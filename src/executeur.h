#ifndef EXECUTEUR_H
#define EXECUTEUR_H

#include "command.h"

char *replace_variable(const char *command, const char *variable, const char *value);
int execute_command(command_t *cmd, int *last_exit_status, int *signal_interrupted);
command_t *parse_command(char **tokens);
int setup_redirections(command_t *cmd);
void free_command(command_t *cmd);

#endif
