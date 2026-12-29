#include "parserhelper.h"
#include "test_framework.h"

/* ASTNode is opaque with no accessors, so trees are checked via printAST. */
static void check_printed(ASTNode node, const char *want) {
  char got[1024] = {0};
  FILE *tmp = tmpfile();
  CHECK(tmp != NULL);
  fflush(stdout);
  CHECK(dup2(fileno(tmp), STDOUT_FILENO) >= 0);
  printAST(node);
  fflush(stdout);
  rewind(tmp);
  size_t n = fread(got, 1, sizeof got - 1, tmp);
  got[n] = '\0';
  if (strcmp(got, want) != 0)
    fprintf(stderr, "    expected:\n%s    got:\n%s", want, got);
  CHECK(strcmp(got, want) == 0);
}

static void check_source(const char *source, const char *want) {
  Parser p = newParser(tokenize((char *)source));
  check_printed(parse_program(p), want);
}

static void hand_built_tree(void) {
  check_printed(newFunction("main", newReturnStmt(newIntLiteral(21))),
                "Function: main\n  Return\n    Integer: 21\n");
}

static void integer_return(void) {
  check_source("int main(void) { return 21; }",
               "Function: main\n  Return\n    Integer: 21\n");
}

static void addition(void) {
  check_source("int main(void) { return 21 + 2; }",
               "Function: main\n  Return\n    Binary: plus\n"
               "      Integer: 21\n      Integer: 2\n");
}

static void subtraction(void) {
  check_source("int main(void) { return 21 - 2; }",
               "Function: main\n  Return\n    Binary: minus\n"
               "      Integer: 21\n      Integer: 2\n");
}

static void chain_is_left_associative(void) {
  check_source("int main(void) { return 10 - 5 + 2; }",
               "Function: main\n  Return\n    Binary: plus\n"
               "      Binary: minus\n        Integer: 10\n"
               "        Integer: 5\n      Integer: 2\n");
}

static void star_binds_tighter_than_plus(void) {
  check_source("int main(void) { return 1 + 2 * 3; }",
               "Function: main\n  Return\n    Binary: plus\n"
               "      Integer: 1\n      Binary: star\n"
               "        Integer: 2\n        Integer: 3\n");
}

static void parens_override_precedence(void) {
  check_source("int main(void) { return (1 + 2) * 3; }",
               "Function: main\n  Return\n    Binary: star\n"
               "      Binary: plus\n        Integer: 1\n"
               "        Integer: 2\n      Integer: 3\n");
}

static void star_and_slash_group_left_to_right(void) {
  check_source("int main(void) { return 8 / 4 * 2; }",
               "Function: main\n  Return\n    Binary: star\n"
               "      Binary: slash\n        Integer: 8\n"
               "        Integer: 4\n      Integer: 2\n");
}

int main(void) {
  RUN(hand_built_tree);
  RUN(integer_return);
  RUN(addition);
  RUN(subtraction);
  RUN(chain_is_left_associative);
  RUN(star_binds_tighter_than_plus);
  RUN(parens_override_precedence);
  RUN(star_and_slash_group_left_to_right);
  return test_summary();
}
