#ifndef GHOSHELL_V2_H
#define GHOSHELL_V2_H

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_INPUT 1024
#define MAX_ARGS 64
#define MAX_CMDS 32

typedef struct {
  char **args;
  char *infile;
  char *outfile;
  int append;
} Command;

typedef struct {
  Command *cmds;
  int num_cmds;
} Pipeline;

// parser.c
Pipeline *parse_input(char *input);

// executor.c
void execute_pipeline(Pipeline *p);

// builtins.c
int is_builtin(char *name);

// shell.c
void free_pipeline(Pipeline *p);

#endif

// fcntl.h is a new one, it is needed for open(), when handling redirects like >
// and < free_pipeline lives in shell.c because the main loop owns the
// lifecycle: it creates the pipeline, passes it around and then tears it down
