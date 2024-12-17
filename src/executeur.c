#include "executeur.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <sys/wait.h>
#include <sys/types.h> 

int lstat(const char *restrict path, struct stat *restrict buf);
extern int last_exit_status;
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

int execute_command(char *command, char *args[]) {
    // pwd
    if (strcmp(command, "pwd") == 0) {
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

    // if
    if (strcmp(command, "if") == 0) {
    // On vérifie la condition (TEST)
    char **test_args = &args[1]; // les arguments après "if"
    int test_result = execute_command(test_args[0], test_args);

    if (test_result == 0) {
        // Exécuter la commande entre { }
        // On cherche l'accolade ouvrante '{' dans args[]
        int i = 2; // Commencer après "if" et l'argument de test
        while (args[i] != NULL) {
            if (strcmp(args[i], "{") == 0) { // Trouver le début du bloc
                i++; // Passer au premier argument de la commande à exécuter
                while (args[i] != NULL) {
                    if (strcmp(args[i], "}") == 0) { // Trouver la fin du bloc
                        break;
                    }
                    // Exécuter la commande à l'intérieur du bloc
                    execute_command(args[i], &args[i]);
                    i++;
                }
                break;
            }
            i++;
        }
    } else {
        // Gérer le cas "else" si la condition échoue
        int i = 2;
        while (args[i] != NULL) {
            if (strcmp(args[i], "else") == 0) { // Trouver "else"
                i++; // Passer à la commande après "else"
                if (args[i] != NULL && strcmp(args[i], "{") == 0) { // Si "{" existe
                    i++; // Passer au premier argument à exécuter
                    while (args[i] != NULL) {
                        if (strcmp(args[i], "}") == 0) { // Fin du bloc
                            break;
                        }
                        // Exécuter les commandes dans le bloc "else"
                        execute_command(args[i], &args[i]);
                        i++;
                    }
                }
                break;
            }
            i++;
        }
    }
}

    fprintf(stderr, "Command not recognized: %s\n", command);
    return -1;
}
