#define _GNU_SOURCE
#include "internes.h"
#include "analyse.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h>
#include "command.h"
#include "executeur.h"

extern int last_exit_status;
extern int signal_interrupted;
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

//char *replace_variable(const char *command, const char *variable, const char *value);

// Déterminer si c'est une commande interne
int is_internal_command(char *command) {
    return strcmp(command, "pwd") == 0 ||
           strcmp(command, "cd") == 0 ||
           strcmp(command, "exit") == 0 ||
           strcmp(command, "ftype") == 0 ||
           strcmp(command, "for") == 0 ||
           strcmp(command, "if") == 0;
}


int handle_internal_command(char *command, char *args[]) {
    //char buffer[256];

    // pwd
    if (strcmp(command, "pwd") == 0) {
        if (args[1] != NULL) { // Vérifiez s'il y a des paramètres supplémentaires
            const char *error_msg = "pwd: extra: invalid argument\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd)) != NULL) {
            write(STDOUT_FILENO, cwd, strlen(cwd));
            write(STDOUT_FILENO, "\n", 1);
            return 0;
        } else {
            perror("pwd failed");
            return 1;
        }
    }

    // cd
    if (strcmp(command, "cd") == 0) {
        if (args[2] != NULL) {
            const char *error_msg = "cd: too many arguments\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            last_exit_status = 1;
            return 1;
        }
        static char prev_dir[PATH_MAX] = "";  // Enregistrer le dernier répertoire de travail
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd)) == NULL) {
            perror("getcwd failed");
            return 1;
        }

        const char *path = args[1];
        if (path == NULL) {                   // S'il n'y a pas d'argument, passez à $HOME
            path = getenv("HOME");
        } else if (strcmp(path, "-") == 0) {  // Si le paramètre est "-", passez au dernier répertoire
            if (prev_dir[0] == '\0') {
                const char *error_msg = "No previous directory\n";
                write(STDERR_FILENO, error_msg, strlen(error_msg));
                last_exit_status = 1;
                return 1;
            }
            path = prev_dir;
        }
        if (chdir(path) == 0) {               // mettre à jour prev_dir
            strcpy(prev_dir, cwd);
            last_exit_status = 0;
            return 0;
        } else {
            const char *error_msg = "cd: No such file or directory\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            last_exit_status = 1;
            return 1;
        }
    }

    // exit
    if (strcmp(command, "exit") == 0) {
        if (args[2] != NULL) {    // Vérifiez s'il y a des paramètres supplémentaires
            const char *error_msg = "exit: too many arguments\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            last_exit_status = 1;
            return 1;
        }
        int exit_code = args[1] ? atoi(args[1]) : last_exit_status;     // Utiliser la variable globale last_exit_status
        exit(exit_code);
    }

    // ftype
    if (strcmp(command, "ftype") == 0) {
        if (args[1] == NULL) {
            const char *error_msg = "Usage: ftype <file>\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }
        struct stat path_stat;
        if (lstat(args[1], &path_stat) != 0) {
            perror("ftype failed");
            return 1;
        }
        if (S_ISREG(path_stat.st_mode)) {
            const char *msg = "regular file\n";
            write(STDOUT_FILENO, msg, strlen(msg));
        } else if (S_ISDIR(path_stat.st_mode)) {
            const char *msg = "directory\n";
            write(STDOUT_FILENO, msg, strlen(msg));
        } else if (S_ISLNK(path_stat.st_mode)) {
            const char *msg = "symbolic link\n";
            write(STDOUT_FILENO, msg, strlen(msg));
        } else if (S_ISFIFO(path_stat.st_mode)) {
            const char *msg = "named pipe\n";
            write(STDOUT_FILENO, msg, strlen(msg));
        } else {
            const char *msg = "other\n";
            write(STDOUT_FILENO, msg, strlen(msg));
        }
        return 0;
    }

    // for
    if (strcmp(command, "for") == 0) {
        return handle_for_loop(args);
    }

    // if
    if (strcmp(command, "if") == 0) {
        // Vérifier si une condition existe
        if (args[1] == NULL) {
            const char *error_msg = "Erreur de syntaxe : condition manquante dans l'instruction if\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }

        // Trouver la position de fin de la commande conditionnelle, c'est-à-dire ']'
        int condition_end = -1;
        for (int i = 1; args[i] != NULL; i++) {
            if (strcmp(args[i], "]") == 0) {
                condition_end = i;
                break;
            }
        }

        if (condition_end == -1) {
            const char *error_msg = "Erreur de syntaxe : ']' manquant\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }

        // Extraire les arguments de la commande conditionnelle, par exemple [ 1 -eq 1 ]
        int condition_arg_count = condition_end - 1; // Exclure 'if' et ']'
        char **condition_args = malloc((condition_arg_count + 1) * sizeof(char *));
        if (!condition_args) {
            perror("Échec de l'allocation de mémoire avec malloc");
            return 1;
        }
        for (int i = 1; i <= condition_end; i++) { // Inclure ']'
            condition_args[i - 1] = args[i];
        }
        condition_args[condition_arg_count] = NULL;

        // Sortie de débogage : afficher les arguments de la commande conditionnelle
        //printf("Condition command:\n");
        for (int i = 0; condition_args[i] != NULL; i++) {
            //printf("  Arg[%d]: %s\n", i, condition_args[i]);
        }

        // Analyser la commande conditionnelle
        command_t *test_cmd = parse_command(condition_args);
        if (test_cmd == NULL) {
            free(condition_args);
            return 1; // Échec de l'analyse
        }

        // Exécuter la commande conditionnelle
        int test_result = execute_command(test_cmd, &last_exit_status, &signal_interrupted);
        free_command(test_cmd);
        free(condition_args);

        // Trouver la position de début de '{'
        int cmd_start = condition_end + 1;
        while (args[cmd_start] != NULL && strcmp(args[cmd_start], "{") != 0) {
            cmd_start++;
        }

        if (args[cmd_start] == NULL) {
            const char *error_msg = "Erreur de syntaxe : '{' manquant dans l'instruction if\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }
        cmd_start++; // Passer '{'

        // Si la condition est vraie, exécuter les commandes entre '{' et '}'
        if (test_result == 0) {
            while (args[cmd_start] != NULL && strcmp(args[cmd_start], "}") != 0) {
                if (strcmp(args[cmd_start], ";") == 0) {
                    cmd_start++;
                    continue;
                }

                // Analyser et exécuter la commande
                char **cmd_args = analyse_input(args[cmd_start]);
                if (cmd_args && cmd_args[0]) {
                    command_t *cmd = parse_command(cmd_args);
                    if (cmd) {
                        execute_command(cmd, &last_exit_status, &signal_interrupted);
                        free_command(cmd);
                    }

                    // Libérer la mémoire allouée pour cmd_args
                    for (int j = 0; cmd_args[j]; j++) {
                        free(cmd_args[j]);
                    }
                    free(cmd_args);
                }
                cmd_start++;
            }
        } else {
            // Si la condition est fausse, traiter l'instruction 'else'
            int else_start = condition_end + 1;
            // Trouver '}'
            while (args[else_start] != NULL && strcmp(args[else_start], "}") != 0) {
                else_start++;
            }
            if (args[else_start] != NULL) else_start++; // Passer '}'

            // Vérifier s'il y a un 'else'
            if (args[else_start] != NULL && strcmp(args[else_start], "else") == 0) {
                else_start++; // Passer 'else'

                if (args[else_start] == NULL || strcmp(args[else_start], "{") != 0) {
                    const char *error_msg = "Erreur de syntaxe : '{' manquant après else\n";
                    write(STDERR_FILENO, error_msg, strlen(error_msg));
                    return 1;
                }
                else_start++; // Passer '{'

                while (args[else_start] != NULL && strcmp(args[else_start], "}") != 0) {
                    if (strcmp(args[else_start], ";") == 0) {
                        else_start++;
                        continue;
                    }

                    // Analyser et exécuter la commande
                    char **cmd_args = analyse_input(args[else_start]);
                    if (cmd_args && cmd_args[0]) {
                        command_t *cmd = parse_command(cmd_args);
                        if (cmd) {
                            execute_command(cmd, &last_exit_status, &signal_interrupted);
                            free_command(cmd);
                        }

                        // Libérer la mémoire allouée pour cmd_args
                        for (int j = 0; cmd_args[j]; j++) {
                            free(cmd_args[j]);
                        }
                        free(cmd_args);
                    }
                    else_start++;
                }
            }
        }

        return 0;
    }


    return -1;
}

int handle_for_loop(char *args[]) {
    if (!args[1] || strcmp(args[2], "in") != 0) {
        const char *error_msg = "Syntax error: for VAR in LIST { COMMAND }\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    char *variable = args[1];
    int list_start = 3;
    int cmd_start = 0;

    // Recherche de la position de '{', pour déterminer le début des commandes
    for (int i = list_start; args[i]; i++) {
        if (strcmp(args[i], "{") == 0) {
            cmd_start = i + 1;
            break;
        }
    }

    // Vérifier si '{' est présent et si les commandes qui suivent sont valides
    if (cmd_start == 0 || !args[cmd_start]) {
        const char *error_msg = "Syntax error: missing or incomplete '{'\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    // Recherche de la position de '}', pour déterminer la fin des commandes
    int cmd_end = cmd_start;
    for (; args[cmd_end]; cmd_end++) {
        if (strcmp(args[cmd_end], "}") == 0) {
            break;
        }
    }

    // Vérifier si '}' est présent
    if (!args[cmd_end]) {
        const char *error_msg = "Syntax error: missing '}'\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    // Collecter les commandes à exécuter
    size_t cmd_len = 0;
    for (int i = cmd_start; i < cmd_end; i++) {
        cmd_len += strlen(args[i]) + 1;
    }

    char *command_line = malloc(cmd_len + 1);
    if (!command_line) {
        const char *error_msg = "malloc failed\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    command_line[0] = '\0';
    for (int i = cmd_start; i < cmd_end; i++) {
        strcat(command_line, args[i]);
        if (i < cmd_end - 1) {
            strcat(command_line, " ");
        }
    }

    // Collecter les éléments de la liste
    size_t list_capacity = 100;
    char **list_items = malloc(list_capacity * sizeof(char *));
    if (!list_items) {
        const char *error_msg = "malloc failed\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        free(command_line);
        return 1;
    }
    int list_count = 0;

    for (int i = list_start; i < cmd_start - 1; i++) {
        char *list_item = args[i];

        struct stat path_stat;
        if (stat(list_item, &path_stat) == 0 && S_ISDIR(path_stat.st_mode)) {

            DIR *dir = opendir(list_item);
            if (!dir) {
                perror("opendir failed");
                continue;
            }

            struct dirent *entry;
            while ((entry = readdir(dir)) != NULL) {
                if (entry->d_name[0] == '.') {
                    continue;
                }

                char *file_path = malloc(strlen(list_item) + strlen(entry->d_name) + 2);
                if (!file_path) {
                    perror("malloc failed");
                    continue;
                }
                sprintf(file_path, "%s/%s", list_item, entry->d_name);

                struct stat st;
                if (stat(file_path, &st) == 0) {
                    if (S_ISDIR(st.st_mode)) {
                        // Ajouter le chemin du sous-répertoire
                        list_items[list_count++] = strdup(file_path);
                        
                        // Traitement des fichiers dans les sous-répertoires
                        DIR *subdir = opendir(file_path);
                        if (subdir) {
                            struct dirent *subentry;
                            while ((subentry = readdir(subdir)) != NULL) {
                                if (subentry->d_name[0] == '.') {
                                    continue;
                                }
                                char *sub_path = malloc(strlen(file_path) + strlen(subentry->d_name) + 2);
                                if (!sub_path) {
                                    perror("malloc failed");
                                    continue;
                                }
                                sprintf(sub_path, "%s/%s", file_path, subentry->d_name);

                                struct stat sub_st;
                                if (stat(sub_path, &sub_st) == 0 && S_ISREG(sub_st.st_mode)) {
                                    list_items[list_count++] = strdup(sub_path);
                                }
                                free(sub_path);
                            }
                            closedir(subdir);
                        }
                    } else {
                        // Si c'est un fichier, ajouter le chemin d'accès au fichier
                        list_items[list_count++] = strdup(file_path);
                    }
                }
                free(file_path);

                // Extension dynamique de la capacité du réseau
                if (list_count >= list_capacity) {
                    list_capacity *= 2;
                    char **temp = realloc(list_items, list_capacity * sizeof(char *));
                    if (!temp) {
                        perror("realloc failed");
                        // Libération de la mémoire allouée
                        for (int j = 0; j < list_count; j++) {
                            free(list_items[j]);
                        }
                        free(list_items);
                        free(command_line);
                        return 1;
                    }
                    list_items = temp;
                }
            }
            closedir(dir);
        } else {
            // Ajouter directement à la liste
            list_items[list_count++] = strdup(list_item);
            if (!list_items[list_count - 1]) {
                perror("strdup failed");
                continue;
            }

            // Extension dynamique de la capacité du réseau
            if (list_count >= list_capacity) {
                list_capacity *= 2;
                char **temp = realloc(list_items, list_capacity * sizeof(char *));
                if (!temp) {
                    perror("realloc failed");
                    for (int j = 0; j < list_count; j++) {
                        free(list_items[j]);
                    }
                    free(list_items);
                    free(command_line);
                    return 1;
                }
                list_items = temp;
            }
        }
    }

    // Exécution de la section de commande
    for (int i = 0; i < list_count; i++) {
        char *list_item = list_items[i];
        struct stat st;

        if (stat(list_item, &st) == 0) {
            if (S_ISREG(st.st_mode)) {
                // Pour les fichiers, exécutez la commande
                char *resolved_command = replace_variable(command_line, variable, list_item);
                
                if (resolved_command) {
                    // Faire une copie de la commande résolue pour que strtok puisse la traiter.
                    char *resolved_command_copy = strdup(resolved_command);
                    if (!resolved_command_copy) {
                        perror("strdup failed");
                        free(resolved_command);
                        continue;
                    }

                    // Utilisation de la commande strtok split
                    char *token = strtok(resolved_command_copy, ";");
                    while (token != NULL) {
                        // Découpage des caractères vides avant et après
                        while (*token == ' ') token++; 
                        char *end = token + strlen(token) - 1;
                        while (end > token && (*end == ' ' || *end == '\n')) {
                            *end = '\0';
                            end--;
                        }

                        if (strlen(token) == 0) {
                            token = strtok(NULL, ";");
                            continue;
                        }

                        // commande d'analyse
                        char **cmd_args = analyse_input(token);
                        if (cmd_args && cmd_args[0]) {
                            if (is_internal_command(cmd_args[0])) {
                                handle_internal_command(cmd_args[0], cmd_args);
                            } else {
                                command_t *cmd = parse_command(cmd_args);
                                if (cmd && cmd->args && cmd->args[0]) {
                                    execute_command(cmd, &last_exit_status, &signal_interrupted);
                                }
                                free_command(cmd);
                            }
                            free(cmd_args);
                        }
                        token = strtok(NULL, ";");
                    }
                    free(resolved_command_copy);
                    free(resolved_command);
                }
            } else if (S_ISDIR(st.st_mode)) {
                // Pour un répertoire, append
                char *append_cmd = malloc(strlen("./append R ") + strlen(list_item) + 1);
                if (append_cmd) {
                    sprintf(append_cmd, "./append R %s", list_item);
                    
                    // Analyse et exécute la commande append
                    char **cmd_args = analyse_input(append_cmd);
                    if (cmd_args && cmd_args[0]) {
                        if (is_internal_command(cmd_args[0])) {
                            handle_internal_command(cmd_args[0], cmd_args);
                        } else {
                            command_t *cmd = parse_command(cmd_args);
                            if (cmd && cmd->args && cmd->args[0]) {
                                execute_command(cmd, &last_exit_status, &signal_interrupted);
                            }
                            free_command(cmd);
                        }
                        free(cmd_args);
                    }
                    free(append_cmd);
                } else {
                    perror("malloc failed");
                }
            }
        }
    }

    for (int i = 0; i < list_count; i++) {
        free(list_items[i]);
    }
    free(list_items);
    free(command_line);
    return 0;
}