#ifndef REDIRECTION_H
#define REDIRECTION_H

#define MAX_REDIRS 16

/* Desteklenen yonlendirme operatorlerinin turleri */
typedef enum {
    REDIR_NONE = 0,
    REDIR_OUT,          /* >   : stdout'u dosyaya yaz (uzerine yaz) */
    REDIR_APPEND,       /* >>  : stdout'u dosyaya ekle (append) */
    REDIR_IN,           /* <   : stdin'i dosyadan oku */
    REDIR_ERR,          /* 2>  : stderr'i dosyaya yaz */
    REDIR_ERR_TO_OUT,   /* 2>&1: stderr'i stdout'un hedefledigi yere yonlendir */
    REDIR_FD_OUT        /* N>  : belirtilen N numarali fd'yi dosyaya yaz */
} RedirType;

/* Tek bir yonlendirme islemini tutan yapi */
typedef struct {
    RedirType type;     /* Yonlendirme tipi */
    int src_fd;         /* Degistirilecek kaynak dosya tanimlayicisi (0, 1, 2, N) */
    char *filename;     /* Hedef dosya adi (2>&1 icin NULL) */
} Redirection;

/* Token dizisini komut argumanlari ve yonlendirme listesi olarak ayirir */
int parse_redirections(char **tokens, int token_count,
                       char **cmd_argv, int *cmd_argc,
                       Redirection *redirs, int *redir_count);

/* Yonlendirmeleri soldan saga sirayla dup2() kullanarak uygular */
int apply_redirections(const Redirection *redirs, int redir_count);

/* Yonlendirme yapisindaki dinamik dosya adi bellegini temizler */
void free_redirections(Redirection *redirs, int redir_count);

#endif /* REDIRECTION_H */