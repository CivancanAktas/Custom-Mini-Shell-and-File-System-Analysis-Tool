#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "dir_manager.h"

/* Hard link ve dizin dongulerini yakalamak icin (st_dev, st_ino) cifti */
typedef struct {
    dev_t dev;
    ino_t ino;
} InodeKey;

typedef struct {
    InodeKey *items;
    size_t count;
    size_t capacity;
} InodeSet;

/* Dosya ve alt dizin yollarini tutan dinamik liste */
typedef struct {
    char **paths;
    size_t count;
    size_t capacity;
} PathList;

static void init_inode_set(InodeSet *set) {
    set->items = NULL;
    set->count = 0;
    set->capacity = 0;
}

static int seen_inode(const InodeSet *set, dev_t dev, ino_t ino) {
    size_t i;
    for (i = 0; i < set->count; i++) {
        if (set->items[i].dev == dev && set->items[i].ino == ino) {
            return 1;
        }
    }
    return 0;
}

static int add_inode(InodeSet *set, dev_t dev, ino_t ino) {
    if (set->count == set->capacity) {
        size_t new_cap = (set->capacity == 0) ? 64 : set->capacity * 2;
        InodeKey *tmp = realloc(set->items, new_cap * sizeof(InodeKey));
        if (tmp == NULL) {
            perror("realloc");
            return -1;
        }
        set->items = tmp;
        set->capacity = new_cap;
    }
    set->items[set->count].dev = dev;
    set->items[set->count].ino = ino;
    set->count++;
    return 0;
}

static void free_inode_set(InodeSet *set) {
    free(set->items);
    set->items = NULL;
    set->count = 0;
    set->capacity = 0;
}

static void init_path_list(PathList *list) {
    list->paths = NULL;
    list->count = 0;
    list->capacity = 0;
}

static int add_path(PathList *list, const char *path) {
    if (list->count == list->capacity) {
        size_t new_cap = (list->capacity == 0) ? 16 : list->capacity * 2;
        char **tmp = realloc(list->paths, new_cap * sizeof(char *));
        if (tmp == NULL) {
            perror("realloc");
            return -1;
        }
        list->paths = tmp;
        list->capacity = new_cap;
    }
    /* readdir() icerigi sonraki cagrida degisebilecegi icin strdup() ile kopyaliyoruz */
    list->paths[list->count] = strdup(path);
    if (list->paths[list->count] == NULL) {
        perror("strdup");
        return -1;
    }
    list->count++;
    return 0;
}

static void free_path_list(PathList *list) {
    size_t i;
    for (i = 0; i < list->count; i++) {
        free(list->paths[i]);
    }
    free(list->paths);
    list->paths = NULL;
    list->count = 0;
    list->capacity = 0;
}

static int cmp_strings(const void *a, const void *b) {
    const char *sa = *(const char * const *)a;
    const char *sb = *(const char * const *)b;
    return strcmp(sa, sb);
}

/*
 * myls -F [directory] komutu:
 * Dizin girislerini alfabetik siralar ve dosya turune gore /, @ veya * ekler.
 */
int cmd_myls(int argc, char **argv) {
    const char *dir_path = ".";
    int show_classify = 0;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-F") == 0) {
            show_classify = 1;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "myls: unsupported option '%s'\n", argv[i]);
            return -1;
        } else {
            dir_path = argv[i];
        }
    }
    (void)show_classify;

    DIR *d = opendir(dir_path);
    if (d == NULL) {
        perror(dir_path);
        return -1;
    }

    PathList names;
    init_path_list(&names);

    struct dirent *de;
    for (de = readdir(d); de != NULL; de = readdir(d)) {
        if (add_path(&names, de->d_name) < 0) {
            closedir(d);
            free_path_list(&names);
            return -1;
        }
    }
    closedir(d);

    qsort(names.paths, names.count, sizeof(char *), cmp_strings);

    for (i = 0; (size_t)i < names.count; i++) {
        const char *name = names.paths[i];
        size_t full_len = strlen(dir_path) + strlen(name) + 2;
        char *s = malloc(full_len);
        if (s == NULL) {
            perror("malloc");
            free_path_list(&names);
            return -1;
        }
        snprintf(s, full_len, "%s/%s", dir_path, name);

        struct stat buf;
        /* Sembolik linkin kendisini tanimak icin stat() yerine lstat() kullaniyoruz */
        int exists = lstat(s, &buf);
        if (exists < 0) {
            perror(s);
            free(s);
            continue;
        }

        char suffix = '\0';
        if (S_ISDIR(buf.st_mode)) {
            suffix = '/';
        } else if (S_ISLNK(buf.st_mode)) {
            suffix = '@';
        } else if (S_ISREG(buf.st_mode) &&
                   (buf.st_mode & (S_IXUSR | S_IXGRP | S_IXOTH))) {
            suffix = '*';
        }

        if (suffix != '\0') {
            printf("%s%c\n", name, suffix);
        } else {
            printf("%s\n", name);
        }

        free(s);
    }

    free_path_list(&names);
    return 0;
}

