#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"
#include "redirection.h"
#include "dir_manager.h"
#include "file_ops.h"

/*
 * Yardimci fonksiyon: Bir token stringini heap'e kopyalayip tokens[] dizisine ekler
 * ve tirnak icinden gelip gelmedigini is_quoted[] dizisine kaydeder.
 */
static int add_token(char **tokens, int *is_quoted, int *count, int max_tokens,
                     const char *str, int quoted) {
    if (*count >= max_tokens - 1) {
        fprintf(stderr, "Error: too many arguments\n");
        free_tokens(tokens, *count);
        return -1;
    }
    tokens[*count] = strdup(str);
    if (tokens[*count] == NULL) {
        perror("strdup");
        free_tokens(tokens, *count);
        return -1;
    }
    is_quoted[*count] = quoted;
    (*count)++;
    return 0;
}

/*
 * tokenize_line:
 * Bosluklara gore satiri kelimelere ayirir.
 * Tek ('...') ve cift ("...") tirnak icindeki bosluklari ve operatorleri korur.
 * Tirnak disindaki bitisik yonlendirme operatorlerini (orn: echo hi>out.txt)
 * ayri birer token olarak boler.
 */
int tokenize_line(const char *line, char **tokens, int *is_quoted, int max_tokens) {
    int count = 0;
    const char *p = line;

    while (*p != '\0') {
        /* Bastaki bosluklari (space, tab, newline) atla */
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') break;

        /* Tirnak disinda dogrudan karsilasilan yonlendirme operatorleri */
        if (strncmp(p, "2>&1", 4) == 0 &&
            (p[4] == '\0' || isspace((unsigned char)p[4]) || p[4] == '>' || p[4] == '<')) {
            if (add_token(tokens, is_quoted, &count, max_tokens, "2>&1", 0) < 0) return -1;
            p += 4;
            continue;
        }
        if (strncmp(p, ">>", 2) == 0) {
            if (add_token(tokens, is_quoted, &count, max_tokens, ">>", 0) < 0) return -1;
            p += 2;
            continue;
        }
        if (*p == '>' || *p == '<') {
            char op[2] = { *p, '\0' };
            if (add_token(tokens, is_quoted, &count, max_tokens, op, 0) < 0) return -1;
            p++;
            continue;
        }

        char buf[MAX_LINE];
        int len = 0;
        int quoted = 0;

        /* Normal kelime veya tirnakli argumani oku */
        while (*p != '\0' && !isspace((unsigned char)*p)) {
            /* Tirnak disindayken '>' veya '<' gorursek bitisik operatoru ayir */
            if (*p == '>' || *p == '<') {
                if (!quoted && len > 0) {
                    /* Oncesindeki karakterlerin tamami rakamsa N> veya N>&M kalibidir */
                    int all_digits = 1;
                    for (int k = 0; k < len; k++) {
                        if (!isdigit((unsigned char)buf[k])) {
                            all_digits = 0;
                            break;
                        }
                    }
                    if (all_digits && *p == '>') {
                        /* 2>&1 veya desteklenmeyen N>>/N>&M kalibini tek token olarak al */
                        if (strncmp(p, ">&", 2) == 0 || strncmp(p, ">>", 2) == 0) {
                            while (*p != '\0' && !isspace((unsigned char)*p) && len < MAX_LINE - 1) {
                                buf[len++] = *p++;
                            }
                            break;
                        }
                        buf[len++] = *p++;
                        break;
                    }
                }
                break;
            }

            /* Tek veya cift tirnak baslangici */
            if (*p == '\'' || *p == '"') {
                quoted = 1;
                char quote = *p++;
                /* Kapanis tirnagini bulana kadar bosluk dahil her seyi buf'a al */
                while (*p != '\0' && *p != quote) {
                    if (len < MAX_LINE - 1) {
                        buf[len++] = *p;
                    }
                    p++;
                }
                /* Kapanmamis tirnak varsa sozdizimi hatasi dondur */
                if (*p != quote) {
                    fprintf(stderr, "Syntax error: unclosed quote\n");
                    free_tokens(tokens, count);
                    return -1;
                }
                p++; /* Kapanis tirnagini atla */
            } else {
                if (len < MAX_LINE - 1) {
                    buf[len++] = *p;
                }
                p++;
            }
        }

        buf[len] = '\0';
        if (add_token(tokens, is_quoted, &count, max_tokens, buf, quoted) < 0) return -1;
    }

    tokens[count] = NULL;
    return count;
}

