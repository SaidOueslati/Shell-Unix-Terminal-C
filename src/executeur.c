#include "executeur.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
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

    // exit
    if (strcmp(command, "exit") == 0) {
        int exit_code = args[1] ? atoi(args[1]) : last_exit_status; // Utiliser la variable globale last_exit_status
        exit(exit_code);
    }

    fprintf(stderr, "Command not recognized: %s\n", command);
    return -1;
}