/*
 * Ders notlarindaki prsize8.c yaklasimi:
 * Alt dizin yollarini listeye alip once closedir(d) ile akisi kapatir,
 * ardindan alt dizinlere inerek acik DIR* sayisini sinirli tutar.
 */
static long long get_size(const char *fn, InodeSet *reg_inodes,
                          InodeSet *dir_inodes, int track_hardlinks,
                          int *err_count) {
    DIR *d = opendir(fn);
    if (d == NULL) {
        perror(fn);
        (*err_count)++;
        return 0;
    }

    PathList directories;
    init_path_list(&directories);

    long long total_size = 0;
    struct dirent *de;

    for (de = readdir(d); de != NULL; de = readdir(d)) {
        /* Sonsuz donguyu onlemek icin . ve .. girislerini atla */
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
            continue;
        }

        size_t path_len = strlen(fn) + strlen(de->d_name) + 2;
        char *s = malloc(path_len);
        if (s == NULL) {
            perror("malloc");
            (*err_count)++;
            continue;
        }
        snprintf(s, path_len, "%s/%s", fn, de->d_name);

        struct stat buf;
        int exists = lstat(s, &buf);
        if (exists < 0) {
            perror(s);
            (*err_count)++;
            free(s);
            continue;
        }

        if (S_ISREG(buf.st_mode)) {
            /* Hard link takibi aciksa ayni (st_dev, st_ino) sadece bir kez sayilir */
            if (!track_hardlinks) {
                total_size += (long long)buf.st_size;
            } else if (!seen_inode(reg_inodes, buf.st_dev, buf.st_ino)) {
                total_size += (long long)buf.st_size;
                add_inode(reg_inodes, buf.st_dev, buf.st_ino);
            }
        } else if (S_ISDIR(buf.st_mode)) {
            /* Dizin dongulerini ve tekrarli erisimi onle */
            if (!seen_inode(dir_inodes, buf.st_dev, buf.st_ino)) {
                add_inode(dir_inodes, buf.st_dev, buf.st_ino);
                add_path(&directories, s);
            }
        }
        /* Sembolik linkler (S_ISLNK) varsayilan olarak takip edilmez */

        free(s);
    }

    closedir(d);

    size_t i;
    for (i = 0; i < directories.count; i++) {
        total_size += get_size(directories.paths[i], reg_inodes, dir_inodes,
                               track_hardlinks, err_count);
    }

    free_path_list(&directories);
    return total_size;
}

/* mydu [-n] [directory]: Toplam mantiksal dosya boyutunu byte ve KiB/MiB olarak basar */
int cmd_mydu(int argc, char **argv) {
    const char *dir_path = ".";
    int track_hardlinks = 1;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0) {
            track_hardlinks = 0;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "mydu: unsupported option '%s'\n", argv[i]);
            return -1;
        } else {
            dir_path = argv[i];
        }
    }

    struct stat root_buf;
    if (lstat(dir_path, &root_buf) < 0) {
        perror(dir_path);
        return -1;
    }

    InodeSet reg_inodes;
    InodeSet dir_inodes;
    init_inode_set(&reg_inodes);
    init_inode_set(&dir_inodes);

    long long total_size = 0;
    int err_count = 0;

    if (S_ISREG(root_buf.st_mode)) {
        total_size = (long long)root_buf.st_size;
    } else if (S_ISDIR(root_buf.st_mode)) {
        add_inode(&dir_inodes, root_buf.st_dev, root_buf.st_ino);
        total_size = get_size(dir_path, &reg_inodes, &dir_inodes,
                              track_hardlinks, &err_count);
    }

    if (total_size >= 1024LL * 1024LL) {
        printf("%lld bytes (%.2f MiB)\n", total_size,
               (double)total_size / (1024.0 * 1024.0));
    } else {
        printf("%lld bytes (%.2f KiB)\n", total_size,
               (double)total_size / 1024.0);
    }

    free_inode_set(&reg_inodes);
    free_inode_set(&dir_inodes);
    return (err_count == 0) ? 0 : -1;
}