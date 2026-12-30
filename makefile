# ============================================================================
# Compiler configuration
# ============================================================================

CC = gcc

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build
TEST_DIR = tests/unit

CPPFLAGS = -I$(INC_DIR)
CFLAGS = -Wall -Wextra -Werror=incompatible-pointer-types -g
DEPFLAGS = -MMD -MP

# ============================================================================
# Compiler files
# ============================================================================

TARGET = parser

SRCS = $(SRC_DIR)/parser.c \
       $(SRC_DIR)/parserhelper.c \
       $(SRC_DIR)/lex.c \
       $(SRC_DIR)/lexhelper.c \
       $(SRC_DIR)/codegen.c

HEADERS = $(INC_DIR)/parserhelper.h \
          $(INC_DIR)/lexhelper.h \
          $(INC_DIR)/codegen.h

OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

CORE_OBJS = $(filter-out $(BUILD_DIR)/parser.o,$(OBJS))

# ============================================================================
# Test files
# ============================================================================

TEST_NAMES = test_lexer test_parser test_ast test_programs test_codegen

TEST_OBJS = $(addprefix $(BUILD_DIR)/,$(addsuffix .o,$(TEST_NAMES)))
TEST_BINS = $(addprefix $(BUILD_DIR)/,$(TEST_NAMES))

DEPS = $(OBJS:.o=.d) $(TEST_OBJS:.o=.d)

# ============================================================================
# Main build
# ============================================================================

all: $(TARGET)

$(TARGET): $(OBJS)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# ============================================================================
# Unit tests
# ============================================================================

$(TEST_OBJS): $(BUILD_DIR)/%.o: $(TEST_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(TEST_BINS): $(BUILD_DIR)/%: $(BUILD_DIR)/%.o $(CORE_OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

test: $(TARGET) $(TEST_BINS)
	@status=0; \
	for test in $(TEST_BINS); do \
		echo "Running $$test"; \
		./$$test || status=1; \
	done; \
	exit $$status

# ============================================================================
# Dependencies
# ============================================================================

-include $(DEPS)

# ============================================================================
# Utilities
# ============================================================================

clean:
	rm -rf $(BUILD_DIR)
	rm -f $(TARGET)

format:
	clang-format -i $(SRCS) $(HEADERS) $(wildcard $(TEST_DIR)/*.c)

.PHONY: all clean format test

# ============================================================================
# Quality targets (benchmark, memcheck, leakcheck, coverage). Kept last so that `all`
# stays the default goal.
# ============================================================================

include mk/benchmark.mk
include mk/memcheck.mk
include mk/leakcheck.mk
include mk/coverage.mk

.PHONY: help
help:
	@echo "make            build ./parser"
	@echo "make test       build and run the test suites"
	@echo "make benchmark  time the compiler   (SMOKE=1 for a quick run)"
	@echo "make memcheck   sanitizers and leak report"
	@echo "make leakcheck  every byte the compiler never frees"
	@echo "make coverage   line, function and branch coverage"
	@echo "Details: docs/quality.md"
