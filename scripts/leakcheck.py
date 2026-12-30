"""Finds every byte the compiler allocates and never frees.

Builds the compiler with tests/leaks/alloc_tracker.h, which counts each malloc
and free itself, so the result does not depend on LeakSanitizer or `leaks`.
Exits non-zero if anything leaks, or if a run could not be measured.
"""
import argparse
import collections
import glob
import json
import os
import platform
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from common import metadata, run  # noqa: E402

TRACKER = "tests/leaks/alloc_tracker"
# Library calls that return memory the caller must free. The tracker does not
# see these unless it wraps them, so the build check rejects direct uses.
ALLOCATORS = {"malloc", "calloc", "realloc", "free", "strdup", "strndup",
              "getline", "getdelim", "asprintf", "vasprintf", "reallocf",
              "reallocarray", "aligned_alloc", "posix_memalign", "realpath",
              "open_memstream"}


def compile_or_exit(command):
    out = run(command)
    if out.returncode != 0:
        sys.exit(f"leakcheck: build failed\n{out.stdout}{out.stderr}")


def build(cc, sources, exe):
    """Builds sources with tracking. Returns allocator calls that escape it."""
    compiler = cc.split()
    tracker = exe + "-tracker.o"
    compile_or_exit(compiler + ["-g", "-c", TRACKER + ".c", "-o", tracker])
    objects = []
    for source in sources:
        obj = f"{exe}-{os.path.basename(source)[:-2]}.o"
        compile_or_exit(compiler + ["-Iinclude", "-g", "-include", TRACKER + ".h",
                                    "-c", source, "-o", obj])
        objects.append(obj)
    compile_or_exit(compiler + objects + [tracker, "-o", exe])

    names = run(["nm", "-u"] + objects)
    if names.returncode != 0:
        sys.exit(f"leakcheck: nm failed\n{names.stderr}")
    # macOS puts an underscore in front of C names.
    prefix = "_" if platform.system() == "Darwin" else ""
    used = {line.split()[-1].split("@")[0].split("$")[0]
            for line in names.stdout.splitlines() if line.split()}
    return sorted(name for name in ALLOCATORS if prefix + name in used)


def build_compiler(cc, exe):
    return build(cc, sorted(glob.glob("src/*.c")), exe)


def measure(exe, args, report):
    """Runs exe once. The result is None if it died without a full report."""
    if os.path.exists(report):
        os.remove(report)
    result = run([exe] + args, env=dict(os.environ, ALLOC_REPORT=report))
    if not os.path.exists(report):
        return result, None
    with open(report) as f:
        text = f.read()
    if not text.endswith("end\n"):
        return result, None

    def pair(word):
        match = re.search(rf"^{word} (\d+) (\d+)$", text, re.M)
        return int(match[1]), int(match[2])

    allocated, freed = pair("allocated"), pair("freed")
    sites = collections.defaultdict(lambda: [0, 0])
    for size, where, func in re.findall(r"^live (\d+) (\S+) (\S+)$", text, re.M):
        site = sites[f"{where} {func}"]
        site[0] += 1
        site[1] += int(size)
    leaked = [sum(s[0] for s in sites.values()), sum(s[1] for s in sites.values())]
    if [a - b for a, b in zip(allocated, freed)] != leaked:
        return result, None  # the books must balance
    return result, {
        "total_allocs": leaked[0], "total_bytes": leaked[1],
        "allocated_allocs": allocated[0], "allocated_bytes": allocated[1],
        "bad_frees": int(re.search(r"^badfrees (\d+)$", text, re.M)[1]),
        "sites": dict(sorted(sites.items(), key=lambda s: -s[1][1])),
    }


def self_test(cc, work):
    """The tracker must get a program with known leaks exactly right."""
    exe = os.path.abspath(os.path.join(work, "known_leaks"))
    build(cc, ["tests/leaks/known_leaks.c"], exe)
    problems = []
    for mode, exit_code, blocks, size, bad in (
            ("", 0, 4, 178, 0), ("exit", 3, 4, 178, 0),
            ("clean", 0, 0, 0, 0), ("double", 0, 0, 0, 1)):
        result, found = measure(exe, [mode] if mode else [], exe + ".report")
        got = found and (result.returncode, found["total_allocs"],
                         found["total_bytes"], found["bad_frees"])
        if got != (exit_code, blocks, size, bad):
            problems.append(f"self-test '{mode or 'leak'}': expected "
                            f"{(exit_code, blocks, size, bad)}, got {got}")
    return problems


