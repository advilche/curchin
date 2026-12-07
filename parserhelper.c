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
      Token name;
      ASTNode body;
    } function;
  } data;
};

/*** Constructors-Destructors ***/

ASTNode newFunction(Token name, ASTNode body){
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

ASTNode parse_program(Parser p){
  expect(p, TOKEN_INT); 
  Token function = expect(p, TOKEN_IDENTIFIER); 
  expect(p, TOKEN_LEFT_PAREN);
  expect(p, TOKEN_VOID);
  expect(p, TOKEN_RIGHT_PAREN);
  expect(p, TOKEN_LEFT_CURLY);
  ASTNode statement = parse_statement(p);
  expect(p, TOKEN_RIGHT_CURLY);

  return newFunction(getTokenName(function), statement);
}

ASTNode parse_statement(Parser p){
  expect(p, TOKEN_RETURN);

  ASTNode expression = parse_expression(p);

  expect(p, TOKEN_SEMI_COLON);

  return newReturnStmt(expression);
}

ASTNode parse_expression(Parser p){
  Token current = expect(p, TOKEN_INTEGER);

  char *text = copyTokenName(current);
  long value = strtol(text, NULL, 10);
  free(text);

  return newIntLiteral(value);
}

/*** Manipulation procedures ***/
Token peek(Parser p) {
  if (p == NULL) exit(EXIT_FAILURE);

  return nextToken(p->current);
}

Token advance(Parser p) {
  if (p == NULL) exit(EXIT_FAILURE);

  p->current = nextToken(p->current);
  p->index += 1;

  return p->current;
}

Token expect(Parser p, TokenType type) {
  if (p == NULL) {
      exit(EXIT_FAILURE);
  }

  Token current = getCurrent(p);

  if (current == NULL || getKind(current) != type) {
      fprintf(stderr, "Unexpected token: expected %s\n",
              tokenTypeToString(type));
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

    case NODE_FUNCTION: {
        /* Assumes function.name is a Token. */
        char *name = copyTokenName(node->data.function.name);
        printf("Function: %s\n", name);
        free(name);

        printASTIndented(node->data.function.body, depth + 1);
        break;
    }

    default:
        printf("Unknown AST node kind: %d\n", (int)node->kind);
        break;
    }
}

void printAST(ASTNode node) {
    printASTIndented(node, 0);
}