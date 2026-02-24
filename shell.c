#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>    /* fork, execvp */
#include <sys/wait.h>  /* wait         */

#define MAX_ARGS 64        /* maximum number of tokens we support */

int main(void) {
    char  *line = NULL;   /* getline will allocate this buffer */
    size_t len  = 0;      /* current buffer capacity           */

    while (1) {
        printf("$ ");
        fflush(stdout);

        if (getline(&line, &len, stdin) == -1) {
            printf("\n");
            break;
        }

        /* --- Phase 2: tokenise --- */
        char *args[MAX_ARGS];  /* array of pointers into `line` */
        int   argc = 0;

        /* strtok splits on spaces and newline (\n from Enter key) */
        char *tok = strtok(line, " \n");
        while (tok != NULL && argc < MAX_ARGS - 1) {
            args[argc++] = tok;
            tok = strtok(NULL, " \n");  /* NULL = continue same string */
        }
        args[argc] = NULL;  /* execvp needs a NULL-terminated array */

        if (argc == 0) continue;  /* user pressed Enter with nothing */

        /* --- Phase 5: built-in cd --- */
        /* cd MUST be a built-in: if we forked and ran chdir in the child,
           the child's directory would change but the parent (shell) would not. */
        if (strcmp(args[0], "cd") == 0) {
            if (argc < 2) {
                fprintf(stderr, "cd: missing argument\n");
            } else if (chdir(args[1]) != 0) {
                perror(args[1]);          /* e.g. "foo: No such file or directory" */
            }
            continue;                     /* skip fork/exec for built-ins */
        }

        /* --- Phase 6: built-in write --- */
        /* Usage: write <filename> <word1> <word2> ...                    */
        /* Creates (or overwrites) <filename> with the remaining words.   */
        if (strcmp(args[0], "write") == 0) {
            if (argc < 3) {
                fprintf(stderr, "usage: write <filename> <text...>\n");
            } else {
                FILE *fp = fopen(args[1], "w");  /* open for writing, create if needed */
                if (fp == NULL) {
                    perror(args[1]);
                } else {
                    /* join remaining args with spaces into the file */
                    for (int i = 2; i < argc; i++) {
                        fprintf(fp, "%s", args[i]);
                        if (i < argc - 1) fprintf(fp, " ");  /* space between words */
                    }
                    fprintf(fp, "\n");  /* newline at end of file */
                    fclose(fp);
                    printf("wrote to %s\n", args[1]);
                }
            }
            continue;  /* skip fork/exec */
        }

        /* --- Phase 3: fork + execvp --- */
        pid_t pid = fork();  /* duplicate this process */

        if (pid < 0) {
            /* fork itself failed (very rare) */
            perror("fork");

        } else if (pid == 0) {
            /* --- child process --- */
            /* execvp searches PATH for args[0], then overlays this process */
            execvp(args[0], args);
            /* if execvp returns, something went wrong */
            perror(args[0]);   /* e.g. "ls: No such file or directory" */
            exit(1);           /* child must exit, never return to the loop */

        } else {
            /* --- parent process --- */
            wait(NULL);  /* block until child exits; NULL = don't need exit status */
        }
    }

    free(line);
    return 0;
}
