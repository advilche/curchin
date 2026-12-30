/* Deliberate defects that prove the tools notice them. Not part of CUrchin. */
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
  if (argc > 1 && argv[1][0] == 'c') { /* leak in a child that uses _exit */
    if (fork() == 0) {
      void *volatile p = malloc(40);
      p = NULL;
      _exit(0);
    }
    wait(NULL);
    return 0;
  }
  void *volatile p = malloc(40);
  p = NULL;
  return 0;
}
