#define _GNU_SOURCE
#include "executeur.h"
#include "analyse.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <dirent.h> // Utilisé pour les opérations sur les répertoires


extern int last_exit_status;
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif


char *replace_variable(const char *command, const char *variable, const char *value) {
    if (!command || !variable || !value) {
        return strdup(command ? command : "");
    }

    size_t var_len = strlen(variable);      // Nom de la variable
    size_t value_len = strlen(value);       // Index de début de la liste
    size_t command_len = strlen(command);   // Index de début des commandes

    // Calculer la longueur maximale de la chaîne résultante
    size_t max_result_len = command_len + value_len * 10;  // Estimer la longueur maximale après remplacement
    char *result = malloc(max_result_len + 1);
    if (!result) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    size_t res_idx = 0;
    for (size_t i = 0; i < command_len;) {
        if (command[i] == '$' && command[i + 1] == variable[0]) {
            // Remplacer $VAR par la valeur
            strcpy(&result[res_idx], value);
            res_idx += value_len;
            i += 2; // Sauter $VAR
        } else {
            result[res_idx++] = command[i++];
        }
    }
    result[res_idx] = '\0';

    return result;
}



int execute_command(char *command, char *args[]) {
    // pwd
    if (strcmp(command, "pwd") == 0) {
        if (args[1] != NULL) { // Vérifiez s'il y a des paramètres supplémentaires
            fprintf(stderr, "pwd: extra: invalid argument\n");
            return 1;
        }
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd)) != NULL) {
            printf("%s\n", cwd);
            return 0;
        } else {
            perror("pwd failed");
            return 1;
        }
    }

    // cd
    if (strcmp(command, "cd") == 0) {
        if (args[2] != NULL) {
            return 1;
        }
        static char prev_dir[PATH_MAX] = "";  // Enregistrer le dernier répertoire de travail
        char cwd[PATH_MAX];
        getcwd(cwd, sizeof(cwd));             // Récupérez le répertoire actuel et préparez-vous à l'enregistrer dans prev_dir

        const char *path = args[1];
        if (path == NULL) {                    // S'il n'y a pas d'argument, passez à $HOME
            path = getenv("HOME");
        } else if (strcmp(path, "-") == 0) {   //Si le paramètre est "-", passez au dernier répertoire
            if (prev_dir[0] == '\0') {
                fprintf(stderr, "No previous directory\n");
                return 1;
            }
            path = prev_dir;
        }
        if (chdir(path) == 0) {
            strcpy(prev_dir, cwd);             // mettre à jour prev_dir
            return 0;
        } else {
            fprintf(stderr, "cd: No such file or directory\n");
            return 1;
        }
    }

    // exit
    if (strcmp(command, "exit") == 0) {
        if (args[2] != NULL) { // Vérifiez s'il y a des paramètres supplémentaires
            fprintf(stderr, "exit: too many arguments\n");
            return 1;
        }
        int exit_code = args[1] ? atoi(args[1]) : last_exit_status; // Utiliser la variable globale last_exit_status
        exit(exit_code);
    }

    // ftype
    if (strcmp(command, "ftype") == 0) {
        if (args[1] == NULL) {
            fprintf(stderr, "Usage: ftype <file>\n");
            return 1;
        }
        struct stat path_stat;
        if (lstat(args[1], &path_stat) != 0) {
            perror("ftype failed");
            return 1;
        }

        if (S_ISREG(path_stat.st_mode)) {
            printf("regular file\n");
        } else if (S_ISDIR(path_stat.st_mode)) {
            printf("directory\n");
        } else if (S_ISLNK(path_stat.st_mode)) {
            printf("symbolic link\n");
        } else if (S_ISFIFO(path_stat.st_mode)) {
            printf("named pipe\n");
        } else {
            printf("other\n");
        }
        return 0;
    }

    if (strcmp(command, "for") == 0) {
        // Vérification de la syntaxe
        if (!args[1] || strcmp(args[2], "in") != 0) {
            fprintf(stderr, "Syntax error: for VAR in LIST { COMMAND }\n");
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
            fprintf(stderr, "Syntax error: missing or incomplete '{'\n");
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
            fprintf(stderr, "Syntax error: missing '}'\n");
            return 1;
        }

        // Collecter les commandes à exécuter
        size_t cmd_len = 0;
        for (int i = cmd_start; i < cmd_end; i++) {
            cmd_len += strlen(args[i]) + 1; // +1 pour l'espace ou le caractère de fin
        }

        char *command_line = malloc(cmd_len + 1);
        if (!command_line) {
            perror("malloc failed");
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
        char **list_items = malloc(100 * sizeof(char *));
        int list_count = 0;

        for (int i = list_start; i < cmd_start - 1; i++) {
            char *list_item = args[i];

            // Vérifier si l'élément de la liste existe
            struct stat path_stat;
            if (stat(list_item, &path_stat) == 0) {
                if (S_ISDIR(path_stat.st_mode)) {
                    // L'élément est un répertoire, parcourir son contenu
                    DIR *dir = opendir(list_item);
                    if (!dir) {
                        perror("opendir failed");
                        continue;
                    }

                    struct dirent *entry;
                    while ((entry = readdir(dir)) != NULL) {
                        // Ignorer les fichiers et répertoires cachés (commençant par '.')
                        if (entry->d_name[0] == '.') {
                            continue;
                        }

                        // Construire le chemin complet du fichier
                        char *file_path = malloc(strlen(list_item) + strlen(entry->d_name) + 2);
                        if (!file_path) {
                            perror("malloc failed");
                            continue;
                        }
                        sprintf(file_path, "%s/%s", list_item, entry->d_name);

                        // Ajouter le chemin du fichier à la liste
                        list_items[list_count++] = file_path;
                    }
                    closedir(dir);
                } else if (S_ISREG(path_stat.st_mode)) {
                    // L'élément est un fichier régulier, lire son contenu
                    FILE *file = fopen(list_item, "r");
                    if (!file) {
                        perror("fopen failed");
                        continue;
                    }

                    char line[1024];
                    while (fgets(line, sizeof(line), file)) {
                        // Supprimer le caractère de fin de ligne
                        line[strcspn(line, "\n")] = '\0';
                        list_items[list_count++] = strdup(line);
                    }
                    fclose(file);
                } else {
                    // Autre type, traiter comme littéral
                    list_items[list_count++] = strdup(list_item);
                }
            } else {
                // L'élément de la liste n'existe pas, traiter comme littéral
                list_items[list_count++] = strdup(list_item);
            }
        }

        // Parcourir les éléments de la liste et exécuter les commandes
        for (int i = 0; i < list_count; i++) {
            char *list_item = list_items[i];

            // Définir la variable d'environnement
            if (setenv(variable, list_item, 1) != 0) {
                perror("setenv failed");
                free(command_line);
                return 1;
            }

            // Remplacer la variable dans la commande
            char *resolved_command = replace_variable(command_line, variable, list_item);
            if (!resolved_command) {
                perror("replace_variable failed");
                continue;
            }

            // Analyser la commande
            char **cmd_args = analyse_input(resolved_command);
            if (cmd_args && cmd_args[0]) {
                last_exit_status = execute_command(cmd_args[0], cmd_args);
            }

            free(cmd_args);
            free(resolved_command);
        }

        // Libérer la mémoire
        for (int i = 0; i < list_count; i++) {
            free(list_items[i]);
        }
        free(list_items);
        free(command_line);
        return 0;
    }


    // execvp
    pid_t pid = fork(); // Création d'un processus enfant
    if (pid == 0) {
        // Processus enfant : exécute la commande externe
        execvp(command, args);
        // Si execvp échoue, affiche une erreur et termine l'enfant
        perror("execvp failed");
        exit(EXIT_FAILURE);
    } else if (pid > 0) {
        // Processus parent : attend la fin de l'exécution de l'enfant
        int status;
        waitpid(pid, &status, 0); // Attend la fin du processus enfant
        if (WIFEXITED(status)) {
            return WEXITSTATUS(status);
        } else {
            return -1;
        }
    } else {
        // Si fork échoue
        perror("fork failed");
        return -1;
    }

    fprintf(stderr, "Command not recognized: %s\n", command);
    return -1;
}
