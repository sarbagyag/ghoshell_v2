#include "ghoshell_v2.h"
#include <stdio.h>
#include <stdlib.h>

static void print_prompt(void) {
  printf("ghoshell_v2> ");
  fflush(stdout);
}

void free_pipeline(Pipeline *p) {
  for (int i = 0; i < p->num_cmds; i++) {
    free(p->cmds[i].args);
  }
  free(p->cmds);
  free(p);
}

int main(void) {
  char input[MAX_INPUT];

  while (1) {
    print_prompt();

    if (fgets(input, MAX_INPUT, stdin) == NULL) {
      printf("\n");
      break;
    }

    Pipeline *p = parse_input(input);

    if (p == NULL || p->num_cmds == 0) {
      if (p)
        free_pipeline(p);
      continue;
    }

    execute_pipeline(p);
    free_pipeline(p);
  }
}
