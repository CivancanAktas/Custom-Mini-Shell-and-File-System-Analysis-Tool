#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include "redirection.h"

/*
 * Yardimci fonksiyon: s stringinin ilk 'len' karakterinin
 * tamamen rakamlardan (0-9) olusup olusmadigini kontrol eder.
 * N> gibi sayisal fd yonlendirmelerini yakalamak icin kullanilir.
 */
static int is_all_digits(const char *s, size_t len) {
    size_t i;
    if (len == 0) return 0;
    for (i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return 0;
    }
    return 1;
}

/*
 * parse_redirections:
 * tokens[] dizisini soldan saga tarar. Tirnak disindaki yonlendirme
 * operatorlerini redirs[] dizisine, geriye kalan komut ve argumanlari
 * ise cmd_argv[] dizisine ayirir.
 */
int parse_redirections(char **tokens, const int *is_quoted, int token_count,
                       char **cmd_argv, int *cmd_argc,
                       Redirection *redirs, int *redir_count) {
    int i;
    *cmd_argc = 0;
    *redir_count = 0;

    for (i = 0; i < token_count; i++) {
        char *tok = tokens[i];
        int quoted = is_quoted[i];
        RedirType rtype = REDIR_NONE;
        int src_fd = -1;
        char *inline_file = NULL; /* Orn: "3>out.txt" bitisik yazilirsa "out.txt" kismini tutar */

        /* Tirnak icinden gelen ">" veya "2>&1" gibi ifadeler operator degil duz argumandir */
        if (!quoted) {
            if (strcmp(tok, "2>&1") == 0) {
                rtype = REDIR_ERR_TO_OUT;
                src_fd = 2;
            } else if (strcmp(tok, ">>") == 0) {
                rtype = REDIR_APPEND;
                src_fd = 1;
            } else if (strcmp(tok, ">") == 0) {
                rtype = REDIR_OUT;
                src_fd = 1;
            } else if (strcmp(tok, "<") == 0) {
                rtype = REDIR_IN;
                src_fd = 0;
            } else if (strcmp(tok, "2>") == 0) {
                rtype = REDIR_ERR;
                src_fd = 2;
            } else {
                /* Sayisal dosya tanimlayici iceren operator kontrolu (orn: 3> veya 9>dosya) */
                char *gt = strchr(tok, '>');
                if (gt != NULL && gt != tok && is_all_digits(tok, (size_t)(gt - tok))) {
                    int fd_num = atoi(tok);
                    if (fd_num < 0 || fd_num > 1023) {
                        fprintf(stderr, "Syntax error: invalid file descriptor '%s'\n", tok);
                        free_redirections(redirs, *redir_count);
                        *redir_count = 0;
                        return -1;
                    }
                    /* Desteklenmeyen 2>>, 3>> veya 3>&1 gibi kalip gelirse acik hata ver */
                    if (gt[1] == '>' || gt[1] == '&') {
                        fprintf(stderr, "Syntax error: unsupported redirection '%s'\n", tok);
                        free_redirections(redirs, *redir_count);
                        *redir_count = 0;
                        return -1;
                    }
                    if (strcmp(gt, ">") == 0) {
                        rtype = (fd_num == 2) ? REDIR_ERR : REDIR_FD_OUT;
                        src_fd = fd_num;
                    } else if (gt[1] != '\0') {
                        /* Bitisik dosya adi varsa (orn: 3>dosya.txt) */
                        rtype = (fd_num == 2) ? REDIR_ERR : REDIR_FD_OUT;
                        src_fd = fd_num;
                        inline_file = gt + 1;
                    }
                }
            }
        }

        if (rtype != REDIR_NONE) {
            /* Dizi siniri asilirsa bellek tasmasi onlenir */
            if (*redir_count >= MAX_REDIRS) {
                fprintf(stderr, "Syntax error: too many redirections\n");
                free_redirections(redirs, *redir_count);
                *redir_count = 0;
                return -1;
            }

            redirs[*redir_count].type = rtype;
            redirs[*redir_count].src_fd = src_fd;
            redirs[*redir_count].filename = NULL;

            /* 2>&1 haric tum yonlendirmelerde bir hedef dosya adi zorunludur */
            if (rtype != REDIR_ERR_TO_OUT) {
                char *target = inline_file;
                if (target == NULL) {
                    /* Operatorun ardindan dosya adi gelmemisse sozdizimi hatasi */
                    if (i + 1 >= token_count) {
                        fprintf(stderr, "Syntax error: missing filename after '%s'\n", tok);
                        free_redirections(redirs, *redir_count);
                        *redir_count = 0;
                        return -1;
                    }
                    /* Dosya adi beklerken tirnaksiz baska bir operator gelirse hata ver */
                    if (!is_quoted[i + 1]) {
                        char *next = tokens[i + 1];
                        if (strcmp(next, ">") == 0 || strcmp(next, ">>") == 0 ||
                            strcmp(next, "<") == 0 || strcmp(next, "2>") == 0 ||
                            strcmp(next, "2>&1") == 0) {
                            fprintf(stderr, "Syntax error: unexpected token '%s'\n", next);
                            free_redirections(redirs, *redir_count);
                            *redir_count = 0;
                            return -1;
                        }
                    }
                    /* Sonraki token dosya adi olarak alinir ve dongu indeksi ilerletilir */
                    target = tokens[++i];
                }
                /* Dosya adini heap'e kopyala (free_redirections ile temizlenecek) */
                redirs[*redir_count].filename = strdup(target);
                if (redirs[*redir_count].filename == NULL) {
                    perror("strdup");
                    free_redirections(redirs, *redir_count);
                    *redir_count = 0;
                    return -1;
                }
            }
            (*redir_count)++;
        } else {
            /* Operator degilse calistirilacak komut veya arguman olarak ekle */
            cmd_argv[(*cmd_argc)++] = tok;
        }
    }

    /* execvp() son elemani NULL olan bir argv dizisi bekler */
    cmd_argv[*cmd_argc] = NULL;
    return 0;
}

