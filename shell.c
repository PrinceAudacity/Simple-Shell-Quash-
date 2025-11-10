#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>       // open, O_*
#include <stdio.h>       // printf, fgets, perror
#include <stdbool.h>     // bool
#include <string.h>      // strtok, strcmp, strlen
#include <stdlib.h>      // getenv, setenv, exit
#include <unistd.h>      // chdir, getcwd, fork, execvp, dup2, setpgid, alarm
#include <sys/types.h>   // pid_t
#include <signal.h>      // signal, kill, SIGINT, SIGALRM
#include <sys/wait.h>    // waitpid

// Some codio/gcc setups want this even though <stdlib.h> has it.
int setenv(const char *name, const char *value, int overwrite);

#define MAX_COMMAND_LINE_LEN 1024

// Track current foreground job
static pid_t fg_pid  = -1;  // single foreground child (no pipe)
static pid_t fg_pgid = -1;  // foreground process group id (for pipelines)

// SIGINT (Ctrl+C): cancel only the foreground job
static void handle_sigint(int sig) {
    (void)sig;
    if (fg_pgid > 0) {
        kill(-fg_pgid, SIGINT); // kill entire process group (pipe)
    } else if (fg_pid > 0) {
        kill(fg_pid, SIGINT);   // single foreground process
    } else {
        printf("\n");
        fflush(stdout);
    }
}

// SIGALRM: 10s timeout for foreground jobs
static void handle_sigalrm(int sig) {
    (void)sig;
    if (fg_pgid > 0) {
        printf("\nProcess group %d exceeded 10s limit — terminating...\n", fg_pgid);
        kill(-fg_pgid, SIGKILL);
        fg_pgid = -1;
        fg_pid  = -1;
    } else if (fg_pid > 0) {
        printf("\nProcess %d exceeded 10s limit — terminating...\n", fg_pid);
        kill(fg_pid, SIGKILL);
        fg_pid = -1;
    }
    fflush(stdout);
}

