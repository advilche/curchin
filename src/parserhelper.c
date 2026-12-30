#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "parserhelper.h"

typedef struct ParserObj {
  Token current;
  size_t index;
  bool debug;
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

/* Frees a tree. A long chain such as 1 + 1 + 1 ... nests on the left, so the
 * left side is walked with a loop and only right sides use recursion. */
void freeAST(ASTNode node) {
  while (node != NULL) {
    ASTNode next = NULL;

    switch (node->kind) {
    case NODE_FUNCTION:
      /* the name belongs to the token it came from */
      next = node->data.function.body;
      break;

    case NODE_RETURN_STMT:
      next = node->data.return_stmt.expression;
      break;

    case NODE_BINARY_OP:
      freeAST(node->data.binary_op.right);
      next = node->data.binary_op.left;
      break;

    default:
      break;
    }

    free(node);
    node = next;
  }
}

/*** ASTNode Access functions ***/

NodeKind getNodeKind(ASTNode node) {
  assert(node != NULL);
  return node->kind;
}

long getIntValue(ASTNode node) {
  assert(getNodeKind(node) == NODE_INT_LITERAL);
  return node->data.int_literal.value;
}

ASTNode getReturnExpression(ASTNode node) {
  assert(getNodeKind(node) == NODE_RETURN_STMT);
  return node->data.return_stmt.expression;
}

const char *getFunctionName(ASTNode node) {
  assert(getNodeKind(node) == NODE_FUNCTION);
  return node->data.function.name;
}

ASTNode getFunctionBody(ASTNode node) {
  assert(getNodeKind(node) == NODE_FUNCTION);
  return node->data.function.body;
}

TokenType getOperator(ASTNode node) {
  assert(getNodeKind(node) == NODE_BINARY_OP);
  return node->data.binary_op.operator;
}

ASTNode getLeft(ASTNode node) {
  assert(getNodeKind(node) == NODE_BINARY_OP);
  return node->data.binary_op.left;
}

ASTNode getRight(ASTNode node) {
  assert(getNodeKind(node) == NODE_BINARY_OP);
  return node->data.binary_op.right;
}

Parser newParser(TokenArray tokens) {
  Parser p = malloc(sizeof(ParserObj));

  p->current = getFront(tokens);
  p->index = 0;
  p->debug = false;

  return p;
}

/* The tokens belong to the token array, so they are not freed here. */
void freeParser(Parser p) { free(p); }

void setParserDebug(Parser p, bool debug) { p->debug = debug; }

static void trace(Parser p, const char *message) {
  if (p->debug) {
    printf("%s\n", message);
  }
}

/*** Access functions ***/
size_t getIndex(Parser p) { return p->index; }
Token getCurrent(Parser p) {
  if (p == NULL)
    exit(EXIT_FAILURE);

  return p->current;
}

/*** Parsing functions ***/

/* Like expect, for tokens whose text is not needed. */
static bool accept(Parser p, TokenType type, const char *message) {
  if (expect(p, type) == NULL) {
    return false;
  }
  trace(p, message);
  return true;
}

ASTNode parse_program(Parser p) {
  if (!accept(p, TOKEN_INT, "made it to token_int")) {
    return NULL;
  }

  Token function = expect(p, TOKEN_IDENTIFIER);
  if (function == NULL) {
    return NULL;
  }
  trace(p, "made it to token_identifier");

  if (!accept(p, TOKEN_LEFT_PAREN, "made it to token_left_paren") ||
      !accept(p, TOKEN_VOID, "made it to token_void") ||
      !accept(p, TOKEN_RIGHT_PAREN, "made it to token_right_paren") ||
      !accept(p, TOKEN_LEFT_CURLY, "made it to token_left_curly")) {
    return NULL;
  }

  ASTNode statement = parse_statement(p);
  if (statement == NULL) {
    return NULL;
  }

  if (!accept(p, TOKEN_RIGHT_CURLY, "made it to token_right_curly")) {
    freeAST(statement);
    return NULL;
  }

  if (getCurrent(p) != NULL) {
    fprintf(stderr, "Unexpected token after function body\n");
    freeAST(statement);
    return NULL;
  }

  return newFunction(getTokenName(function), statement);
}

ASTNode parse_statement(Parser p) {
  trace(p, "made it inside statement");
  if (!accept(p, TOKEN_RETURN, "made it to token_return")) {
    return NULL;
  }

  ASTNode expression = parse_expression(p);
  if (expression == NULL) {
    return NULL;
  }

  if (!accept(p, TOKEN_SEMI_COLON, "made it to semicolon")) {
    freeAST(expression);
    return NULL;
  }

  return newReturnStmt(expression);
}

static ASTNode parse_int_literal(Parser p) {
  Token token = expect(p, TOKEN_INTEGER);
  if (token == NULL) {
    return NULL;
  }

  long value = strtol(getTokenName(token), NULL, 10);

  return newIntLiteral(value);
}

static bool current_is(Parser p, TokenType type) {
  Token current = getCurrent(p);
  return current != NULL && getKind(current) == type;
}

// factor = integer_literal | "(", expression, ")"
static ASTNode parse_factor(Parser p) {
  if (!current_is(p, TOKEN_LEFT_PAREN)) {
    return parse_int_literal(p);
  }

  advance(p);
  ASTNode inner = parse_expression(p);
  if (inner == NULL) {
    return NULL;
  }

  if (expect(p, TOKEN_RIGHT_PAREN) == NULL) {
    freeAST(inner);
    return NULL;
  }

  // the tree shape records the grouping, so no node is needed for the parens
  return inner;
}

// Joins two operands. If the right one failed to parse, drops the left one too.
static ASTNode join(TokenType op, ASTNode left, ASTNode right) {
  if (right == NULL) {
    freeAST(left);
    return NULL;
  }
  return newBinOp(op, left, right);
}

// term = factor, { ( "*" | "/" ), factor }
static ASTNode parse_term(Parser p) {
  ASTNode term = parse_factor(p);

  while (term != NULL &&
         (current_is(p, TOKEN_STAR) || current_is(p, TOKEN_SLASH))) {
    TokenType op = getKind(getCurrent(p));
    advance(p);
    term = join(op, term, parse_factor(p));
  }

  return term;
}

// expression = term, { ( "+" | "-" ), term }
// Parsing * and / one level below + and - gives them higher precedence.
ASTNode parse_expression(Parser p) {
  ASTNode expression = parse_term(p);

  // wrapping the tree built so far makes + and - left associative
  while (expression != NULL &&
         (current_is(p, TOKEN_PLUS) || current_is(p, TOKEN_MINUS))) {
    TokenType op = getKind(getCurrent(p));
    advance(p);
    expression = join(op, expression, parse_term(p));
  }

  return expression;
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
    return NULL;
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