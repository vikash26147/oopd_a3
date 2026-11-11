#!/usr/bin/env python3
"""End-to-end tests. Run from the project folder:  python tests/run_tests.py

Needs the programs to be built first (make, or build.bat).
It checks that the CSV output is IDENTICAL for the sequential version and for
every combination of threads, division and executor.
"""
import csv
import filecmp
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")
EXT = ".exe" if os.name == "nt" else ""
PANDEMIC = os.path.join(BUILD, "pandemic" + EXT)
SWEEP = os.path.join(BUILD, "sweep" + EXT)
UNITS = os.path.join(BUILD, "test_units" + EXT)
TMP = os.path.join(ROOT, "tests", "tmp")

passed = 0
failed = 0


def check(name, ok, detail=""):
    global passed, failed
    if ok:
        passed += 1
    else:
        failed += 1
        print(f"  FAIL: {name} {detail}")


def run(exe, *args, timeout=300):
    return subprocess.run([exe] + [str(a) for a in args], capture_output=True,
                          text=True, timeout=timeout)


def tmp(name):
    return os.path.join(TMP, name)


def read_rows(path):
    with open(path, newline="") as f:
        return list(csv.reader(f))[1:]


def section(title):
    print(f"\n== {title}")


def test_unit_binary():
    section("unit tests")
    r = run(UNITS)
    print("  " + r.stdout.strip().splitlines()[-1])
    check("test_units exit code", r.returncode == 0, "\n" + r.stdout)


def test_determinism():
    section("same CSV for every T, division and executor (N=100, 30 days)")
    base = tmp("base.csv")
    r = run(PANDEMIC, "--N", 100, "--days", 30, "--seed", 42, "--executor", "seq", "--out", base)
    check("sequential run works", r.returncode == 0, r.stderr)
    count = 0
    for T in (1, 2, 3, 4, 7, 8, 16):
        for mode in ("rows", "blocks", "interleaved"):
            for ex in ("thread", "pool"):
                out = tmp("x.csv")
                run(PANDEMIC, "--N", 100, "--days", 30, "--seed", 42, "--T", T, "--C", T,
                    "--grid-mode", mode, "--executor", ex, "--out", out)
                same = filecmp.cmp(base, out, shallow=False)
                check(f"T={T} {mode} {ex}", same)
                count += 1
    print(f"  {count} combinations compared")


def test_hard_cases():
    section("harder cases: N not divisible, C > T, vaccination, masks, lockdown")
    base = tmp("hard_base.csv")
    common = ["--N", 97, "--days", 120, "--seed", 7, "--v", 0.2, "--m", 0.8]
    run(PANDEMIC, *common, "--executor", "seq", "--out", base)
    n = 0
    for T in (3, 8):
        for C in (5, 13, 40):
            for mode in ("rows", "blocks", "interleaved"):
                out = tmp("x.csv")
                run(PANDEMIC, *common, "--T", T, "--C", C, "--grid-mode", mode,
                    "--executor", "pool", "--out", out)
                check(f"pool T={T} C={C} {mode}", filecmp.cmp(base, out, shallow=False))
                n += 1
    out = tmp("x.csv")
    run(PANDEMIC, *common, "--T", 4, "--C", 9, "--grid-mode", "blocks", "--executor", "thread", "--out", out)
    check("thread T=4 C=9 blocks", filecmp.cmp(base, out, shallow=False))
    print(f"  {n + 1} combinations compared")

    rows = read_rows(base)
    check("every day: S+I+R+V+D = N*N", all(sum(map(int, r[1:6])) == 97 * 97 for r in rows))
    betas = {r[6] for r in rows}
    check("lockdown changes beta_eff (0.064 -> 0.0192)", len(betas) >= 2, str(betas))
    check("first beta_eff = beta * m = 0.064", rows[0][6] == "0.064", rows[0][6])


def test_vaccination():
    section("vaccination is exact, and extreme values do not hang")
    for N, v in ((100, 0.2), (97, 0.5), (1000, 0.5), (60, 0.0), (60, 1.0)):
        out = tmp("v.csv")
        r = run(PANDEMIC, "--N", N, "--days", 0, "--v", v, "--out", out)
        row = read_rows(out)[0]
        want = int(v * N * N + 0.5)   # round half up, like the C++ code
        check(f"N={N} v={v}: V == {want}", int(row[4]) == want, f"got {row[4]}")
        check(f"N={N} v={v}: exit code", r.returncode == 0)
    out = tmp("v1.csv")
    r = run(PANDEMIC, "--N", 50, "--days", 50, "--v", 1.0, "--out", out, timeout=20)
    check("v=1.0 ends at once (nobody to infect)", len(read_rows(out)) == 1)


