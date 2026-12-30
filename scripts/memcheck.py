"""Memory error and leak check.

1. Self-test: the tools must catch deliberate defects.
2. Test suites under ASan/UBSan, leak detection off (memory errors only).
3. Direct compiler runs with leak detection on.
Exits non-zero on any memory error, leak, test failure or missing tool.
"""
import argparse
import glob
import json
import os
import platform
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
import leakcheck  # noqa: E402
from common import first_line, metadata, run, sandbox, suite_counts  # noqa: E402

ERROR = re.compile(r"ERROR: AddressSanitizer: ([\w-]+)|runtime error: (.+)")
LEAK = re.compile(r"(Direct|Indirect) leak of (\d+) byte\(s\) in (\d+) object")


def sanitizer_env(log_prefix, leaks):
    env = dict(os.environ)
    env["ASAN_OPTIONS"] = (f"detect_leaks={int(leaks)}:exitcode=99:"
                           f"log_path={log_prefix}")
    env["UBSAN_OPTIONS"] = (f"halt_on_error=1:exitcode=99:print_stacktrace=1:"
                            f"log_path={log_prefix}")
    return env


def read_logs(prefix):
    text = ""
    for path in sorted(glob.glob(prefix + ".*")):
        with open(path, errors="replace") as f:
            text += f.read()
    return text


def error_classes(text):
    return sorted({a or b.strip() for a, b in ERROR.findall(text)})


def leak_totals(text):
    totals = {"direct_bytes": 0, "direct_allocs": 0,
              "indirect_bytes": 0, "indirect_allocs": 0}
    for kind, size, count in LEAK.findall(text):
        totals[kind.lower() + "_bytes"] += int(size)
        totals[kind.lower() + "_allocs"] += int(count)
    return totals


def run_logged(args, logs, name, leaks, cwd=None):
    prefix = os.path.abspath(os.path.join(logs, name))
    result = run(args, env=sanitizer_env(prefix, leaks), cwd=cwd, timeout=600)
    report = read_logs(prefix)
    with open(prefix + ".out", "w") as f:
        f.write(f"$ {' '.join(args)}\nexit: {result.returncode}\n"
                f"{result.stdout}{result.stderr}")
    return result, report + result.stderr


def self_test(cc, flags, work, logs):
    """Returns (leak detection supported, list of problems)."""
    problems = []

    def compile_fixture(name):
        exe = os.path.abspath(os.path.join(work, name))
        out = run(cc.split() + flags.split() +
                  ["-g", f"scripts/fixtures/{name}.c", "-o", exe])
        if out.returncode != 0:
            sys.exit(f"memcheck: cannot build with sanitizers:\n{out.stderr}")
        return exe

    for name, expected in (("overflow", "heap-buffer-overflow"),
                           ("undefined", "signed integer overflow")):
        _, report = run_logged([compile_fixture(name)], logs,
                               "selftest-" + name, False)
        if expected not in report:
            problems.append(f"self-test: did not detect {expected}")

    leak = compile_fixture("leak")
    result, report = run_logged([leak], logs, "selftest-leak", True)
    supported = leak_totals(report)["direct_bytes"] == 40
    if supported:
        _, child = run_logged([leak, "child"], logs, "selftest-leak-child", True)
        note = ("seen" if leak_totals(child)["direct_bytes"] else
                "not seen: leaks are only measured on direct compiler runs")
        print(f"self-test: leak in an _exit child is {note}")
    return supported, problems


def valgrind_totals(exe, args, logs):
    """Independent cross-check on an uninstrumented build."""
    result = run(["valgrind", "--leak-check=full", "--show-leak-kinds=all",
                  exe] + args, timeout=600)
    with open(os.path.join(logs, "valgrind-representative.log"), "w") as f:
        f.write(result.stderr)
    found = {}
    for kind in ("definitely lost", "indirectly lost", "possibly lost",
                 "still reachable"):
        match = re.search(kind + r": ([\d,]+) bytes in ([\d,]+) blocks",
                          result.stderr)
        if match:
            found[kind] = {"bytes": int(match[1].replace(",", "")),
                           "blocks": int(match[2].replace(",", ""))}
    return found


