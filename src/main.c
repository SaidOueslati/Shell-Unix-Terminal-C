#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <signal.h>
#include "affiche.h"
#include "analyse.h"
#include "executeur.h"
#include "command.h"

// 全局变量记录最后退出状态和信号中断状态
int last_exit_status = 0;
int signal_interrupted = 0;

void sigint_handler(int signo) {
    signal_interrupted = 1; 
    // 不立即结束程序，在当前命令执行后体现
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

        // 释放 tokens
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

        // 重置signal_interrupted在显示下一个prompt时可以决定颜色和状态
        // 这里的策略是：如果收到了SIGINT，就在本轮结束显示[SIG]，下轮重置？
        // 视题意而定，这里不重置让下个prompt显示SIG状态。
    }

    return 0;
}
