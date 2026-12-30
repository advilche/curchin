/* Deliberate signed overflow. Not part of CUrchin. */
#include <limits.h>

int main(void) {
  volatile int x = INT_MAX;
  x = x + 1;
  return 0;
}
