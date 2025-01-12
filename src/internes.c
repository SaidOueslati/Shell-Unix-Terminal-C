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
}

/*
 * Gère l'exécution des commandes internes du shell
 * Logique:
 * - Vérifie quelle commande interne est demandée
 * - Exécute la logique spécifique pour chaque commande:
 *   - pwd: Affiche le répertoire courant
 *   - cd: Change le répertoire de travail
 *   - exit: Termine le shell avec le code de sortie spécifié
 *   - ftype: Affiche le type d'un fichier
 *   - for: Exécute une boucle sur des fichiers/répertoires
 *   - if: Exécute des commandes conditionnellement
 * Retourne: Code de sortie de la commande exécutée
 */
int handle_internal_command(char *command, char *args[]) {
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
        if (chdir(path) == 0) {             // mettre à jour prev_dir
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
        int exit_code = args[1] ? atoi(args[1]) : last_exit_status;    // Utiliser la variable globale last_exit_status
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

    //if
    if (strcmp(command, "if") == 0) {
        return handle_if_command(args);
    }

    return -1;
}

/*
 * Remplace les variables d'environnement ($VAR) par leurs valeurs
 * Logique:
 * - Parcourt la chaîne d'entrée à la recherche de $
 * - Pour chaque $VAR trouvé, récupère la valeur depuis l'environnement
 * - Remplace la variable par sa valeur
 * Retourne: Nouvelle chaîne avec les variables remplacées
 */
char *expand_variables(const char *input) {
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
    }

    return result;
}


/*
 * Gère la commande 'for' qui permet d'itérer sur des fichiers/répertoires
 * Logique:
 * - Parse la syntaxe: for VAR in LIST { COMMANDS }
 * - Gère les options (-A, -t, -e, -r, -p)
 * - Collecte les fichiers/répertoires selon les critères
 * - Exécute les commandes pour chaque élément
 * Retourne: Code de sortie maximal des commandes exécutées
 */