/* Dinamik olarak ayrilan tum token bellegini serbest birakir */
void free_tokens(char **tokens, int count) {
    int i;
    for (i = 0; i < count; i++) {
        free(tokens[i]);
        tokens[i] = NULL;
    }
}

/* Verilen komutun kabuk ici (built-in) bir komut olup olmadigini kontrol eder */
static int is_builtin(const char *cmd) {
    if (strcmp(cmd, "exit") == 0) return 1;
    if (strcmp(cmd, "myls") == 0) return 1;
    if (strcmp(cmd, "mydu") == 0) return 1;
    if (strcmp(cmd, "mylink") == 0) return 1;
    if (strcmp(cmd, "mysymlink") == 0) return 1;
    if (strcmp(cmd, "myreadlink") == 0) return 1;
    if (strcmp(cmd, "mychmod") == 0) return 1;
    if (strcmp(cmd, "myumask") == 0) return 1;
    if (strcmp(cmd, "myunlink") == 0) return 1;
    if (strcmp(cmd, "mycat_bench") == 0) return 1;
    return 0;
}

/* Built-in komutu ilgili modulun C fonksiyonuna yonlendirir */
static int run_builtin(int argc, char **argv) {
    if (strcmp(argv[0], "myls") == 0) return cmd_myls(argc, argv);
    if (strcmp(argv[0], "mydu") == 0) return cmd_mydu(argc, argv);
    if (strcmp(argv[0], "mylink") == 0) return cmd_mylink(argc, argv);
    if (strcmp(argv[0], "mysymlink") == 0) return cmd_mysymlink(argc, argv);
    if (strcmp(argv[0], "myreadlink") == 0) return cmd_myreadlink(argc, argv);
    if (strcmp(argv[0], "mychmod") == 0) return cmd_mychmod(argc, argv);
    if (strcmp(argv[0], "myumask") == 0) return cmd_myumask(argc, argv);
    if (strcmp(argv[0], "myunlink") == 0) return cmd_myunlink(argc, argv);
    if (strcmp(argv[0], "mycat_bench") == 0) return cmd_mycat_bench(argc, argv);
    return -1;
}

/*
 * run_myumask_in_parent:
 * POSIX umask() surece ozeldir; child icinde degistirilirse parent kabugu etkilemez.
 * Bu nedenle myumask her zaman parent'ta calisir. Eger yonlendirme varsa orijinal
 * 0, 1, 2 descriptor'lari dup() ile yedeklenir, islem bitince dup2() ile geri yuklenir.
 */
static void run_myumask_in_parent(int argc, char **argv, const Redirection *redirs, int redir_count) {
    int saved_stdin = -1, saved_stdout = -1, saved_stderr = -1;

    if (redir_count > 0) {
        saved_stdin = dup(STDIN_FILENO);
        saved_stdout = dup(STDOUT_FILENO);
        saved_stderr = dup(STDERR_FILENO);

        if (apply_redirections(redirs, redir_count) < 0) {
            if (saved_stdin >= 0) { dup2(saved_stdin, STDIN_FILENO); close(saved_stdin); }
            if (saved_stdout >= 0) { dup2(saved_stdout, STDOUT_FILENO); close(saved_stdout); }
            if (saved_stderr >= 0) { dup2(saved_stderr, STDERR_FILENO); close(saved_stderr); }
            return;
        }
    }

    run_builtin(argc, argv);
    /* Yonlendirilmis dosyaya tamponda veri kalmamasi icin buffer'lari bosalt */
    fflush(stdout);
    fflush(stderr);

    if (redir_count > 0) {
        if (saved_stdin >= 0) { dup2(saved_stdin, STDIN_FILENO); close(saved_stdin); }
        if (saved_stdout >= 0) { dup2(saved_stdout, STDOUT_FILENO); close(saved_stdout); }
        if (saved_stderr >= 0) { dup2(saved_stderr, STDERR_FILENO); close(saved_stderr); }
    }
}

