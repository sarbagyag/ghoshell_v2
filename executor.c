#include "ghoshell_v2.h"
#include <stdio.h>
#include <sys/fcntl.h>
#include <unistd.h>

static void setup_redirects(Command *cmd) {
  if (cmd->infile) {
    int fd = open(cmd->infile, O_RDONLY);
    if (fd < 0) {
      perror(cmd->infile);
      exit(1);
    }
    dup2(fd, STDIN_FILENO);
    close(fd);
  }

  if (cmd->outfile) {
    int flags = O_WRONLY | O_CREAT;
    flags |= cmd->append ? O_APPEND : O_TRUNC;
    int fd = open(cmd->outfile, flags, 0644);
    if (fd < 0) {
      perror(cmd->outfile);
      exit(1);
    }
    dup2(fd, STDOUT_FILENO);
    close(fd);
  }
}

void execute_pipeline(Pipeline *p) {
  if (p->num_cmds == 0)
    return;

  // single command - no pipes needed
  if (p->num_cmds == 1) {
    if (is_builtin(p->cmds[0].args[0])) {
      // builtins not implemented yet
      fprintf(stderr, "builtins not yet implemented\n");
      return;
    }

    pid_t pid = fork();
    if (pid == -1) {
      perror("fork");
      return;
    }

    if (pid == 0) {
      setup_redirects(&p->cmds[0]);
      execvp(p->cmds[0].args[0], p->cmds[0].args);
      perror(p->cmds[0].args[0]);
      exit(1);
    }

    int status;
    waitpid(pid, &status, 0);
    return;
  }

  // multiple commands - need pipes
  int num_pipes = p->num_cmds - 1;
  int pipefds[num_pipes][2];

  for (int i = 0; i < num_pipes; i++) {
    if (pipe(pipefds[i]) < 0) {
      perror("pipe");
      return;
    }
  }

  for (int i = 0; i < p->num_cmds; i++) {
    pid_t pid = fork();
    if (pid == -1) {
      perror("fork");
      continue;
    }

    if (pid == 0) {
      // child process

      // redirect stdin from previous pipe
      if (i > 0) {
        dup2(pipefds[i - 1][0], STDIN_FILENO);
      }

      // redirect stdout to next pipe
      if (i < p->num_cmds - 1) {
        dup2(pipefds[i][1], STDOUT_FILENO);
      }

      // close all pipe fds
      for (int j = 0; j < num_pipes; j++) {
        close(pipefds[j][0]);
        close(pipefds[j][1]);
      }

      setup_redirects(&p->cmds[i]);
      execvp(p->cmds[i].args[0], p->cmds[i].args);
      perror(p->cmds[i].args[0]);
      exit(1);
    }
  }

  // parent closes all pipes
  for (int i = 0; i < num_pipes; i++) {
    close(pipefds[i][0]);
    close(pipefds[i][1]);
  }

  // wait for all children
  for (int i = 0; i < p->num_cmds; i++) {
    wait(NULL);
  }
}
