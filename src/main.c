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

        // 检查是否包含多个由 ';' 分隔的命令,并且这些 ';' 不在 'if' 或 'for' 语句的 '{}' 内部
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
            // 按照分号拆分输入字符串
            char *cmd_str = strtok(input, ";");
            while (cmd_str) {
                // 跳过前导空格
                while (*cmd_str == ' ') {
                    cmd_str++;
                }

                printf("Executing command: %s\n", cmd_str);

                char **tokens = analyse_input(cmd_str);
                for (int i = 0; tokens[i]; i++) {
                    printf("Token[%d]: %s\n", i, tokens[i]);
                }

                command_t *cmd = parse_command(tokens);
                if (cmd) {
                    printf("Parsed command:\n");
                    printf("Args: ");
                    for (int i = 0; cmd->args[i]; i++) {
                        printf("%s ", cmd->args[i]);
                    }
                    printf("\n");
                    if (cmd->infile) printf("Infile: %s\n", cmd->infile);
                    if (cmd->outfile) printf("Outfile: %s (mode: %d)\n", cmd->outfile, cmd->out_mode);
                    if (cmd->errfile) printf("Errfile: %s\n", cmd->errfile);
                }

                int cmd_success = 1;
                if (cmd) {
                    if (cmd->args && cmd->args[0]) {
                        execute_command(cmd, &last_exit_status, &signal_interrupted);
                    }
                    free_command(cmd);
                }

                printf("Command execution %s\n", cmd_success ? "succeeded" : "failed");

                // 释放 tokens
                {
                    int i=0;
                    while(tokens && tokens[i]) {
                        i++;
                    }
                    free(tokens);
                }

                // 获取下一个命令字符串
                cmd_str = strtok(NULL, ";");
            }
        } else {
            // 将整个输入作为一个命令来处理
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

        free(input);
    }

    return 0;
}