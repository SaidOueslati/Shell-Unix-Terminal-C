
#include "analyse.h"
#include <string.h>
#include <stdlib.h>

char **analyse_input(char *input) {
    // allouer la mémoire au tableau de paramètres pour stocker les commandes et les paramètres divisés
    char **args = malloc(100 * sizeof(char*));
    int i = 0;

    // Utilisez strtok pour diviser la chaîne saisie par l'utilisateur une par une, en utilisant des espaces comme délimiteur.
    args[i] = strtok(input, " ");
    while (args[i] != NULL) { // Lorsque le résultat du fractionnement n'est pas vide
        i++;
        args[i] = strtok(NULL, " "); // Obtenir le paramètre suivant
    }
    return args; // Renvoie le tableau de paramètres divisé
}
