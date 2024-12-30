#ifndef INTERNES_H
#define INTERNES_H

int handle_internal_command(char *command, char *args[]);
int is_internal_command(char *command);
char *expand_variables(const char *input);
int handle_for_loop(char *args[]);
int find_matching_brace(char *args[], int start_pos);

#endif
