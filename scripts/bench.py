#!/usr/bin/env python3
"""Performance experiments D1-D5.   Usage:  python scripts/bench.py d1|d2|d3|d4|d5|hardware [options]

Only the simulation loop is timed (the program prints sim_time_sec; for D5 it
prints total_time_sec, which also includes the snapshot writing).
Close other heavy programs first. Use --quick for a fast test run.
Results go to results/*.csv ; draw the graphs with  python scripts/plots.py
"""
import argparse
import csv
import math
import os
import platform
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import PANDEMIC, SWEEP, results_path, run_program  # noqa: E402


def write_rows(name, header, rows):
    path = results_path(name)
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(header)
        w.writerows(rows)
    print("saved", path)


def sim_time(*args):
    _, info = run_program(PANDEMIC, *args)
    return float(info["sim_time_sec"])


def hardware(args):
    lines = [f"OS: {platform.platform()}",
             f"CPU: {platform.processor() or 'unknown'}",
             f"Logical cores: {os.cpu_count()}",
             "Physical cores: (fill in by hand, e.g. from Task Manager)",
             "Cache sizes and memory: (fill in by hand)",
             f"Python: {platform.python_version()}"]
    try:
        import subprocess
        v = subprocess.run(["g++", "--version"], capture_output=True, text=True).stdout.splitlines()[0]
        lines.append(f"Compiler: {v}")
    except Exception:
        pass
    path = results_path("hardware.txt")
    open(path, "w").write("\n".join(lines) + "\n")
    print("\n".join(lines))
    print("saved", path)


def d1(args):
    logical = args.logical
    ts, t = [], 1
    while t <= 2 * logical:
        ts.append(t)
        t *= 2
    rows = []
    for T in ts:
        for rep in range(1, args.repeats + 1):
            sec = sim_time("--N", args.n, "--days", args.days, "--seed", 42, "--T", T, "--C", T,
                           "--executor", "pool", "--grid-mode", "rows",
                           "--out", results_path("tmp.csv"))
            print(f"D1 T={T} run={rep} {sec:.3f}s")
            rows.append([T, rep, sec])
    write_rows("d1_times.csv", ["T", "run", "time_sec"], rows)


def d2(args):
    rows = []
    t = 1
    while t <= args.logical:
        N = round(math.sqrt(t * args.cells_per_thread))
        for rep in range(1, args.repeats + 1):
            sec = sim_time("--N", N, "--days", args.days, "--seed", 42, "--T", t, "--C", t,
                           "--executor", "pool", "--out", results_path("tmp.csv"))
            print(f"D2 T={t} N={N} run={rep} {sec:.3f}s")
            rows.append([t, N, rep, sec])
        t *= 2
    write_rows("d2_times.csv", ["T", "N", "run", "time_sec"], rows)


def d3(args):
    T = args.phys
    rows = []
    for factor in (1, 2, 4, 8, 16, 32, 64):
        C = T * factor
        for rep in range(1, args.repeats + 1):
            sec = sim_time("--N", args.n, "--days", args.days, "--T", T, "--C", C,
                           "--executor", "pool", "--grid-mode", "rows",
                           "--out", results_path("tmp.csv"))
            print(f"D3.1 T={T} C={C} run={rep} {sec:.3f}s")
            rows.append([T, C, rep, sec])
    write_rows("d3_times.csv", ["T", "C", "run", "time_sec"], rows)

    rows = []
    for mode in ("rows", "blocks", "interleaved"):
        for rep in range(1, args.repeats + 1):
            sec = sim_time("--N", args.n, "--days", args.days, "--T", T, "--C", T,
                           "--executor", "pool", "--grid-mode", mode,
                           "--out", results_path("tmp.csv"))
            print(f"D3.2 {mode} run={rep} {sec:.3f}s")
            rows.append([mode, rep, sec])
    write_rows("d3_modes.csv", ["mode", "run", "time_sec"], rows)

    rows = []
    for N in args.small_sizes:
        for ex in ("seq", "thread", "pool"):
            for rep in range(1, args.repeats + 1):
                sec = sim_time("--N", N, "--days", args.small_days, "--T", T, "--C", T,
                               "--executor", ex, "--out", results_path("tmp.csv"))
                print(f"D3.3 N={N} {ex} run={rep} {sec:.4f}s")
                rows.append([N, ex, rep, sec])
    write_rows("d3_small.csv", ["N", "executor", "run", "time_sec"], rows)


