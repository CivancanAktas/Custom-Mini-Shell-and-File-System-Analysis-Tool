#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include "redirection.h"

/* Verilen stringin ilk len karakterinin tamamen rakam olup olmadigini kontrol eder */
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
 * tokens dizisini tarar; yonlendirme operatorlerini redirs[] dizisine,
 * geriye kalan komut ve argumanlari cmd_argv[] dizisine ayirir.
 * Hata durumunda ayrilmis bellegi temizleyip -1 dondurur.
 */
int parse_redirections(char **tokens, int token_count,
                       char **cmd_argv, int *cmd_argc,
                       Redirection *redirs, int *redir_count) {
    int i;
    *cmd_argc = 0;
    *redir_count = 0;

    for (i = 0; i < token_count; i++) {
        char *tok = tokens[i];
        RedirType rtype = REDIR_NONE;
        int src_fd = -1;
        char *inline_file = NULL;

        /* Standart operator kontrolleri */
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
            /* N> veya 3>dosya gibi sayisal fd iceren operator kontrolu */
            char *gt = strchr(tok, '>');
            if (gt != NULL && gt != tok && is_all_digits(tok, (size_t)(gt - tok))) {
                int fd_num = atoi(tok);
                if (fd_num < 0 || fd_num > 1023) {
                    fprintf(stderr, "Syntax error: invalid file descriptor '%s'\n", tok);
                    free_redirections(redirs, *redir_count);
                    *redir_count = 0;
                    return -1;
                }
                if (strcmp(gt, ">") == 0) {
                    rtype = (fd_num == 2) ? REDIR_ERR : REDIR_FD_OUT;
                    src_fd = fd_num;
                } else if (gt[1] != '\0' && gt[1] != '>' && gt[1] != '&') {
                    rtype = (fd_num == 2) ? REDIR_ERR : REDIR_FD_OUT;
                    src_fd = fd_num;
                    inline_file = gt + 1;
                }
            }
        }

        if (rtype != REDIR_NONE) {
            if (*redir_count >= MAX_REDIRS) {
                fprintf(stderr, "Syntax error: too many redirections\n");
                free_redirections(redirs, *redir_count);
                *redir_count = 0;
                return -1;
            }

            redirs[*redir_count].type = rtype;
            redirs[*redir_count].src_fd = src_fd;
            redirs[*redir_count].filename = NULL;

            /* 2>&1 haric tum yonlendirmelerde hedef dosya adi gereklidir */
            if (rtype != REDIR_ERR_TO_OUT) {
                char *target = inline_file;
                if (target == NULL) {
                    if (i + 1 >= token_count) {
                        fprintf(stderr, "Syntax error: missing filename after '%s'\n", tok);
                        free_redirections(redirs, *redir_count);
                        *redir_count = 0;
                        return -1;
                    }
                    target = tokens[++i];
                    /* Dosya adi yerine baska bir operator gelirse sozdizimi hatasi */
                    if (strcmp(target, ">") == 0 || strcmp(target, ">>") == 0 ||
                        strcmp(target, "<") == 0 || strcmp(target, "2>") == 0 ||
                        strcmp(target, "2>&1") == 0) {
                        fprintf(stderr, "Syntax error: unexpected token '%s'\n", target);
                        free_redirections(redirs, *redir_count);
                        *redir_count = 0;
                        return -1;
                    }
                }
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
            /* Operator degilse komut veya arguman olarak ekle */
            cmd_argv[(*cmd_argc)++] = tok;
        }
    }

    /* execvp() NULL ile sonlanan arguman dizisi bekler */
    cmd_argv[*cmd_argc] = NULL;
    return 0;
}

/*
 * apply_redirections:
 * redirs[] dizisindeki islemleri SOLDAN SAGA sirayla uygular.
 * Bu sira sayesinde "cmd > out 2>&1" ile "cmd 2>&1 > out" farkli sonuclar uretir.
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
                /* Yazma amacli ac, yoksa olustur, varsa icerigini sifirla (O_TRUNC) */
                fd = open(redirs[i].filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) {
                    perror(redirs[i].filename);
                    return -1;
                }
                /* Yeni acilan dosyayi target_fd (1, 2 veya N) uzerine kopyala */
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
                /* Salt okunur modda ac (O_RDONLY) */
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
                /* O anki stdout (1) nereye isaret ediyorsa stderr (2) de oraya baglanir */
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

/* Dinamik olarak ayrilan dosya adi stringlerini serbest birakir */
void free_redirections(Redirection *redirs, int redir_count) {
    int i;
    for (i = 0; i < redir_count; i++) {
        free(redirs[i].filename);
        redirs[i].filename = NULL;
    }
}