# Quality infrastructure

| Command | What it does | Output |
|---|---|---|
| `make benchmark` | Times each compiler phase and the full build | `build/reports/benchmark/` |
| `make memcheck` | ASan, UBSan and leak report | `build/reports/memcheck/` |
| `make leakcheck` | Every byte the compiler never frees | `build/reports/leakcheck/` |
| `make coverage` | Line, function and branch coverage | `build/reports/coverage/` |

Each target rebuilds into its own directory under `build/`, so no objects are
shared with `make`. `make clean` deletes the reports: copy any you want to keep.

## Prerequisites

- An ARM64 host, `python3`, and `cc`.
- `memcheck`: `clang` with the sanitizer runtime (Ubuntu: `libclang-rt-18-dev`).
  Valgrind is used as a cross-check if installed.
- `coverage`: `clang`, `llvm-profdata` and `llvm-cov` of matching versions.
  On macOS these come from the Xcode command line tools through `xcrun`.

## make benchmark

    make benchmark                                  # 5 warmups, 30 trials
    make benchmark SMOKE=1                          # quick check
    make benchmark STRESS=1                         # adds a 90k-operand case
    make benchmark BENCH_TRIALS=100
    make benchmark BASELINE=path/to/summary.json    # adds a "vs base" column

Workloads are generated from a fixed seed (`benchmarks/workloads.py`).

| Phase | Timed |
|---|---|
| `lex` | `tokenize`, including its allocations |
| `parse` | parser creation and `parse_program` |
| `codegen` | `generate_assembly` into a memory buffer |
| `front_back` | the three above, summed per trial |
| `assemble`, `link` | `cc -c` and `cc` on the generated files, as processes |
| `end_to_end` | `parser file.c -o exe`, including process startup |

- Not timed: corpus generation, reading the source file, cleanup (the compiler
  does none), debug printing.
- One compile per process, because leaks would otherwise accumulate. In-process
  phases therefore include first-use costs of a fresh heap.
- Clock: `CLOCK_MONOTONIC_RAW` in process, Python `perf_counter_ns` outside.
- p95 is nearest rank. Token counts exclude EOF (the lexer emits none).
- Every workload's executable is run and its exit status checked before timing.
- A failure is recorded and makes the command exit non-zero.
- Peak memory use is not measured.

## make memcheck

It fails while any leak or memory error exists, so **it fails today**.

1. Self-test with deliberate defects (`scripts/fixtures/`).
2. All test suites under ASan and UBSan, leak detection off.
3. Direct compiler runs with leak detection on. `scripts/representative.c` is the
   fixed program for before and after comparisons.

Limits:

- LeakSanitizer does not run in children that end with `_exit`, which includes
  every test case. Leaks are measured only on direct compiler runs.
- Rejected inputs report 0 leaks because the compiler calls `exit()` while its
  data is still referenced. That memory is "still reachable", not freed.
- Leaks in the test programs themselves are not measured.
- Apple clang has no LeakSanitizer, so on macOS the leak figures come from the
  `leakcheck` tracker below. Earlier versions used Apple's `leaks`, which
  reported 0 for a compiler that does leak. Ignore those results.

## make leakcheck

The leak test. It behaves the same on macOS and Linux and **fails today**.

It rebuilds the compiler with `tests/leaks/alloc_tracker.h`, which replaces
`malloc`, `calloc`, `realloc`, `strdup` and `free` with counting versions. When
the compiler exits, every block not yet freed is listed with the line that
allocated it.

- Memory still held when an error path calls `exit()` counts as leaked. Other
  tools call that "still reachable" and may not report it.
- Before measuring, it must count `tests/leaks/known_leaks.c` exactly.
- Allocated minus freed must equal the listed blocks, or the run is "not measured".
- It fails if `src/` calls an allocating function the tracker does not wrap.
- Memory allocated inside library calls such as `fopen` is not seen.
- The test programs' own allocations are not measured.

## make coverage

- Counts `src/` and `include/` only. Tests are outside the denominator.
- Continuous mode keeps counts from processes that end with `_exit`; a self-test
  checks this on every run.
- The parser and AST share `parserhelper.c`, so they are reported together.
