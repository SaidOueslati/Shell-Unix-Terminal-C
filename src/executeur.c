#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "executeur.h"
#include "internes.h"
#include "externes.h"
#include "command.h"
<<<<<<< HEAD

=======
#include <ctype.h>
>>>>>>> main

extern int last_exit_status;
extern int signal_interrupted;

// replace_variable 函数定义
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
        fprintf(stderr, "Error: malloc failed while replacing variable '%s' in command '%s'\n", variable, command);
        exit(EXIT_FAILURE);
    }

    size_t res_idx = 0;
    size_t i = 0;

    while (i < command_len) {
        if (command[i] == '$') {
            if (command[i + 1] == '{') {
                size_t j = i + 2;
                while (j < command_len && command[j] != '}') {
                    j++;
                }
                if (j < command_len && (j - (i + 2)) == var_len && strncmp(&command[i + 2], variable, var_len) == 0) {
                    strcpy(&result[res_idx], value);
                    res_idx += value_len;
                    i = j + 1;
                    continue;
                }
            } else {
                if (strncmp(&command[i + 1], variable, var_len) == 0 && 
                    (i + 1 + var_len == command_len || !isalnum((unsigned char)command[i + 1 + var_len]))) {
                    strcpy(&result[res_idx], value);
                    res_idx += value_len;
                    i += 1 + var_len;
                    continue;
                }
            }
        }

        result[res_idx++] = command[i++];
    }

    result[res_idx] = '\0';

    return result;
}

<<<<<<< HEAD
// 解析tokens，提取重定向和参数
=======
>>>>>>> main
command_t *parse_command(char **tokens) {
    command_t *cmd = calloc(1, sizeof(command_t));
    cmd->args = calloc(100, sizeof(char*));

    int arg_index = 0;
    for (int i = 0; tokens[i]; i++) {
        if (strcmp(tokens[i], "<") == 0) {
            if (!tokens[i+1]) {
                const char *error_msg = "Syntax error: missing file after <\n";
                write(STDERR_FILENO, error_msg, strlen(error_msg));
                free_command(cmd);
                return NULL;
            }
            cmd->infile = strdup(tokens[++i]);
        } else if (strcmp(tokens[i], ">") == 0 || strcmp(tokens[i], "2>") == 0) {
            if (!tokens[i+1]) {
                char buf[256];
                int len = snprintf(buf, sizeof(buf), "Syntax error: missing file after %s\n", tokens[i]);
                if (len > 0) {
                    write(STDERR_FILENO, buf, (size_t)len);
                }
                free_command(cmd);
                return NULL;
            }
            if (tokens[i][0] == '2') {
                cmd->errfile = strdup(tokens[++i]);
                cmd->err_mode = NO_TRUNC;
            } else {
                cmd->outfile = strdup(tokens[++i]);
                cmd->out_mode = NO_TRUNC;
            }
        } else if (strcmp(tokens[i], ">|") == 0 || strcmp(tokens[i], "2>|") == 0) {
            if (!tokens[i+1]) {
                char buf[256];
                int len = snprintf(buf, sizeof(buf), "Syntax error: missing file after %s\n", tokens[i]);
                if (len > 0) {
                    write(STDERR_FILENO, buf, (size_t)len);
                }

                free_command(cmd);
                return NULL;
            }
            if (tokens[i][0] == '2') {
                cmd->errfile = strdup(tokens[++i]);
                cmd->err_mode = FORCE_TRUNC;
            } else {
                cmd->outfile = strdup(tokens[++i]);
                cmd->out_mode = FORCE_TRUNC;
            }
        } else if (strcmp(tokens[i], ">>") == 0 || strcmp(tokens[i], "2>>") == 0) {
            if (!tokens[i+1]) {
                char buf[256];
                int len = snprintf(buf, sizeof(buf), "Syntax error: missing file after %s\n", tokens[i]);
                if (len > 0) {
                    write(STDERR_FILENO, buf, (size_t)len);
                }
                free_command(cmd);
                return NULL;
            }
            if (tokens[i][0] == '2') {
                cmd->errfile = strdup(tokens[++i]);
                cmd->err_mode = APPEND;
            } else {
                cmd->outfile = strdup(tokens[++i]);
                cmd->out_mode = APPEND;
            }
        } else {
            cmd->args[arg_index++] = strdup(tokens[i]);
        }
    }
    cmd->args[arg_index] = NULL;

    return cmd;
}


int setup_redirections(command_t *cmd) {
    int fd;
    if (cmd->infile) {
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

void free_command(command_t *cmd) {
    if (!cmd) return;
    if (cmd->args) {
        for (int i = 0; cmd->args[i]; i++) {
            free(cmd->args[i]);
        }
        free(cmd->args);
    }
    free(cmd->infile);
    free(cmd->outfile);
    free(cmd->errfile);
    free(cmd);
}


int execute_command(command_t *cmd, int *last_exit_status, int *signal_interrupted) {
    if (!cmd || !cmd->args || !cmd->args[0]) {
        return 0;
    }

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
                *last_exit_status = 255;
                return 255;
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
