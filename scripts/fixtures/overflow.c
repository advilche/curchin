/* Deliberate heap overflow. Not part of CUrchin. */
#include <stdlib.h>

int main(void) {
  volatile int index = 8;
  char *p = malloc(8);
  p[index] = 1;
  free(p);
  return 0;
}
