/* End-to-end: every .c file in tests/valid must parse and every one in
 * tests/invalid must be rejected. Drop in a new file to add a case. */
#include <dirent.h>

#include "parserhelper.h"
#include "test_framework.h"

static void compile(const char *path) {
  char *source = read_file_to_string(path);
  CHECK(source != NULL);
  Parser p = newParser(tokenize(source));
  ASTNode ast = parse_program(p);
  _exit(ast == NULL ? REJECTED : 0);
}

static void run_directory(const char *dir, int should_pass) {
  struct dirent **entries;
  int n = scandir(dir, &entries, NULL, alphasort);
  if (n < 0) {
    perror(dir);
    exit(1);
  }
  for (int i = 0; i < n; i++) {
    const char *file = entries[i]->d_name;
    size_t len = strlen(file);
    if (len > 2 && strcmp(file + len - 2, ".c") == 0) {
      char path[512];
      snprintf(path, sizeof path, "%s/%s", dir, file);
      int status = run_isolated(compile, path);
      int want = should_pass ? 0 : REJECTED;
      int passed = WIFEXITED(status) && WEXITSTATUS(status) == want;
      report(path, passed, status);
    }
    free(entries[i]);
  }
  free(entries);
}

int main(void) {
  run_directory("tests/valid", 1);
  run_directory("tests/invalid", 0);
  return test_summary();
}
