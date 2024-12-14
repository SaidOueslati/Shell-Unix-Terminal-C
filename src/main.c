#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <signal.h>
#include "affiche.h"
#include "analyse.h"
#include "executeur.h"
#include "command.h"

// Variable globale permettant d'enregistrer le dernier état de sortie et de signaler l'état d'interruption.
int last_exit_status = 0;
int signal_interrupted = 0;

void sigint_handler(int signo) {
    signal_interrupted = 1; 
    // Ne met pas fin au programme immédiatement, mais se répercute après l'exécution de la commande en cours.
}

int main() {
    signal(SIGINT, sigint_handler);
    signal(SIGTERM, SIG_IGN); // ignore SIGTERM

    while (1) {
        char *prompt = get_affiche(last_exit_status, signal_interrupted);
        rl_outstream = stderr;
        char *input = readline(prompt);
        free(prompt);

        if (!input) {
            // Ctrl+D
            exit(last_exit_status);
        }

        if (input[0] != '\0') {
            add_history(input);
        }

        char **tokens = analyse_input(input);
        command_t *cmd = parse_command(tokens);

        //Libérer les tokens
        {
            int i=0;
            while(tokens && tokens[i]) {
                i++;
            }
            free(tokens);
        }

        if (cmd) {
            if (cmd->args && cmd->args[0]) {
                execute_command(cmd, &last_exit_status, &signal_interrupted);
            }
            free_command(cmd);
        }

        free(input);
    }

    return 0;
}
