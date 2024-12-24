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
#include <ctype.h>
#include <stddef.h>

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


    //if
    if (strcmp(command, "if") == 0) {
        return handle_if_command(args);
    }

    return -1;
}

char *expand_variables(const char *input) {
    //printf("DEBUG: Expanding variables in: \"%s\"\n", input);
    char *result = strdup(input);
    if (!result) {
        perror("strdup failed");
        exit(EXIT_FAILURE);
    }

    char *pos = result;
    while ((pos = strchr(pos, '$')) != NULL) {
        char varname[256];
        int varlen = 0;
        char *start = pos + 1;
        while (isalnum((unsigned char)*start) || *start == '_') {
            if (varlen < 255) {
                varname[varlen++] = *start;
            }
            start++;
        }
        varname[varlen] = '\0';

        if (varlen == 0) {
            pos++;
            continue;
        }

        char *env_value = getenv(varname);
        if (!env_value) {
            env_value = "";
        }

        ptrdiff_t offset = pos - result;
        char *new_result = replace_variable(result, varname, env_value);
        free(result);
        result = new_result;
        pos = result + offset + strlen(env_value);

        //printf("DEBUG: Replaced variable \"$%s\" with \"%s\", result: \"%s\"\n", varname, env_value, result);
    }

    //printf("DEBUG: Final expanded result: \"%s\"\n", result);
    return result;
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

    int max_status = 0;

    char **list_items = malloc(100 * sizeof(char *));
    if (!list_items) {
        perror("malloc failed");
        return 1;
    }
    int list_count = 0;

    int include_hidden = 0; // -A
    char file_type = '\0';  // -t
    char ext[256] = "";      // -e EXT

    // Parsage des options
    for (int i = list_start; args[i] && strcmp(args[i], "{") != 0; i++) {
        if (args[i][0] == '-') {
            // Handle options
            if (strcmp(args[i], "-A") == 0) {
                include_hidden = 1;
            } else if (strcmp(args[i], "-t") == 0) {
                if (args[i + 1] && strlen(args[i + 1]) == 1) {
                    file_type = args[++i][0];
                    if (file_type != 'f' && file_type != 'd' && file_type != 'l' && file_type != 'p') {
                        write(STDERR_FILENO, "Syntax error: invalid type for -t\n", 35);
                        // Libération de la mémoire
                        for (int j = 0; j < list_count; j++) {
                            free(list_items[j]);
                        }
                        free(list_items);
                        return 1;
                    }
                } else {
                    write(STDERR_FILENO, "Syntax error: missing or invalid type for -t\n", 45);
                    // Libération de la mémoire
                    for (int j = 0; j < list_count; j++) {
                        free(list_items[j]);
                    }
                    free(list_items);
                    return 1;
                }
            } else if (strcmp(args[i], "-e") == 0) {
                if (args[i + 1]) {
                    strncpy(ext, args[++i], sizeof(ext) - 1);
                    ext[sizeof(ext) - 1] = '\0';
                }
                else {
                    write(STDERR_FILENO, "Syntax error: -e requires an argument\n", 40);
                    // Libération de la mémoire
                    for (int j = 0; j < list_count; j++) {
                        free(list_items[j]);
                    }
                    free(list_items);
                    return 1;
                }
            }
            else {
                write(STDERR_FILENO, "Syntax error: unknown option\n", 30);
                // Libération de la mémoire
                for (int j = 0; j < list_count; j++) {
                    free(list_items[j]);
                }
                free(list_items);
                return 1;
            }
        } else {
            // Traiter comme un élément de la liste
            // Vous pouvez ajouter les éléments directement ici si nécessaire
            // list_items[list_count++] = strdup(args[i]);
            // Nous gérons cela plus tard
        }
    }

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
        free(list_items);
        return 1;
    }

    char *path = args[list_start];
    struct stat path_stat;
    if (stat(path, &path_stat) != 0) {
        fprintf(stderr, "command_for_run: %s: No such file or directory\n", path);
        return 1;
    }
    if (!S_ISDIR(path_stat.st_mode)) {
        fprintf(stderr, "command_for_run: %s: Not a directory\n", path);
        return 1;
    }

    // Recherche de la position de '}', pour déterminer la fin des commandes
    int cmd_end = cmd_start;
    int nesting_level = 1;
    for (; args[cmd_end]; cmd_end++) {
        if (strcmp(args[cmd_end], "{") == 0) {
            nesting_level++;
        } else if (strcmp(args[cmd_end], "}") == 0) {
            nesting_level--;
            if (nesting_level == 0) {
                break;
            }
        }
    }

    // Vérifier si '}' est présent
    if (!args[cmd_end]) {
        const char *error_msg = "Syntax error: missing '}'\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        free(list_items);
        return 1;
    }

    // Collecter les commandes à exécuter
    size_t cmd_len = 0;
    for (int i = cmd_start; i < cmd_end; i++) {
        cmd_len += strlen(args[i]) + 1;
    }

    char *command_line = malloc(cmd_len + 1);
    if (!command_line) {
        perror("malloc failed");
        free(list_items);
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
    for (int i = list_start; i < cmd_start - 1; i++) {
        char *list_item = args[i];

        struct stat path_stat;
        if (stat(list_item, &path_stat) == 0 && S_ISDIR(path_stat.st_mode)) {
            // L'élément est un répertoire, parcourir son contenu
            DIR *dir = opendir(list_item);
            if (!dir) {
                perror("opendir failed");
                continue;
            }

            struct dirent *entry;
            while ((entry = readdir(dir)) != NULL) {
                // Gestion des fichiers cachés
                if (!include_hidden && entry->d_name[0] == '.') {
                    continue; // Ignorer les fichiers cachés
                } else if (include_hidden && (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)) {
                    continue; // Ignorer "." et ".."
                }

                // Construire le chemin complet du fichier
                char *file_path = malloc(strlen(list_item) + strlen(entry->d_name) + 2);
                if (!file_path) {
                    perror("malloc failed");
                    continue;
                }
                sprintf(file_path, "%s/%s", list_item, entry->d_name);

                // Filtrage par type de fichier
                if (file_type) {
                    if (lstat(file_path, &path_stat) != 0) {
                        perror("lstat failed");
                        free(file_path);
                        continue;
                    }
                    if ((file_type == 'f' && !S_ISREG(path_stat.st_mode)) ||
                        (file_type == 'd' && !S_ISDIR(path_stat.st_mode)) ||
                        (file_type == 'l' && !S_ISLNK(path_stat.st_mode)) ||
                        (file_type == 'p' && !S_ISFIFO(path_stat.st_mode))) {
                        free(file_path);
                        continue;
                    }
                }

                // Filtrage par extension si l'option -e est utilisée
                if (strlen(ext) > 0) {
                    char *dot = strrchr(entry->d_name, '.');
                    if (!dot || strcmp(dot + 1, ext) != 0) {
                        free(file_path);
                        continue; // Ignorer les fichiers sans l'extension spécifiée
                    }

                    // Créer une copie du nom sans l'extension
                    size_t name_len = dot - entry->d_name;
                    char *name_without_ext = malloc(name_len + 1);
                    if (!name_without_ext) {
                        perror("malloc failed");
                        free(file_path);
                        continue;
                    }
                    strncpy(name_without_ext, entry->d_name, name_len);
                    name_without_ext[name_len] = '\0';

                    // Construire le chemin complet sans l'extension
                    char *path_without_ext = malloc(strlen(list_item) + 1 + name_len + 1);
                    if (!path_without_ext) {
                        perror("malloc failed");
                        free(name_without_ext);
                        free(file_path);
                        continue;
                    }
                    sprintf(path_without_ext, "%s/%s", list_item, name_without_ext);
                    free(name_without_ext);

                    // Ajouter le chemin sans extension à la liste
                    list_items[list_count++] = path_without_ext;
                    free(file_path); // On n'a plus besoin du chemin complet avec extension
                } else {
                    // Ajouter directement le chemin complet à la liste
                    list_items[list_count++] = file_path;
                }

                // Vérifier la limite de la liste
                if (list_count >= 100) {
                    // Optionnel : gérer le redimensionnement dynamique si nécessaire
                    break;
                }
            }

            closedir(dir);
        } else {
            // Traiter les éléments non-directory
            // Filtrage par extension si nécessaire
            if (strlen(ext) > 0) {
                char *dot = strrchr(list_item, '.');
                if (!dot || strcmp(dot + 1, ext) != 0) {
                    continue; // Ignorer les fichiers sans l'extension spécifiée
                }

                // Créer une copie du nom sans l'extension
                size_t name_len = dot - list_item;
                char *name_without_ext = malloc(name_len + 1);
                if (!name_without_ext) {
                    perror("malloc failed");
                    continue;
                }
                strncpy(name_without_ext, list_item, name_len);
                name_without_ext[name_len] = '\0';

                // Ajouter le nom sans extension à la liste
                list_items[list_count++] = name_without_ext;
            } else {
                // Ajouter directement l'élément à la liste
                //list_items[list_count++] = strdup(list_item);
                if (!list_items[list_count - 1]) {
                    perror("strdup failed");
                    continue;
                }
            }
        }
    }

    // Parcourir les éléments de la liste et exécuter les commandes
    for (int i = 0; i < list_count; i++) {
        char *list_item = list_items[i];

        // Définir les variables d'environnement
        if (setenv(variable, list_item, 1) != 0) {
            perror("setenv failed");
            free(command_line);
            // Libération de la mémoire
            for (int j = 0; j < list_count; j++) {
                free(list_items[j]);
            }
            free(list_items);
            return 1;
        }

        // Remplacer les variables dans le bloc de commande
        char *resolved_command_line = replace_variable(command_line, variable, list_item);
        if (!resolved_command_line) {
            perror("replace_variable failed");
            continue;
        }

        // Analyse des blocs de commande, prise en charge du traitement imbriqué
        char **tokens = analyse_input(resolved_command_line);
        int current_status = 0;
        if (tokens && tokens[0]) {
            int start = 0;
            for (int j = 0; ; j++) {
                if (tokens[j] == NULL || strcmp(tokens[j], ";") == 0) {
                    if (j > start) {
                        // Extraire la sous-commande
                        int sub_len = j - start;
                        char **sub_cmd_args = malloc((sub_len + 1) * sizeof(char *));
                        if (!sub_cmd_args) {
                            perror("malloc failed");
                            exit(EXIT_FAILURE);
                        }
                        for (int k = 0; k < sub_len; k++) {
                            sub_cmd_args[k] = strdup(tokens[start + k]);
                            if (!sub_cmd_args[k]) {
                                perror("strdup failed");
                                exit(EXIT_FAILURE);
                            }
                        }
                        sub_cmd_args[sub_len] = NULL;

                        // Exécuter la sous-commande
                        if (sub_cmd_args[0] && strcmp(sub_cmd_args[0], "for") == 0) {
                            // Gestion des boucles imbriquées
                            int extended_len = sub_len + 1; 
                            char **extended_args = malloc((extended_len + 1) * sizeof(char *));
                            if (!extended_args) {
                                perror("malloc failed");
                                exit(EXIT_FAILURE);
                            }

                            for (int k = 0; k < sub_len; k++) {
                                extended_args[k] = strdup(sub_cmd_args[k]); 
                                if (!extended_args[k]) {
                                    perror("strdup failed");
                                    exit(EXIT_FAILURE);
                                }
                            }
                            extended_args[sub_len] = "}";  
                            extended_args[extended_len] = NULL; 
                            //free(sub_cmd_args);

                            handle_for_loop(extended_args);

                            free(extended_args);
                        } else {
                            for (int x = 0; sub_cmd_args[x]; x++) {
                                char *old_arg = sub_cmd_args[x];
                                sub_cmd_args[x] = expand_variables(old_arg);
                                free(old_arg);
                            }

                            if (is_internal_command(sub_cmd_args[0])) {
                                //handle_internal_command(sub_cmd_args[0], sub_cmd_args);
                                current_status = handle_internal_command(sub_cmd_args[0], sub_cmd_args);
                            } else {
                                if (sub_cmd_args[sub_len - 1] && strcmp(sub_cmd_args[sub_len - 1], "}") == 0) {
                                    sub_cmd_args[sub_len - 1] = NULL;
                                }
                                command_t *sub_cmd = parse_command(sub_cmd_args);
                                if (sub_cmd && sub_cmd->args && sub_cmd->args[0]) {
                                    execute_command(sub_cmd, &current_status, &signal_interrupted);
                                }
                                free_command(sub_cmd);
                            }
                        }

                        // Libération de la mémoire
                        for (int k = 0; sub_cmd_args[k]; k++) {
                            free(sub_cmd_args[k]);
                        }
                        free(sub_cmd_args);
                    }
                    if (tokens[j] == NULL) {
                        break; 
                    } else {
                        start = j + 1;
                    }

                }
            }
            free(tokens);
        }

        if (current_status > max_status) {
                max_status = current_status;
            }
        free(resolved_command_line);
    }

    // Libérer la mémoire
    free(command_line);
    for (int i = 0; i < list_count; i++) {
        free(list_items[i]);
    }
    free(list_items);

    return max_status;
}