def d4(args):
    P = args.phys
    rows = []
    for R in range(1, P + 1):
        if P % R:
            continue
        T = P // R
        for rep in range(1, args.repeats + 1):
            _, info = run_program(SWEEP, "--N", args.n, "--days", args.days,
                                  "--betas", "0.04,0.08,0.12,0.16", "--vs", "0,0.2", "--seeds", 4,
                                  "--parallel", R, "--threads", T,
                                  "--out", results_path("tmp_sweep.csv"))
            print(f"D4 {R}x{T} run={rep} total={info['total_time_sec']}s "
                  f"({info['runs_per_sec']} runs/s)")
            rows.append([R, T, rep, info["total_time_sec"], info["runs_per_sec"]])
    write_rows("d4_times.csv", ["R", "T", "run", "total_sec", "runs_per_sec"], rows)


def d5(args):
    T = args.phys
    snapdir = results_path("snap")
    os.makedirs(snapdir, exist_ok=True)
    prefix = os.path.join(snapdir, "s_")
    base = ["--N", args.n, "--days", args.days, "--T", T, "--C", T, "--executor", "pool",
            "--snap-prefix", prefix, "--out", results_path("tmp.csv")]
    rows = []

    def one(mode, latency, K, Q):
        for rep in range(1, args.repeats + 1):
            extra = [] if mode == "none" else ["--snapshot-mode", mode, "--K", K, "--Q", Q,
                                               "--io-latency", latency]
            _, info = run_program(PANDEMIC, *base, *extra)
            print(f"D5 {mode} latency={latency} K={K} Q={Q} run={rep} "
                  f"sim={info['sim_time_sec']} total={info['total_time_sec']}")
            rows.append([mode, latency, K, Q, rep, info["sim_time_sec"],
                         info["total_time_sec"], info["peak_pending"]])

    one("none", 0, 0, 0)
    for K in args.ks:
        for latency in args.latencies:
            one("block", latency, K, 1)
            one("async", latency, K, args.q)
    for Q in (1, 2, 4, 8, 16):   # effect of Q
        one("async", args.latencies[-1], args.ks[0], Q)
    write_rows("d5_times.csv", ["mode", "latency", "K", "Q", "run", "sim_time_sec",
                                "total_time_sec", "peak_pending"], rows)
    for name in os.listdir(snapdir):
        os.remove(os.path.join(snapdir, name))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("experiment", choices=["hardware", "d1", "d2", "d3", "d4", "d5"])
    ap.add_argument("--logical", type=int, default=os.cpu_count() or 4, help="logical cores")
    ap.add_argument("--phys", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="physical cores")
    ap.add_argument("--repeats", type=int, default=5)
    ap.add_argument("--n", type=int, help="grid size (default depends on the experiment)")
    ap.add_argument("--days", type=int, help="days (default depends on the experiment)")
    ap.add_argument("--cells-per-thread", type=int, default=1000 * 1000, help="D2")
    ap.add_argument("--small-sizes", type=int, nargs="+", default=[50, 100, 200, 300, 500, 700, 1000])
    ap.add_argument("--small-days", type=int, default=100)
    ap.add_argument("--latencies", type=int, nargs="+", default=[0, 20, 50, 100], help="D5 (ms)")
    ap.add_argument("--ks", type=int, nargs="+", default=[5, 10, 20], help="D5")
    ap.add_argument("--q", type=int, default=4, help="D5 default Q")
    ap.add_argument("--quick", action="store_true", help="tiny sizes, 2 repeats (for testing)")
    args = ap.parse_args()

    defaults = {"d1": (4000, 200), "d2": (None, 200), "d3": (2000, 200), "d4": (500, 100), "d5": (1000, 100)}
    n, d = defaults.get(args.experiment, (0, 0))
    args.n = args.n or n
    args.days = args.days or d
    if args.quick:
        args.n, args.days, args.repeats = min(args.n or 150, 150), min(args.days or 30, 30), 2
        args.cells_per_thread, args.small_sizes, args.small_days = 150 * 150, [50, 100], 20
        args.latencies, args.ks = [0, 10], [5]

    for exe in (PANDEMIC, SWEEP):
        if not os.path.exists(exe):
            sys.exit(f"Missing {exe}. Build first (make, or build.bat).")
    globals()[args.experiment](args)


if __name__ == "__main__":
    main()
