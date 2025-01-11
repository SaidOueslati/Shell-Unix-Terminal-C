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

void sigint_handler(int signo) {
    signal_interrupted = 1; 
    //write(STDERR_FILENO, "\n[INFO] Interrupted by SIGINT\n", 29);
    // Ne met pas fin au programme immédiatement, mais se répercute après l'exécution de la commande en cours.
}

void sigterm_handler(int signo) { 
    signal_interrupted = 1;
    //write(STDERR_FILENO, "\n<SIGTERM>\n", 11);
}

int main() {
    signal(SIGINT, sigint_handler);
    signal(SIGTERM, sigterm_handler); // ignore SIGTERM
    //signal(SIGTERM, sigterm_handler);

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
        int was_interrupted = signal_interrupted;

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
            int start = 0;
            int i = 0;
            
            while (input[i] != '\0') {
                // 寻找命令结束位置（分号）
                while (input[i] != '\0' && input[i] != ';') {
                    i++;
                }
                
                // 创建当前命令的副本
                int cmd_len = i - start;
                if (cmd_len > 0) {
                    // 为命令分配空间并复制
                    char *cmd_str = malloc(cmd_len + 1);
                    strncpy(cmd_str, input + start, cmd_len);
                    cmd_str[cmd_len] = '\0';
                    
                    // 手动分割参数
                    char **args = malloc(100 * sizeof(char *));
                    int arg_count = 0;
                    int cmd_idx = 0;
                    int arg_start = 0;
                    
                    // 跳过前导空格
                    while (cmd_str[cmd_idx] == ' ') cmd_idx++;
                    arg_start = cmd_idx;
                    
                    while (cmd_str[cmd_idx] != '\0') {
                        if (cmd_str[cmd_idx] == ' ') {
                            // 找到一个参数
                            if (cmd_idx > arg_start) {
                                int arg_len = cmd_idx - arg_start;
                                args[arg_count] = malloc(arg_len + 1);
                                strncpy(args[arg_count], cmd_str + arg_start, arg_len);
                                args[arg_count][arg_len] = '\0';
                                arg_count++;
                            }
                            // 跳过空格
                            while (cmd_str[cmd_idx] == ' ') cmd_idx++;
                            arg_start = cmd_idx;
                        } else {
                            cmd_idx++;
                        }
                    }
                    
                    // 处理最后一个参数
                    if (cmd_idx > arg_start) {
                        int arg_len = cmd_idx - arg_start;
                        args[arg_count] = malloc(arg_len + 1);
                        strncpy(args[arg_count], cmd_str + arg_start, arg_len);
                        args[arg_count][arg_len] = '\0';
                        arg_count++;
                    }
                    args[arg_count] = NULL;

                    // 使用分割好的参数创建命令
                    command_t *cmd = parse_command(args);
                    if (cmd) {
                        if (cmd->args && cmd->args[0]) {
                            execute_command(cmd, &last_exit_status, &signal_interrupted);
                        }
                        free_command(cmd);
                    }

                    // 清理资源
                    for (int j = 0; j < arg_count; j++) {
                        free(args[j]);
                    }
                    free(args);
                    free(cmd_str);
                }
                
                if (input[i] == '\0') break;
                i++; // 跳过分号
                start = i;
            }
        }
        else {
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
        if (was_interrupted && !strcmp(input, "false")) {
            signal_interrupted = 0;
        }

        free(input);
    }

    return 0;
}