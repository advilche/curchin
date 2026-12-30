#pragma once

/*
 * Counts every allocation and every free, so that whatever was never freed can
 * be listed when the program exits. `make leakcheck` adds this header to each
 * compiler source with -include. The normal build never sees it.
 */

/* Declare the real functions before the macros below replace their names. */
#include <stdlib.h>
#include <string.h>

void *tracked_malloc(size_t size, const char *file, int line, const char *func);
void *tracked_calloc(size_t count, size_t size, const char *file, int line,
                     const char *func);
void *tracked_realloc(void *old, size_t size, const char *file, int line,
                      const char *func);
char *tracked_strdup(const char *text, const char *file, int line,
                     const char *func);
void tracked_free(void *block, const char *file, int line);

#ifndef ALLOC_TRACKER_IMPLEMENTATION
#undef strdup
#define malloc(size) tracked_malloc((size), __FILE__, __LINE__, __func__)
#define calloc(count, size) \
  tracked_calloc((count), (size), __FILE__, __LINE__, __func__)
#define realloc(old, size) \
  tracked_realloc((old), (size), __FILE__, __LINE__, __func__)
#define strdup(text) tracked_strdup((text), __FILE__, __LINE__, __func__)
#define free(block) tracked_free((block), __FILE__, __LINE__)
#endif
