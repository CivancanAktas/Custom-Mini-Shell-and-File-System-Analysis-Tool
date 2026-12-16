#ifndef REDIRECTION_H
#define REDIRECTION_H

#define MAX_REDIRS 16

typedef enum {
    REDIR_NONE = 0,
    REDIR_OUT,          /* >   */
    REDIR_APPEND,       /* >>  */
    REDIR_IN,           /* <   */
    REDIR_ERR,          /* 2>  */
    REDIR_ERR_TO_OUT,   /* 2>&1 */
    REDIR_FD_OUT        /* N>  */
} RedirType;

typedef struct {
    RedirType type;
    int src_fd;
    char *filename;
} Redirection;

int parse_redirections(char **tokens, int token_count,
                       char **cmd_argv, int *cmd_argc,
                       Redirection *redirs, int *redir_count);
int apply_redirections(const Redirection *redirs, int redir_count);
void free_redirections(Redirection *redirs, int redir_count);

#endif /* REDIRECTION_H */