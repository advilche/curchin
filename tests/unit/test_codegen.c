/* Code generation tests. Most compile a program with ./parser, run the result
 * and check its exit status, so they need an ARM64 machine. */
#define TEST_TIMEOUT_SECONDS 30 /* linking and first launch can be slow */

#include <fcntl.h>

#include "codegen.h"
#include "test_framework.h"

static char work_dir[] = "/tmp/curchin-test-XXXXXX";

/* Runs a program to completion and returns its exit status, or -1. */
static int run_program(char *const args[]) {
  fflush(NULL);
  pid_t pid = fork();
  CHECK(pid >= 0);
  if (pid == 0) {
    execv(args[0], args);
    _exit(127);
  }
  int status = 0;
  CHECK(waitpid(pid, &status, 0) == pid);
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* Compiles source to <work_dir>/out and returns the compiler's exit status. */
static int compile(const char *source, char *exe, size_t size) {
  char path[256];
  snprintf(path, sizeof path, "%s/in.c", work_dir);
  snprintf(exe, size, "%s/out", work_dir);
  unlink(exe);

  FILE *f = fopen(path, "w");
  CHECK(f != NULL);
  fputs(source, f);
  CHECK(fclose(f) == 0);

  char *args[] = {"./parser", path, "-o", exe, NULL};
  return run_program(args);
}

static void check_exit(const char *expression, int want) {
  char source[256];
  char exe[256];
  snprintf(source, sizeof source, "int main(void) { return %s; }", expression);
  CHECK(compile(source, exe, sizeof exe) == 0);

  char *args[] = {exe, NULL};
  int got = run_program(args);
  if (got != want)
    fprintf(stderr, "    return %s: expected %d, got %d\n", expression, want,
            got);
  CHECK(got == want);
}

#define EXIT_TEST(name, expression, want)                                      \
  static void name(void) { check_exit(expression, want); }

EXIT_TEST(return_21, "21", 21)
EXIT_TEST(return_zero, "0", 0)
EXIT_TEST(return_255, "255", 255)
EXIT_TEST(status_keeps_low_8_bits, "256", 0)
EXIT_TEST(literal_wider_than_16_bits, "65537", 1)
EXIT_TEST(largest_int, "2147483647", 255)
EXIT_TEST(add, "21 + 2", 23)
EXIT_TEST(add_zero, "21 + 0", 21)
EXIT_TEST(add_wide_literals, "65536 + 65543", 7)
EXIT_TEST(subtract, "21 - 2", 19)
EXIT_TEST(subtract_to_zero, "21 - 21", 0)
EXIT_TEST(subtract_below_zero, "2 - 5", 253)

static void literal_too_large_is_rejected(void) {
  char exe[256];
  CHECK(compile("int main(void) { return 2147483648; }", exe, sizeof exe) != 0);
  CHECK(access(exe, F_OK) != 0);
}

static void syntax_error_makes_no_executable(void) {
  char exe[256];
  CHECK(compile("int main(void) { return 21 }", exe, sizeof exe) != 0);
  CHECK(access(exe, F_OK) != 0);
}

/* Checks the assembly text itself, so it runs on any architecture. */
static void emits_return_sequence(void) {
  ASTNode program =
      newFunction("main", newReturnStmt(newBinOp(TOKEN_MINUS, newIntLiteral(21),
                                                 newIntLiteral(2))));
  FILE *out = tmpfile();
  CHECK(out != NULL);
  CHECK(generate_assembly(program, out) == 0);
  rewind(out);

  char text[1024] = {0};
  CHECK(fread(text, 1, sizeof text - 1, out) > 0);
  CHECK(strstr(text, "main:\n    movz w0, #21\n    movz w1, #2\n"
                     "    sub w0, w0, w1\n    ret\n") != NULL);
}

static void remove_work_dir(void) {
  const char *files[] = {"in.c", "out", "out.s", "out.o"};
  for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
    char path[256];
    snprintf(path, sizeof path, "%s/%s", work_dir, files[i]);
    unlink(path);
  }
  rmdir(work_dir);
}

int main(void) {
  RUN(emits_return_sequence);

#ifdef __aarch64__
  if (mkdtemp(work_dir) == NULL) {
    perror("mkdtemp");
    return 1;
  }
  RUN(return_21);
  RUN(return_zero);
  RUN(return_255);
  RUN(status_keeps_low_8_bits);
  RUN(literal_wider_than_16_bits);
  RUN(largest_int);
  RUN(add);
  RUN(add_zero);
  RUN(add_wide_literals);
  RUN(subtract);
  RUN(subtract_to_zero);
  RUN(subtract_below_zero);
  RUN(literal_too_large_is_rejected);
  RUN(syntax_error_makes_no_executable);
  remove_work_dir();
#else
  printf("  SKIP  executable tests (not an ARM64 host)\n");
#endif

  return test_summary();
}