def main():
    parser = argparse.ArgumentParser()
    for name in ("--build-dir", "--report-dir", "--cc", "--san-flags", "--make"):
        parser.add_argument(name, required=True)
    args = parser.parse_args()

    for path in (args.build_dir, args.report_dir):
        shutil.rmtree(path, ignore_errors=True)
    logs = os.path.join(args.report_dir, "logs")
    work = os.path.join(args.build_dir, "work")
    root = os.path.join(args.build_dir, "root")
    for path in (logs, work, root):
        os.makedirs(path, exist_ok=True)

    supported, problems = self_test(args.cc, args.san_flags, work, logs)

    build = run([args.make, "memcheck-build"])
    if build.returncode != 0:
        sys.exit(f"memcheck: build failed\n{build.stdout}{build.stderr}")
    sandbox(root)

    report = {"metadata": {**metadata(args.cc), "flags": args.san_flags},
              "leak_detection": "LeakSanitizer" if supported else "unsupported",
              "suites": {}, "cli": [], "problems": problems}

    # Test suites: memory errors only.
    output = ""
    for binary in sorted(glob.glob(os.path.join(args.build_dir, "obj", "test_*"))):
        if not os.access(binary, os.X_OK) or "." in os.path.basename(binary):
            continue
        name = os.path.basename(binary)
        result, text = run_logged([os.path.abspath(binary)], logs, name, False,
                                  cwd=root)
        output += result.stdout
        classes = error_classes(text)
        report["suites"][name] = {"exit": result.returncode, "errors": classes}
        if classes:
            problems.append(f"{name}: {', '.join(classes)}")
        if result.returncode != 0:
            problems.append(f"{name}: test failures (exit {result.returncode})")
    report["tests"] = suite_counts(output)

    # Direct compiler runs: errors and leaks.
    exe = os.path.abspath(os.path.join(root, "parser"))
    fallback = None
    tracked = None
    if not supported:  # Apple clang has no LeakSanitizer
        broken = leakcheck.self_test(args.cc, work)
        problems += broken
        if not broken:
            report["leak_detection"] = "allocation tracker (see make leakcheck)"
            tracked = os.path.abspath(os.path.join(work, "parser-tracked"))
            problems += [f"src/ calls {name}, which the tracker does not see"
                         for name in leakcheck.build_compiler(args.cc, tracked)]
    if shutil.which("valgrind"):
        fallback = os.path.abspath(os.path.join(work, "parser-plain"))
        sources = sorted(glob.glob("src/*.c"))
        out = run(args.cc.split() + ["-Iinclude", "-g", "-o", fallback] + sources)
        if out.returncode != 0:
            sys.exit(f"memcheck: build failed\n{out.stderr}")

    bad_lexeme = os.path.join(work, "bad_character.c")
    with open(bad_lexeme, "w") as f:
        f.write("int main(void) { return 1 @ 2; }\n")

    cases = [("representative", "scripts/representative.c", True, False),
             ("representative-codegen", "scripts/representative.c", True, True)]
    cases += [("valid-" + os.path.basename(p)[:-2], p, True, True)
              for p in sorted(glob.glob("tests/valid/*.c"))]
    cases += [("invalid-" + os.path.basename(p)[:-2], p, False, False)
              for p in sorted(glob.glob("tests/invalid/*.c"))]
    cases += [("invalid-bad_character", bad_lexeme, False, False)]
    native = platform.machine() in ("arm64", "aarch64")

    for name, source, valid, codegen in cases:
        if codegen and not native:
            report["cli"].append({"case": name, "skipped": "needs ARM64"})
            continue
        cli = [os.path.abspath(source)]
        if codegen:
            cli += ["-o", os.path.abspath(os.path.join(work, name))]
        result, text = run_logged([exe] + cli, logs, name, supported)
        classes = error_classes(text)
        entry = {"case": name, "expected": "accept" if valid else "reject",
                 "exit": result.returncode, "errors": classes}
        if supported:
            entry["leaks"] = leak_totals(text)
        elif tracked:
            _, found = leakcheck.measure(
                tracked, cli, os.path.abspath(os.path.join(logs, name + ".allocs")))
            entry["leaks"] = found and {k: found[k] for k in
                                        ("total_bytes", "total_allocs")}
            if found is None:
                problems.append(f"{name}: leaks not measured")
        if classes:  # the run was cut short, so its leak figures mean nothing
            entry["leaks"] = None
        report["cli"].append(entry)

        if classes:
            problems.append(f"{name}: {', '.join(classes)}")
        # 99 is the sanitizer's status; a negative status means a signal.
        leaked = any((entry.get("leaks") or {}).values())
        wrong = (result.returncode < 0 or
                 (valid and result.returncode != 0 and not (leaked and
                  result.returncode == 99)) or
                 (not valid and result.returncode == 0))
        if wrong:
            problems.append(f"{name}: unexpected exit status {result.returncode}")
        if leaked:
            problems.append(f"{name}: memory leaked")

    if report["leak_detection"] == "unsupported":
        problems.append("leak detection is unsupported here: not a clean run")
    if fallback:
        report["valgrind_representative"] = valgrind_totals(
            fallback, [os.path.abspath("scripts/representative.c")], logs)
        report["valgrind_version"] = first_line(["valgrind", "--version"])

    with open(os.path.join(args.report_dir, "summary.json"), "w") as f:
        json.dump(report, f, indent=2)
    lines = [f"{k}: {v}" for k, v in report["metadata"].items()]
    lines.append(f"leak detection: {report['leak_detection']}")
    t = report["tests"]
    lines.append(f"tests under sanitizers: {t['passed']}/{t['run']} passed, "
                 f"{t['skipped_groups']} skipped groups")
    lines.append("\ncompiler runs (each figure is for that one run):")
    for c in report["cli"]:
        figures = c.get("skipped") or c.get("leaks") or "not measured"
        lines.append(f"  {c['case']:<34}{figures}"
                     f"{'  ERRORS ' + str(c['errors']) if c.get('errors') else ''}")
    if "valgrind_representative" in report:
        lines.append(f"\nvalgrind, representative: {report['valgrind_representative']}")
    lines.append(f"\nproblems: {len(problems)}")
    lines += ["  " + p for p in problems]
    text = "\n".join(lines) + "\n"
    with open(os.path.join(args.report_dir, "summary.txt"), "w") as f:
        f.write(text)
    print(text)
    print(f"reports and raw logs: {args.report_dir}")
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
