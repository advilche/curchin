#include <limits.h>

#include "codegen.h"

/* Apple's toolchain prefixes C symbol names with an underscore. */
#ifdef __APPLE__
#define SYMBOL_PREFIX "_"
#else
#define SYMBOL_PREFIX ""
#endif

/* Loads an integer literal into the 32-bit register w<reg>. */
static int emit_literal(ASTNode node, int reg, FILE *out) {
  if (node == NULL || getNodeKind(node) != NODE_INT_LITERAL) {
    fprintf(stderr, "codegen: expected an integer literal\n");
    return -1;
  }

  long value = getIntValue(node);
  if (value < 0 || value > INT_MAX) {
    fprintf(stderr, "codegen: integer literal is too large for int\n");
    return -1;
  }

  /* One instruction holds 16 bits, so larger values take two. */
  fprintf(out, "    movz w%d, #%ld\n", reg, value & 0xFFFF);
  if (value > 0xFFFF) {
    fprintf(out, "    movk w%d, #%ld, lsl #16\n", reg, value >> 16);
  }

  return 0;
}

/* Leaves the value of the expression in w0. */
static int emit_expression(ASTNode node, FILE *out) {
  if (node == NULL) {
    fprintf(stderr, "codegen: missing expression\n");
    return -1;
  }

  if (getNodeKind(node) != NODE_BINARY_OP) {
    return emit_literal(node, 0, out);
  }

  const char *instruction;
  switch (getOperator(node)) {
  case TOKEN_PLUS:
    instruction = "add";
    break;
  case TOKEN_MINUS:
    instruction = "sub";
    break;
  case TOKEN_STAR:
    instruction = "mul";
    break;
  case TOKEN_SLASH:
    /* No zero check: on AArch64 sdiv does not trap, and x / 0 gives 0. */
    instruction = "sdiv";
    break;
  default:
    fprintf(stderr, "codegen: unsupported binary operator\n");
    return -1;
  }

  if (emit_expression(getLeft(node), out) != 0) {
    return -1;
  }

  /* Get the right operand into w1 without losing the left one in w0. */
  ASTNode right = getRight(node);
  if (right != NULL && getNodeKind(right) == NODE_BINARY_OP) {
    /* sp must stay 16-byte aligned on AArch64 */
    fprintf(out, "    str w0, [sp, #-16]!\n");
    if (emit_expression(right, out) != 0) {
      return -1;
    }
    fprintf(out, "    mov w1, w0\n");
    fprintf(out, "    ldr w0, [sp], #16\n");
  } else if (emit_literal(right, 1, out) != 0) {
    return -1;
  }

  fprintf(out, "    %s w0, w0, w1\n", instruction);
  return 0;
}

static int emit_statement(ASTNode node, FILE *out) {
  if (node == NULL || getNodeKind(node) != NODE_RETURN_STMT) {
    fprintf(stderr, "codegen: expected a return statement\n");
    return -1;
  }

  /* The AArch64 calling convention returns an int in w0. */
  if (emit_expression(getReturnExpression(node), out) != 0) {
    return -1;
  }

  fprintf(out, "    ret\n");
  return 0;
}

int generate_assembly(ASTNode program, FILE *out) {
  if (program == NULL || out == NULL ||
      getNodeKind(program) != NODE_FUNCTION) {
    fprintf(stderr, "codegen: expected a function\n");
    return -1;
  }

  const char *name = getFunctionName(program);

  fprintf(out, "    .text\n");
  fprintf(out, "    .globl %s%s\n", SYMBOL_PREFIX, name);
  fprintf(out, "    .p2align 2\n");
  fprintf(out, "%s%s:\n", SYMBOL_PREFIX, name);

  return emit_statement(getFunctionBody(program), out);
}