/*
 * execute_command:
 * 1. parse_redirections ile arguman ve yonlendirmeleri ayirir.
 * 2. exit, myumask ve yonlendirmesiz built-in'leri parent'ta calistirir.
 * 3. Harici komutlar veya yonlendirmeli built-in'ler icin fork() ile child acar.
 * 4. Child icinde apply_redirections() sonrasi run_builtin() veya execvp() calistirir.
 * 5. Parent, waitpid() ile child'in bitmesini bekler ve bellegi temizler.
 */
int execute_command(char **tokens, const int *is_quoted, int token_count) {
    char *cmd_argv[MAX_ARGS];
    int cmd_argc = 0;
    Redirection redirs[MAX_REDIRS];
    int redir_count = 0;

    if (token_count == 0) {
        return 0;
    }

    if (parse_redirections(tokens, is_quoted, token_count, cmd_argv, &cmd_argc,
                           redirs, &redir_count) < 0) {
        return 0;
    }

    if (cmd_argc == 0) {
        fprintf(stderr, "Syntax error: missing command\n");
        free_redirections(redirs, redir_count);
        return 0;
    }

    /* exit komutu dogrudan ana donguyu sonlandirmak icin 1 dondurur */
    if (strcmp(cmd_argv[0], "exit") == 0) {
        free_redirections(redirs, redir_count);
        return 1;
    }

    /* myumask kabugun maskesini degistirdigi icin her zaman parent'ta calisir */
    if (strcmp(cmd_argv[0], "myumask") == 0) {
        run_myumask_in_parent(cmd_argc, cmd_argv, redirs, redir_count);
        free_redirections(redirs, redir_count);
        return 0;
    }

    /* Yonlendirmesi olmayan built-in'ler gereksiz fork() acmadan parent'ta calisir */
    if (is_builtin(cmd_argv[0]) && redir_count == 0) {
        run_builtin(cmd_argc, cmd_argv);
        free_redirections(redirs, redir_count);
        return 0;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        free_redirections(redirs, redir_count);
        return 0;
    }

    if (pid == 0) {
        /* Child surec: execvp() oncesinde yonlendirmeleri uygula */
        if (apply_redirections(redirs, redir_count) < 0) {
            _exit(1); /* Parent tamponlarini bozmamak icin _exit kullanilir */
        }
        if (is_builtin(cmd_argv[0])) {
            int ret = run_builtin(cmd_argc, cmd_argv);
            fflush(stdout);
            fflush(stderr);
            _exit(ret == 0 ? 0 : 1);
        }
        /* PATH uzerinden harici komutu yukle ve calistir */
        execvp(cmd_argv[0], cmd_argv);
        /* execvp sadece hata durumunda geri doner */
        perror(cmd_argv[0]);
        _exit(127); /* Standart "command not found" cikis kodu */
    } else {
        /* Parent surec: zombi surec olusmamasi icin child'i bekle */
        int status;
        if (waitpid(pid, &status, 0) < 0) {
            perror("waitpid");
        }
    }

    free_redirections(redirs, redir_count);
    return 0;
}

/*
 * run_shell:
 * isatty() ile girisin terminalden mi yoksa dosyadan/pipe'tan mi geldigini kontrol eder.
 * Terminal ise "minishell> " promptu basar, satiri okur, tokenize edip calistirir.
 */
void run_shell(void) {
    char line[MAX_LINE];
    char *tokens[MAX_ARGS];
    int is_quoted[MAX_ARGS];
    int interactive = isatty(STDIN_FILENO);

    while (1) {
        if (interactive) {
            printf("minishell> ");
            fflush(stdout);
        }

        /* EOF (Ctrl+D) gelirse donguden cik */
        if (fgets(line, sizeof(line), stdin) == NULL) {
            if (interactive) {
                printf("\n");
            }
            break;
        }

        /* Satir tamponu astiysa (\n yoksa) geri kalanini temizle ve hata ver */
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] != '\n' && !feof(stdin)) {
            int ch;
            while ((ch = fgetc(stdin)) != '\n' && ch != EOF) {
                /* uzun satirin kalan karakterlerini at */
            }
            fprintf(stderr, "Error: command line exceeds maximum length (%d)\n", MAX_LINE - 1);
            continue;
        }

        int token_count = tokenize_line(line, tokens, is_quoted, MAX_ARGS);
        if (token_count <= 0) {
            continue;
        }

        int should_exit = execute_command(tokens, is_quoted, token_count);
        free_tokens(tokens, token_count);
        if (should_exit) {
            break;
        }
    }
}