def test_snapshots():
    section("snapshots: block == async, same CSV, failures reported")
    common = ["--N", 60, "--days", 20, "--seed", 42, "--K", 5]
    run(PANDEMIC, "--N", 60, "--days", 20, "--seed", 42, "--out", tmp("s_none.csv"))
    run(PANDEMIC, *common, "--snapshot-mode", "block", "--snap-prefix", tmp("sb_"),
        "--io-latency", 10, "--out", tmp("s_block.csv"))
    r = run(PANDEMIC, *common, "--snapshot-mode", "async", "--Q", 2, "--snap-prefix", tmp("sa_"),
            "--io-latency", 10, "--out", tmp("s_async.csv"))
    check("CSV same with no / block / async snapshots",
          filecmp.cmp(tmp("s_none.csv"), tmp("s_block.csv"), shallow=False) and
          filecmp.cmp(tmp("s_none.csv"), tmp("s_async.csv"), shallow=False))
    days = [0, 5, 10, 15, 20]
    for d in days:
        a, b = tmp(f"sb_{d}.ppm"), tmp(f"sa_{d}.ppm")
        check(f"snapshot day {d} exists and block == async",
              os.path.exists(a) and os.path.exists(b) and filecmp.cmp(a, b, shallow=False))
    m = re.search(r"peak_pending=(\d+)", r.stdout)
    check("never more than Q=2 pending", m is not None and int(m.group(1)) <= 2)
    check("snapshots_submitted=5", "snapshots_submitted=5" in r.stdout)

    bad = run(PANDEMIC, *common, "--snapshot-mode", "async", "--snap-prefix",
              tmp("no_such_dir/s_"), "--out", tmp("s_bad.csv"))
    check("failed writes give exit code 2", bad.returncode == 2)
    check("failed writes are listed", "snapshots_failed=5" in bad.stdout and "FAILED" in bad.stderr)


def sweep_rows(path):
    return sorted(tuple(r[:9]) for r in read_rows(path))  # drop the last column (seconds)


def test_sweep():
    section("sweep: same results for any parallel/threads, progress, time limit")
    common = ["--N", 40, "--days", 80, "--betas", "0.06,0.12", "--vs", "0,0.4", "--seeds", 3]
    r1 = run(SWEEP, *common, "--parallel", 1, "--threads", 1, "--out", tmp("sw1.csv"))
    r2 = run(SWEEP, *common, "--parallel", 4, "--threads", 2, "--out", tmp("sw2.csv"))
    check("sweep exit codes", r1.returncode == 0 and r2.returncode == 0, r1.stderr + r2.stderr)
    check("12 results each", len(read_rows(tmp("sw1.csv"))) == 12 and len(read_rows(tmp("sw2.csv"))) == 12)
    check("results do not depend on parallel/threads", sweep_rows(tmp("sw1.csv")) == sweep_rows(tmp("sw2.csv")))
    check("progress lines printed", "12/12 runs done" in r2.stdout and "1/12 runs done" in r2.stdout)
    ids = [int(r[0]) for r in read_rows(tmp("sw1.csv"))]
    check("every run_id appears once", sorted(ids) == list(range(12)))

    lim = run(SWEEP, "--N", 300, "--days", 200, "--seeds", 20, "--parallel", 1,
              "--time-limit", 1, "--out", tmp("sw_lim.csv"))
    done = len(read_rows(tmp("sw_lim.csv")))
    m = re.search(r"Missing runs: (\d+)", lim.stdout)
    check("time limit: some runs missing", m is not None and int(m.group(1)) > 0, lim.stdout[-300:])
    check("time limit: done + missing = total",
          m is not None and done + int(m.group(1)) == 5 * 4 * 20, f"done={done}")
    check("time limit: exit code 2", lim.returncode == 2)
    listed = len(re.findall(r"^  run \d+:", lim.stdout, re.M))
    check("time limit: every missing run is listed", m is not None and listed == int(m.group(1)))


def test_bad_input():
    section("bad input is rejected")
    for args in (["--N", 0], ["--v", 2], ["--bogus", 1], ["--executor", "x"], ["--N"]):
        r = run(PANDEMIC, *args)
        check(f"rejects {' '.join(map(str, args))}", r.returncode == 1 and "Error" in r.stderr)
    check("--help works", run(PANDEMIC, "--help").returncode == 0)


def test_reference():
    section("independent Python model gives the same numbers")
    try:
        import numpy  # noqa: F401
    except ImportError:
        print("  numpy not installed: skipped")
        return
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import reference_check
    cfgs = [dict(N=100, days=30, seed=42),
            dict(N=97, days=120, seed=7, v=0.2, m=0.8),
            dict(N=60, days=200, seed=3, beta=0.12, mu=0.05, d=5, v=0.35)]
    for c in cfgs:
        args = ["--N", c["N"], "--days", c["days"], "--seed", c["seed"], "--out", tmp("ref.csv")]
        for key, flag in (("v", "--v"), ("m", "--m"), ("beta", "--beta"), ("mu", "--mu"), ("d", "--d")):
            if key in c:
                args += [flag, c[key]]
        run(PANDEMIC, *args)
        got = [list(map(int, r[:6])) for r in read_rows(tmp("ref.csv"))]
        check(f"reference model matches {c}", got == reference_check.run(**c))


def main():
    for exe in (PANDEMIC, SWEEP, UNITS):
        if not os.path.exists(exe):
            print(f"Missing {exe}. Build first (make, or build.bat).")
            return 2
    os.makedirs(TMP, exist_ok=True)
    t0 = time.time()
    test_unit_binary()
    test_determinism()
    test_hard_cases()
    test_vaccination()
    test_snapshots()
    test_sweep()
    test_bad_input()
    test_reference()
    print(f"\n{passed} checks passed, {failed} failed ({time.time() - t0:.1f}s)")
    print("ALL TESTS PASSED" if failed == 0 else "SOME TESTS FAILED")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
