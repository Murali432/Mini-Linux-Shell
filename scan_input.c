#include "main.h"
#include <strings.h>   // bzero

//Global definitions (match extern in main.h)
char *external_cmd[156]; 
char input_cmd[50];        // full command line (for jobs)
slist *head = NULL;        // job list head
int pid = -1;              // current child pid
int status = 0;            // last child status
char prompt_cmd[50];       // current prompt

//get first word (command)
char *get_command(char *input_string)
{
    char *cmd = malloc(50);
    if (!cmd)
        return NULL;

    int k = 0, i = 0;

    // Skip leading spaces
    while (input_string[i] == ' ')
        i++;

    // Copy till space or end
    while (input_string[i] != ' ' && input_string[i] != '\0')
    {
        cmd[k++] = input_string[i++];
    }

    cmd[k] = '\0';
    return cmd;
}

//Command type checker (BUILTIN vs EXTERNAL)
int check_command_type(char *command)
{
    //builtin commands examples
    char *builtins[] = {"echo", "printf", "read", "cd", "pwd", "exit","jobs", "fg", "bg", NULL};

    for (int i = 0; builtins[i] != NULL; i++)
    {
        if (strcmp(builtins[i], command) == 0)
            return BUILTIN;
    }

    // Everything else is treated as external.
    // execvp() will search the PATH and run commands like ls, cat, grep, vi, etc.
    return EXTERNAL;
}

// Prompt change (PS1=...)
void copy_change(char *prompt, char *input_string)
{
    int len  = strlen(input_string);
    if (len == 4)    // only "PS1="
    {
        printf("No command!\n");
        return;
    }

    // No spaces after PS1=
    for (int i = 4; i < len; i++)
    {
        if (input_string[i] == ' ')
        {
            printf("No command!\n");
            return;
        }
    }

    strcpy(prompt, input_string + 4);
    strcpy(prompt_cmd, prompt);
}

// ===== Builtin commands =====
void execute_internal_commands(char *input_string,char *prompt)
{
    char *cmd = get_command(input_string);
    if (!cmd)
        return;

    // exit
    if (strcmp(cmd, "exit") == 0)
    {
        free(cmd);
        exit(0);
    }

    // pwd
    if (strcmp(cmd, "pwd") == 0)
    {
        char cwd[100];
        if (getcwd(cwd, sizeof(cwd)))
            printf("%s\n", cwd);
        free(cmd);
        return;
    }

    // cd
    if (strcmp(cmd, "cd") == 0)
    {
        char *dir = input_string + strlen(cmd);
        while (*dir == ' ')
            dir++;

        if (*dir == '\0')
        {
            dir = getenv("HOME");
        }

        if (chdir(dir) == -1)
        {
            printf("cd: no such file or directory: %s\n", dir);
        }

        free(cmd);
        return;
    }

    // echo (with $SHELL, $?, $$ support)
    if (strcmp(cmd, "echo") == 0)
    {
        int len = strlen(input_string);

        if (len >= 6 && strncmp(input_string + len - 6 ,"$SHELL", 6) == 0)
        {
            char *shell = getenv("SHELL");
            if (shell)
                printf("%s\n", shell);
            else
                printf("\n");
            free(cmd);
            return;
        }

        if (len >= 2 && strncmp(input_string + len - 2, "$?", 2) == 0)
        {
            printf("%d\n", status);
            free(cmd);
            return;
        }

        if (len >= 2 && strncmp(input_string + len - 2, "$$", 2) == 0)
        {
            printf("%d\n", getpid());
            free(cmd);
            return;
        }

        // normal echo
        char *msg = input_string + 4;
        while (*msg == ' ')
            msg++;
        printf("%s\n", msg);
        free(cmd);
        return;
    }

    free(cmd);
}