/*
 * apply_redirections:
 * redirs[] dizisindeki islemleri SOLDAN SAGA sirayla uygular.
 * Bu sira sayesinde "cmd > out.txt 2>&1" ile "cmd 2>&1 > out.txt"
 * komutlarinin stdout/stderr hedefleri birbirinden farkli olur.
 */
int apply_redirections(const Redirection *redirs, int redir_count) {
    int i;
    for (i = 0; i < redir_count; i++) {
        int fd = -1;
        int target_fd = redirs[i].src_fd;

        switch (redirs[i].type) {
            case REDIR_OUT:
            case REDIR_ERR:
            case REDIR_FD_OUT:
                /* Yazma modunda ac; yoksa 0644 izniyle olustur, varsa icerigi sifirla */
                fd = open(redirs[i].filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) {
                    perror(redirs[i].filename);
                    return -1;
                }
                /* Acilan dosyayi target_fd (1, 2 veya N) uzerine kopyala */
                if (dup2(fd, target_fd) < 0) {
                    perror("dup2");
                    close(fd);
                    return -1;
                }
                /* Gecici fd hedef fd'den farkliysa fd sizintisini onlemek icin kapat */
                if (fd != target_fd) {
                    close(fd);
                }
                break;

            case REDIR_APPEND:
                /* Dosyanin sonuna ekleme modunda ac (O_APPEND) */
                fd = open(redirs[i].filename, O_WRONLY | O_CREAT | O_APPEND, 0644);
                if (fd < 0) {
                    perror(redirs[i].filename);
                    return -1;
                }
                if (dup2(fd, STDOUT_FILENO) < 0) {
                    perror("dup2");
                    close(fd);
                    return -1;
                }
                if (fd != STDOUT_FILENO) {
                    close(fd);
                }
                break;

            case REDIR_IN:
                /* Dosyayi salt okunur modda ac ve stdin'e (fd 0) bagla */
                fd = open(redirs[i].filename, O_RDONLY);
                if (fd < 0) {
                    perror(redirs[i].filename);
                    return -1;
                }
                if (dup2(fd, STDIN_FILENO) < 0) {
                    perror("dup2");
                    close(fd);
                    return -1;
                }
                if (fd != STDIN_FILENO) {
                    close(fd);
                }
                break;

            case REDIR_ERR_TO_OUT:
                /* O anki stdout (1) nereye isaret ediyorsa stderr (2) de oraya kopyalanir */
                if (dup2(STDOUT_FILENO, STDERR_FILENO) < 0) {
                    perror("dup2");
                    return -1;
                }
                break;

            default:
                break;
        }
    }
    return 0;
}

/* parse_redirections icinde strdup() ile ayrilan dosya adlarini temizler */
void free_redirections(Redirection *redirs, int redir_count) {
    int i;
    for (i = 0; i < redir_count; i++) {
        free(redirs[i].filename);
        redirs[i].filename = NULL;
    }
}