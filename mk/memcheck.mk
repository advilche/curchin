# AddressSanitizer + UndefinedBehaviorSanitizer build in its own directory.
MEM_DIR = $(BUILD_DIR)/memcheck
MEM_CC ?= clang
SAN_FLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all

.PHONY: memcheck memcheck-build
memcheck:
	python3 scripts/memcheck.py --build-dir $(MEM_DIR) \
		--report-dir $(BUILD_DIR)/reports/memcheck \
		--cc "$(MEM_CC)" --san-flags="$(SAN_FLAGS)" --make "$(MAKE)"

# Called by scripts/memcheck.py. The parser goes in $(MEM_DIR)/root because the
# tests run it as ./parser from their working directory.
memcheck-build:
	$(MAKE) CC="$(MEM_CC)" BUILD_DIR=$(MEM_DIR)/obj TARGET=$(MEM_DIR)/root/parser \
		CFLAGS="$(CFLAGS) $(SAN_FLAGS)" LDFLAGS="$(SAN_FLAGS)" \
		$(MEM_DIR)/root/parser $(addprefix $(MEM_DIR)/obj/,$(TEST_NAMES))
