#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "executeur.h"
#include "internes.h"
#include "command.h"
#include <ctype.h>

extern int last_exit_status;
extern int signal_interrupted;

/*
 * Remplace les occurrences d'une variable par sa valeur dans une chaîne
 * Logique:
 * - Parcourt la chaîne caractère par caractère
 * - Quand '$' est trouvé, vérifie si la variable qui suit correspond
 * - Si oui, remplace la variable par sa valeur
 * - Gère les différents délimiteurs possibles (espace, /, ;, }, ., =)
 * Retourne: Nouvelle chaîne avec les variables remplacées
 */
char *replace_variable(const char *command, const char *variable, const char *value) {
    if (!command || !variable || !value) {
        return strdup(command ? command : "");
    }

    size_t var_len = strlen(variable);
    size_t value_len = strlen(value);
    size_t command_len = strlen(command);

    size_t max_result_len = command_len + value_len * 10;
    char *result = malloc(max_result_len + 1);
    if (!result) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    size_t res_idx = 0;
    for (size_t i = 0; i < command_len;) {
        if (command[i] == '$') {
            if (strncmp(&command[i+1], variable, var_len) == 0 &&
                (command[i+1+var_len] == '\0' 
                 || isspace((unsigned char)command[i+1+var_len]) 
                 || command[i+1+var_len] == '/' 
                 || command[i+1+var_len] == ';' 
                 || command[i+1+var_len] == '}' 
                 || command[i+1+var_len] == '.'
                 || command[i+1+var_len] == '=')) 
            {
                strcpy(&result[res_idx], value);
                res_idx += value_len;
                i += var_len + 1;
            } else {
                result[res_idx++] = command[i++];
            }
        } else {
            result[res_idx++] = command[i++];
        }
    }
    result[res_idx] = '\0';
    return result;
}

/*
 * Analyse une ligne de commande et crée une structure de commande
 * Logique:
 * - Gère les pipelines (|)
 * - Gère les redirections (<, >, >>, 2>, 2>>)
 * - Gère les accolades pour les blocs de commandes
 * - Crée une chaîne de structures command_t pour les pipelines
 * Retourne: Pointeur vers la première commande de la chaîne
 */
