#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

#include "codegen.h"
#include "lexhelper.h"
#include "parserhelper.h"

/* Runs the system compiler driver, which calls the assembler or linker.
 * No shell is involved, so file names are passed through untouched. */
static void run_tool(char *const args[]) {
  pid_t pid = fork();
  if (pid < 0) {
    err(EXIT_FAILURE, "fork");
  }
  if (pid == 0) {
    execvp(args[0], args);
    err(EXIT_FAILURE, "could not run %s", args[0]);
  }

  int status;
  if (waitpid(pid, &status, 0) < 0) {
    err(EXIT_FAILURE, "waitpid");
  }
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    errx(EXIT_FAILURE, "%s failed", args[0]);
  }
}

/* AST -> <output>.s -> <output>.o -> <output> */
static void build_executable(ASTNode ast, const char *output) {
  char asm_path[4096];
  char object_path[4096];
  int n = snprintf(asm_path, sizeof asm_path, "%s.s", output);
  if (n < 0 || (size_t)n >= sizeof asm_path) {
    errx(EXIT_FAILURE, "output path is too long");
  }
  snprintf(object_path, sizeof object_path, "%s.o", output);

  FILE *out = fopen(asm_path, "w");
  if (out == NULL) {
    err(EXIT_FAILURE, "%s", asm_path);
  }
  int result = generate_assembly(ast, out);
  if (fclose(out) != 0 || result != 0) {
    remove(asm_path);
    errx(EXIT_FAILURE, "code generation failed");
  }

  char *assemble[] = {"cc", "-c", asm_path, "-o", object_path, NULL};
  run_tool(assemble);

  char *link[] = {"cc", object_path, "-o", (char *)output, NULL};
  run_tool(link);
}

static void usage(const char *program) {
  errx(EXIT_FAILURE, "usage: %s [--debug] <file.c> [-o <executable>]", program);
}

int main(int argc, const char *argv[]) {
  const char *input = NULL;
  const char *output = NULL;
  bool debug = false;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--debug") == 0) {
      debug = true;
    } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc && output == NULL) {
      output = argv[++i];
    } else if (argv[i][0] != '-' && input == NULL) {
      input = argv[i];
    } else {
      usage(argv[0]);
    }
  }

  if (input == NULL) {
    usage(argv[0]);
  }

  char *file_content = read_file_to_string(input);

  if (file_content == NULL) {
    err(EXIT_FAILURE, "File Error: file_content not read");
  }

  TokenArray tokens = tokenize(file_content);
  if (debug) {
    printTokenArray(stdout, tokens);
  }

  Parser p = newParser(tokens);
  setParserDebug(p, debug);

  ASTNode ast = parse_program(p);
  if (debug) {
    printAST(ast);
    printf("File Content:\n%s\n", file_content);
    fflush(stdout); /* so the fork in run_tool does not repeat the output */
  }

  if (output != NULL) {
    build_executable(ast, output);
  }

  /* the tree borrows its function name from a token, so tokens go after it */
  freeAST(ast);
  freeParser(p);
  freeTokenArray(&tokens);
  free(file_content);

  return 0;
}
