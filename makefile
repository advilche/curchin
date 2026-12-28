CC = gcc

CPPFLAGS = -Iinclude
CFLAGS = -Wall -Wextra -Werror=incompatible-pointer-types -g
DEPFLAGS = -MMD -MP

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build
TEST_DIR = tests/unit

TARGET = parser

SRCS = $(SRC_DIR)/parser.c \
       $(SRC_DIR)/parserhelper.c \
       $(SRC_DIR)/lex.c \
       $(SRC_DIR)/lexhelper.c

HEADERS = $(INC_DIR)/parserhelper.h \
          $(INC_DIR)/lexhelper.h

OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
DEPS = $(OBJS:.o=.d)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

-include $(DEPS)

clean:
	rm -rf $(BUILD_DIR)
	rm -f $(TARGET)

format:
	clang-format -i $(SRCS) $(HEADERS)

.PHONY: all clean format