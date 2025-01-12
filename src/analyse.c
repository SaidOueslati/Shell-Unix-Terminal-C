#include "analyse.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/*
 * Analyse une ligne de commande et la découpe en tokens (arguments)
 * 
 * Logique:
 * - Prend une chaîne de caractères en entrée
 * - Alloue un tableau pour stocker jusqu'à 100 arguments
 * - Découpe la chaîne en utilisant l'espace comme délimiteur
 * - Met NULL à la fin du tableau pour marquer sa fin
 * 
 * Paramètres:
 * - input: chaîne de caractères contenant la commande à analyser
 * 
 * Retourne:
 * - Un tableau de pointeurs vers les différents arguments
 * - NULL en cas d'erreur ou si input est NULL
 * 
 * Utilisation:
 * - Première étape du traitement d'une commande
 * - Transforme "ls -l /home" en {"ls", "-l", "/home", NULL}
 * 
 * Note:
 * - Limite de 99 arguments maximum
 * - Modification directe de la chaîne d'entrée (strtok)
 */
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