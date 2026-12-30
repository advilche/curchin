#include "parserhelper.h"
#include "test_framework.h"

static void parse(const char *source) {
  Parser p = newParser(tokenize((char *)source));
  ASTNode ast = parse_program(p);
  _exit(ast == NULL ? REJECTED : 0);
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

/* A rejection is a NULL return, not an exit, a crash or a hang. */
static void rejects(const char *name, const char *source) {
  int status = run_isolated(parse_quietly, source);
  report(name, WIFEXITED(status) && WEXITSTATUS(status) == REJECTED, status);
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

static void expect_mismatch_consumes_nothing(void) {
  TokenArray tokens = tokenize("int main");
  Parser p = newParser(tokens);
  CHECK(expect(p, TOKEN_VOID) == NULL);
  CHECK(getCurrent(p) == getFront(tokens) && getIndex(p) == 0);
}

int main(void) {
  RUN(advance_and_peek);
  RUN(expect_returns_consumed_token);
  RUN(expect_mismatch_consumes_nothing);

  accepts("return_integer", "int main(void) { return 21; }");
  accepts("return_addition", "int main(void) { return 21 + 2; }");
  accepts("return_subtraction", "int main(void) { return 21 - 2; }");

  accepts("chained_addition", "int main(void) { return 1 + 2 + 3; }");
  accepts("chained_mixed", "int main(void) { return 10 - 2 + 3 - 4; }");

  accepts("multiplication", "int main(void) { return 6 * 7; }");
  accepts("nested_parens", "int main(void) { return ((1 + 2) * (3)); }");

  rejects("unclosed_paren", "int main(void) { return (1 + 2; }");
  rejects("extra_close_paren", "int main(void) { return 1 + 2); }");
  rejects("empty_parens", "int main(void) { return (); }");
  rejects("missing_factor", "int main(void) { return 2 * ; }");
  rejects("leading_star", "int main(void) { return * 2; }");
  rejects("implicit_multiplication", "int main(void) { return 2 (3); }");
  accepts("division", "int main(void) { return 8 / 2; }");
  accepts("division_by_zero", "int main(void) { return 8 / 0; }");

  rejects("missing_divisor", "int main(void) { return 8 / ; }");
  rejects("double_slash", "int main(void) { return 8 // 2; }");
  rejects("empty_file", "");
  rejects("missing_return_type", "main(void) { return 1; }");
  rejects("missing_name", "int (void) { return 1; }");
  rejects("missing_void", "int main() { return 1; }");
  rejects("missing_open_brace", "int main(void) return 1; }");
  rejects("missing_close_brace", "int main(void) { return 1;");
  rejects("missing_semicolon", "int main(void) { return 1 }");
  rejects("missing_expression", "int main(void) { return ; }");
  rejects("missing_right_operand", "int main(void) { return 1 + ; }");
  rejects("chain_ends_in_operator", "int main(void) { return 1 + 2 - ; }");
  rejects("doubled_operator", "int main(void) { return 1 + + 2; }");
  rejects("missing_operator", "int main(void) { return 1 2; }");
  rejects("trailing_tokens", "int main(void) { return 1; } int");
  rejects("truncated_input", "int main(void) { return");
  return test_summary();
}