def write(path, text):
    with open(path, "w") as f:
        f.write(text)
    return path


def cases(work):
    """(name, arguments, should the compiler accept it)"""
    out = ["-o", os.path.join(work, "program")]
    found = [("representative", ["scripts/representative.c"], True),
             ("representative -o", ["scripts/representative.c"] + out, True),
             ("representative --debug", ["scripts/representative.c", "--debug"],
              True)]
    for count in (100, 1000, 10000):
        source = "int main(void) { return 1" + " + 1" * (count - 1) + "; }\n"
        found.append((f"chain of {count} numbers",
                      [write(os.path.join(work, f"chain_{count}.c"), source)], True))
    found += [("valid " + os.path.basename(p), [p], True)
              for p in sorted(glob.glob("tests/valid/*.c"))]
    found += [("invalid " + os.path.basename(p), [p], False)
              for p in sorted(glob.glob("tests/invalid/*.c"))]
    for name, source in (("bad character", "int main(void) { return 1 @ 2; }\n"),
                         ("unclosed paren", "int main(void) { return (1 + 2; }\n"),
                         ("text after program", "int main(void) { return 1; } 2\n")):
        path = os.path.join(work, name.replace(" ", "_") + ".c")
        found.append(("invalid " + name, [write(path, source)], False))
    big = write(os.path.join(work, "too_large.c"),
                "int main(void) { return 99999999999; }\n")
    found += [("codegen failure", [big] + out, False),
              ("missing file", [os.path.join(work, "no_such_file.c")], False)]
    return found


def main():
    parser = argparse.ArgumentParser()
    for name in ("--build-dir", "--report-dir", "--cc"):
        parser.add_argument(name, required=True)
    args = parser.parse_args()
    for path in (args.build_dir, args.report_dir):
        shutil.rmtree(path, ignore_errors=True)
        os.makedirs(path)
    work = os.path.abspath(args.build_dir)

    problems = self_test(args.cc, work)
    if problems:
        sys.exit("leakcheck: the tracker is broken here\n  " +
                 "\n  ".join(problems))
    print("self-test passed: known leaks were counted exactly\n")

    exe = os.path.join(work, "parser")
    problems += [f"src/ calls {name}, which the tracker does not see"
                 for name in build_compiler(args.cc, exe)]

    rows, leaking = [], 0
    for name, cli, valid in cases(work):
        result, found = measure(exe, cli, os.path.join(work, "report"))
        rows.append({"case": name, "exit": result.returncode, "leaks": found})
        if found is None:
            problems.append(f"{name}: not measured (exit {result.returncode})")
            continue
        if (result.returncode == 0) != valid:
            problems.append(f"{name}: unexpected exit {result.returncode}")
        if found["bad_frees"]:
            problems.append(f"{name}: {found['bad_frees']} bad free(s)")
        leaking += found["total_bytes"] > 0

    info = metadata(args.cc)
    lines = [f"{k}: {v}" for k, v in info.items()]
    lines.append(f"\n{'one compiler run':<34}{'allocated':>10}{'leaked':>10}"
                 f"{'blocks':>9}")
    for row in rows:
        found = row["leaks"]
        lines.append(f"  {row['case']:<32}" + (
            f"{found['allocated_bytes']:>10}{found['total_bytes']:>10}"
            f"{found['total_allocs']:>9}" if found else "  NOT MEASURED"))
    first = rows[0]["leaks"]
    if first and first["sites"]:
        lines.append("\nwhere the representative program's leaks were allocated:")
        lines += [f"  {size:>6} bytes {count:>4} blocks  {site}"
                  for site, (count, size) in first["sites"].items()]
    lines.append(f"\nruns that leak: {leaking} of {len(rows)}")
    lines.append(f"other problems: {len(problems)}")
    lines += ["  " + p for p in problems]
    text = "\n".join(lines) + "\n"
    write(os.path.join(args.report_dir, "summary.txt"), text)
    write(os.path.join(args.report_dir, "summary.json"),
          json.dumps({"metadata": info, "runs": rows, "problems": problems},
                     indent=2))
    print(text)
    print(f"reports: {args.report_dir}")
    sys.exit(1 if leaking or problems else 0)


if __name__ == "__main__":
    main()
