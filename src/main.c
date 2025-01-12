#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <signal.h>
#include "affiche.h"
#include "analyse.h"
#include "executeur.h"
#include "command.h"
#include <stdbool.h>
#include <unistd.h>

// Variable globale permettant d'enregistrer le dernier état de sortie et de signaler l'état d'interruption.
int last_exit_status = 0;
int signal_interrupted = 0;
int current_signal = 0;

// Gestionnaire pour le signal SIGINT
void sigint_handler(int signo) {
    signal_interrupted = 1; 
    current_signal = SIGINT;
}

// Gestionnaire pour le signal SIGTERM
void sigterm_handler(int signo) { 
    signal_interrupted = 1;
    current_signal = SIGTERM;
}

int main() {
    // Définir les gestionnaires de signaux pour SIGINT et SIGTERM
    signal(SIGINT, sigint_handler);
    signal(SIGTERM, sigterm_handler); // ignore SIGTERM

    while (1) {
        // Afficher l'invite personnalisée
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
        int was_interrupted = signal_interrupted;

        // Vérifier la présence de plusieurs commandes séparées par des «  ; » qui ne se trouvent pas à l'intérieur de « {} » dans une instruction « if » ou « for ».
        bool has_multiple_commands = false;
        int nesting_level = 0;
        for (int i = 0; input[i] != '\0'; i++) {
            if (input[i] == '{') {
                nesting_level++;
            } else if (input[i] == '}') {
                nesting_level--;
            } else if (input[i] == ';' && nesting_level == 0) {
                has_multiple_commands = true;
                break;
            }
        }

        if (has_multiple_commands) {
            int start = 0;
            int i = 0;
            bool should_continue = true; 
            
            while (input[i] != '\0') {
                while (input[i] != '\0' && input[i] != ';') {
                    i++;
                }
                int cmd_len = i - start;
                if (cmd_len > 0) {
                    char *cmd_str = malloc(cmd_len + 1);
                    strncpy(cmd_str, input + start, cmd_len);
                    cmd_str[cmd_len] = '\0';
                    
                    char **args = malloc(100 * sizeof(char *));
                    int arg_count = 0;
                    int cmd_idx = 0;
                    int arg_start = 0;
                    
                    while (cmd_str[cmd_idx] == ' ') cmd_idx++;
                    arg_start = cmd_idx;
                    
                    while (cmd_str[cmd_idx] != '\0') {
                        if (cmd_str[cmd_idx] == ' ') {
                            if (cmd_idx > arg_start) {
                                int arg_len = cmd_idx - arg_start;
                                args[arg_count] = malloc(arg_len + 1);
                                strncpy(args[arg_count], cmd_str + arg_start, arg_len);
                                args[arg_count][arg_len] = '\0';
                                arg_count++;
                            }
                            while (cmd_str[cmd_idx] == ' ') cmd_idx++;
                            arg_start = cmd_idx;
                        } else {
                            cmd_idx++;
                        }
                    }
                    
                    if (cmd_idx > arg_start) {
                        int arg_len = cmd_idx - arg_start;
                        args[arg_count] = malloc(arg_len + 1);
                        strncpy(args[arg_count], cmd_str + arg_start, arg_len);
                        args[arg_count][arg_len] = '\0';
                        arg_count++;
                    }
                    args[arg_count] = NULL;

                    command_t *cmd = parse_command(args);
                    if (cmd) {
                        if (cmd->args && cmd->args[0]) {
                            int prev_interrupted = signal_interrupted;
                            execute_command(cmd, &last_exit_status, &signal_interrupted);

                            // Si cette exécution reçoit un SIGINT
                            if (!prev_interrupted && signal_interrupted && 
                                current_signal == SIGINT) {
                                should_continue = false;  // Mise en place pour arrêter la boucle
                            }
                        }
                        free_command(cmd);
                    }

                    for (int j = 0; j < arg_count; j++) {
                        free(args[j]);
                    }
                    free(args);
                    free(cmd_str);
                }
                
                if (input[i] == '\0') break;
                i++; // saut ;
                start = i;
            }
        }
        else {
            // Traite l'ensemble de l'entrée en une seule commande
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
            
        }
        if (was_interrupted && !strcmp(input, "false")) {
            signal_interrupted = 0;
            current_signal = 0;
        }

        free(input);
    }

    return 0;
}