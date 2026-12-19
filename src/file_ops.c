#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "file_ops.h"

/* Hard link olusturur: link(source, target) */
int cmd_mylink(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: mylink <source> <target>\n");
        return -1;
    }
    if (link(argv[1], argv[2]) < 0) {
        perror("link");
        return -1;
    }
    return 0;
}

/* Sembolik (soft) link olusturur: symlink(target, link_name) */
int cmd_mysymlink(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: mysymlink <target> <link_name>\n");
        return -1;
    }
    if (symlink(argv[1], argv[2]) < 0) {
        perror("symlink");
        return -1;
    }
    return 0;
}

/* Sembolik linkin hedef yolunu okur ve yazdirir */
int cmd_myreadlink(int argc, char **argv) {
    char buf[4096];
    ssize_t len;

    if (argc != 2) {
        fprintf(stderr, "Usage: myreadlink <link_name>\n");
        return -1;
    }

    len = readlink(argv[1], buf, sizeof(buf) - 1);
    if (len < 0) {
        perror("readlink");
        return -1;
    }
    /* readlink() sonuna '\0' koymaz, kendimiz ekliyoruz */
    buf[len] = '\0';
    printf("%s\n", buf);
    return 0;
}

/* Octal izin bitlerini (orn. 0644) dosyaya uygular */
int cmd_mychmod(int argc, char **argv) {
    char *endptr = NULL;
    long mode;

    if (argc != 3) {
        fprintf(stderr, "Usage: mychmod <octal_mode> <file>\n");
        return -1;
    }

    mode = strtol(argv[1], &endptr, 8);
    if (*argv[1] == '\0' || *endptr != '\0' || mode < 0 || mode > 07777) {
        fprintf(stderr, "mychmod: invalid mode '%s'\n", argv[1]);
        return -1;
    }

    if (chmod(argv[2], (mode_t)mode) < 0) {
        perror("chmod");
        return -1;
    }
    return 0;
}

/* Mevcut umask degerini gosterir veya yeni octal maske ayarlar */
int cmd_myumask(int argc, char **argv) {
    if (argc == 1) {
        mode_t cur = umask(0);
        umask(cur);
        printf("%04o\n", (unsigned int)cur);
        return 0;
    }
    if (argc != 2) {
        fprintf(stderr, "Usage: myumask [octal_mask]\n");
        return -1;
    }

    char *endptr = NULL;
    long new_mask = strtol(argv[1], &endptr, 8);
    if (*argv[1] == '\0' || *endptr != '\0' || new_mask < 0 || new_mask > 0777) {
        fprintf(stderr, "myumask: invalid mask '%s'\n", argv[1]);
        return -1;
    }

    mode_t old_mask = umask((mode_t)new_mask);
    printf("umask changed: %04o -> %04o\n",
           (unsigned int)old_mask, (unsigned int)new_mask);
    return 0;
}

/* Dizin girisini unlink() ile kaldirir */
int cmd_myunlink(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: myunlink <file>\n");
        return -1;
    }
    if (unlink(argv[1]) < 0) {
        perror("unlink");
        return -1;
    }
    return 0;
}

/* Short write durumunda kalan byte'lari da yazan yardimci fonksiyon */
static int write_all(int fd, const char *buf, size_t count) {
    size_t written = 0;
    while (written < count) {
        ssize_t n = write(fd, buf + written, count - written);
        if (n < 0) {
            perror("write");
            return -1;
        }
        written += (size_t)n;
    }
    return 0;
}

/* Yontem A: Tamponsuz, tek seferde 1 byte read()/write() sistem cagrilari */
static int copy_syscall_1b(const char *src, const char *dst) {
    int in_fd = open(src, O_RDONLY);
    if (in_fd < 0) {
        perror(src);
        return -1;
    }
    int out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd < 0) {
        perror(dst);
        close(in_fd);
        return -1;
    }

    char c;
    ssize_t n;
    while ((n = read(in_fd, &c, 1)) > 0) {
        if (write_all(out_fd, &c, 1) < 0) {
            close(in_fd);
            close(out_fd);
            return -1;
        }
    }
    if (n < 0) {
        perror("read");
        close(in_fd);
        close(out_fd);
        return -1;
    }

    close(in_fd);
    if (close(out_fd) < 0) {
        perror("close");
        return -1;
    }
    return 0;
}

/* Yontem B: Verilen bufsize degeri ile tamponlu read()/write() */
static int copy_syscall_buf(const char *src, const char *dst, size_t bufsize) {
    int in_fd = open(src, O_RDONLY);
    if (in_fd < 0) {
        perror(src);
        return -1;
    }
    int out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd < 0) {
        perror(dst);
        close(in_fd);
        return -1;
    }

    char *buf = malloc(bufsize);
    if (buf == NULL) {
        perror("malloc");
        close(in_fd);
        close(out_fd);
        return -1;
    }

    ssize_t n;
    while ((n = read(in_fd, buf, bufsize)) > 0) {
        if (write_all(out_fd, buf, (size_t)n) < 0) {
            free(buf);
            close(in_fd);
            close(out_fd);
            return -1;
        }
    }
    if (n < 0) {
        perror("read");
        free(buf);
        close(in_fd);
        close(out_fd);
        return -1;
    }

    free(buf);
    close(in_fd);
    if (close(out_fd) < 0) {
        perror("close");
        return -1;
    }
    return 0;
}

