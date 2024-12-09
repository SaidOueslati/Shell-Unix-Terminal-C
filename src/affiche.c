#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

char *get_affiche(int last_exit_status) {
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd failed");
        exit(EXIT_FAILURE);
    }

    const size_t max_display_length = 30;
    const int color_length = 14; // 长度包括颜色代码
    char display_path[max_display_length + 1];
    size_t cwd_len = strlen(cwd);

    // 动态计算退出状态占用的字符长度
    char status[16];
    snprintf(status, sizeof(status), "%d", last_exit_status); // 转换退出状态为字符串
    size_t status_length = strlen(status); // 计算退出状态的长度

    // 动态调整路径部分的长度
    size_t available_length = max_display_length - 2 - status_length; // 扣除退出状态和 "[ ]"
    if (cwd_len > available_length) {
        snprintf(display_path, sizeof(display_path), "...%s", cwd + cwd_len - available_length + 5);
    } else {
        snprintf(display_path, sizeof(display_path), "%s", cwd);
    }

    // 分配足够的内存
    size_t prompt_size = strlen(display_path) + color_length + 20;
    char *prompt = malloc(prompt_size);
    if (prompt == NULL) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    snprintf(prompt, prompt_size,
             "\001\033[%sm\002[%d]\001\033[34m\002%s\001\033[00m\002$ ",
             last_exit_status == 0 ? "32" : "91",
             last_exit_status, display_path);

    return prompt;
}
