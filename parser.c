#include "ghoshell_v2.h"
#include <stdio.h>

static Pipeline *create_pipeline(void) {
  Pipeline *p = malloc(sizeof(Pipeline));

  if (!p) {
    perror("malloc");
    exit(1);
  }
  p->cmds = malloc(MAX_CMDS * sizeof(Command));

  if (!p->cmds) {
    perror("malloc");
    exit(1);
  }

  p->num_cmds = 0;
  return p;
}

static void parse_command(char *segment, Command *cmd) {
  cmd->args = malloc(MAX_ARGS * sizeof(char *));

  if (!cmd->args) {
    perror("malloc");
    exit(1);
  }

  cmd->infile = NULL;
  cmd->outfile = NULL;
  cmd->append = 0;

  int i = 0;
  char *token;

  while ((token = strsep(&segment, " \t\n")) != NULL) {
    if (*token == '\0')
      continue;

    if (strcmp(token, "<") == 0) {
      token = strsep(&segment, " \t\n");

      while (token && *token == '\0')
        token = strsep(&segment, " \t\n");
      if (token)
        cmd->infile = token;
    } else if (strcmp(token, ">") == 0) {
      token = strsep(&segment, " \t\n");
      while (token && *token == '\0')
        token = strsep(&segment, " \t\n");
      if (token)
        cmd->outfile = token;
    } else if (strcmp(token, ">>") == 0) {
      token = strsep(&segment, " \t\n");
      while (token && *token == '\0')
        token = strsep(&segment, " \t\n");
      if (token) {
        cmd->outfile = token;
        cmd->append = 1;
      }
    } else {
      if (i < MAX_ARGS - 1) {
        cmd->args[i++] = token;
      }
    }
  }
  cmd->args[i] = NULL;
}

Pipeline *parse_input(char *input) {
  Pipeline *p = create_pipeline();

  char *segment;

  while ((segment = strsep(&input, "|")) != NULL) {
    if (*segment == '\0')
      continue; // skip empty segments

    if (p->num_cmds >= MAX_CMDS) {
      fprintf(stderr, "too many commands in pipeline\n");
      break;
    }
    parse_command(segment, &p->cmds[p->num_cmds]);
    p->num_cmds++;
  }
  return p;
}
