#include <stdio.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "affiche.h"
#include "analyse.h"
#include "executeur.h"

// 全局变量：记录上一次命令的返回状态
int last_exit_status = 0;

int main() {
    char *input;

    while (1) {
        char *prompt = get_affiche(last_exit_status);
        rl_outstream = stderr;  // 将 readline 的输出定向到标准错误
        input = readline(prompt);
        free(prompt);

        if (!input) {
            exit(last_exit_status); // 如果用户按下 Ctrl+D，使用上一次的返回码退出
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
