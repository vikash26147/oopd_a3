"""Small helpers shared by the experiment scripts."""
import csv
import os
import re
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXT = ".exe" if os.name == "nt" else ""
PANDEMIC = os.path.join(ROOT, "build", "pandemic" + EXT)
SWEEP = os.path.join(ROOT, "build", "sweep" + EXT)
RESULTS = os.path.join(ROOT, "results")


def results_path(name):
    os.makedirs(RESULTS, exist_ok=True)
    return os.path.join(RESULTS, name)


def run_program(exe, *args):
    """Runs a program, returns (stdout text, key=value dict of its summary)."""
    proc = subprocess.run([exe] + [str(a) for a in args], capture_output=True, text=True)
    if proc.returncode not in (0, 2):
        raise RuntimeError(f"{exe} failed: {proc.stderr.strip()}")
    info = dict(re.findall(r"^(\w+)=([\w.+-]+)", proc.stdout, re.M))
    return proc.stdout, info


def read_sim_csv(path):
    """Returns columns day, S, I, R, V, D as lists of ints."""
    cols = {k: [] for k in ("day", "S", "I", "R", "V", "D")}
    with open(path, newline="", encoding="utf-8-sig") as f:
        reader = csv.reader(f)
        next(reader)
        for row in reader:
            if len(row) < 6:
                continue
            for key, value in zip(cols, row[:6]):
                cols[key].append(int(value))
    return cols


def read_table(path):
    with open(path, newline="", encoding="utf-8-sig") as f:
        return list(csv.DictReader(f))


def median(values):
    v = sorted(values)
    n = len(v)
    return v[n // 2] if n % 2 else (v[n // 2 - 1] + v[n // 2]) / 2
