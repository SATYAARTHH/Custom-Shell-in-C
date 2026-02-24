# shell-c — Minimal Unix Shell: End-to-End Explainer

> A 108-line Unix shell written in C, built incrementally across 6 phases.  
> Covers: `getline`, `strtok`, `fork`, `execvp`, `wait`, `chdir`, `fopen`.

---

## How to Build and Run

```bash
make          # compiles shell.c → ./shell binary
./shell       # launches the shell
```

To exit: press **Ctrl+D**.

---

## Workflow Diagram

This is what happens every time you type a command:

```mermaid
flowchart TD
    A([Start: ./shell]) --> B

    B["① Print prompt: $ \nfflush(stdout)"]
    B --> C

    C["② Read input line\ngetline(&line, &len, stdin)"]
    C -->|"Ctrl+D / EOF"| Z([Exit: free line, return 0])
    C --> D

    D["③ Tokenise with strtok\nsplit on spaces and newline\nbuild args[] array"]
    D -->|"Empty input"| B
    D --> E

    E{Which command?}

    E -->|"args[0] == cd"| F["Built-in: cd\nchdir(args[1])"]
    F -->|success| B
    F -->|fail| F2["perror(args[1])"] --> B

    E -->|"args[0] == write"| G["Built-in: write\nfopen → fprintf → fclose"]
    G -->|success| G2["print: wrote to file"] --> B
    G -->|fail| G3["perror / usage error"] --> B

    E -->|"any other command"| H

    H["④ fork()\nDuplicate the shell process"]
    H -->|"pid < 0 — fork failed"| H2["perror(fork)"] --> B
    H -->|"pid == 0 — child"| I
    H -->|"pid > 0 — parent"| J

    I["⑤ execvp(args[0], args)\nReplace child with the program\ne.g. ls, echo, date ..."]
    I -->|"execvp fails"| I2["perror + exit(1)"]

    J["⑥ wait(NULL)\nBlock until child exits\nReap zombie"]
    J --> B
```

---

## Phase-by-Phase Breakdown

### Phase 1 — REPL Loop (`getline`)

```c
while (1) {
    printf("$ ");
    fflush(stdout);
    if (getline(&line, &len, stdin) == -1) break;
}
```

| Concept | Explanation |
|---|---|
| `getline` | Reads a full line; allocates the buffer automatically |
| `fflush` | Forces the prompt to appear before blocking on input |
| `EOF (-1)` | User pressed Ctrl+D — time to exit cleanly |
| `free(line)` | `getline` uses `malloc` internally; we must free it |

---

### Phase 2 — Tokenise (`strtok`)

```c
char *tok = strtok(line, " \n");
while (tok != NULL) {
    args[argc++] = tok;
    tok = strtok(NULL, " \n");
}
args[argc] = NULL;
```

`strtok` walks through `line`, replacing each delimiter with `\0` and returning a pointer to the start of each token.

```
Input:   "ls  -la /tmp\n"
         ─────────────────
args[0]  "ls"
args[1]  "-la"
args[2]  "/tmp"
args[3]  NULL          ← required by execvp
```

> **Key gotcha:** `strtok` mutates the original string. That's fine — we don't need it again.

---

### Phase 3 — Fork + Exec (`fork` + `execvp`)

```c
pid_t pid = fork();

if (pid == 0) {          // child
    execvp(args[0], args);
    perror(args[0]);
    exit(1);
} else {                 // parent
    wait(NULL);
}
```

```
Before fork():          After fork():
┌──────────┐           ┌──────────┐   ┌──────────┐
│  shell   │  ──────▶  │  shell   │   │  child   │
│ (parent) │           │ (parent) │   │ pid == 0  │
└──────────┘           └──────────┘   └──────────┘
                                            │
                                       execvp("ls")
                                            │
                                       becomes ls
```

`execvp` — the `p` means it searches your **PATH** automatically. You don't need to write `/bin/ls`; just `ls`.

---

### Phase 4 — Wait (`wait`)

