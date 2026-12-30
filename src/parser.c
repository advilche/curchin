#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

#include "codegen.h"
#include "lexhelper.h"
#include "parserhelper.h"

/* Runs the system compiler driver, which calls the assembler or linker.
 * No shell is involved, so file names are passed through untouched.
 * Returns 0 on success, or -1 after printing a message. */
static int run_tool(char *const args[]) {
  pid_t pid = fork();
  if (pid < 0) {
    warn("fork");
    return -1;
  }
  if (pid == 0) {
    execvp(args[0], args);
    warn("could not run %s", args[0]);
    _exit(127); /* the child must not run the parent's cleanup */
  }

  int status;
  if (waitpid(pid, &status, 0) < 0) {
    warn("waitpid");
    return -1;
  }
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    warnx("%s failed", args[0]);
    return -1;
  }
  return 0;
}

/* AST -> <output>.s -> <output>.o -> <output>
 * Returns 0 on success, or -1 after printing a message. */
static int build_executable(ASTNode ast, const char *output) {
  char asm_path[4096];
  char object_path[4096];
  int n = snprintf(asm_path, sizeof asm_path, "%s.s", output);
  if (n < 0 || (size_t)n >= sizeof asm_path) {
    warnx("output path is too long");
    return -1;
  }
  snprintf(object_path, sizeof object_path, "%s.o", output);

  FILE *out = fopen(asm_path, "w");
  if (out == NULL) {
    warn("%s", asm_path);
    return -1;
  }
  int result = generate_assembly(ast, out);
  if (fclose(out) != 0 || result != 0) {
    remove(asm_path);
    warnx("code generation failed");
    return -1;
  }

  char *assemble[] = {"cc", "-c", asm_path, "-o", object_path, NULL};
  if (run_tool(assemble) != 0) {
    return -1;
  }

  char *link[] = {"cc", object_path, "-o", (char *)output, NULL};
  return run_tool(link);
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

  /* Any step can fail. Each one prints its own message, and every path ends at
   * cleanup, where freeing something never created does nothing. */
  int status = EXIT_FAILURE;
  Parser p = NULL;
  ASTNode ast = NULL;

  TokenArray tokens = tokenize(file_content);
  if (tokens == NULL) {
    goto cleanup;
  }
  if (debug) {
    printTokenArray(stdout, tokens);
  }

  p = newParser(tokens);
  setParserDebug(p, debug);

  ast = parse_program(p);
  if (ast == NULL) {
    goto cleanup;
  }
  if (debug) {
    printAST(ast);
    printf("File Content:\n%s\n", file_content);
    fflush(stdout); /* so the fork in run_tool does not repeat the output */
  }

  if (output != NULL && build_executable(ast, output) != 0) {
    goto cleanup;
  }

  status = EXIT_SUCCESS;

cleanup:
  /* the tree borrows its function name from a token, so tokens go after it */
  freeAST(ast);
  freeParser(p);
  freeTokenArray(&tokens);
  free(file_content);

  return status;
}
