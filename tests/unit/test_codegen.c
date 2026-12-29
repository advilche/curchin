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

EXIT_TEST(chained_add, "1 + 2 + 3 + 4", 10)
EXIT_TEST(chained_subtract_is_left_associative, "10 - 5 - 2", 3)
EXIT_TEST(chained_mixed, "10 - 2 + 3 - 4", 7)
EXIT_TEST(chain_dips_below_zero, "2 - 5 + 10", 7)

EXIT_TEST(multiply, "6 * 7", 42)
EXIT_TEST(multiply_before_add, "2 + 3 * 4", 14)
EXIT_TEST(parens_first, "(2 + 3) * 4", 20)
EXIT_TEST(parens_on_the_right, "10 - (5 - 2)", 7)
EXIT_TEST(both_sides_nested, "(1 + 2) * (3 + 4)", 21)
EXIT_TEST(deeply_nested, "2 * (3 + 4 * (5 - 1)) - 1", 37)

EXIT_TEST(divide, "42 / 6", 7)
EXIT_TEST(divide_truncates, "7 / 2", 3)
EXIT_TEST(negative_truncates_toward_zero, "(0 - 7) / 2", 253) /* -3 */
EXIT_TEST(divide_is_left_associative, "100 / 10 / 5", 2)
EXIT_TEST(divide_before_add, "1 + 8 / 4", 3)
EXIT_TEST(divide_by_zero_is_zero, "42 / 0", 0)
EXIT_TEST(divide_by_zero_keeps_going, "42 / (3 - 3) + 5", 5)
EXIT_TEST(zero_by_zero, "0 / 0", 0)
/* INT_MIN / -1 overflows; sdiv wraps to INT_MIN, so compare its top byte */
EXIT_TEST(int_min_by_minus_one,
          "(0 - 2147483647 - 1) / (0 - 1) / 16777216 + 200", 72)

static void long_chain(void) {
  char expression[200] = "0";
  for (int i = 0; i < 40; i++)
    strcat(expression, " + 1");
  check_exit(expression, 40);
}

/* Code generation from a hand-built tree: 10 - (5 - 2). */
static void right_nested_tree_runs(void) {
  ASTNode inner =
      newBinOp(TOKEN_MINUS, newIntLiteral(5), newIntLiteral(2));
  ASTNode program = newFunction(
      "main",
      newReturnStmt(newBinOp(TOKEN_MINUS, newIntLiteral(10), inner)));

  char asm_path[256];
  char exe[256];
  snprintf(asm_path, sizeof asm_path, "%s/out.s", work_dir);
  snprintf(exe, sizeof exe, "%s/out", work_dir);

  FILE *out = fopen(asm_path, "w");
  CHECK(out != NULL);
  CHECK(generate_assembly(program, out) == 0);
  CHECK(fclose(out) == 0);

  char *build[] = {"/usr/bin/cc", asm_path, "-o", exe, NULL};
  CHECK(run_program(build) == 0);
  char *run[] = {exe, NULL};
  CHECK(run_program(run) == 7);
}

/* Without --debug a successful compile prints nothing. */
static void check_output(char *flag, int want_output) {
  char path[256];
  char captured[256];
  snprintf(path, sizeof path, "%s/in.c", work_dir);
  snprintf(captured, sizeof captured, "%s/stdout", work_dir);

  FILE *f = fopen(path, "w");
  CHECK(f != NULL);
  fputs("int main(void) { return 1 + 2; }", f);
  CHECK(fclose(f) == 0);

  CHECK(freopen(captured, "w", stdout) != NULL);
  char *args[] = {"./parser", path, flag, NULL};
  CHECK(run_program(args) == 0);

  f = fopen(captured, "r");
  CHECK(f != NULL);
  CHECK((fgetc(f) != EOF) == want_output);
  fclose(f);
}

static void quiet_by_default(void) { check_output(NULL, 0); }
static void debug_flag_prints(void) { check_output("--debug", 1); }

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
  const char *files[] = {"in.c", "out", "out.s", "out.o", "stdout"};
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
  RUN(chained_add);
  RUN(chained_subtract_is_left_associative);
  RUN(chained_mixed);
  RUN(chain_dips_below_zero);
  RUN(long_chain);
  RUN(divide);
  RUN(divide_truncates);
  RUN(negative_truncates_toward_zero);
  RUN(divide_is_left_associative);
  RUN(divide_before_add);
  RUN(divide_by_zero_is_zero);
  RUN(divide_by_zero_keeps_going);
  RUN(zero_by_zero);
  RUN(int_min_by_minus_one);
  RUN(multiply);
  RUN(multiply_before_add);
  RUN(parens_first);
  RUN(parens_on_the_right);
  RUN(both_sides_nested);
  RUN(deeply_nested);
  RUN(right_nested_tree_runs);
  RUN(quiet_by_default);
  RUN(debug_flag_prints);
  RUN(literal_too_large_is_rejected);
  RUN(syntax_error_makes_no_executable);
  remove_work_dir();
#else
  printf("  SKIP  executable tests (not an ARM64 host)\n");
#endif

  return test_summary();
}