command_t *parse_command(char **tokens) {
    command_t *first_cmd = NULL;
    command_t *current_cmd = NULL;
    char **current_args = NULL;
    int arg_index = 0;
    int nesting_level = 0;

    first_cmd = calloc(1, sizeof(command_t));
    if (!first_cmd) {
        perror("calloc failed");
        return NULL;
    }
    current_cmd = first_cmd;

    current_args = calloc(100, sizeof(char*));
    if (!current_args) {
        perror("calloc failed");
        free(first_cmd);
        return NULL;
    }
    current_cmd->args = current_args;

    for (int i = 0; tokens[i]; i++) {
        if (strcmp(tokens[i], "{") == 0) {
            nesting_level++;
        } else if (strcmp(tokens[i], "}") == 0) {
            nesting_level--;
        } else if (strcmp(tokens[i], ";") == 0 && nesting_level == 0) {
            current_cmd->args[arg_index] = NULL;
            return first_cmd;
        }
        if (strcmp(tokens[i], "|") == 0) {
            // Fin de la liste des paramètres de la commande en cours
            if (!first_cmd) {
                // Si c est la première commande, créez-la
                first_cmd = calloc(1, sizeof(command_t));
                if (!first_cmd) {
                    perror("calloc failed");
                    return NULL;
                }
                current_cmd = first_cmd;
                current_cmd->args = current_args;
            } else {
                // Les paramètres de la commande en cours ont été collectés
                current_args[arg_index] = NULL;
                
                // Créer une nouvelle structure de commandement
                current_cmd->pipe_to = calloc(1, sizeof(command_t));
                if (!current_cmd->pipe_to) {
                    perror("calloc failed");
                    free_command(first_cmd);
                    return NULL;
                }
                current_cmd = current_cmd->pipe_to;
            }
            
            // Préparer le tableau de paramètres pour la nouvelle commande
            current_args = calloc(100, sizeof(char*));
            if (!current_args) {
                perror("calloc failed");
                free_command(first_cmd);
                return NULL;
            }
            current_cmd->args = current_args;
            arg_index = 0;
            continue;
        }

        // Si cest la premier argument, la première commande est créée
        if (!first_cmd) {
            first_cmd = calloc(1, sizeof(command_t));
            if (!first_cmd) {
                perror("calloc failed");
                return NULL;
            }
            current_cmd = first_cmd;
            
            current_args = calloc(100, sizeof(char*));
            if (!current_args) {
                perror("calloc failed");
                free(first_cmd);
                return NULL;
            }
            current_cmd->args = current_args;
        }

        if (strcmp(tokens[i], "<") == 0) {
            if (!tokens[i+1]) {
                const char *error_msg = "Syntax error: missing file after <\n";
                write(STDERR_FILENO, error_msg, strlen(error_msg));
                //free_command(cmd);
                free_command(first_cmd);
                return NULL;
            }
            if (!first_cmd) {
                first_cmd = calloc(1, sizeof(command_t));
                current_cmd = first_cmd;
            }
            current_cmd->infile = strdup(tokens[++i]);
        } else if (strcmp(tokens[i], ">") == 0 || strcmp(tokens[i], "2>") == 0) {
            if (!tokens[i+1]) {
                char buf[256];
                int len = snprintf(buf, sizeof(buf), "Syntax error: missing file after %s\n", tokens[i]);
                if (len > 0) {
                    write(STDERR_FILENO, buf, (size_t)len);
                }
                free_command(first_cmd);
                return NULL;
            }
            if (tokens[i][0] == '2') {
                current_cmd->errfile = strdup(tokens[++i]);
                current_cmd->err_mode = NO_TRUNC;
            } else {
                current_cmd->outfile = strdup(tokens[++i]);
                current_cmd->out_mode = NO_TRUNC;
            }
        } else if (strcmp(tokens[i], ">|") == 0 || strcmp(tokens[i], "2>|") == 0) {
            if (!tokens[i+1]) {
                char buf[256];
                int len = snprintf(buf, sizeof(buf), "Syntax error: missing file after %s\n", tokens[i]);
                if (len > 0) {
                    write(STDERR_FILENO, buf, (size_t)len);
                }

                free_command(first_cmd);
                return NULL;
            }
            if (tokens[i][0] == '2') {
                current_cmd->errfile = strdup(tokens[++i]);
                current_cmd->err_mode = FORCE_TRUNC;
            } else {
                current_cmd->outfile = strdup(tokens[++i]);
                current_cmd->out_mode = FORCE_TRUNC;
            }
        } else if (strcmp(tokens[i], ">>") == 0 || strcmp(tokens[i], "2>>") == 0) {
            if (!tokens[i+1]) {
                char buf[256];
                int len = snprintf(buf, sizeof(buf), "Syntax error: missing file after %s\n", tokens[i]);
                if (len > 0) {
                    write(STDERR_FILENO, buf, (size_t)len);
                }
                free_command(first_cmd);
                return NULL;
            }
            if (tokens[i][0] == '2') {
                current_cmd->errfile = strdup(tokens[++i]);
                current_cmd->err_mode = APPEND;
            } else {
                current_cmd->outfile = strdup(tokens[++i]);
                current_cmd->out_mode = APPEND;
            }
        } else {
            current_cmd->args[arg_index++] = strdup(tokens[i]);
        }
    }
     if (!first_cmd) {
        first_cmd = calloc(1, sizeof(command_t));
        current_cmd = first_cmd;
    }
    current_cmd->args = current_args;
    current_cmd->args[arg_index] = NULL;

    return first_cmd;
}

/*
 * Configure les redirections d'entrée/sortie pour une commande
 * Logique:
 * - Gère la redirection d'entrée (<)
 * - Gère la redirection de sortie (>, >|, >>)
 * - Gère la redirection d'erreur (2>, 2>|, 2>>)
 * - Utilise dup2 pour rediriger les descripteurs de fichiers
 * Retourne: 0 en cas de succès, -1 en cas d'erreur
 */
