# Counts every malloc and free in the compiler. Works the same on macOS and Linux.
LEAK_CC ?= cc

.PHONY: leakcheck
leakcheck:
	python3 scripts/leakcheck.py --build-dir $(BUILD_DIR)/leakcheck \
		--report-dir $(BUILD_DIR)/reports/leakcheck --cc "$(LEAK_CC)"