int handle_if_command(char *args[]) {
    if (args[1] == NULL || (strcmp(args[1], "[") != 0 && strcmp(args[1], "test") != 0)) {
        const char *error_msg = "Syntax error: expected [ condition ] or test condition { commands } else { commands }\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    int condition_end = 2;
    if (strcmp(args[1], "[") == 0) {
        while (args[condition_end] && strcmp(args[condition_end], "]") != 0) {
            condition_end++;
        }
        if (args[condition_end] == NULL) {
            const char *error_msg = "Syntax error: missing ']'\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }
    } else {
        while (args[condition_end] && strcmp(args[condition_end], "{") != 0) {
            condition_end++;
        }
        if (args[condition_end] == NULL) {
            const char *error_msg = "Syntax error: missing '{' after condition\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }
    }

    int if_command_start = condition_end + 1;
    while (args[if_command_start] && strcmp(args[if_command_start], "{") != 0) {
        if_command_start++;
    }
    if (args[if_command_start] == NULL) {
        const char *error_msg = "Syntax error: missing '{' after condition\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    int if_command_end = if_command_start + 1;
    int nesting_level = 1;
    while (args[if_command_end]) {
        if (strcmp(args[if_command_end], "{") == 0) {
            nesting_level++;
        } else if (strcmp(args[if_command_end], "}") == 0) {
            nesting_level--;
            if (nesting_level == 0) {
                break;
            }
        }
        if_command_end++;
    }
    if (args[if_command_end] == NULL) {
        const char *error_msg = "Syntax error: missing '}' for if block\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    int else_command_start = if_command_end + 1;
    int else_command_end = -1;
    if (args[else_command_start] && strcmp(args[else_command_start], "else") == 0) {
        else_command_start++;
        while (args[else_command_start] && strcmp(args[else_command_start], "{") != 0) {
            else_command_start++;
        }
        if (args[else_command_start] == NULL) {
            const char *error_msg = "Syntax error: missing '{' after else\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }

        else_command_end = else_command_start + 1;
        nesting_level = 1;
        while (args[else_command_end]) {
            if (strcmp(args[else_command_end], "{") == 0) {
                nesting_level++;
            } else if (strcmp(args[else_command_end], "}") == 0) {
                nesting_level--;
                if (nesting_level == 0) {
                    break;
                }
            }
            else_command_end++;
        }
        if (args[else_command_end] == NULL) {
            const char *error_msg = "Syntax error: missing '}' for else block\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }
    }

    char condition[256] = {0};
    for (int i = 2; i < condition_end; i++) {
        strcat(condition, args[i]);
        strcat(condition, " ");
    }

    char test_command[512] = "/usr/bin/test ";
    strcat(test_command, condition);
    int status = system(test_command);
    if (WIFEXITED(status)) {
        last_exit_status = WEXITSTATUS(status);
    }

    if (last_exit_status == 0) {
        execute_command_block(args, if_command_start + 1, if_command_end);
    } else if (else_command_end != -1) {
        execute_command_block(args, else_command_start + 1, else_command_end);
    }

    return 0;
}


void execute_command_block(char *args[], int start, int end) {
    size_t cmd_len = 0;
    for (int i = start; i < end; i++) {
        cmd_len += strlen(args[i]) + 1;
    }

    char *command_line = malloc(cmd_len + 1);
    if (!command_line) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    command_line[0] = '\0';
    for (int i = start; i < end; i++) {
        strcat(command_line, args[i]);
        if (i < end - 1) {
            strcat(command_line, " ");
        }
    }

    char **tokens = analyse_input(command_line);
    if (tokens && tokens[0]) {
        if (is_internal_command(tokens[0])) {
            handle_internal_command(tokens[0], tokens);
        } else {
            command_t *cmd = parse_command(tokens);
            if (cmd && cmd->args && cmd->args[0]) {
                execute_command(cmd, &last_exit_status, &signal_interrupted);
            }
            free_command(cmd);
        }
        free(tokens);
    }
    free(command_line);
}

int is_option(const char *arg) {
    return arg[0] == '-' && strlen(arg) > 1; 
}
