/*
 * Times one lex -> parse -> codegen pass over a file and prints one line:
 *   lex_ns parse_ns codegen_ns tokens asm_bytes
 *
 * One pass per process, because the compiler does not free its tokens or AST
 * yet: repeating inside one process would let leaks pile up and skew samples.
 */
#include <time.h>

#include "codegen.h"

static long long now_ns(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC_RAW, &t);
  return (long long)t.tv_sec * 1000000000LL + t.tv_nsec;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: %s <file.c>\n", argv[0]);
    return 2;
  }
  char *source = read_file_to_string(argv[1]); /* not timed */
  if (source == NULL)
    return 1;

  /* Assembly goes to memory, so no disk I/O is timed. */
  char *assembly = NULL;
  size_t assembly_size = 0;
  FILE *out = open_memstream(&assembly, &assembly_size);
  if (out == NULL)
    return 1;

  long long t0 = now_ns();
  TokenArray tokens = tokenize(source);
  long long t1 = now_ns();
  ASTNode ast = parse_program(newParser(tokens));
  long long t2 = now_ns();
  int result = generate_assembly(ast, out);
  fflush(out);
  long long t3 = now_ns();

  if (result != 0)
    return 1;

  printf("%lld %lld %lld %zu %zu\n", t1 - t0, t2 - t1, t3 - t2, length(tokens),
         assembly_size);
  return 0;
}
