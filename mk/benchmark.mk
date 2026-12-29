# Release build in its own directory; never reuses objects from `make`.
BENCH_DIR = $(BUILD_DIR)/benchmark
BENCH_CC ?= cc
BENCH_CFLAGS ?= -O2 -g -Wall -Wextra
BENCH_WARMUPS ?= 5
BENCH_TRIALS ?= 30
CORE_SRCS = $(filter-out $(SRC_DIR)/parser.c,$(SRCS))

.PHONY: benchmark
benchmark:
	rm -rf $(BENCH_DIR)
	mkdir -p $(BENCH_DIR) $(BUILD_DIR)/reports/benchmark
	$(BENCH_CC) $(CPPFLAGS) $(BENCH_CFLAGS) -o $(BENCH_DIR)/parser $(SRCS)
	$(BENCH_CC) $(CPPFLAGS) $(BENCH_CFLAGS) -o $(BENCH_DIR)/bench_phases benchmarks/bench_phases.c $(CORE_SRCS)
	python3 benchmarks/run.py --build-dir $(BENCH_DIR) \
		--report-dir $(BUILD_DIR)/reports/benchmark \
		--cc "$(BENCH_CC)" --cflags="$(BENCH_CFLAGS)" \
		--warmups $(BENCH_WARMUPS) --trials $(BENCH_TRIALS) \
		$(if $(SMOKE),--smoke) $(if $(STRESS),--stress) \
		$(if $(BASELINE),--baseline $(BASELINE))