```c
wait(NULL);   // parent blocks here until child exits
```

Without `wait`:
- The parent loops immediately back to the prompt
- Output from the command and the prompt interleave on screen
- The child becomes a **zombie** (its exit status lingers in the kernel)

With `wait(NULL)`:
- Parent sleeps until child is done
- Output appears cleanly, then the prompt
- Child is reaped — no zombie

---

### Phase 5 — Built-in: `cd`

```c
if (strcmp(args[0], "cd") == 0) {
    chdir(args[1]);
    continue;   // skip fork/exec
}
```

**Why can't `cd` be a normal program?**

If `cd` were a regular external command, we'd fork a child, call `chdir()` in the child, and that child's working directory would change — but the **parent (the shell)** would remain in the old directory. When the child exits, the directory change is lost.

`cd` *must* call `chdir()` directly inside the shell process.

---

### Phase 6 — Built-in: `write`

```c
if (strcmp(args[0], "write") == 0) {
    FILE *fp = fopen(args[1], "w");
    for (int i = 2; i < argc; i++)
        fprintf(fp, "%s ", args[i]);
    fprintf(fp, "\n");
    fclose(fp);
}
```

Usage:
```sh
$ write hello.txt This is my shell project
wrote to hello.txt
$ cat hello.txt
This is my shell project
```

Creates (or overwrites) a file with all remaining arguments joined by spaces. Runs entirely in the shell process — no fork needed.

---

## Headers Used

| Header | Provides |
|---|---|
| `<stdio.h>` | `printf`, `getline`, `fopen`, `fprintf`, `fclose`, `perror` |
| `<stdlib.h>` | `free`, `exit` |
| `<string.h>` | `strtok`, `strcmp` |
| `<unistd.h>` | `fork`, `execvp`, `chdir` |
| `<sys/wait.h>` | `wait` |

---

## What This Shell Does NOT Support

| Feature | Why omitted |
|---|---|
| Pipes (`\|`) | Requires `pipe()` + two forks |
| Redirection (`>`, `<`) | Requires `dup2()` to rewire file descriptors |
| Signal handling | Requires `sigaction()` / `signal()` |
| Environment variables | Requires `getenv()` / `setenv()` |
| Quoting (`"hello world"`) | Requires smarter tokeniser than `strtok` |

These are the natural next steps to extend this into a more complete shell.

---

## Complete Source

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAX_ARGS 64

int main(void) {
    char  *line = NULL;
    size_t len  = 0;

    while (1) {
        printf("$ ");
        fflush(stdout);

        if (getline(&line, &len, stdin) == -1) {
            printf("\n");
            break;
        }

        char *args[MAX_ARGS];
        int   argc = 0;
        char *tok = strtok(line, " \n");
        while (tok != NULL && argc < MAX_ARGS - 1) {
            args[argc++] = tok;
            tok = strtok(NULL, " \n");
        }
        args[argc] = NULL;

        if (argc == 0) continue;

        if (strcmp(args[0], "cd") == 0) {
            if (argc < 2) fprintf(stderr, "cd: missing argument\n");
            else if (chdir(args[1]) != 0) perror(args[1]);
            continue;
        }

        if (strcmp(args[0], "write") == 0) {
            if (argc < 3) {
                fprintf(stderr, "usage: write <filename> <text...>\n");
            } else {
                FILE *fp = fopen(args[1], "w");
                if (!fp) { perror(args[1]); }
                else {
                    for (int i = 2; i < argc; i++) {
                        fprintf(fp, "%s", args[i]);
                        if (i < argc - 1) fprintf(fp, " ");
                    }
                    fprintf(fp, "\n");
                    fclose(fp);
                    printf("wrote to %s\n", args[1]);
                }
            }
            continue;
        }

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
        } else if (pid == 0) {
            execvp(args[0], args);
            perror(args[0]);
            exit(1);
        } else {
            wait(NULL);
        }
    }

    free(line);
    return 0;
}
```
