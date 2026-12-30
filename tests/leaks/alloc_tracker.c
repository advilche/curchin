#define ALLOC_TRACKER_IMPLEMENTATION
#include "alloc_tracker.h"

#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

/* One record per live block, kept in a hash table keyed by address. */
typedef struct Record {
  void *block;
  size_t size;
  const char *file;
  int line;
  const char *func;
  struct Record *next;
} Record;

#define BUCKETS 65536
static Record *table[BUCKETS];

static size_t allocated_count, allocated_bytes;
static size_t freed_count, freed_bytes;
static size_t bad_frees;
static pid_t owner;

static Record **bucket(void *block) {
  return &table[((uintptr_t)block >> 4) % BUCKETS];
}

static void add(void *block, size_t size, const char *file, int line,
                const char *func) {
  Record *record = malloc(sizeof *record);
  if (record == NULL) {
    fprintf(stderr, "alloc_tracker: out of memory\n");
    abort();
  }
  Record **head = bucket(block);
  *record = (Record){block, size, file, line, func, *head};
  *head = record;
  allocated_count++;
  allocated_bytes += size;
}

/* Returns 0 if the block is not live: never allocated, or already freed. */
static int forget(void *block) {
  for (Record **link = bucket(block); *link != NULL; link = &(*link)->next) {
    Record *record = *link;
    if (record->block == block) {
      *link = record->next;
      freed_count++;
      freed_bytes += record->size;
      free(record);
      return 1;
    }
  }
  return 0;
}

static void bad_free(const char *file, int line) {
  bad_frees++;
  fprintf(stderr, "alloc_tracker: bad free at %s:%d\n", file, line);
}

void *tracked_malloc(size_t size, const char *file, int line,
                     const char *func) {
  void *block = malloc(size);
  if (block != NULL) {
    add(block, size, file, line, func);
  }
  return block;
}

void *tracked_calloc(size_t count, size_t size, const char *file, int line,
                     const char *func) {
  void *block = calloc(count, size);
  if (block != NULL) {
    add(block, count * size, file, line, func);
  }
  return block;
}

void *tracked_realloc(void *old, size_t size, const char *file, int line,
                      const char *func) {
  if (old == NULL) {
    return tracked_malloc(size, file, line, func);
  }
  /* A fresh block every time keeps the bookkeeping simple. */
  size_t old_size = 0;
  int found = 0;
  for (Record *r = *bucket(old); r != NULL; r = r->next) {
    if (r->block == old) {
      old_size = r->size;
      found = 1;
    }
  }
  if (!found) {
    bad_free(file, line);
    return NULL;
  }
  void *block = tracked_malloc(size, file, line, func);
  if (block != NULL) {
    memcpy(block, old, old_size < size ? old_size : size);
    tracked_free(old, file, line);
  }
  return block;
}

char *tracked_strdup(const char *text, const char *file, int line,
                     const char *func) {
  size_t size = strlen(text) + 1;
  char *copy = tracked_malloc(size, file, line, func);
  if (copy != NULL) {
    memcpy(copy, text, size);
  }
  return copy;
}

void tracked_free(void *block, const char *file, int line) {
  if (block == NULL) {
    return;
  }
  if (forget(block)) {
    free(block);
  } else {
    bad_free(file, line); /* report it instead of crashing */
  }
}

/* Runs on return from main and on every exit() call, so error paths count. */
static void write_report(void) {
  const char *path = getenv("ALLOC_REPORT");
  if (path == NULL || getpid() != owner) { /* skip forked children */
    return;
  }
  FILE *out = fopen(path, "w");
  if (out == NULL) {
    perror("alloc_tracker");
    return;
  }
  fprintf(out, "allocated %zu %zu\n", allocated_count, allocated_bytes);
  fprintf(out, "freed %zu %zu\n", freed_count, freed_bytes);
  fprintf(out, "badfrees %zu\n", bad_frees);
  for (size_t i = 0; i < BUCKETS; i++) {
    for (Record *r = table[i]; r != NULL; r = r->next) {
      fprintf(out, "live %zu %s:%d %s\n", r->size, r->file, r->line, r->func);
    }
  }
  fprintf(out, "end\n");
  fclose(out);
}

/* Before main, so a run that allocates nothing still writes a report. */
__attribute__((constructor)) static void start(void) {
  owner = getpid();
  atexit(write_report);
}
