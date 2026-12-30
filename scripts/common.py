"""Helpers shared by the benchmark, memcheck and coverage runners."""
import datetime
import os
import platform
import re
import shutil
import subprocess


def run(args, timeout=300, **kwargs):
    """Like subprocess.run, capturing output. A timeout returns code -999."""
    try:
        return subprocess.run(args, capture_output=True, text=True,
                              errors="replace", timeout=timeout, **kwargs)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess(args, -999, "", "timed out")


def first_line(args):
    try:
        out = run(args)
    except OSError:
        return "unavailable"
    lines = (out.stdout or out.stderr).strip().splitlines()
    return lines[0] if out.returncode == 0 and lines else "unavailable"


def cpu_model():
    if platform.system() == "Darwin":
        return first_line(["sysctl", "-n", "machdep.cpu.brand_string"])
    out = run(["lscpu"]).stdout if shutil.which("lscpu") else ""
    match = re.search(r"Model name:\s*(.+)", out)
    return match.group(1) if match else platform.processor() or "unknown"


def metadata(cc):
    """Where and on what a measurement was made."""
    dirty = run(["git", "status", "--porcelain"]).stdout.strip()
    return {
        "date": datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
        "commit": first_line(["git", "rev-parse", "--short", "HEAD"]),
        "dirty": bool(dirty),
        "os": f"{platform.system()} {platform.release()}",
        "arch": platform.machine(),
        "cpu": cpu_model(),
        "cpu_count": os.cpu_count(),
        "compiler": first_line(cc.split() + ["--version"]),
    }


def suite_counts(output):
    """Totals the 'N/M passed' and SKIP lines printed by the test binaries."""
    pairs = [(int(a), int(b)) for a, b in
             re.findall(r"^(\d+)/(\d+) passed", output, re.M)]
    return {
        "suites": len(pairs),
        "passed": sum(a for a, _ in pairs),
        "run": sum(b for _, b in pairs),
        "skipped_groups": len(re.findall(r"^\s*SKIP", output, re.M)),
    }


def sandbox(root):
    """Makes `root` look like the repo root to tests that use relative paths."""
    os.makedirs(root, exist_ok=True)
    link = os.path.join(root, "tests")
    if not os.path.exists(link):
        os.symlink(os.path.abspath("tests"), link)
