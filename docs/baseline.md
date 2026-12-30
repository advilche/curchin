# Baseline: compiler source at 3744dae

Recorded 2026-12-28, before any leak fix or optimization. The quality tooling was
not yet committed; `src/` and `include/` were unmodified.

**Environment:** Linux 6.18.44 ARM64 virtual machine, Cortex-A78, 2 CPUs.
Ubuntu clang 18.1.3 (memcheck, coverage). `cc` is GCC 13.3.0 (benchmark,
`-O2 -g`). macOS: **not yet measured**.

## Tests

103 of 103 passed, none skipped, both normally and under ASan/UBSan.

## Performance (30 trials after 5 warmups; median / p95 in ms)

| Workload | Bytes | Tokens | Lex | Parse | Codegen | Front+back | End to end |
|---|---|---|---|---|---|---|---|
| flat_small | 100 | 40 | 0.0050 / 0.0055 | 0.0026 / 0.0029 | 0.0082 / 0.0089 | 0.016 / 0.017 | 12.7 / 13.7 |
| flat_medium | 6,970 | 3,028 | 0.250 / 0.264 | 0.102 / 0.114 | 0.262 / 0.280 | 0.62 / 0.64 | 18.2 / 18.8 |
| flat_large | 138,316 | 60,072 | 4.84 / 4.94 | 2.11 / 2.25 | 5.21 / 5.35 | 12.2 / 12.5 | 116.4 / 117.9 |
| nested_small | 157 | 80 | 0.0082 / 0.0087 | 0.0031 / 0.0032 | 0.0089 / 0.0097 | 0.020 / 0.021 | 12.8 / 13.2 |
| nested_medium | 7,428 | 4,232 | 0.333 / 0.349 | 0.097 / 0.107 | 0.206 / 0.224 | 0.64 / 0.66 | 17.8 / 18.7 |
| nested_large | 135,598 | 78,008 | 6.05 / 6.14 | 1.86 / 1.91 | 3.68 / 3.81 | 11.6 / 11.8 | 104.9 / 106.6 |

On the medium and large workloads:

- Lexing: 12.1 to 12.9 million tokens/s.
- Source to assembly: 4.9 to 6.7 million tokens/s, 11.3 to 11.7 MB/s.
- On `flat_large` the compiler's own work is 12 ms of 116 ms. Assembling takes 91 ms.

## Memory (per single compile)

| Input | Direct leaks | Indirect leaks |
|---|---|---|
| `scripts/representative.c` | 80 bytes, 3 allocations | 1,333 bytes, 50 allocations |

Total: **1,413 bytes in 53 allocations**, matched by Valgrind. ASan and UBSan
found no memory errors in the tests or compiler runs.

`make leakcheck` (added 2026-12-29, same compiler source) also counts memory still
held when a rejected program exits, which the figures above miss:

| Input | Never freed |
|---|---|
| `scripts/representative.c` | 1,413 bytes, 53 blocks |
| 1,000-number chain | 164,493 bytes, 6,019 blocks |
| 10,000-number chain | 1,640,493 bytes, 60,019 blocks |
| Rejected: missing brace | 609 bytes, 23 blocks |
| Rejected: unclosed paren | 842 bytes, 32 blocks |

18 of its 19 runs leak. The exception allocates nothing.

**After the fixes:** 0 of 19 runs leak. Accepted programs were fixed first (6 of 19
still leaking), then rejected ones, by returning errors to `main` for cleanup.

## Coverage

| File | Functions | Lines | Branches |
|---|---|---|---|
| codegen.c | 4/4 | 62/83 (74.70%) | 32/46 (69.57%) |
| lex.c | 1/1 | 116/116 (100%) | 47/48 (97.92%) |
| lexhelper.c | 29/32 | 174/241 (72.20%) | 71/100 (71.00%) |
| parser.c (driver) | 3/4 | 60/82 (73.17%) | 29/44 (65.91%) |
| parserhelper.c (parser, AST) | 29/29 | 194/217 (89.40%) | 42/52 (80.77%) |
| **Total** | **66/70 (94.29%)** | **606/739 (82.00%)** | **221/290 (76.21%)** |

Most useful gaps to test:

1. Codegen's error returns for trees it cannot compile.
2. Driver failures: bad arguments, unwritable output path, failing `cc`.
3. Unreadable or missing input file.
4. Allocation-failure branches (low value without fault injection).

## Known defects

- **Stack overflow on long expressions.** With an 8 MB stack, a flat chain of
  150,000 operators compiles and 175,000 crashes with a segmentation fault. The
  likely cause is recursion over the left-deep tree in codegen (not confirmed).
- Tokens, parser and AST are never freed. *Fixed: see Memory above.*
