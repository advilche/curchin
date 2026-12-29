#include "lexhelper.h"
#include "test_framework.h"

typedef struct {
  TokenType kind;
  const char *text;
} Expected;

static void check_tokens(const char *source, const Expected *want, size_t n) {
  TokenArray tokens = tokenize((char *)source);
  CHECK(tokens != NULL);
  CHECK(length(tokens) == n);
  Token t = getFront(tokens);
  for (size_t i = 0; i < n; i++, t = getNext(t)) {
    CHECK(t != NULL);
    CHECK(getKind(t) == want[i].kind);
    CHECK(strcmp(getTokenName(t), want[i].text) == 0);
  }
  CHECK(t == NULL);
  freeTokenArray(&tokens);
}

#define LEX(src, ...)                                                          \
  do {                                                                         \
    const Expected want[] = {__VA_ARGS__};                                     \
    check_tokens(src, want, sizeof want / sizeof want[0]);                     \
  } while (0)

static void new_and_free_token(void) {
  Token token = newToken(TOKEN_RETURN, "return", 6);
  CHECK(token != NULL);
  CHECK(getKind(token) == TOKEN_RETURN);
  CHECK(strcmp(getTokenName(token), "return") == 0);
  freeToken(&token);
  CHECK(token == NULL);
}

static void array_append_and_delete(void) {
  TokenArray a = newTokenArray();
  CHECK(length(a) == 0 && getFront(a) == NULL && getBack(a) == NULL);
  Token first = newToken(TOKEN_INT, "int", 3);
  Token second = newToken(TOKEN_VOID, "void", 4);
  appendToken(a, first);
  appendToken(a, second);
  CHECK(length(a) == 2 && getFront(a) == first && getBack(a) == second);
  deleteFront(a);
  CHECK(length(a) == 1 && getFront(a) == second);
  deleteFront(a);
  CHECK(length(a) == 0 && getFront(a) == NULL && getBack(a) == NULL);
  freeTokenArray(&a);
  CHECK(a == NULL);
}

static void array_copy_is_independent(void) {
  TokenArray a = tokenize("return 21;");
  TokenArray b = copyTokenArray(a);
  CHECK(length(b) == 3 && getFront(b) != getFront(a));
  freeTokenArray(&a);
  CHECK(strcmp(getTokenName(getFront(b)), "return") == 0);
  freeTokenArray(&b);
}

static void empty_input(void) {
  TokenArray a = tokenize("");
  CHECK(length(a) == 0);
}

static void whitespace_only(void) {
  TokenArray a = tokenize(" \t\r\n ");
  CHECK(length(a) == 0);
}

static void keywords(void) {
  LEX("int void return", {TOKEN_INT, "int"}, {TOKEN_VOID, "void"},
      {TOKEN_RETURN, "return"});
}

static void keyword_prefixes_are_identifiers(void) {
  LEX("integer voided returns in", {TOKEN_IDENTIFIER, "integer"},
      {TOKEN_IDENTIFIER, "voided"}, {TOKEN_IDENTIFIER, "returns"},
      {TOKEN_IDENTIFIER, "in"});
}

static void integers(void) {
  LEX("0 7 12345", {TOKEN_INTEGER, "0"}, {TOKEN_INTEGER, "7"},
      {TOKEN_INTEGER, "12345"});
}

static void punctuators(void) {
  LEX("(){}[];", {TOKEN_LEFT_PAREN, "("}, {TOKEN_RIGHT_PAREN, ")"},
      {TOKEN_LEFT_CURLY, "{"}, {TOKEN_RIGHT_CURLY, "}"},
      {TOKEN_LEFT_BRACKET, "["}, {TOKEN_RIGHT_BRACKET, "]"},
      {TOKEN_SEMI_COLON, ";"});
}

static void plus_operator(void) {
  LEX("1+2", {TOKEN_INTEGER, "1"}, {TOKEN_PLUS, "+"}, {TOKEN_INTEGER, "2"});
}

static void minus_operator(void) {
  LEX("1-2", {TOKEN_INTEGER, "1"}, {TOKEN_MINUS, "-"}, {TOKEN_INTEGER, "2"});
}

static void star_operator(void) {
  LEX("2*3", {TOKEN_INTEGER, "2"}, {TOKEN_STAR, "*"}, {TOKEN_INTEGER, "3"});
}

static void slash_operator(void) {
  LEX("6/3", {TOKEN_INTEGER, "6"}, {TOKEN_SLASH, "/"}, {TOKEN_INTEGER, "3"});
}

static void minus_has_a_name(void) {
  CHECK(strcmp(tokenTypeToString(TOKEN_MINUS), "minus") == 0);
}

/* Any response is fine here except hanging or crashing. */
static void lex_one(const char *source) { tokenize((char *)source); }

static void check_terminates(const char *name, const char *source) {
  int status = run_isolated(lex_one, source);
  report(name, WIFEXITED(status), status);
}

int main(void) {
  RUN(new_and_free_token);
  RUN(array_append_and_delete);
  RUN(array_copy_is_independent);
  RUN(empty_input);
  RUN(whitespace_only);
  RUN(keywords);
  RUN(keyword_prefixes_are_identifiers);
  RUN(integers);
  RUN(punctuators);
  RUN(plus_operator);
  RUN(minus_operator);
  RUN(minus_has_a_name);
  RUN(star_operator);
  RUN(slash_operator);
  check_terminates("unknown_char_at_terminates", "2 @ 3");
  check_terminates("unknown_char_underscore_terminates", "a_b");
  return test_summary();
}
