# shell-c — Minimal Unix Shell in C

A learning project: building a Unix shell from scratch, step by step.

## Build

```bash
make
```

## Run

```bash
./shell
```

## Phases

| Phase | Feature |
|-------|---------|
| 1 | REPL loop — `getline` |
| 2 | Tokenise input — `strtok` |
| 3 | Launch programs — `fork` + `execvp` |
| 4 | Wait for child — `wait` |
| 5 | Built-in `cd` |
