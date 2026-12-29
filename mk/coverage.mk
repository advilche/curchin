# Clang source-based coverage build in its own directory.
COV_DIR = $(BUILD_DIR)/coverage
COV_CC ?= clang
COV_FLAGS = -fprofile-instr-generate -fcoverage-mapping
# Continuous mode (%c in the profile name) keeps counters from processes that
# end in _exit or a signal. Linux needs an extra compile flag for it.
ifeq ($(shell uname -s),Linux)
COV_CFLAGS_EXTRA = -mllvm -runtime-counter-relocation
endif

.PHONY: coverage coverage-build
coverage:
	python3 scripts/coverage.py --build-dir $(COV_DIR) \
		--report-dir $(BUILD_DIR)/reports/coverage \
		--cc "$(COV_CC)" --flags="$(COV_FLAGS) $(COV_CFLAGS_EXTRA)" --make "$(MAKE)"

coverage-build:
	$(MAKE) CC="$(COV_CC)" BUILD_DIR=$(COV_DIR)/obj TARGET=$(COV_DIR)/root/parser \
		CFLAGS="$(CFLAGS) $(COV_FLAGS) $(COV_CFLAGS_EXTRA)" LDFLAGS="$(COV_FLAGS)" \
		$(COV_DIR)/root/parser $(addprefix $(COV_DIR)/obj/,$(TEST_NAMES))
