#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "affiche.h"
#include "analyse.h"
#include "executeur.h"

// variable globale : enregistre le code de retour de la dernière commande exécutée
int last_exit_status = 0;

int main() {
    char *input;

    while (1) {
        char *prompt = get_affiche(last_exit_status);
        rl_outstream = stderr;
        input = readline(prompt);
        free(prompt);

        if (!input) {
            exit(last_exit_status); //si l'utilisateur appuie sur Ctrl+D, quitter avec le dernier code de retour
        }

        add_history(input);
        char **args = analyse_input(input);
        if (args[0]) {
            last_exit_status = execute_command(args[0], args);
        }

        free(args);
        free(input);
    }

    return 0;
}
