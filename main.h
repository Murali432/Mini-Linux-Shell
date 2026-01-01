#ifndef MAIN_H
#define MAIN_H

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdio_ext.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

// Command type macros
#define BUILTIN     1
#define EXTERNAL    2
#define NO_COMMAND  3

// Job list node
typedef struct node
{
    int pid;
    char cmd[50];
    struct node *link;
}slist;

// Global state (defined in scan_input.c)
extern char *external_cmd[156];    // external command list from external.txt
extern char input_cmd[50];         // full input line (for jobs)
extern slist *head;                // job list head
extern int pid;                    // current child pid (foreground)
extern int status;                 // last child status
extern char prompt_cmd[50];        // current prompt string

// Prototypes
void scan_input(char *prompt, char *input_string);
char *get_command(char *input_string);

void copy_change(char *prompt, char *input_string);
void execute_external_commands(char *input_string);
int  check_command_type(char *command);
void execute_internal_commands(char *input_string,char *prompt);
void signal_handler(int sig_num);
void extract_external_commands(char **external_commands);
int  insert_first(slist **head,int pid, char *cmd);
void print_list(slist *head);
void delete_first(slist **head);

#endif
