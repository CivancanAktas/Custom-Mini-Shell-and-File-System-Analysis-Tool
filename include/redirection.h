#ifndef REDIRECTION_H
#define REDIRECTION_H

#define MAX_REDIRS 16 /* Tek bir komutta izin verilen maksimum yonlendirme sayisi */

/* Desteklenen I/O yonlendirme operatorlerinin turleri */
typedef enum {
    REDIR_NONE = 0,     /* Yonlendirme yok */
    REDIR_OUT,          /* >    : stdout'u (fd 1) dosyaya yonlendir (ustune yaz) */
    REDIR_APPEND,       /* >>   : stdout'u (fd 1) dosyanin sonuna ekle */
    REDIR_IN,           /* <    : stdin'i (fd 0) dosyadan oku */
    REDIR_ERR,          /* 2>   : stderr'i (fd 2) dosyaya yonlendir */
    REDIR_ERR_TO_OUT,   /* 2>&1 : stderr'i (fd 2) o anki stdout'a (fd 1) bagla */
    REDIR_FD_OUT        /* N>   : belirtilen N numarali dosya tanimlayicisini dosyaya yaz */
} RedirType;

/* Ayristirilan tek bir yonlendirme islemini saklayan yapi */
typedef struct {
    RedirType type;     /* Islem turu (REDIR_OUT, REDIR_IN vb.) */
    int src_fd;         /* Degistirilecek dosya tanimlayicisi (0, 1, 2 veya N) */
    char *filename;     /* Hedef dosya adi (2>&1 icin dosya acilmadigindan NULL) */
} Redirection;

/* Token dizisini calistirilacak komut (cmd_argv) ve yonlendirmeler (redirs) olarak ayirir */
int parse_redirections(char **tokens, const int *is_quoted, int token_count,
                       char **cmd_argv, int *cmd_argc,
                       Redirection *redirs, int *redir_count);

/* redirs[] dizisindeki yonlendirmeleri soldan saga sirayla dup2() ile uygular */
int apply_redirections(const Redirection *redirs, int redir_count);

/* redirs[] icinde strdup() ile ayrilmis dosya adi stringlerini serbest birakir */
void free_redirections(Redirection *redirs, int redir_count);

#endif /* REDIRECTION_H */