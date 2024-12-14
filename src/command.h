#ifndef COMMAND_H
#define COMMAND_H

typedef enum {
    NO_MODE = 0,
    NO_TRUNC,    // 对应 > 和 2>
    FORCE_TRUNC, // 对应 >| 和 2>|
    APPEND       // 对应 >> 和 2>>
} redir_mode;

typedef struct command_s {
    char **args;        // 命令及其参数
    char *infile;       // 输入重定向文件名（<）
    char *outfile;      // 输出重定向文件名（>、>|、>>）
    char *errfile;      // 错误输出重定向文件名（2>、2>|、2>>）
    redir_mode out_mode;
    redir_mode err_mode;
} command_t;

#endif