/* Yontem C: Karakter bazli standart C I/O (EOF ayrimi icin c degiskeni int turunde) */
static int copy_stdio_char(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (in == NULL) {
        perror(src);
        return -1;
    }
    FILE *out = fopen(dst, "wb");
    if (out == NULL) {
        perror(dst);
        fclose(in);
        return -1;
    }

    int c;
    while ((c = fgetc(in)) != EOF) {
        if (fputc(c, out) == EOF) {
            perror("fputc");
            fclose(in);
            fclose(out);
            return -1;
        }
    }

    /* fclose() oncesinde okuma/yazma hatasi ve flush kontrolu */
    if (ferror(in)) {
        perror("fgetc");
        fclose(in);
        fclose(out);
        return -1;
    }
    if (fflush(out) == EOF || ferror(out)) {
        perror("fflush");
        fclose(in);
        fclose(out);
        return -1;
    }

    fclose(in);
    if (fclose(out) == EOF) {
        perror("fclose");
        return -1;
    }
    return 0;
}

/* Yontem D: Tamponlu fread()/fwrite() standart C I/O */
static int copy_stdio_buf(const char *src, const char *dst, size_t bufsize) {
    FILE *in = fopen(src, "rb");
    if (in == NULL) {
        perror(src);
        return -1;
    }
    FILE *out = fopen(dst, "wb");
    if (out == NULL) {
        perror(dst);
        fclose(in);
        return -1;
    }

    char *buf = malloc(bufsize);
    if (buf == NULL) {
        perror("malloc");
        fclose(in);
        fclose(out);
        return -1;
    }

    size_t n;
    while ((n = fread(buf, 1, bufsize, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            perror("fwrite");
            free(buf);
            fclose(in);
            fclose(out);
            return -1;
        }
    }

    if (ferror(in)) {
        perror("fread");
        free(buf);
        fclose(in);
        fclose(out);
        return -1;
    }
    if (fflush(out) == EOF || ferror(out)) {
        perror("fflush");
        free(buf);
        fclose(in);
        fclose(out);
        return -1;
    }

    free(buf);
    fclose(in);
    if (fclose(out) == EOF) {
        perror("fclose");
        return -1;
    }
    return 0;
}

/*
 * 4 kopyalama yontemini ayri hedef dosyalara yazarak calistirir.
 * Istege bagli 3. argumanla tek bir yontem de secilebilir (orn. B_8K).
 */
int cmd_mycat_bench(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "Usage: mycat_bench <source> <target_prefix> [method]\n");
        return -1;
    }

    const char *src = argv[1];
    const char *prefix = argv[2];
    const char *only = (argc == 4) ? argv[3] : NULL;
    const size_t sizes[] = {128, 1024, 8192, 65536};
    const char *labels[] = {"128B", "1K", "8K", "64K"};
    char dst[4096];
    int i;

    if (only == NULL || strcmp(only, "A") == 0) {
        snprintf(dst, sizeof(dst), "%s_A_1B", prefix);
        if (copy_syscall_1b(src, dst) < 0) return -1;
        printf("Method A (read/write 1B) -> %s OK\n", dst);
    }

    for (i = 0; i < 4; i++) {
        char tag[32];
        snprintf(tag, sizeof(tag), "B_%s", labels[i]);
        if (only == NULL || strcmp(only, tag) == 0) {
            snprintf(dst, sizeof(dst), "%s_%s", prefix, tag);
            if (copy_syscall_buf(src, dst, sizes[i]) < 0) return -1;
            printf("Method B (read/write %s) -> %s OK\n", labels[i], dst);
        }
    }

    if (only == NULL || strcmp(only, "C") == 0) {
        snprintf(dst, sizeof(dst), "%s_C_char", prefix);
        if (copy_stdio_char(src, dst) < 0) return -1;
        printf("Method C (fgetc/fputc) -> %s OK\n", dst);
    }

    for (i = 0; i < 4; i++) {
        char tag[32];
        snprintf(tag, sizeof(tag), "D_%s", labels[i]);
        if (only == NULL || strcmp(only, tag) == 0) {
            snprintf(dst, sizeof(dst), "%s_%s", prefix, tag);
            if (copy_stdio_buf(src, dst, sizes[i]) < 0) return -1;
            printf("Method D (fread/fwrite %s) -> %s OK\n", labels[i], dst);
        }
    }

    return 0;
}