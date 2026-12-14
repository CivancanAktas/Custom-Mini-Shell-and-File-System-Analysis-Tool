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

int tokenize_line(const char *line, char **tokens, int max_tokens) {
    int count = 0;
    const char *p = line;

    while (*p != '\0') {
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') break;

        if (count >= max_tokens - 1) {
            fprintf(stderr, "Error: too many arguments\n");
            free_tokens(tokens, count);
            return -1;
        }

        char buf[MAX_LINE];
        int len = 0;

        while (*p != '\0' && !isspace((unsigned char)*p)) {
            if (*p == '\'' || *p == '"') {
                char quote = *p++;
                while (*p != '\0' && *p != quote) {
                    if (len < MAX_LINE - 1) {
                        buf[len++] = *p;
                    }
                    p++;
                }
                if (*p != quote) {
                    fprintf(stderr, "Syntax error: unclosed quote\n");
                    free_tokens(tokens, count);
                    return -1;
                }
                p++;
            } else {
                if (len < MAX_LINE - 1) {
                    buf[len++] = *p;
                }
                p++;
            }
        }

        buf[len] = '\0';
        tokens[count] = strdup(buf);
        if (tokens[count] == NULL) {
            perror("strdup");
            free_tokens(tokens, count);
            return -1;
        }
        count++;
    }

    tokens[count] = NULL;
    return count;
}

void free_tokens(char **tokens, int count) {
    int i;
    for (i = 0; i < count; i++) {
        free(tokens[i]);
        tokens[i] = NULL;
    }
}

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

int execute_command(char **tokens, int token_count) {
    char *cmd_argv[MAX_ARGS];
    int cmd_argc = 0;
    Redirection redirs[MAX_REDIRS];
    int redir_count = 0;

    if (token_count == 0) {
        return 0;
    }

    if (parse_redirections(tokens, token_count, cmd_argv, &cmd_argc,
                           redirs, &redir_count) < 0) {
        return 0;
    }

    if (cmd_argc == 0) {
        fprintf(stderr, "Syntax error: missing command\n");
        free_redirections(redirs, redir_count);
        return 0;
    }

    if (strcmp(cmd_argv[0], "exit") == 0) {
        free_redirections(redirs, redir_count);
        return 1;
    }

    if (is_builtin(cmd_argv[0]) &&
        (redir_count == 0 || strcmp(cmd_argv[0], "myumask") == 0)) {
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
        if (apply_redirections(redirs, redir_count) < 0) {
            _exit(1);
        }
        if (is_builtin(cmd_argv[0])) {
            int ret = run_builtin(cmd_argc, cmd_argv);
            fflush(stdout);
            fflush(stderr);
            _exit(ret == 0 ? 0 : 1);
        }
        execvp(cmd_argv[0], cmd_argv);
        perror(cmd_argv[0]);
        _exit(127);
    } else {
        int status;
        if (waitpid(pid, &status, 0) < 0) {
            perror("waitpid");
        }
    }

    free_redirections(redirs, redir_count);
    return 0;
}

void run_shell(void) {
    char line[MAX_LINE];
    char *tokens[MAX_ARGS];
    int interactive = isatty(STDIN_FILENO);

    while (1) {
        if (interactive) {
            printf("minishell> ");
            fflush(stdout);
        }

        if (fgets(line, sizeof(line), stdin) == NULL) {
            if (interactive) {
                printf("\n");
            }
            break;
        }

        int token_count = tokenize_line(line, tokens, MAX_ARGS);
        if (token_count < 0) {
            continue;
        }
        if (token_count == 0) {
            continue;
        }

        int should_exit = execute_command(tokens, token_count);
        free_tokens(tokens, token_count);
        if (should_exit) {
            break;
        }
    }
}