int handle_for_loop(char *args[]) {
    // 1) Vérification des arguments de base: "for <var> in <liste> { ... }"
    if (!args[1] || strcmp(args[2], "in") != 0) {
        const char *error_msg = "Syntax error: for VAR in LIST { COMMANDS }\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    // Nom de la variable (ex: F)
    char *variable = args[1];

    // 2) Début de la liste d'arguments (après for VAR in)
    int list_start = 3;
    int cmd_start = 0;
    int max_status = 0;

    // On va stocker temporairement les items (fichiers / dossiers trouvés) ici
    char **list_items = malloc(100 * sizeof(char *));
    if (!list_items) {
        perror("malloc failed");
        return 1;
    }
    int list_count = 0;

    int include_hidden = 0; // -A
    char file_type = '\0';  // -t
    char ext[256] = "";     // -e EXT
    int recursive = 0;      // -r
    int parallel_degree = 0;

    // 3) Parcours des args pour détecter les options éventuelles (-A, -t, -e) OU jusqu'à '{'
    for (int i = list_start; args[i] && strcmp(args[i], "{") != 0; i++) {
        if (args[i][0] == '-') {
            // Gérer les options
            if (strcmp(args[i], "-A") == 0) {
                include_hidden = 1;
            } else if (strcmp(args[i], "-p") == 0) {
                if (args[i + 1]) {
                    parallel_degree = atoi(args[++i]);
                    if (parallel_degree <= 0) {
                        const char *error_msg = "Syntax error: invalid value for -p\n";
                        write(STDERR_FILENO, error_msg, strlen(error_msg));
                        return 1;
                    }
                } else {
                    const char *error_msg = "Syntax error: -p requires a value\n";
                    write(STDERR_FILENO, error_msg, strlen(error_msg));
                    return 1;
                }
            }
             else if (strcmp(args[i], "-r") == 0) {
                recursive = 1;
            } else if (strcmp(args[i], "-t") == 0) {
                if (args[i + 1] && strlen(args[i + 1]) == 1) {
                    file_type = args[++i][0];
                    if (file_type != 'f' && file_type != 'd' && file_type != 'l' && file_type != 'p') {
                        write(STDERR_FILENO, "Syntax error: invalid type for -t\n", 35);
                        free(list_items);
                        return 1;
                    }
                } else {
                    write(STDERR_FILENO, "Syntax error: missing/invalid type for -t\n", 42);
                    free(list_items);
                    return 1;
                }
            } else if (strcmp(args[i], "-e") == 0) {
                if (args[i + 1]) {
                    strncpy(ext, args[++i], sizeof(ext) - 1);
                    ext[sizeof(ext) - 1] = '\0';
                } else {
                    write(STDERR_FILENO, "Syntax error: -e requires an argument\n", 37);
                    free(list_items);
                    return 1;
                }
            } else {
                write(STDERR_FILENO, "Syntax error: unknown option\n", 29);
                free(list_items);
                return 1;
            }
        } 
    }

    // 4) Trouver la position de '{' => début du bloc de commandes
    for (int i = list_start; args[i]; i++) {
        if (strcmp(args[i], "{") == 0) {
            cmd_start = i + 1;  // cmd_start pointe sur le premier token après '{'
            break;
        }
    }
    if (cmd_start == 0 || !args[cmd_start]) {
        const char *error_msg = "Syntax error: missing '{' or incomplete for-block\n";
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

    // 5) Trouver la position de '}' => fin du bloc de commandes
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
    if (!args[cmd_end]) {
        const char *error_msg = "Syntax error: missing '}'\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        free(list_items);
        return 1;
    }

    // 6) Concaténer tous les tokens entre '{' et '}' dans une seule chaîne command_line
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

    // 7) Récupération des arguments juste avant '{' => potentiels chemins / fichiers
    //    Ex: for X in dir-1 ...
    //    On se base sur "list_start" jusqu'à la position de '{' - 1
    for (int i = list_start; i < cmd_start - 1; i++) {
        char *list_item = args[i];
        // Vérifier s'il n'est pas vide ou s'il ne s'agit pas d'une option déjà traitée
        if (!list_item || list_item[0] == '-') {
            continue;
        }

        // Vérifier si c'est un répertoire
        struct stat path_stat;
        if (stat(list_item, &path_stat) == 0 && S_ISDIR(path_stat.st_mode)) {

            if (recursive) {
                traverse_directory(list_item, file_type, include_hidden, ext, list_items, &list_count);
            }else {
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
            }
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

    // 8) Pour chaque élément collecté dans list_items, on exécute le bloc { ... } *indépendamment*
    for (int i = 0; i < list_count; i++) {
        char *current_item = list_items[i];

        // Définir la variable d'environnement (ex: VAR=dir-1/mouse/spray)
        if (setenv(variable, current_item, 1) != 0) {
            perror("setenv failed");
            continue;
        }

        // Remplacer toutes les occurrences de $VAR dans le bloc command_line
        // (ex: "./append-list R $F ; dd if=$F..." => "./append-list R dir-1/mouse/spray ; dd if=dir-1/mouse/spray ...")
        char *resolved_command_line = replace_variable(command_line, variable, current_item);
        if (!resolved_command_line) {
            perror("replace_variable failed");
            continue;
        }

        // Analyser la ligne résultante => on obtient un tableau de tokens
        char **tokens = analyse_input(resolved_command_line);
        if (tokens && tokens[0]) {
            int start = 0;
            int current_status = 0;

            // Balayage pour découper en sous-commandes par ";"
            for (int j = 0; ; j++) {
                 if (tokens[j] == NULL  || (strcmp(tokens[j], ";") == 0 && nesting_level == 0)) {
                    // On a trouvé la fin d'une sous-commande
                    if (j > start) {
                        // Construire sub_cmd_args
                        int sub_len = j - start;
                        char **sub_cmd_args = malloc((sub_len + 1) * sizeof(char *));
                        if (!sub_cmd_args) {
                            perror("malloc failed");
                            exit(EXIT_FAILURE);
                        }
                        for (int k = 0; k < sub_len; k++) {
                            sub_cmd_args[k] = strdup(tokens[start + k]);
                        }
                        sub_cmd_args[sub_len] = NULL;

                        // Exécuter la sous-commande
                        if (sub_cmd_args[0]) {
                            command_t *sub_cmd = parse_command(sub_cmd_args);
                            if (sub_cmd && sub_cmd->args && sub_cmd->args[0]) {
                                execute_command(sub_cmd, &current_status, &signal_interrupted);
                                free_command(sub_cmd);
                            }
                        }


                        // Libérer sub_cmd_args
                        for (int k = 0; k < sub_len; k++) {
                            free(sub_cmd_args[k]);
                        }
                        free(sub_cmd_args);
                    }

                    if (tokens[j] == NULL) {
                        // On a atteint la fin de tokens
                        // => On sort de la boucle
                        break;
                    } else {
                        // Sinon, sauter le ";"
                        start = j + 1;
                    }
                } else if (strcmp(tokens[j], "{") == 0) {
                    nesting_level++;  // Incrémentation de nesting_level quand on rencontre '{'
                } else if (strcmp(tokens[j], "}") == 0) {
                    nesting_level--;  // Décrémentation de nesting_level quand on rencontre '}'
                }
            }
            // Mettre à jour max_status si besoin
            if (current_status > max_status) {
                max_status = current_status;
            }

            free(tokens);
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

/*
 * Gère la commande conditionnelle 'if'
 * Logique:
 * - Parse la syntaxe: if CONDITION { COMMANDS } else { COMMANDS }
 * - Exécute la condition
 * - Selon le résultat, exécute le bloc 'if' ou 'else'
 * Retourne: Code de sortie du bloc exécuté
 */
int handle_if_command(char *args[]) {
    // Supprimer la vérification restrictive des tests/[
    if (args[1] == NULL) {
        const char *error_msg = "Syntax error: missing condition after if\n";
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    // Trouver le début du bloc de commande {
    int cmd_block_start = 1;
    while (args[cmd_block_start] && strcmp(args[cmd_block_start], "{") != 0) {
        cmd_block_start++;
    }
    
    if (args[cmd_block_start] == NULL) {
        const char *error_msg = "Syntax error: missing { after condition\n"; 
        write(STDERR_FILENO, error_msg, strlen(error_msg));
        return 1;
    }

    // Exécuter la commande conditionnelle
    // Créer un tableau de commandes conditionnelles de args[1] à args[cmd_block_start-1] 
    int condition_len = cmd_block_start - 1;
    char **condition_args = malloc((condition_len + 1) * sizeof(char *));
    for (int i = 0; i < condition_len; i++) {
        condition_args[i] = strdup(args[i + 1]);
    }
    condition_args[condition_len] = NULL;

    // Analyse et exécution des commandes conditionnelles
    command_t *cond_cmd = parse_command(condition_args);
    int condition_status = 0;
    execute_command(cond_cmd, &condition_status, &signal_interrupted);
    
    // Ressources relatives aux ordonnances de mise en liberté sous condition
    free_command(cond_cmd);
    for (int i = 0; i < condition_len; i++) {
        free(condition_args[i]);
    }
    free(condition_args);

    // Trouver les limites du bloc if
    int if_block_end = find_matching_brace(args, cmd_block_start);
    if (if_block_end == -1) {
        return 1;
    }

    // Vérification de l'existence d'un bloc else
    int else_block_start = -1; 
    int else_block_end = -1;
    if (args[if_block_end + 1] && strcmp(args[if_block_end + 1], "else") == 0) {
        else_block_start = if_block_end + 2;
        while (args[else_block_start] && strcmp(args[else_block_start], "{") != 0) {
            else_block_start++;
        }
        if (args[else_block_start]) {
            else_block_end = find_matching_brace(args, else_block_start);
        }
    }

    // Exécuter le bloc de code approprié en fonction de l'état conditionnel.
    if (condition_status == 0) {
        return execute_command_block(args, cmd_block_start + 1, if_block_end);
    } else if (else_block_start != -1 && else_block_end != -1) {
        return execute_command_block(args, else_block_start + 1, else_block_end);
    }

    return 0;
}

/*
 * Exécute un bloc de commandes entre accolades
 * Logique:
 * - Concatène les commandes en une seule chaîne
 * - Sépare les commandes par ;
 * - Exécute chaque commande séquentiellement
 * Retourne: Code de sortie de la dernière commande
 */
int execute_command_block(char *args[], int start, int end) {
    size_t cmd_len = 0;
    int final_status = 0;  // Enregistrement de l'état final de sortie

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

    char *saveptr;
    char *cmd = strtok_r(command_line, ";", &saveptr);
    while (cmd != NULL) {
        while (isspace(*cmd)) cmd++;
        char *end = cmd + strlen(cmd) - 1;
        while (end > cmd && isspace(*end)) *end-- = '\0';

        if (*cmd != '\0') {
            char **tokens = analyse_input(cmd);
            if (tokens && tokens[0]) {
                if (is_internal_command(tokens[0])) {
                    int cmd_status = handle_internal_command(tokens[0], tokens);
                    if (cmd_status != -1) {
                        final_status = cmd_status;
                        last_exit_status = cmd_status;
                    }
                } else {
                    command_t *cmd_struct = parse_command(tokens);
                    if (cmd_struct && cmd_struct->args && cmd_struct->args[0]) {
                        execute_command(cmd_struct, &final_status, &signal_interrupted);
                        last_exit_status = final_status;
                    }
                    free_command(cmd_struct);
                }
                free(tokens);
            }
        }
        cmd = strtok_r(NULL, ";", &saveptr);
    }

    free(command_line);
    return final_status;  // Renvoie l'état de sortie de la dernière commande exécutée
}


int is_option(const char *arg) {
    return arg[0] == '-' && strlen(arg) > 1; 
}

/*
 * Parcourt récursivement un répertoire
 * Logique:
 * - Explore le répertoire et ses sous-répertoires
 * - Applique les filtres (type, extension, fichiers cachés)
 * - Collecte les chemins des fichiers/répertoires correspondants
 */
void traverse_directory(const char *path, const char file_type, int include_hidden, 
                       const char *ext, char **list_items, int *list_count) {
    DIR *dir = opendir(path);
    if (!dir) {
        perror("opendir failed");
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && *list_count < 100) {
        // Sauter . et .
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        
        // Traitement des fichiers cachés
        if (!include_hidden && entry->d_name[0] == '.') {
            continue;
        }

        // Construire un parcours complet
        char full_path[PATH_MAX];
        snprintf(full_path, PATH_MAX, "%s/%s", path, entry->d_name);

        struct stat path_stat;
        if (lstat(full_path, &path_stat) != 0) {
            continue;
        }

        // Si c est un répertoire, traitement récursif
        if (S_ISDIR(path_stat.st_mode)) {
            if (file_type == 'd' || !file_type) {
                list_items[*list_count] = strdup(full_path);
                (*list_count)++;
            }
            traverse_directory(full_path, file_type, include_hidden, ext, list_items, list_count);
        } else if (file_type == '\0' ||
                  (file_type == 'f' && S_ISREG(path_stat.st_mode)) ||
                  (file_type == 'l' && S_ISLNK(path_stat.st_mode)) ||
                  (file_type == 'p' && S_ISFIFO(path_stat.st_mode))) {
            
            // Vérifier l'extension
            if (strlen(ext) > 0) {
                char *dot = strrchr(entry->d_name, '.');
                if (!dot || strcmp(dot + 1, ext) != 0) {
                    continue;
                }
                // Retirer l'extension
                size_t name_len = dot - entry->d_name;
                char *name_without_ext = malloc(strlen(path) + name_len + 2);
                sprintf(name_without_ext, "%s/%.*s", path, (int)name_len, entry->d_name);
                list_items[*list_count] = name_without_ext;
            } else {
                list_items[*list_count] = strdup(full_path);
            }
            (*list_count)++;
        }
    }

    closedir(dir);
}

/*
 * Trouve l'accolade fermante correspondante
 * Logique:
 * - Compte les niveaux d'imbrication des accolades
 * - Trouve l'accolade fermante du même niveau
 * Retourne: Position de l'accolade fermante ou -1 si non trouvée
 */
int find_matching_brace(char *args[], int start_pos) {
    int nesting_level = 1;  // En commençant par 1, puisque nous avons déjà rencontré la première accolade gauche
    int current_pos = start_pos + 1;
    
    while (args[current_pos] != NULL) {
        if (strcmp(args[current_pos], "{") == 0) {
            nesting_level++;
        } else if (strcmp(args[current_pos], "}") == 0) {
            nesting_level--;
            if (nesting_level == 0) {
                // Trouver les parenthèses droites correspondantes
                return current_pos;
            }
        }
        current_pos++;
    }
    
    // Si aucune parenthèse droite correspondante n'est trouvée, -1 est renvoyé en cas d'erreur
    return -1;
}