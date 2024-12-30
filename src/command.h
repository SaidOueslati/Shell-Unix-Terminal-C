#ifndef COMMAND_H
#define COMMAND_H

typedef enum {
    NO_MODE = 0,
    NO_TRUNC,    // Correspondant > et 2>
    FORCE_TRUNC, // Correspondant >| et 2>|
    APPEND       // Correspondant >> et 2>>
} redir_mode;

typedef struct command_s {
    char **args;        // commandes et leurs arguments
    char *infile;       // Saisir le nom du fichier de redirection (<)
    char *outfile;      // Nom du fichier de redirection en sortie (>, >|, >>)
    char *errfile;      // Nom du fichier de redirection de la sortie d'erreur (2>, 2>|, 2>>)
    redir_mode out_mode;
    redir_mode err_mode;
    struct command_s *pipe_to;
} command_t;

#endif
