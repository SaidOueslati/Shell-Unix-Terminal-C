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
        // On vérifie la condition (TEST)
        char **test_args = &args[1]; // les arguments après "if"
        if (test_args[0] == NULL) {
            const char *error_msg = "if: missing condition\n";
            write(STDERR_FILENO, error_msg, strlen(error_msg));
            return 1;
        }

        int test_result = system(test_args[0]); // Exécuter la condition

        if (test_result == 0) {
            // Exécuter la commande entre { }
            int i = 2; // Commencer après "if" et l'argument de test
            while (args[i] != NULL && strcmp(args[i], "{") != 0) {
                i++; // Chercher l'accolade ouvrante '{'
            }
            if (args[i] == NULL) {
                const char *error_msg = "if: missing '{'\n";
                write(STDERR_FILENO, error_msg, strlen(error_msg));
                return 1;
            }
            i++; // Passer après '{'

            while (args[i] != NULL) {
                if (strcmp(args[i], "}") == 0) {
                    break; // Fin du bloc
                }
                // Découper et exécuter chaque commande
                char **cmd_args = analyse_input(args[i]);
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
                i++;
            }
        } else {
            // Gérer le cas "else" si la condition échoue
            int i = 2;
            while (args[i] != NULL && strcmp(args[i], "else") != 0) {
                i++;
            }
            if (args[i] != NULL && strcmp(args[i], "else") == 0) {
                i++; // Passer après "else"
                if (args[i] == NULL || strcmp(args[i], "{") != 0) {
                    const char *error_msg = "else: missing '{'\n";
                    write(STDERR_FILENO, error_msg, strlen(error_msg));
                    return 1;
                }
                i++; // Passer après '{'

                while (args[i] != NULL) {
                    if (strcmp(args[i], "}") == 0) {
                        break; // Fin du bloc "else"
                    }
                    // Découper et exécuter chaque commande
                    char **cmd_args = analyse_input(args[i]);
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
                    i++;
                }
            }
        }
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

    int is_variable_replaced = 0;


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
    int nesting_level = 1;
    for (; args[cmd_end]; cmd_end++) {
        if (strcmp(args[cmd_end], "{") == 0) {
            nesting_level++;
        } else if (strcmp(args[cmd_end], "}") == 0) {
            nesting_level--;
            if (nesting_level == 0) {
                //cmd_end++;
                break;
            }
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
                if (entry->d_name[0] == '.') {
                    continue; // Ignorer les fichiers cachés
                }
                char *file_path = malloc(strlen(list_item) + strlen(entry->d_name) + 2);
                if (!file_path) {
                    perror("malloc failed");
                    continue;
                }
                sprintf(file_path, "%s/%s", list_item, entry->d_name);
                list_items[list_count++] = file_path;
            }
            closedir(dir);
        } else {
            // Ajoute directement à la liste
            list_items[list_count++] = strdup(list_item);
        }
    }

    

    // Parcourir les éléments de la liste et exécuter les commandes
    for (int i = 0; i < list_count; i++) {
        char *list_item = list_items[i];

        // Définir les variables d'environnement
        if (setenv(variable, list_item, 1) != 0) {
            perror("setenv failed");
            free(command_line);
            return 1;
        }

        //printf("DEBUG: Command line before replace_variable: %s\n", command_line);
        // Remplacer les variables dans le bloc de commande
        char *resolved_command_line = replace_variable(command_line, variable, list_item);
        if (!resolved_command_line) {
            perror("replace_variable failed");
            continue;
        }
        
        
        //printf("DEBUG: Command line after replace_variable: %s\n", resolved_command_line);

        //printf("DEBUG: Replacing variable '%s' with '%s' in command: %s\n", variable, list_item, resolved_command_line);

        // Analyse des blocs de commande, prise en charge du traitement imbriqué
        // 在handle_for_loop中解析完resolved_command_line后：
        char **tokens = analyse_input(resolved_command_line);
        if (tokens && tokens[0]) {
            int start = 0;
            for (int j = 0; ; j++) {
                if (tokens[j] == NULL || strcmp(tokens[j], ";") == 0) {
                    if (j > start) {
                        // 抽取子命令
                        int sub_len = j - start;
                        char **sub_cmd_args = malloc((sub_len + 1) * sizeof(char *));
                        for (int k = 0; k < sub_len ; k++) {
                            // 使用strdup为sub_cmd_args[k]分配独立内存
                            sub_cmd_args[k] = strdup(tokens[start + k]);
                        }
                        sub_cmd_args[sub_len] = NULL;

                        
                        

                        // 执行子命令
                        if (sub_cmd_args[0] && strcmp(sub_cmd_args[0], "for") == 0) {
                            // 此时sub_cmd_args是一条完整的for命令
                            int extended_len = sub_len + 1;  // 增加一个位置用于存放 `}`
                            char **extended_args = malloc((extended_len + 1) * sizeof(char *));
                            if (!extended_args) {
                                perror("malloc failed");
                                exit(EXIT_FAILURE);
                            }

                            // 复制原有的参数到新数组
                            for (int k = 0; k < sub_len; k++) {
                                extended_args[k] = strdup(sub_cmd_args[k]); // 深拷贝原参数
                                if (!extended_args[k]) {
                                    perror("strdup failed");
                                    exit(EXIT_FAILURE);
                                }
                            }
                            extended_args[sub_len] = "}";        // 添加 `}` 到最后
                            extended_args[extended_len] = NULL; // 确保以 NULL 结尾
                            free(sub_cmd_args);

                            // 运行 handle_for_loop
                            handle_for_loop(extended_args);

                            // 释放动态分配的内存
                            free(extended_args);
                        } else {
                            // 非for命令或内部命令，在执行前expand一次
                            for (int x = 0; sub_cmd_args[x]; x++) {
                                char *old_arg = sub_cmd_args[x];
                                sub_cmd_args[x] = expand_variables(old_arg);
                                free(old_arg);
                            }

                            // 执行命令
                            if (is_internal_command(sub_cmd_args[0])) {
                                handle_internal_command(sub_cmd_args[0], sub_cmd_args);
                            } else {
                                // externe
                                if (sub_cmd_args[sub_len - 1] && strcmp(sub_cmd_args[sub_len - 1], "}") == 0) {
                                    sub_cmd_args[sub_len - 1] = NULL;
                                }
                                command_t *sub_cmd = parse_command(sub_cmd_args);
                                if (sub_cmd && sub_cmd->args && sub_cmd->args[0]) {
                                    execute_command(sub_cmd, &last_exit_status, &signal_interrupted);
                                }
                                free_command(sub_cmd);
                            }

                            for (int k = 0; sub_cmd_args[k]; k++) {
                                free(sub_cmd_args[k]);
                            }
                            free(sub_cmd_args);
                        }

                        // 释放子命令参数数组（如果需要）
                        //free(sub_cmd_args);
                    }

                    if (tokens[j] == NULL) {
                        break; // 所有tokens处理完成
                    } else {
                        // 跳过 ';'
                        start = j + 1;
                    }
                }
            }
            free(tokens);
        }


        free(resolved_command_line);
    }

    // Libérer la mémoire
    for (int i = 0; i < list_count; i++) {
        free(list_items[i]);
    }
    free(list_items);
    free(command_line);

    return 0;
}
