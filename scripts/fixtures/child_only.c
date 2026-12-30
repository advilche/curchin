/* A function that only runs in a child that uses _exit. Coverage must see it. */
#include <sys/wait.h>
#include <unistd.h>

__attribute__((noinline)) static int only_in_child(int x) { return x + 1; }

int main(void) {
  if (fork() == 0)
    _exit(only_in_child(-1));
  wait(NULL);
  return 0;
}
