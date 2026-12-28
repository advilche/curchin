#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "parserhelper.h"

typedef struct ParserObj {
  Token current;
  size_t index;
} ParserObj;

struct ASTNodeObj {
  NodeKind kind;

  union {
    struct {
      long value;
    } int_literal;

    struct {
      ASTNode expression;
    } return_stmt;

    struct {
      const char *name;
      ASTNode body;
    } function;

    struct {
      TokenType operator;
      ASTNode left;
      ASTNode right;
    } binary_op;
  } data;
};

/*** Constructors-Destructors ***/

ASTNode newFunction(const char *name, ASTNode body) {
  ASTNode node = malloc(sizeof(*node));

  if (node == NULL) {
    fprintf(stderr, "Failed to allocate function node\n");
    exit(EXIT_FAILURE);
  }

  node->kind = NODE_FUNCTION;
  node->data.function.name = name;
  node->data.function.body = body;

  return node;
}

ASTNode newReturnStmt(ASTNode expression) {
  ASTNode node = malloc(sizeof(*node));

  if (node == NULL) {
    fprintf(stderr, "Failed to allocate return-stmt node\n");
    exit(EXIT_FAILURE);
  }

  node->kind = NODE_RETURN_STMT;
  node->data.return_stmt.expression = expression;

  return node;
}

ASTNode newIntLiteral(long value) {
  ASTNode node = malloc(sizeof(*node));

  if (node == NULL) {
    fprintf(stderr, "Failed to allocate integer-literal node\n");
    exit(EXIT_FAILURE);
  }

  node->kind = NODE_INT_LITERAL;
  node->data.int_literal.value = value;

  return node;
}

ASTNode newBinOp(TokenType operator, ASTNode left, ASTNode right) {
    ASTNode node = malloc(sizeof(*node));

    if (node == NULL) {
        fprintf(stderr, "Failed to allocate binary-expression node\n");
        exit(EXIT_FAILURE);
    }

    node->kind = NODE_BINARY_OP;
    node->data.binary_op.operator = operator;
    node->data.binary_op.left = left;
    node->data.binary_op.right = right;

    return node;
}

Parser newParser(TokenArray tokens) {
  Parser p = malloc(sizeof(ParserObj));

  p->current = getFront(tokens);
  p->index = 0;

  return p;
}

/*** Access functions ***/
size_t getIndex(Parser p) { return p->index; }
Token getCurrent(Parser p) {
  if (p == NULL)
    exit(EXIT_FAILURE);

  return p->current;
}

/*** Parsing functions ***/

ASTNode parse_program(Parser p) {
  expect(p, TOKEN_INT);
  printf("made it to token_int\n");
  Token function = expect(p, TOKEN_IDENTIFIER);
  printf("made it to token_identifier\n");
  expect(p, TOKEN_LEFT_PAREN);
  printf("made it to token_left_paren\n");
  expect(p, TOKEN_VOID);
  printf("made it to token_void\n");
  expect(p, TOKEN_RIGHT_PAREN);
  printf("made it to token_left_paren\n");
  expect(p, TOKEN_LEFT_CURLY);
  printf("made it to token_left_curly\n");
  ASTNode statement = parse_statement(p);
  printf("made it to token_right_curly\n");

  return newFunction(getTokenName(function), statement);
}

ASTNode parse_statement(Parser p) {
  printf("made it inside statement\n");
  expect(p, TOKEN_RETURN);
  printf("made it to token_return\n");

  ASTNode expression = parse_expression(p);

  printf("made it to semicolon\n");

  return newReturnStmt(expression);
}

ASTNode parse_expression(Parser p) {
  if (getKind(getCurrent(p)) != TOKEN_INTEGER) {
    exit(EXIT_FAILURE);
  }

  Token next = peek(p);
  printf("current is an int\n");

  switch (getKind(next)) {
    case TOKEN_SEMI_COLON:
      printf("semi colon\n");
      Token current = expect(p, TOKEN_INTEGER);
      printf("made it to token_integer\n");
      
      char *textCurrent = copyTokenName(current);
      long valueCurrent = strtol(textCurrent, NULL, 10);
      free(textCurrent);

      return newIntLiteral(valueCurrent);
      break;
    case TOKEN_PLUS:
      printf("next is pluh\n");

      current = expect(p, TOKEN_INTEGER);
      textCurrent = copyTokenName(current);
      valueCurrent = strtol(textCurrent, NULL, 10);

      Token nexter = getNext(next);                       // Token 2
      char *textNexter = copyTokenName(nexter);           // char * "2"
      long valueNexter = strtol(textNexter, NULL, 10);    // long 2
      
      ASTNode left = newIntLiteral(valueCurrent); 
      ASTNode right = newIntLiteral(valueNexter);

      free(textCurrent);
      free(textNexter);

      return newBinOp(TOKEN_PLUS, left, right);
      break;
    case TOKEN_MINUS:
      printf("minus\n");
      return newBinOp(TOKEN_MINUS, left, right);
      break;
    default:
      printf("didn't recognize token kind\n");
      break;
  }

  exit(EXIT_FAILURE);
}

/*** Manipulation procedures ***/
Token peek(Parser p) {
  if (p == NULL)
    exit(EXIT_FAILURE);

  return getNext(p->current);
}

Token advance(Parser p) {
  if (p == NULL)
    exit(EXIT_FAILURE);

  p->current = getNext(p->current);
  p->index += 1;

  return p->current;
}

Token expect(Parser p, TokenType type) {
  if (p == NULL) {
    exit(EXIT_FAILURE);
  }

  Token current = getCurrent(p);

  if (current == NULL || getKind(current) != type) {
    fprintf(stderr, "Unexpected token: expected %s\n", tokenTypeToString(type));
    exit(EXIT_FAILURE);
  }

  advance(p);
  return current;
}

/*** Other Functions ***/

static void printASTIndented(ASTNode node, size_t depth) {
  for (size_t i = 0; i < depth; i++) {
    printf("  ");
  }

  if (node == NULL) {
    printf("(null)\n");
    return;
  }

  switch (node->kind) {
  case NODE_INT_LITERAL:
    printf("Integer: %ld\n", node->data.int_literal.value);
    break;

  case NODE_RETURN_STMT:
    printf("Return\n");
    printASTIndented(node->data.return_stmt.expression, depth + 1);
    break;

  case NODE_FUNCTION:
    printf("Function: %s\n", node->data.function.name);
    printASTIndented(node->data.function.body, depth + 1);
    break;

  case NODE_BINARY_OP:
    printf("Binary: %s\n",
      tokenTypeToString(node->data.binary_op.operator));
    printASTIndented(node->data.binary_op.left, depth + 1);
    printASTIndented(node->data.binary_op.right, depth + 1);
    break;

  default:
    printf("Unknown AST node kind: %d\n", (int)node->kind);
    break;
  }
}

void printAST(ASTNode node) { printASTIndented(node, 0); }