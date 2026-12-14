#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE 4096
#define MAX_ARGS 128

int tokenize_line(const char *line, char **tokens, int max_tokens);
void free_tokens(char **tokens, int count);
int execute_command(char **tokens, int token_count);
void run_shell(void);

#endif /* SHELL_H */