int main(void) {
    // Signal handlers
    signal(SIGINT,  handle_sigint);
    signal(SIGALRM, handle_sigalrm);

    char command_line[MAX_COMMAND_LINE_LEN];

    while (true) {
        // Prompt
        char cwd[1024];
        getcwd(cwd, sizeof(cwd));
        printf("%s> ", cwd);
        fflush(stdout);

        // Read input
        if (fgets(command_line, sizeof(command_line), stdin) == NULL)
            break;
        command_line[strcspn(command_line, "\n")] = '\0';
        if (command_line[0] == '\0') continue;

        // --- Strip comments (# → end of line) ---
        char *comment = strchr(command_line, '#');
        if (comment) *comment = '\0';

        // --- Skip blank lines after stripping ---
        if (strlen(command_line) == 0)
            continue;

        // Tokenize
        char *args[128];
        int   argc = 0;
        for (char *tok = strtok(command_line, " \t");
             tok && argc < 127;
             tok = strtok(NULL, " \t")) {
            args[argc++] = tok;
        }
        args[argc] = NULL;
        if (argc == 0) continue;

        // ===============================
        // Built-ins
        // ===============================
        if (strcmp(args[0], "exit") == 0) {
            printf("Goodbye!\n");
            break;
        } else if (strcmp(args[0], "pwd") == 0) {
            getcwd(cwd, sizeof(cwd));
            printf("%s\n", cwd);
            continue;
        } else if (strcmp(args[0], "cd") == 0) {
            if (argc < 2) {
                printf("Usage: cd <directory>\n");
            } else if (chdir(args[1]) != 0) {
                perror("cd failed");
            }
            continue;
        } else if (strcmp(args[0], "echo") == 0) {
            for (int i = 1; i < argc; i++) {
                if (args[i][0] == '$') {
                    char *val = getenv(args[i] + 1);
                    if (val) printf("%s ", val);
                } else {
                    printf("%s ", args[i]);
                }
            }
            printf("\n");
            continue;
        } else if (strcmp(args[0], "env") == 0) {
            extern char **environ;
            if (argc == 2) {
                char *val = getenv(args[1]);
                if (val) printf("%s\n", val);
                else     printf("%s not set\n", args[1]);
            } else {
                for (char **e = environ; *e; ++e) printf("%s\n", *e);
            }
            continue;
        } else if (strcmp(args[0], "setenv") == 0) {
            if (argc != 3) {
                printf("Usage: setenv <VAR> <VALUE>\n");
            } else if (setenv(args[1], args[2], 1) != 0) {
                perror("setenv failed");
            }
            continue;
        }

        // ===============================
        // Background detection
        // ===============================
        int background = 0;
        if (argc > 0 && strcmp(args[argc - 1], "&") == 0) {
            background = 1;
            args[--argc] = NULL;
        }

        // Detect redirection / pipe (single pipe)
        int redirect_out = 0, redirect_in = 0, pipe_pos = -1;
        char *outfile = NULL, *infile = NULL;

        for (int i = 0; i < argc; i++) {
            if (strcmp(args[i], ">") == 0 && i + 1 < argc) {
                redirect_out = 1;
                outfile = args[i + 1];
                args[i] = NULL;
                argc = i;
                break;
            } else if (strcmp(args[i], "<") == 0 && i + 1 < argc) {
                redirect_in = 1;
                infile = args[i + 1];
                args[i] = NULL;
                argc = i;
                break;
            } else if (strcmp(args[i], "|") == 0) {
                pipe_pos = i;
                args[i] = NULL;
                break;
            }
        }

        // ===============================
        // Pipeline
        // ===============================
        if (pipe_pos != -1) {
            char *left[128], *right[128];
            int li = 0, ri = 0;

            for (int i = 0; i < pipe_pos; i++) left[li++] = args[i];
            left[li] = NULL;

            for (int i = pipe_pos + 1; i < argc; i++) right[ri++] = args[i];
            right[ri] = NULL;

            if (li == 0 || ri == 0) {
                fprintf(stderr, "pipe: syntax error\n");
                continue;
            }

            int pipefd[2];
            if (pipe(pipefd) == -1) {
                perror("pipe failed");
                continue;
            }

            pid_t p1 = fork();
            if (p1 == 0) {
                setpgid(0, 0);
                signal(SIGINT, SIG_DFL);
                signal(SIGALRM, SIG_DFL);
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[0]);
                close(pipefd[1]);
                execvp(left[0], left);
                perror("execvp failed (left)");
                _exit(127);
            } else if (p1 < 0) {
                perror("fork failed (left)");
                close(pipefd[0]); close(pipefd[1]);
                continue;
            }

            pid_t p2 = fork();
            if (p2 == 0) {
                setpgid(0, p1);
                signal(SIGINT, SIG_DFL);
                signal(SIGALRM, SIG_DFL);
                dup2(pipefd[0], STDIN_FILENO);
                close(pipefd[0]);
                close(pipefd[1]);
                execvp(right[0], right);
                perror("execvp failed (right)");
                _exit(127);
            } else if (p2 < 0) {
                perror("fork failed (right)");
                close(pipefd[0]); close(pipefd[1]);
                waitpid(p1, NULL, 0);
                continue;
            }

            close(pipefd[0]);
            close(pipefd[1]);
            setpgid(p1, p1);
            setpgid(p2, p1);

            if (!background) {
                fg_pid = -1;
                fg_pgid = p1;
                alarm(10);
                waitpid(p1, NULL, 0);
                waitpid(p2, NULL, 0);
                alarm(0);
                fg_pgid = -1;
            } else {
                printf("[Background PGID %d]\n", p1);
            }
            continue;
        }

        // ===============================
        // Non-pipeline path (redirection)
        // ===============================
        pid_t pid = fork();
        if (pid == 0) {
            signal(SIGINT, SIG_DFL);
            signal(SIGALRM, SIG_DFL);
            alarm(0);

            if (redirect_out && outfile) {
                int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) { perror("open (>) failed"); _exit(126); }
                dup2(fd, STDOUT_FILENO);
                close(fd);
            }
            if (redirect_in && infile) {
                int fd = open(infile, O_RDONLY);
                if (fd < 0) { perror("open (<) failed"); _exit(126); }
                dup2(fd, STDIN_FILENO);
                close(fd);
            }

            execvp(args[0], args);
            perror("execvp failed");
            _exit(127);
        } else if (pid > 0) {
            if (!background) {
                fg_pgid = -1;
                fg_pid  = pid;
                alarm(10);
                waitpid(pid, NULL, 0);
                alarm(0);
                fg_pid = -1;
            } else {
                printf("[Background PID %d]\n", pid);
            }
        } else {
            perror("fork failed");
        }
    }

    printf("Goodbye!\n");
    return 0;
}
