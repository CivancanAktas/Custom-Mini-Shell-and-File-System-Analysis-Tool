#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE 4096
#define MAX_ARGS 128

/* Komut satirini tirnak ve bitisik yonlendirme operatorlerini dikkate alarak parcalar */
int tokenize_line(const char *line, char **tokens, int max_tokens);

/* Dinamik olarak ayrilan token dizisinin bellegini serbest birakir */
void free_tokens(char **tokens, int count);

/* Ayrilmis token'lari built-in veya fork/execvp ile calistirir */
int execute_command(char **tokens, int token_count);

/* Ana kabuk dongusunu (REPL) baslatir */
void run_shell(void);

#endif /* SHELL_H */