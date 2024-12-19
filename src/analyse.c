#include "analyse.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

char **analyse_input(char *input) {
    if (!input) return NULL;
    
    char **args = malloc(100 * sizeof(char *));
    if (!args) {
        perror("malloc failed");
        return NULL;
    }

    int i = 0;
    args[i] = strtok(input, " ");
    while (args[i] != NULL && i < 99) {
        i++;
        args[i] = strtok(NULL, " ");
    }
    args[i] = NULL;
    
    return args;
}