int setup_redirections(command_t *cmd) {
    int fd;
    if (cmd->infile) {
        //printf("DEBUG: Attempting to open infile: %s\n", cmd->infile);
        fd = open(cmd->infile, O_RDONLY);
        if (fd < 0) {
            perror("open infile failed");
            return -1;
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }

    if (cmd->outfile) {
        int flags = O_WRONLY | O_CREAT;
        mode_t mode = 0666;
        if (cmd->out_mode == NO_TRUNC) {
            flags |= O_EXCL;
        } else if (cmd->out_mode == FORCE_TRUNC) {
            flags |= O_TRUNC;
        } else if (cmd->out_mode == APPEND) {
            flags |= O_APPEND;
        }
        fd = open(cmd->outfile, flags, mode);
        if (fd < 0) {
            perror("open outfile failed");
            return -1;
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }

    if (cmd->errfile) {
        int flags = O_WRONLY | O_CREAT;
        mode_t mode = 0666;
        if (cmd->err_mode == NO_TRUNC) {
            flags |= O_EXCL;
        } else if (cmd->err_mode == FORCE_TRUNC) {
            flags |= O_TRUNC;
        } else if (cmd->err_mode == APPEND) {
            flags |= O_APPEND;
        }
        fd = open(cmd->errfile, flags, mode);
        if (fd < 0) {
            perror("open errfile failed");
            return -1;
        }
        dup2(fd, STDERR_FILENO);
        close(fd);
    }

    return 0;
}

/*
 * Libère la mémoire allouée pour une structure de commande
 * Logique:
 * - Libère récursivement toute la chaîne de commandes (pour les pipelines)
 * - Libère les arguments, les noms de fichiers et la structure elle-même
 */
void free_command(command_t *cmd) {
    while (cmd) {
        command_t *next = cmd->pipe_to;
        if (cmd->args) {
            for (int i = 0; cmd->args[i]; i++) {
                free(cmd->args[i]);
            }
            free(cmd->args);
            cmd->args = NULL;
        }
        free(cmd->infile);
        cmd->infile = NULL;
        free(cmd->outfile);
        cmd->outfile = NULL;
        free(cmd->errfile);
        cmd->errfile = NULL;
        free(cmd);
        cmd = next;
    }
}

/*
 * Exécute une commande ou une chaîne de commandes
 * Logique:
 * - Gère l'exécution des commandes simples et des pipelines
 * - Pour les pipelines:
 *   - Crée les tubes nécessaires
 *   - Fork pour chaque commande
 *   - Configure les redirections entre les commandes
 * - Pour les commandes simples:
 *   - Distingue commandes internes et externes
 *   - Gère les redirections
 *   - Fork pour les commandes externes
 * - Gère les signaux et les codes de retour
 * Retourne: Code de retour de la commande
 */
int execute_command(command_t *cmd, int *last_exit_status, int *signal_interrupted) {
    if (!cmd || !cmd->args || !cmd->args[0]) {
        return 0;
    }

    if(cmd->pipe_to) {
        // Créer tous les pipelines nécessaires
        int pipes[100][2]; // max 100 pipelines
        int pipe_count = 0;
        command_t *current = cmd;
        
        // Calculer le nombre pipeline nécessaires et les créer
        while (current->pipe_to) {
            if (pipe(pipes[pipe_count]) == -1) {
                perror("pipe failed");
                return 1;
            }
            pipe_count++;
            current = current->pipe_to;
        }

        // Chaîne de commandement d'exécution
        current = cmd;
        int cmd_index = 0;
        pid_t last_pid = 0;

        while (current) {
            pid_t pid = fork();
            if (pid == 0) {
                // processus fils
                
                // Mise en place d'une redirection de pipeline
                if (cmd_index > 0) {
                    // Ce n'est pas la première commande, elle lit les données du pipeline précédent.
                    dup2(pipes[cmd_index-1][0], STDIN_FILENO);
                } else if (current->infile) {
                    // Redirection des entrées pour la première commande
                    int fd = open(current->infile, O_RDONLY);
                    if (fd < 0) {
                        perror("open infile failed");
                        exit(1);
                    }
                    dup2(fd, STDIN_FILENO);
                    close(fd);
                }

                if (current->pipe_to) {
                    // Pas la dernière commande, sortie vers le pipeline
                    dup2(pipes[cmd_index][1], STDOUT_FILENO);
                } else if (current->outfile) {
                    // Redirection de la sortie pour la dernière commande
                    int flags = O_WRONLY | O_CREAT;
                    if (current->out_mode == NO_TRUNC) 
                        flags |= O_EXCL;
                    else if (current->out_mode == FORCE_TRUNC)
                        flags |= O_TRUNC;
                    else if (current->out_mode == APPEND)
                        flags |= O_APPEND;
                    
                    int fd = open(current->outfile, flags, 0666);
                    if (fd < 0) {
                        perror("open outfile failed");
                        exit(1);
                    }
                    dup2(fd, STDOUT_FILENO);
                    close(fd);
                }

                // Redirection de la sortie d'erreur
                if (current->errfile) {
                    int flags = O_WRONLY | O_CREAT;
                    if (current->err_mode == NO_TRUNC)
                        flags |= O_EXCL;
                    else if (current->err_mode == FORCE_TRUNC)
                        flags |= O_TRUNC;
                    else if (current->err_mode == APPEND)
                        flags |= O_APPEND;

                    int fd = open(current->errfile, flags, 0666);
                    if (fd < 0) {
                        perror("open errfile failed");
                        exit(1);
                    }
                    dup2(fd, STDERR_FILENO);
                    close(fd);
                }

                // Fermer tous les pipelines dans les sous-processus
                for (int i = 0; i < pipe_count; i++) {
                    close(pipes[i][0]);
                    close(pipes[i][1]);
                }

                // exécuter une commande
                if (is_internal_command(current->args[0])) {
                    exit(handle_internal_command(current->args[0], current->args));
                } else {
                    execvp(current->args[0], current->args);
                    perror("execvp failed");
                    exit(EXIT_FAILURE);
                }
            } else if (pid < 0) {
                perror("fork failed");
                return 1;
            }

            // Fermer les extrémités de tuyaux inutiles dans le processus parent
            if (cmd_index > 0) {
                close(pipes[cmd_index-1][0]);  // Fermer le côté lecture du pipeline précédent
            }
            if (current->pipe_to) {
                close(pipes[cmd_index][1]);    // Fermer la fin de l'écriture du pipeline en cours
            }

            last_pid = pid;
            current = current->pipe_to;
            cmd_index++;
        }

        // Attendre la fin de la dernière commande et obtenir son état de sortie
        int status;
        waitpid(last_pid, &status, 0);

        if (WIFEXITED(status)) {
            *last_exit_status = WEXITSTATUS(status);
            return 0;
        } else if (WIFSIGNALED(status)) {
            *signal_interrupted = 1;
            *last_exit_status = -1;
            return -1;
        } else {
            *last_exit_status = 1;
        }

        // Attente de l'achèvement d'autres processus enfants
        while (wait(NULL) > 0);

        return *last_exit_status;
    } else {
        if (is_internal_command(cmd->args[0])) {
            // Commandes internes
            // Pour les commandes internes, la prise en charge de la redirection peut être déterminée sur demande
            // Si la redirection est nécessaire :
            int backup_stdin = dup(STDIN_FILENO);
            int backup_stdout = dup(STDOUT_FILENO);
            int backup_stderr = dup(STDERR_FILENO);

            if (setup_redirections(cmd) < 0) {
                // Échec de la redirection
                *last_exit_status = 1;
                // descripteur de récupération
                dup2(backup_stdin, STDIN_FILENO);
                dup2(backup_stdout, STDOUT_FILENO);
                dup2(backup_stderr, STDERR_FILENO);
                close(backup_stdin);
                close(backup_stdout);
                close(backup_stderr);
                return 1;
            }

            int status = handle_internal_command(cmd->args[0], cmd->args);

            // Récupération des erreurs d'entrée/sortie standard
            dup2(backup_stdin, STDIN_FILENO);
            dup2(backup_stdout, STDOUT_FILENO);
            dup2(backup_stderr, STDERR_FILENO);
            close(backup_stdin);
            close(backup_stdout);
            close(backup_stderr);

            *last_exit_status = status;
            return status;
        } else {
            // commandes externes
            pid_t pid = fork();
            if (pid == 0) {
                signal(SIGTERM, SIG_DFL);
                // sous-processus
                if (setup_redirections(cmd) < 0) {
                    exit(1);
                }
                execvp(cmd->args[0], cmd->args);
                perror("execvp failed");
                exit(EXIT_FAILURE);
            } else if (pid > 0) {
                int status;
                waitpid(pid, &status, 0);
                if (WIFEXITED(status)) {
                    *last_exit_status = WEXITSTATUS(status);
                    return *last_exit_status;
                } else if (WIFSIGNALED(status)) {
                    // interrompu par un signal
                    *signal_interrupted = 1;
                    *last_exit_status = -1;
                    return -1;
                } else {
                    *last_exit_status = 1;
                    return 1;
                }
            } else {
                perror("fork failed");
                *last_exit_status = 1;
                return 1;
            }
        } 
    }
    
}
