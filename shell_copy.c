#include <stdio.h>       // printf, fgets, perror
#include <stdbool.h>     // bool, true, false
#include <string.h>      // strtok, strcmp, strlen
#include <stdlib.h>      // getenv, setenv, malloc, exit
#include <unistd.h>      // chdir, getcwd, fork, execvp
#include <sys/types.h>   // pid_t
#include <sys/wait.h>    // waitpid

int setenv(const char *name, const char *value, int overwrite);

#define MAX_COMMAND_LINE_LEN 1024

int main() {
    char command_line[MAX_COMMAND_LINE_LEN];

    while (true) {
        // --- Show current directory prompt ---
        char cwd[1024];
        getcwd(cwd, sizeof(cwd));
        printf("%s> ", cwd);
        fflush(stdout);

        // --- Read user input ---
        if (fgets(command_line, sizeof(command_line), stdin) == NULL)
            break;  // EOF (Ctrl+D)

        command_line[strcspn(command_line, "\n")] = '\0';  // remove newline

        // --- Skip empty lines ---
        if (strlen(command_line) == 0)
            continue;

        // --- Tokenize input ---
        char *token;
        char *args[128];
        int arg_count = 0;

        token = strtok(command_line, " \t");
        while (token != NULL && arg_count < 127) {
            args[arg_count++] = token;
            token = strtok(NULL, " \t");
        }
        args[arg_count] = NULL; // Null terminate

        if (arg_count == 0) continue; // No command entered

        // ===============================
        // Built-in commands
        // ===============================

        // exit
        if (strcmp(args[0], "exit") == 0) {
            printf("Goodbye!\n");
            break;
        }

        // pwd
        else if (strcmp(args[0], "pwd") == 0) {
            getcwd(cwd, sizeof(cwd));
            printf("%s\n", cwd);
            continue;
        }

        // cd
        else if (strcmp(args[0], "cd") == 0) {
            if (args[1] == NULL) {
                printf("Usage: cd <directory>\n");
            } else {
                if (chdir(args[1]) != 0)
                    perror("cd failed");
            }
            continue;
        }

        // echo
        else if (strcmp(args[0], "echo") == 0) {
            for (int j = 1; j < arg_count; j++) {
                if (args[j][0] == '$') {
                    char *val = getenv(args[j] + 1);
                    if (val)
                        printf("%s ", val);
                } else {
                    printf("%s ", args[j]);
                }
            }
            printf("\n");
            continue;
        }

        // env
        else if (strcmp(args[0], "env") == 0) {
            extern char **environ;
            if (arg_count == 2) {
                char *val = getenv(args[1]);
                if (val)
                    printf("%s\n", val);
                else
                    printf("%s not set\n", args[1]);
            } else {
                for (char **env = environ; *env != NULL; env++)
                    printf("%s\n", *env);
            }
            continue;
        }

        // setenv
        else if (strcmp(args[0], "setenv") == 0) {
            if (arg_count != 3) {
                printf("Usage: setenv <VAR> <VALUE>\n");
            } else {
                if (setenv(args[1], args[2], 1) != 0)
                    perror("setenv failed");
            }
            continue;
        }

        // ===============================
        // External commands (processes)
        // ===============================

        // --- Check if background process (&) ---
        int background = 0;
        if (arg_count > 0 && strcmp(args[arg_count - 1], "&") == 0) {
            background = 1;
            args[arg_count - 1] = NULL;  // remove '&' from argument list
        }

        // --- Create process ---
        pid_t pid = fork();

        if (pid == 0) {
            // Child process
            if (execvp(args[0], args) == -1) {
                perror("execvp failed");
            }
            exit(EXIT_FAILURE);
        } 
        else if (pid > 0) {
            // Parent
            if (!background) {
                waitpid(pid, NULL, 0);   // wait only if NOT background
            } else {
                printf("[Background PID %d]\n", pid);
            }
        } 
        else {
            perror("fork failed");
        }

    }

    printf("Goodbye!\n");
    return 0;
}
