#include "parserhelper.h"
#include "test_framework.h"

static void parse(const char *source) {
  Parser p = newParser(tokenize((char *)source));
  parse_program(p);
}

static void accepts(const char *name, const char *source) {
  int status = run_isolated(parse, source);
  report(name, WIFEXITED(status) && WEXITSTATUS(status) == 0, status);
}

static void parse_quietly(const char *source) {
  if (freopen("/dev/null", "w", stderr) == NULL)
    _exit(1);
  parse(source);
}

/* A rejection is a clean non-zero exit, not a crash or a hang. */
static void rejects(const char *name, const char *source) {
  int status = run_isolated(parse_quietly, source);
  report(name, WIFEXITED(status) && WEXITSTATUS(status) != 0, status);
}

static void advance_and_peek(void) {
  TokenArray tokens = tokenize("int main");
  Parser p = newParser(tokens);
  CHECK(getIndex(p) == 0 && getCurrent(p) == getFront(tokens));
  CHECK(peek(p) == getBack(tokens));
  CHECK(advance(p) == getBack(tokens));
  CHECK(getIndex(p) == 1);
}

static void expect_returns_consumed_token(void) {
  TokenArray tokens = tokenize("int main");
  Parser p = newParser(tokens);
  CHECK(expect(p, TOKEN_INT) == getFront(tokens));
  CHECK(getCurrent(p) == getBack(tokens));
}

int main(void) {
  RUN(advance_and_peek);
  RUN(expect_returns_consumed_token);

  accepts("return_integer", "int main(void) { return 21; }");
  accepts("return_addition", "int main(void) { return 21 + 2; }");
  accepts("return_subtraction", "int main(void) { return 21 - 2; }");

  rejects("empty_file", "");
  rejects("missing_return_type", "main(void) { return 1; }");
  rejects("missing_name", "int (void) { return 1; }");
  rejects("missing_void", "int main() { return 1; }");
  rejects("missing_open_brace", "int main(void) return 1; }");
  rejects("missing_close_brace", "int main(void) { return 1;");
  rejects("missing_semicolon", "int main(void) { return 1 }");
  rejects("missing_expression", "int main(void) { return ; }");
  rejects("missing_right_operand", "int main(void) { return 1 + ; }");
  rejects("chained_operators", "int main(void) { return 1 + 2 + 3; }");
  rejects("trailing_tokens", "int main(void) { return 1; } int");
  rejects("truncated_input", "int main(void) { return");
  return test_summary();
}
