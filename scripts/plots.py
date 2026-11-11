#!/usr/bin/env python3
"""Graphs for D1-D5.   Usage:  python scripts/plots.py d1|d2|d3|d4|d5|all
Reads results/*.csv made by bench.py, writes results/*.png and prints the numbers."""
import os
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import median, read_table, results_path  # noqa: E402


def group(rows, key, value):
    g = defaultdict(list)
    for r in rows:
        g[r[key]].append(float(r[value]))
    return g


def spread_bars(ax, xs, groups):
    lo = [median(groups[x]) - min(groups[x]) for x in xs]
    hi = [max(groups[x]) - median(groups[x]) for x in xs]
    return [lo, hi]


def save(fig, name):
    path = results_path(name)
    fig.tight_layout()
    fig.savefig(path, dpi=150)
    plt.close(fig)
    print("saved", path)


def d1():
    g = group(read_table(results_path("d1_times.csv")), "T", "time_sec")
    Ts = sorted(g, key=int)
    ps = [int(t) for t in Ts]
    med = [median(g[t]) for t in Ts]
    speed = [med[0] / m for m in med]
    eff = [s / p for s, p in zip(speed, ps)]
    kf = [((1 / s - 1 / p) / (1 - 1 / p)) if p > 1 else float("nan") for s, p in zip(speed, ps)]
    valid = [k for k in kf if k == k]
    f = sum(valid[:3]) / len(valid[:3]) if valid else 0.0   # serial fraction from the first points
    amdahl = [1 / (f + (1 - f) / p) for p in ps]
    print("T  median(s)  speedup  efficiency  karp-flatt")
    for p, m, s, e, k in zip(ps, med, speed, eff, kf):
        print(f"{p:<3}{m:<10.3f}{s:<9.2f}{e * 100:<12.1f}{k:.4f}")
    print(f"serial fraction used for the Amdahl curve: {f:.4f}")

    fig, axs = plt.subplots(1, 3, figsize=(16, 4.5))
    axs[0].errorbar(ps, speed, yerr=None, fmt="o-", label="measured")
    axs[0].plot(ps, ps, "k--", alpha=.4, label="ideal")
    axs[0].plot(ps, amdahl, "r:", label=f"Amdahl (f={f:.3f})")
    axs[0].set(xlabel="threads T", ylabel="speedup", title="D1 speedup", xscale="log", yscale="log")
    axs[1].plot(ps, [e * 100 for e in eff], "o-", color="orange")
    axs[1].axhline(100, color="k", ls="--", alpha=.4)
    axs[1].set(xlabel="threads T", ylabel="efficiency (%)", title="D1 efficiency", xscale="log")
    axs[2].plot(ps, kf, "o-", color="green")
    axs[2].set(xlabel="threads T", ylabel="Karp-Flatt e(p)", title="D1 serial fraction", xscale="log")
    for a in axs:
        a.grid(True, alpha=.3)
        a.set_xticks(ps)
        a.get_xaxis().set_major_formatter(plt.ScalarFormatter())
    axs[0].legend()
    save(fig, "d1_strong_scaling.png")


def d2():
    rows = read_table(results_path("d2_times.csv"))
    g = group(rows, "T", "time_sec")
    n = {r["T"]: r["N"] for r in rows}
    Ts = sorted(g, key=int)
    med = [median(g[t]) for t in Ts]
    eff = [med[0] / m * 100 for m in med]
    print("T  N  median(s)  efficiency")
    for t, m, e in zip(Ts, med, eff):
        print(f"{t:<3}{n[t]:<6}{m:<10.3f}{e:.1f}%")
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.5))
    axs[0].errorbar([int(t) for t in Ts], med, yerr=spread_bars(axs[0], Ts, g), fmt="o-", color="teal")
    axs[0].axhline(med[0], color="r", ls="--", alpha=.5, label="ideal (constant)")
    axs[0].set(xlabel="threads T", ylabel="time (s)", title="D2 weak scaling: time")
    axs[1].plot([int(t) for t in Ts], eff, "o-", color="purple")
    axs[1].plot([int(t) for t in Ts], [100] * len(Ts), "k--", alpha=.4, label="ideal")
    axs[1].set(xlabel="threads T", ylabel="efficiency (%)", title="D2 weak scaling: efficiency")
    for a in axs:
        a.grid(True, alpha=.3)
        a.legend()
    save(fig, "d2_weak_scaling.png")


