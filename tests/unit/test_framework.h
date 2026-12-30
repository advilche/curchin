/* Minimal test harness. Each test runs in a forked child, so an exit(), crash
 * or infinite loop in the compiler fails that one test instead of the run. */
#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef TEST_TIMEOUT_SECONDS
#define TEST_TIMEOUT_SECONDS 2
#endif

static int tests_run = 0;
static int tests_failed = 0;

/* Exit status of a child whose input was turned down by a NULL return. It is
 * distinct so that a stray exit(1) in the compiler does not count. */
#define REJECTED 42

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "    %s:%d: check failed: %s\n", __FILE__, __LINE__,     \
              #cond);                                                          \
      _exit(1);                                                                \
    }                                                                          \
  } while (0)

/* Runs fn in a child and returns the wait() status. The compiler's debug
 * output is discarded; failure messages go to stderr. */
static int run_isolated(void (*fn)(const char *), const char *arg) {
  fflush(NULL);
  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    exit(1);
  }
  if (pid == 0) {
    if (freopen("/dev/null", "w", stdout) == NULL)
      _exit(1);
    alarm(TEST_TIMEOUT_SECONDS);
    fn(arg);
    fflush(NULL);
    _exit(0);
  }
  int status = 0;
  waitpid(pid, &status, 0);
  return status;
}

static void report(const char *name, int passed, int status) {
  tests_run++;
  if (passed) {
    printf("  PASS  %s\n", name);
    return;
  }
  tests_failed++;
  if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM)
    printf("  FAIL  %s (timed out)\n", name);
  else if (WIFSIGNALED(status))
    printf("  FAIL  %s (crashed: %s)\n", name, strsignal(WTERMSIG(status)));
  else
    printf("  FAIL  %s\n", name);
}

static void call_void(const char *arg) {
  void (*fn)(void);
  memcpy(&fn, arg, sizeof fn);
  fn();
}

__attribute__((unused)) static void run_test(const char *name, void (*fn)(void)) {
  int status = run_isolated(call_void, (const char *)&fn);
  report(name, WIFEXITED(status) && WEXITSTATUS(status) == 0, status);
}

#define RUN(fn) run_test(#fn, fn)

static int test_summary(void) {
  printf("%d/%d passed\n", tests_run - tests_failed, tests_run);
  return tests_failed ? 1 : 0;
}

#endif
