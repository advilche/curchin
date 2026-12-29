"""Runs the benchmark workloads and writes samples.csv, summary.json and .txt."""
import argparse
import csv
import json
import math
import os
import platform
import statistics
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "scripts"))
from common import metadata, run  # noqa: E402
import workloads  # noqa: E402

PHASES = ["lex", "parse", "codegen", "front_back", "assemble", "link",
          "end_to_end"]
TIMEOUT = 60


def p95(samples):
    """Nearest-rank: the value at position ceil(0.95 * n) of the sorted data."""
    ordered = sorted(samples)
    return ordered[math.ceil(0.95 * len(ordered)) - 1]


def timed(args):
    start = time.perf_counter_ns()
    result = run(args, timeout=TIMEOUT)
    return time.perf_counter_ns() - start, result


def measure(build, work, item, warmups, trials, native):
    """Returns (samples by phase, token count, failures)."""
    source = os.path.join(work, item["name"] + ".c")
    exe = os.path.join(work, item["name"])
    with open(source, "w") as f:
        f.write(item["source"])

    samples = {phase: [] for phase in PHASES}
    failures = []
    tokens = None

    def fail(stage, trial, result):
        failures.append({"workload": item["name"], "stage": stage,
                         "trial": trial, "returncode": result.returncode,
                         "stderr": result.stderr.strip()[-300:]})

    # Correctness is checked first, outside every timed region.
    compiled = run([os.path.join(build, "parser"), source, "-o", exe],
                   timeout=TIMEOUT)
    if compiled.returncode != 0:
        fail("validate-compile", -1, compiled)
        return samples, tokens, failures
    if native:
        result = run([exe], timeout=TIMEOUT)
        if result.returncode != item["exit_status"]:
            result.stderr = f"expected exit status {item['exit_status']}"
            fail("validate-run", -1, result)
            return samples, tokens, failures

    for i in range(warmups + trials):
        keep = i >= warmups
        phases = run([os.path.join(build, "bench_phases"), source],
                     timeout=TIMEOUT)
        if phases.returncode != 0:
            fail("phases", i, phases)
        else:
            lex, parse, codegen, tokens, _ = map(int, phases.stdout.split())
            if keep:
                samples["lex"].append(lex)
                samples["parse"].append(parse)
                samples["codegen"].append(codegen)
                samples["front_back"].append(lex + parse + codegen)

        steps = [
            ("end_to_end", [os.path.join(build, "parser"), source, "-o", exe]),
            ("assemble", ["cc", "-c", exe + ".s", "-o", exe + ".o"]),
            ("link", ["cc", exe + ".o", "-o", exe + ".linked"]),
        ]
        for stage, args in steps:
            elapsed, result = timed(args)
            if result.returncode != 0:
                fail(stage, i, result)
            elif keep:
                samples[stage].append(elapsed)

    return samples, tokens, failures


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--report-dir", required=True)
    parser.add_argument("--cc", required=True)
    parser.add_argument("--cflags", required=True)
    parser.add_argument("--warmups", type=int, default=5)
    parser.add_argument("--trials", type=int, default=30)
    parser.add_argument("--smoke", action="store_true")
    parser.add_argument("--stress", action="store_true")
    parser.add_argument("--baseline", help="summary.json from an earlier run")
    args = parser.parse_args()
    if args.smoke:
        args.warmups, args.trials = 1, 3
    if args.trials < 1:
        parser.error("--trials must be at least 1")

    native = platform.machine() in ("arm64", "aarch64")
    work = os.path.join(args.build_dir, "work")
    os.makedirs(work, exist_ok=True)

    report = {
        "metadata": {**metadata(args.cc), "cflags": args.cflags,
                     "warmups": args.warmups, "trials": args.trials,
                     "smoke": args.smoke, "seed": workloads.SEED,
                     "p95_method": "nearest rank",
                     "executables_validated": native},
        "workloads": [],
        "failures": [],
    }
    if not native:
        # The assembly is ARM64, so nothing past code generation can run.
        sys.exit("benchmark: unsupported host, an ARM64 machine is required")

    rows = []
    for item in workloads.build(args.smoke, args.stress):
        print(f"benchmarking {item['name']} ...", flush=True)
        samples, tokens, failures = measure(
            args.build_dir, work, item, args.warmups, args.trials, native)
        report["failures"] += failures
        entry = {k: item[k] for k in ("name", "operands", "paren_depth")}
        entry["source_bytes"] = len(item["source"].encode())
        entry["tokens_excluding_eof"] = tokens
        entry["phases"] = {}
        for phase in PHASES:
            data = samples[phase]
            if not data:
                continue
            median = statistics.median(data)
            stats = {"samples": len(data), "median_ns": median,
                     "p95_ns": p95(data)}
            if phase in ("lex", "parse", "front_back") and median > 0:
                stats["tokens_per_sec"] = round(tokens / median * 1e9)
            if phase in ("lex", "front_back") and median > 0:
                stats["source_bytes_per_sec"] = round(
                    entry["source_bytes"] / median * 1e9)
            entry["phases"][phase] = stats
            rows += [(item["name"], phase, i, v) for i, v in enumerate(data)]
        report["workloads"].append(entry)

    os.makedirs(args.report_dir, exist_ok=True)
    with open(os.path.join(args.report_dir, "samples.csv"), "w") as f:
        writer = csv.writer(f)
        writer.writerow(["workload", "phase", "trial", "nanoseconds"])
        writer.writerows(rows)
    with open(os.path.join(args.report_dir, "summary.json"), "w") as f:
        json.dump(report, f, indent=2)

    text = summarize(report, args.baseline)
    with open(os.path.join(args.report_dir, "summary.txt"), "w") as f:
        f.write(text)
    print(text)
    print(f"reports: {args.report_dir}")
    sys.exit(1 if report["failures"] else 0)


def summarize(report, baseline_path):
    old = {}
    if baseline_path:
        with open(baseline_path) as f:
            old = {w["name"]: w for w in json.load(f)["workloads"]}
    lines = [f"{k}: {v}" for k, v in report["metadata"].items()]
    for w in report["workloads"]:
        lines.append(f"\n{w['name']}: {w['source_bytes']} bytes, "
                     f"{w['tokens_excluding_eof']} tokens, "
                     f"{w['operands']} operands, paren depth {w['paren_depth']}")
        lines.append(f"  {'phase':<11}{'median ms':>11}{'p95 ms':>11}"
                     f"{'Mtok/s':>9}{'MB/s':>8}{'vs base':>9}")
        for phase, s in w["phases"].items():
            tok = s.get("tokens_per_sec")
            mb = s.get("source_bytes_per_sec")
            prior = old.get(w["name"], {}).get("phases", {}).get(phase)
            change = (f"{(s['median_ns'] / prior['median_ns'] - 1) * 100:+.1f}%"
                      if prior and prior["median_ns"] else "")
            lines.append(
                f"  {phase:<11}{s['median_ns'] / 1e6:>11.4f}"
                f"{s['p95_ns'] / 1e6:>11.4f}"
                f"{f'{tok / 1e6:.2f}' if tok else '':>9}"
                f"{f'{mb / 1e6:.2f}' if mb else '':>8}{change:>9}")
    lines.append(f"\nfailures: {len(report['failures'])}")
    lines += [json.dumps(f) for f in report["failures"][:20]]
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    main()
