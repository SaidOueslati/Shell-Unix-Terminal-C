#ifndef INTERNES_H
#define INTERNES_H

int handle_internal_command(char *command, char *args[]);
int is_internal_command(char *command);
char *expand_variables(const char *input);
int handle_for_loop(char *args[]);
int find_matching_brace(char *args[], int start_pos);
int handle_if_command(char *args[]);
void traverse_directory(const char *path, const char file_type, int include_hidden, const char *ext, char **list_items, int *list_count);
int execute_command_block(char *args[], int start, int end);

#endif
