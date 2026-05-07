#include "ghoshell_v2.h"

int is_builtin(char *name) {
  if (!name)
    return 0;

  return (strcmp(name, "cd") == 0 || strcmp(name, "exit") == 0 ||
          strcmp(name, "help") == 0);
}
