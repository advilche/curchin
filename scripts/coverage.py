"""Line, function and branch coverage of src/ and include/ from the test suites."""
import argparse
import glob
import json
import os
import platform
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from common import first_line, metadata, run, sandbox, suite_counts  # noqa: E402


def llvm_tool(name):
    if platform.system() == "Darwin":
        found = run(["xcrun", "-f", name])
        if found.returncode == 0:
            return found.stdout.strip()
    path = shutil.which(name)
    if not path:
        sys.exit(f"coverage: {name} not found")
    return path


def must(args, what, **kwargs):
    result = run(args, **kwargs)
    if result.returncode != 0:
        sys.exit(f"coverage: {what} failed\n{result.stdout}{result.stderr}")
    return result.stdout


def self_test(cc, flags, work, profdata, cov):
    """Proves that counts from an _exit child are collected."""
    exe = os.path.join(work, "child_only")
    must(cc.split() + flags.split() +
         ["scripts/fixtures/child_only.c", "-o", exe], "self-test build")
    env = dict(os.environ,
               LLVM_PROFILE_FILE=os.path.join(work, "self-%m_%p%c.profraw"))
    must([exe], "self-test run", env=env)
    merged = os.path.join(work, "self.profdata")
    must([profdata, "merge", "-sparse", "-o", merged] +
         glob.glob(os.path.join(work, "self-*.profraw")), "self-test merge")
    data = json.loads(must([cov, "export", exe, f"-instr-profile={merged}"],
                           "self-test export"))
    counts = {f["name"].split(":")[-1]: f["count"]
              for f in data["data"][0]["functions"]}
    if not counts.get("only_in_child"):
        sys.exit("coverage: counts from _exit children are being lost")


def main():
    parser = argparse.ArgumentParser()
    for name in ("--build-dir", "--report-dir", "--cc", "--flags", "--make"):
        parser.add_argument(name, required=True)
    args = parser.parse_args()
    profdata, cov = llvm_tool("llvm-profdata"), llvm_tool("llvm-cov")

    for path in (args.build_dir, args.report_dir):
        shutil.rmtree(path, ignore_errors=True)
    root = os.path.abspath(os.path.join(args.build_dir, "root"))
    raw = os.path.abspath(os.path.join(args.build_dir, "raw"))
    work = os.path.abspath(os.path.join(args.build_dir, "work"))
    for path in (root, raw, work, args.report_dir):
        os.makedirs(path, exist_ok=True)

    self_test(args.cc, args.flags, work, profdata, cov)
    must([args.make, "coverage-build"], "build")
    sandbox(root)

    env = dict(os.environ,
               LLVM_PROFILE_FILE=os.path.join(raw, "%m_%p%c.profraw"))
    binaries = sorted(
        os.path.abspath(p)
        for p in glob.glob(os.path.join(args.build_dir, "obj", "test_*"))
        if "." not in os.path.basename(p))
    output, failed = "", []
    for binary in binaries:
        result = run([binary], env=env, cwd=root, timeout=600)
        output += result.stdout + result.stderr
        if result.returncode != 0:
            failed.append(os.path.basename(binary))
    with open(os.path.join(args.report_dir, "tests.log"), "w") as f:
        f.write(output)

    profiles = glob.glob(os.path.join(raw, "*.profraw"))
    if not profiles:
        sys.exit("coverage: no profiles were written")
    merged = os.path.join(args.report_dir, "coverage.profdata")
    must([profdata, "merge", "-sparse", "-failure-mode=any", "-o", merged] +
         profiles, "profile merge")

    # Production code only: naming the sources excludes tests and libraries.
    sources = sorted(glob.glob("src/*.c") + glob.glob("include/*.h"))
    exe = os.path.join(root, "parser")
    objects = [exe] + [x for b in binaries for x in ("-object", b)]
    common = objects + [f"-instr-profile={merged}"]

    data = json.loads(must([cov, "export"] + common + sources, "export"))
    with open(os.path.join(args.report_dir, "coverage.json"), "w") as f:
        json.dump(data, f)
    summary = must([cov, "report", "-show-region-summary=false"] + common +
                   sources, "report")
    must([cov, "show", "-format=html", "-show-branches=count",
          f"-output-dir={os.path.join(args.report_dir, 'html')}"] + common +
         sources, "html")

    # Collection must have reached the parser, codegen and the exec'd driver.
    counts = {}
    for f in data["data"][0]["functions"]:
        name = f["name"].split(":")[-1]
        counts[name] = counts.get(name, 0) + f["count"]
    missing = [n for n in ("tokenize", "parse_expression", "generate_assembly",
                           "build_executable") if not counts.get(n)]
    if missing and platform.machine() in ("arm64", "aarch64"):
        sys.exit(f"coverage: no counts collected for {missing}")

    detail = []
    for file in data["data"][0]["files"]:
        name = os.path.relpath(file["filename"])
        # segment: [line, col, count, has_count, is_region_entry, is_gap]
        cold = sorted({s[0] for s in file["segments"]
                       if s[3] and s[4] and not s[5] and s[2] == 0})
        # branch: [line, col, end_line, end_col, true_count, false_count, ...]
        sides = sorted({f"{b[0]}:{'true' if not b[4] else 'false'}"
                        for b in file["branches"] if not b[4] or not b[5]})
        if cold or sides:
            detail.append(f"{name}\n  lines with code never run: {cold}\n"
                          f"  branch outcomes never taken: {sides}")
    unused = sorted(n for n, c in counts.items() if not c)

    meta = {**metadata(args.cc), "flags": args.flags,
            "llvm_cov": first_line([cov, "--version"])}
    tests = suite_counts(output)
    with open(os.path.join(args.report_dir, "metadata.json"), "w") as f:
        json.dump({**meta, "tests": tests, "failed_suites": failed,
                   "totals": data["data"][0]["totals"]}, f, indent=2)
    text = "\n".join(f"{k}: {v}" for k, v in meta.items())
    text += (f"\ntests: {tests['passed']}/{tests['run']} passed, "
             f"{tests['skipped_groups']} skipped groups, failed: {failed}\n\n"
             f"{summary}\nFunctions never run: {unused}\n\n" +
             "\n".join(detail) + "\n")
    with open(os.path.join(args.report_dir, "summary.txt"), "w") as f:
        f.write(text)
    print(text)
    print(f"HTML: {os.path.join(args.report_dir, 'html', 'index.html')}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
