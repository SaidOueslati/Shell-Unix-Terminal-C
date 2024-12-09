#define _GNU_SOURCE
#include "executeur.h"
#include "internes.h"
#include "externes.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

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
    if (is_internal_command(command)) {
        if (strcmp(command, "for") == 0) {
            return handle_for_loop(args);
        }
        return handle_internal_command(command, args);
    } else {
        return handle_external_command(command, args);
    }
}