// External commands (with pipes + editor/file support)
void execute_external_commands(char *input_string)
{
    char cmd[50];
    strcpy(cmd, input_string);

    char *argv[30];
    int count = 0;
    char *word = strtok(cmd, " ");
    while (word != NULL && count < 29)
    {
        argv[count++] = word;
        word = strtok(NULL, " ");
    }
    argv[count] = NULL;

    if (count == 0)
        return;

    int cmd_ind[count];
    int k = 1;
    int cmd_count = 1;
    int pipe_found = 0;

    cmd_ind[0] = 0;
    for (int i = 0; i < count; i++)
    {
        if (strcmp(argv[i], "|") == 0)
        {
            pipe_found = 1;
            argv[i] = NULL;
            cmd_ind[k++] = i + 1;
            cmd_count++;
        }
    }

    // No pipe
    if (!pipe_found)
    {
        pid = fork();
        if (pid == 0)
        {
            signal(SIGTSTP, SIG_DFL);
            signal(SIGINT, SIG_DFL);
            // For commands like "vi 1.txt", "nano 1.txt", "cat file", execvp()
            // will automatically open the file via the editor/command. 
            execvp(argv[0], argv);
            printf("Error: execvp failed\n");
            exit(1);
        }
        else if (pid > 0)
        {
            waitpid(pid, &status, WUNTRACED);
            pid = -1;
            return;
        }
        return;
    }

    // With pipes
    int fd[2];
    int backup_stdout = dup(1);
    int backup_stdin  = dup(0);

    for (int i = 0; i < cmd_count; i++)
    {
        if (i != cmd_count - 1)
        {
            pipe(fd);
        }

        pid = fork();
        if (pid == 0)
        {
            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);

            if (i != cmd_count - 1)
            {
                close(fd[0]);
                dup2(fd[1], 1);
            }

            execvp(argv[cmd_ind[i]], argv + cmd_ind[i]);
            printf("Error: execvp failed\n");
            exit(1);
        }
        else if (pid > 0)
        {
            if (i != cmd_count - 1)
            {
                close(fd[1]);
                dup2(fd[0], 0);
                close(fd[0]);
            }
        }
    }

    while (waitpid(-1, &status, WUNTRACED) > 0);
    pid = -1;

    dup2(backup_stdin, 0);
    dup2(backup_stdout, 1);
    close(backup_stdin);
    close(backup_stdout);
}

// ===== Job list helpers =====
int insert_first(slist **head,int pid, char *cmd)
{
    slist *new = malloc(sizeof(slist));
    if (new == NULL)
        return -1;

    new->pid = pid;
    strcpy(new->cmd, cmd);
    new->link = *head;
    *head = new;
    return 0;
}

void print_list(slist *head)
{
    if (head == NULL)
    {
        printf("jobs: current: no such job\n");
        return;
    }

    while (head)
    {
        printf("Stopped       %s\n", head->cmd);
        head = head->link;
    }
}

void delete_first(slist **head)
{
    if (*head == NULL)
        return;

    slist *temp = *head;
    *head = (*head)->link;
    free(temp);
}

// ===== Signal handler =====
void signal_handler(int sig_num)
{
    if (sig_num == SIGINT)    // Ctrl+C
    {
        if (pid == -1)
        {
            write(1, "\n", 1);
            write(1, prompt_cmd, strlen(prompt_cmd));
        }
    }
    else if (sig_num == SIGTSTP)   // Ctrl+Z
    {
        if (pid != -1)
        {
            insert_first(&head, pid, input_cmd);
            printf("\nStopped       %s\n", input_cmd);
        }
        else
        {
            write(1, "\n", 1);
            write(1, prompt_cmd, strlen(prompt_cmd));
        }
    }
    else if (sig_num == SIGCHLD)   // child exit
    {
        while (waitpid(-1, &status, WNOHANG) > 0);
    }
}

// ===== Main input loop =====
void scan_input(char *prompt, char *input_string)
{
    strcpy(prompt_cmd, prompt);

    signal(SIGINT,  signal_handler);
    signal(SIGTSTP, signal_handler);
    signal(SIGCHLD, signal_handler);

    // external_cmd[] is no longer required for classification,
    // but kept allocated if you still want to load from file later.

    while (1)
    {
        bzero(input_string, 50);
        printf("%s", prompt);
        fflush(stdout);

        int ret = scanf("%[^\n]", input_string);
        if (ret == EOF)
        {
            printf("\n");
            exit(0);
        }
        __fpurge(stdin);

        if (input_string[0] == '\0')
            continue;

        if (strncmp(input_string, "PS1=", 4) == 0)
        {
            copy_change(prompt, input_string);
            continue;
        }

        strcpy(input_cmd, input_string);

        char *cmd = get_command(input_string);
        if (!cmd)
            continue;

        if (strcmp(cmd, "jobs") == 0)
        {
            print_list(head);
            free(cmd);
            continue;
        }

        if (strcmp(cmd, "fg") == 0)
        {
            if (head == NULL)
            {
                printf("fg: current: no such job\n");
                free(cmd);
                continue;
            }
            printf("%s\n", head->cmd);
            kill(head->pid, SIGCONT);
            waitpid(head->pid, &status, WUNTRACED);
            delete_first(&head);
            free(cmd);
            continue;
        }

        if (strcmp(cmd, "bg") == 0)
        {
            if (head == NULL)
            {
                printf("bg: current: no such job\n");
                free(cmd);
                continue;
            }
            printf("%s\n", head->cmd);
            kill(head->pid, SIGCONT);
            delete_first(&head);
            free(cmd);
            continue;
        }

        int op = check_command_type(cmd);
        if (op == BUILTIN)
        {
            execute_internal_commands(input_string, prompt);
        }
        else if (op == EXTERNAL)
        {
            execute_external_commands(input_string);
        }

        free(cmd);
    }
}
