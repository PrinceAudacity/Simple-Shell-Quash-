🐚 Quash — A Custom UNIX Shell Implementation

Author: Tyler Durden (Codio Workspace: fictionpackage-davidbalsa)
Course Project: Create Your Own Shell
Language: C (POSIX-compliant)
Instructor Spec: Tasks 1–6

📘 Overview

This project implements a fully functional UNIX-like command shell called Quash, developed from scratch in C.
It mirrors key features of Bash (sh) including command parsing, process control, I/O redirection, background execution, and basic signal handling.

Quash supports both built-in shell commands and external executables.
It was built incrementally across six major development tasks, each introducing core concepts in system calls, process management, and UNIX I/O.

⚙️ Features

✅ Built-in commands

cd – change directory

pwd – print working directory

echo – prints messages or environment variables

env – print environment variables or specific variable

setenv – set environment variable

exit – terminate the shell

✅ External process support using fork() and execvp()
✅ Background execution with &
✅ Signal handling — Ctrl+C terminates foreground jobs without killing the shell
✅ Timeout system — any foreground process running longer than 10s is automatically killed
✅ I/O redirection using < and >
✅ Pipes using | (e.g. cat testData | grep this)
✅ Comment parsing — lines beginning with # are ignored

🧩 Design Summary
Command Parsing

Input is read using fgets() and stripped of newlines.

Tokenization uses strtok() to split commands on whitespace.

Comments (#) are removed before tokenization.

Built-in Command Execution

Handled internally before any process forking.
For example:

if (strcmp(args[0], "cd") == 0) {
    chdir(args[1]);
    continue;
}

Process Management

fork() creates a child process for non-builtin commands.

Parent waits using waitpid() unless the job ends with &.

Background jobs are acknowledged with [Background PID n].

Signal Handling

SIGINT (Ctrl+C) caught by parent.

Forwarded only to foreground process or pipeline process group (kill(-pgid, SIGINT)).

The shell remains active even after interruption.

Timeout Control

alarm(10) starts a 10-second timer for each foreground process.

If not completed, handler calls:

kill(fg_pid, SIGKILL);


Prevents indefinite hangs from runaway programs.

Redirection & Piping

Redirection (<, >) implemented using dup2().

Simple pipe support: one | connecting two processes.

Both sides forked, linked via pipe(), and share a common process group for signal propagation.

Background Processes

Recognized by trailing &.

Executes asynchronously while prompt immediately returns.

🧪 Testing Summary
Test Case	Command	Result
Built-ins	pwd, cd testDir1, cd .., echo $HOME	✅
External commands	ls, cat, more < shell.c	✅
Redirection	cat shell.c > outputfile	✅
Piping	`cat testData	grep this`
Background	sleep 5 &	✅ (returns immediately)
Timeout	sleep 15	✅ (killed after 10 seconds)
Signal handling	Run long job then press Ctrl+C	✅ (kills only child)
🧱 Development Log (Step-by-Step)
Task 1 — Built-in Commands

Goal: Build shell prompt, implement cd, pwd, echo, env, setenv, and exit.
Challenges:

Parsing $VAR syntax for environment variables.
Fix: Used getenv() to expand $ variables during tokenization.

Task 2 — External Processes

Goal: Add fork() + execvp() to run system commands.
Challenges:

Handling “command not found” gracefully.
Fix: Added perror("execvp failed") after failed execvp() call.

Task 3 — Background Processes

Goal: Support & to execute processes asynchronously.
Challenges:

Parent blocked while child ran.
Fix: Added a check for trailing & and conditional waitpid() skipping.

Task 4 — Signal Handling

Goal: Prevent Ctrl+C from quitting the shell.
Challenges:

SIGINT killed both shell and child.
Fix: Introduced handle_sigint() forwarding SIGINT only to the foreground process group.

Task 5 — 10s Timeout

Goal: Kill foreground jobs exceeding 10 seconds.
Challenges:

Needed separate behavior for foreground vs. background.
Fix: Added alarm(10) on job start, alarm(0) on completion, and handle_sigalrm() to kill overrun jobs.

Task 6 — I/O Redirection and Piping

Goal: Implement <, >, and |.
Challenges:

Coordinating process groups for pipes; race conditions between forks.
Fix:

Used dup2() to redirect STDIN/STDOUT.

Created shared process group via setpgid(p2, p1) to handle both ends cleanly.

Added # comment stripping and graceful handling of malformed input.

🧠 Lessons Learned

Deepened understanding of UNIX process control, signals, and system-level I/O.

Learned debugging methods for forking/race conditions with ps and strace.

Gained practical experience with dup2(), setpgid(), and kill() signaling hierarchy.

🚀 Running the Shell
make
./shell

Example Session:
/home/codio/workspace> echo hello world
hello world
/home/codio/workspace> cat testData | grep this
this line is the 1st lower case line in this file.
Two lines above this line is empty.
And this is the last line.
/home/codio/workspace> sleep 15
Process 1234 exceeded 10s limit — terminating...
/home/codio/workspace> exit
Goodbye!

🧾 Conclusion

The final implementation of Quash is a lightweight, POSIX-compliant shell demonstrating:

Command parsing

Process management

Interprocess communication

Signal safety

Resource control and recovery



### Getting started
There are various things you can do to quickly and efficiently configure your Codio Box to your exact requirements. 

### GUI Applications and the Virtual Desktop 
The Virtual Desktop allows you auto develop GUI based applications using any programming language. You can install a Virtual Desktop in your Box. You can then start the desktop and view it within the Codio IDE or in a new browser tab.

[Virtual Desktop documentation](https://codio.com/docs/ide/boxes/installsw/gui/)


### Command line access and the Terminal window
All Codio Boxes provide sudo level privileges to the underlying Ubuntu server. This means you can install and configure any component you like. You access the terminal from the **Tools->Terminal** menu item.

### Debugger
The Codio IDE comes with a powerful visual debugger. Currently we support Python, Java, C, C++ and NodeJS. Other languages can be added on request.

[Debugger documentation](https://codio.com/docs/ide/features/debugging/)


### Content authoring and assessments
Codio comes with a very powerful content authoring tool, Codio Guides. Guides is also where you create all forms of auto-graded assessments. 

- [Guides documentation](https://codio.com/docs/content/authoring/overview/)
- [Assessments documentation](https://codio.com/docs/content/authoring/assessments/)

### Templating Box configurations and projects
Codio offers two very powerful templating options so you can create new projects from those templates with just a couple of clicks. **Stacks** allow you to create snapshots of the Box’s underlying software configuration. You can then create new projects from a Stack avoiding having to configure anew each time you start a new project. **Starter Packs** allow you to template an entire project, including workspace code.

- [Stacks documentation](https://codio.com/docs/project/stacks/)
- [Starter Packs documentation](https://codio.com/docs/project/packs/)

### Install software
You can always install software onto your Box using the command line. However, Codio offers a shortcut for commonly installed components that can be accessed from the **Tools->Install Software** menu.

We can easily add new items to the Install Software screen, so feel free to submit requests.

[Install Software documentation](https://codio.com/docs/ide/boxes/installsw/box-parts/)