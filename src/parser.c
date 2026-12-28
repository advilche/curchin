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

int main(int argc, const char *argv[]) {
  if (argc != 2 && !(argc == 4 && strcmp(argv[2], "-o") == 0)) {
    errx(EXIT_FAILURE, "usage: %s <file.c> [-o <executable>]", argv[0]);
  }

  char *file_content = read_file_to_string(argv[1]);

  if (file_content == NULL) {
    err(EXIT_FAILURE, "File Error: file_content not read");
  }

  TokenArray tokens = tokenize(file_content);
  printTokenArray(stdout, tokens);

  Parser p = newParser(tokens);

  ASTNode ast = parse_program(p);
  printAST(ast);

  if (argc == 4) {
    build_executable(ast, argv[3]);
  }

  if (file_content != NULL) {
    printf("File Content:\n%s\n", file_content);

    free(file_content);
  }

  // free(tokens);
  // free(file_content);

  return 0;
}
