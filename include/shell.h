#ifndef SHELL_H
#define SHELL_H

#define MAX_LINE 4096   /* Bir komut satirinin alabilecegi maksimum karakter sayisi */
#define MAX_ARGS 128    /* Bir komutta izin verilen maksimum token/arguman sayisi */

/* Kullanici satirini bosluk, tirnak ve yonlendirme operatorlerine gore parcalar */
int tokenize_line(const char *line, char **tokens, int *is_quoted, int max_tokens);

/* tokenize_line tarafindan dinamik olarak ayrilan token bellegini temizler */
void free_tokens(char **tokens, int count);

/* Komutu ayristirir; built-in ise dogrudan veya child'da, harici ise fork/execvp ile calistirir */
int execute_command(char **tokens, const int *is_quoted, int token_count);

/* Etkilesimli veya toplu (batch) modda calisan ana kabuk dongusu */
void run_shell(void);

#endif /* SHELL_H */