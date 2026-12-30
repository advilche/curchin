#pragma once

#include <stdio.h>
#include <stdlib.h>

#include "lexhelper.h"

typedef enum {
  NODE_INT_LITERAL,
  NODE_IDENTIFIER,
  NODE_BINARY_OP,
  NODE_IF_STMT,
  NODE_RETURN_STMT,
  NODE_FUNCTION
} NodeKind;

typedef struct ASTNodeObj *ASTNode;
typedef struct ParserObj *Parser;

/*** Constructors-Destructors ***/
Parser newParser(TokenArray tokens);
void freeParser(Parser p);

/* Prints parsing progress to stdout when enabled. Off by default. */
void setParserDebug(Parser p, bool debug);

/*** Access functions ***/
size_t getIndex(Parser p);
Token getCurrent(Parser p);
Token peek(Parser p);
Token advance(Parser p);
/* Consumes and returns the current token if it has the given type. Otherwise
 * prints a message and returns NULL without consuming anything. */
Token expect(Parser p, TokenType type);

/*** Parsing functions ***/
/* Each returns NULL on a syntax error, after printing a message and freeing
 * whatever part of the tree it had built. */

ASTNode parse_program(Parser p);
ASTNode parse_statement(Parser p);
ASTNode parse_expression(Parser p);

/*** ASTNode Constructors-Destructors ***/

ASTNode newIntLiteral(long value);
ASTNode newReturnStmt(ASTNode expression);
ASTNode newFunction(const char *name, ASTNode body);
ASTNode newBinOp(TokenType op, ASTNode left, ASTNode right);
void freeAST(ASTNode node);

/*** ASTNode Access functions ***/
/* Each getter requires a node of the matching kind. */
NodeKind getNodeKind(ASTNode node);
long getIntValue(ASTNode node);
ASTNode getReturnExpression(ASTNode node);
const char *getFunctionName(ASTNode node);
ASTNode getFunctionBody(ASTNode node);
TokenType getOperator(ASTNode node);
ASTNode getLeft(ASTNode node);
ASTNode getRight(ASTNode node);

/**

program         = "int" identifier "(" "void" ")" "{" statement "}" EOF
statement       = "return" expression ";"
expression      = term { ( "+" | "-" ) term }
term            = factor { ( "*" | "/" ) factor }
factor          = integer_literal | "(" expression ")"
integer_literal = [0-9]+

**/

/*** Manipulation procedures ***/

/*** Other Functions ***/
void printAST(ASTNode node);
