#include <stdio.h>
#include <stdlib.h>
#include "affiche.h"
#include <readline/readline.h> // utilise readline pour lire les input de l utilisateur
#include <readline/history.h>

int main() {
    char *input; // pour stocker les entrees de l utilisateur

    while (1) {
        // 
        char *prompt = get_affiche(0);
        input = readline(prompt); // lire l entre
        free(prompt);

        // test si input est vide 
        if (!input) break;

        // historique
        add_history(input);

        // test
        printf("You entered: %s\n", input);

        free(input);
    }
    return 0;
}