def d3():
    rows = read_table(results_path("d3_times.csv"))
    g = group(rows, "C", "time_sec")
    Cs = sorted(g, key=int)
    med = [median(g[c]) for c in Cs]
    best = Cs[med.index(min(med))]
    print("D3.1 best C =", best, "median", min(med))
    modes = group(read_table(results_path("d3_modes.csv")), "mode", "time_sec")
    small = read_table(results_path("d3_small.csv"))
    sizes = sorted({int(r["N"]) for r in small})
    fig, axs = plt.subplots(1, 3, figsize=(17, 4.5))
    axs[0].errorbar([int(c) for c in Cs], med, yerr=spread_bars(axs[0], Cs, g), fmt="o-", color="purple")
    axs[0].set(xlabel="chunks C", ylabel="time (s)", title="D3.1 number of chunks", xscale="log", xticks=[int(c) for c in Cs])
    axs[0].get_xaxis().set_major_formatter(plt.ScalarFormatter())
    names = list(modes)
    axs[1].bar(names, [median(modes[m]) for m in names], color=["#4c78a8", "#f58518", "#54a24b"][:len(names)])
    axs[1].set(ylabel="time (s)", title="D3.2 ways of dividing the grid")
    for ex, style in (("seq", "k--"), ("thread", "o-"), ("pool", "s-")):
        ys = [median([float(r["time_sec"]) for r in small if int(r["N"]) == n and r["executor"] == ex]) for n in sizes]
        axs[2].plot(sizes, ys, style, label=ex)
    axs[2].set(xlabel="grid size N", ylabel="time (s)", title="D3.3 small grids", xscale="log", yscale="log")
    print("D3.3 N  seq  thread  pool (median s)")
    for n in sizes:
        v = {ex: median([float(r["time_sec"]) for r in small if int(r["N"]) == n and r["executor"] == ex])
             for ex in ("seq", "thread", "pool")}
        print(f"  {n:<5}{v['seq']:.5f} {v['thread']:.5f} {v['pool']:.5f}")
    for a in axs:
        a.grid(True, alpha=.3)
    axs[2].legend()
    save(fig, "d3_chunk_size.png")


def d4():
    rows = read_table(results_path("d4_times.csv"))
    keys = sorted({(int(r["R"]), int(r["T"])) for r in rows})
    labels = [f"{r}x{t}" for r, t in keys]
    tot = [median([float(r["total_sec"]) for r in rows if (int(r["R"]), int(r["T"])) == k]) for k in keys]
    rps = [median([float(r["runs_per_sec"]) for r in rows if (int(r["R"]), int(r["T"])) == k]) for k in keys]
    print("RxT  total(s)  runs/s")
    for l, a, b in zip(labels, tot, rps):
        print(f"{l:<6}{a:<9.3f}{b:.2f}")
    fig, axs = plt.subplots(1, 2, figsize=(10, 4.5))
    axs[0].bar(labels, tot, color="#4c78a8")
    axs[0].set(xlabel="R runs at once x T threads", ylabel="total time (s)", title="D4 total time for 32 runs")
    axs[1].bar(labels, rps, color="#54a24b")
    axs[1].set(xlabel="R runs at once x T threads", ylabel="runs per second", title="D4 throughput")
    save(fig, "d4_runs.png")


def d5():
    rows = read_table(results_path("d5_times.csv"))

    def med(mode, latency, K, Q, col="total_time_sec"):
        v = [float(r[col]) for r in rows if r["mode"] == mode and int(r["latency"]) == latency
             and int(r["K"]) == K and (Q is None or int(r["Q"]) == Q)]
        return median(v) if v else float("nan")

    base = med("none", 0, 0, None)
    lats = sorted({int(r["latency"]) for r in rows if r["mode"] != "none"})
    Ks = sorted({int(r["K"]) for r in rows if r["mode"] != "none"})
    Qdef = 4   # the Q used in the K x latency comparison (bench.py --q)
    print(f"no snapshots: {base:.3f}s")
    print("K latency  block(s)  async(s)  hidden%")
    fig, axs = plt.subplots(1, 2, figsize=(12, 4.5))
    for K in Ks:
        blk = [med("block", l, K, 1) for l in lats]
        asy = [med("async", l, K, Qdef) for l in lats]
        axs[0].plot(lats, blk, "o--", label=f"block K={K}")
        axs[0].plot(lats, asy, "s-", label=f"async K={K}")
        for l, b, a in zip(lats, blk, asy):
            hidden = (b - a) / (b - base) * 100 if b > base else float("nan")
            print(f"{K:<3}{l:<8}{b:<10.3f}{a:<10.3f}{hidden:.0f}%")
    axs[0].axhline(base, color="k", ls=":", label="no snapshots")
    axs[0].set(xlabel="--io-latency (ms)", ylabel="total time (s)", title="D5 blocking vs asynchronous")
    qs = sorted({int(r["Q"]) for r in rows if r["mode"] == "async"})
    lat, K = lats[-1], Ks[0]
    axs[1].plot(qs, [med("async", lat, K, q) for q in qs], "o-", label="total time (s)")
    ax2 = axs[1].twinx()
    ax2.plot(qs, [med("async", lat, K, q, "peak_pending") for q in qs], "s--", color="red", label="peak pending (memory)")
    axs[1].set(xlabel="Q (max pending writes)", ylabel="time (s)", title=f"D5 effect of Q (latency={lat}ms, K={K})")
    ax2.set_ylabel("peak pending grid copies")
    axs[1].legend(loc="upper left")
    ax2.legend(loc="upper right")
    for a in axs:
        a.grid(True, alpha=.3)
    axs[0].legend(fontsize=8)
    save(fig, "d5_io_hiding.png")


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "all"
    for name, fn in (("d1", d1), ("d2", d2), ("d3", d3), ("d4", d4), ("d5", d5)):
        if what in (name, "all"):
            fn()
