/* Leaks a known amount, to prove the tracker finds it. Not part of CUrchin.
 *
 *   ./known_leaks          4 blocks, 178 bytes never freed
 *   ./known_leaks exit     the same, but leaves through exit()
 *   ./known_leaks clean    nothing left
 *   ./known_leaks double   one double free
 */
#include <stdlib.h>
#include <string.h>

static void *still_referenced; /* the kind other leak checkers ignore */

int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "";

  void *freed = malloc(1000);
  free(freed);
  if (strcmp(mode, "double") == 0) {
    free(freed);
  }
  if (strcmp(mode, "clean") == 0 || strcmp(mode, "double") == 0) {
    return 0;
  }

  void *lost = malloc(40);
  lost = calloc(4, 8);
  lost = strdup("hello");
  still_referenced = realloc(malloc(10), 100);

  if (strcmp(mode, "exit") == 0) {
    exit(3);
  }
  return lost == NULL || still_referenced == NULL;
}
