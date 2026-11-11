#!/usr/bin/env python3
"""Part E: epidemiology.   Usage:  python scripts/part_e.py [--n 500] [--seeds 10] [--quick]

Every setting is run with several seeds (default 10) and reported as mean and
standard deviation. E1 uses the default parameters (lockdown ON). E2, E3 and E5
switch the lockdown off (lambda = 1) so that you see the disease itself.
Graphs: results/e1..e5 *.png   Text summary: results/part_e_summary.txt
"""
import argparse
import os
import sys
from concurrent.futures import ThreadPoolExecutor

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import PANDEMIC, read_sim_csv, results_path, run_program  # noqa: E402

ARGS = None
SUMMARY = []


def say(text=""):
    print(text)
    SUMMARY.append(text)


def one_run(seed, beta=0.08, v=0.0, m=1.0, lam=0.3):
    out = results_path(f"e_tmp_{os.getpid()}_{seed}_{beta}_{v}_{m}_{lam}.csv")
    run_program(PANDEMIC, "--N", ARGS.n, "--days", ARGS.days, "--seed", seed, "--beta", beta,
                "--v", v, "--m", m, "--lambda", lam, "--executor", "pool", "--T", 1, "--out", out)
    cols = read_sim_csv(out)
    os.remove(out)
    return cols


def many(**kw):
    seeds = range(42, 42 + ARGS.seeds)
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
        return list(ex.map(lambda s: one_run(s, **kw), seeds))


def stats(runs):
    """Mean/std of: peak fraction, peak day, attack rate (of the unvaccinated), deaths fraction, length."""
    N2 = ARGS.n ** 2
    peak, day, attack, deaths, length = [], [], [], [], []
    for c in runs:
        I = np.array(c["I"]) / N2
        peak.append(I.max())
        day.append(int(I.argmax()))
        pool = N2 - c["V"][0]
        attack.append((pool - c["S"][-1]) / pool if pool else 0.0)
        deaths.append(c["D"][-1] / N2)
        length.append(c["day"][-1])
    f = lambda a: (float(np.mean(a)), float(np.std(a)))
    return dict(peak=f(peak), day=f(day), attack=f(attack), deaths=f(deaths), length=f(length),
                major=float(np.mean([a > 0.05 for a in attack])))


def mean_curve(runs, key):
    n = max(len(c[key]) for c in runs)
    arr = np.array([c[key] + [c[key][-1]] * (n - len(c[key])) for c in runs], dtype=float) / ARGS.n ** 2
    return arr.mean(0), arr.std(0)


def save(fig, name):
    fig.tight_layout()
    fig.savefig(results_path(name), dpi=150)
    plt.close(fig)
    say(f"saved results/{name}")


def e1():
    say("== E1 default parameters (lockdown on)")
    runs = many()
    fig, ax = plt.subplots(figsize=(9, 5))
    for key, color in (("S", "blue"), ("I", "red"), ("R", "green"), ("D", "black")):
        mu, sd = mean_curve(runs, key)
        x = np.arange(len(mu))
        ax.plot(x, mu, color=color, label=key)
        ax.fill_between(x, mu - sd, mu + sd, color=color, alpha=.2)
    ax.set(xlabel="day", ylabel="fraction of population",
           title=f"E1 default parameters, mean +- sd over {ARGS.seeds} seeds (N={ARGS.n})")
    ax.legend()
    ax.grid(alpha=.3)
    save(fig, "e1_default.png")
    s = stats(runs)
    say(f"peak I = {s['peak'][0]:.4f} +- {s['peak'][1]:.4f} on day {s['day'][0]:.0f} +- {s['day'][1]:.0f}; "
        f"attack rate {s['attack'][0]:.3f} +- {s['attack'][1]:.3f}; deaths {s['deaths'][0]:.4f}")


def e2():
    say("== E2 vary beta (no lockdown)")
    betas = [0.005, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06, 0.08, 0.10]
    res = [stats(many(beta=b, lam=1.0)) for b in betas]
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.5))
    axs[0].errorbar(betas, [r["attack"][0] for r in res], [r["attack"][1] for r in res], fmt="o-")
    axs[0].set(xlabel="beta", ylabel="fraction ever infected", title="E2 attack rate (mean +- sd)")
    axs[1].plot(betas, [r["major"] for r in res], "s-", color="red")
    axs[1].set(xlabel="beta", ylabel="fraction of seeds with a big outbreak (>5%)", title="E2 outbreak probability")
    for a in axs:
        a.grid(alpha=.3)
    save(fig, "e2_beta.png")
    for b, r in zip(betas, res):
        say(f"beta={b:<6} attack={r['attack'][0]:.3f}+-{r['attack'][1]:.3f} big outbreaks={r['major'] * 100:.0f}% "
            f"length={r['length'][0]:.0f} days")
    died = [b for b, r in zip(betas, res) if r["major"] < 0.5]
    say(f"-> outbreaks mostly die out for beta <= {max(died) if died else 'none of the tested values'}")


def e3():
    say("== E3 vary vaccination v (no lockdown)")
    vs = [0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8]
    res = [stats(many(v=v, lam=1.0)) for v in vs]
    fig, ax = plt.subplots(figsize=(8, 5))
    ax.errorbar(vs, [r["attack"][0] for r in res], [r["attack"][1] for r in res], fmt="o-", label="attack rate")
    ax.plot(vs, [r["major"] for r in res], "s--", color="red", label="big outbreaks (fraction of seeds)")
    ax.set(xlabel="vaccinated fraction v", ylabel="fraction", title="E3 herd immunity")
    ax.legend()
    ax.grid(alpha=.3)
    save(fig, "e3_vaccine.png")
    for v, r in zip(vs, res):
        say(f"v={v:<4} attack={r['attack'][0]:.3f}+-{r['attack'][1]:.3f} big outbreaks={r['major'] * 100:.0f}%")
    safe = [v for v, r in zip(vs, res) if r["major"] < 0.1]
    say(f"-> smallest tested v with (almost) no big outbreaks: {min(safe) if safe else 'none of the tested values'}")


def e4():
    say("== E4 masks and lockdown")
    cases = {"no intervention": dict(m=1.0, lam=1.0), "lockdown": dict(m=1.0, lam=0.3),
             "masks (m=0.5)": dict(m=0.5, lam=1.0), "masks + lockdown": dict(m=0.5, lam=0.3)}
    fig, ax = plt.subplots(figsize=(9, 5))
    for name, kw in cases.items():
        runs = many(**kw)
        mu, sd = mean_curve(runs, "I")
        x = np.arange(len(mu))
        ax.plot(x, mu, label=name)
        ax.fill_between(x, mu - sd, mu + sd, alpha=.15)
        s = stats(runs)
        say(f"{name:<18} peak={s['peak'][0]:.4f}+-{s['peak'][1]:.4f} peak day={s['day'][0]:.0f}+-{s['day'][1]:.0f} "
            f"attack={s['attack'][0]:.3f}")
    ax.set(xlabel="day", ylabel="infected fraction", title="E4 masks and lockdown (mean +- sd)")
    ax.legend()
    ax.grid(alpha=.3)
    save(fig, "e4_masks.png")


def e5():
    say("== E5 grid vs standard SIR (no lockdown)")
    from scipy.integrate import odeint
    runs = many(lam=1.0)
    mu, _ = mean_curve(runs, "I")
    t = np.arange(len(mu))
    beta, gamma, nb = 0.08, 1 / 7, 8

    def sir(y, _t, b):
        s, i, _r = y
        return [-b * s * i, b * s * i - gamma * i, gamma * i]

    i0 = ARGS.seeds and 10 / ARGS.n ** 2
    fig, ax = plt.subplots(figsize=(9, 5))
    ax.plot(t, mu, "r", lw=2, label="grid simulation (mean)")
    for b, label, style in ((nb * beta, "SIR, rate = 8*beta (well mixed, 8 contacts)", "--"),
                            (beta, "SIR, rate = beta (naive)", ":")):
        sol = odeint(sir, [1 - i0, i0, 0], t, args=(b,))
        ax.plot(t, sol[:, 1], style, label=label)
        say(f"SIR with rate {b:.2f}: peak I = {sol[:, 1].max():.3f} on day {int(sol[:, 1].argmax())}")
    say(f"grid: peak I = {mu.max():.3f} on day {int(mu.argmax())}")
    ax.set(xlabel="day", ylabel="infected fraction", title="E5 grid vs SIR equations")
    ax.legend()
    ax.grid(alpha=.3)
    save(fig, "e5_sir_compare.png")
    say("Why they differ: in the grid a person only meets 8 neighbours, so the disease spreads as a "
        "slow wave from the first cases; the SIR equations assume everybody can meet everybody at once.")


def main():
    global ARGS
    ap = argparse.ArgumentParser()
    ap.add_argument("--n", type=int, default=500)
    ap.add_argument("--seeds", type=int, default=10)
    ap.add_argument("--days", type=int, default=600, help="safety limit; runs stop when nobody is infected")
    ap.add_argument("--quick", action="store_true")
    ap.add_argument("--only", choices=["e1", "e2", "e3", "e4", "e5"])
    ARGS = ap.parse_args()
    if ARGS.quick:
        ARGS.n, ARGS.seeds, ARGS.days = 80, 3, 300
    if not os.path.exists(PANDEMIC):
        sys.exit(f"Missing {PANDEMIC}. Build first (make, or build.bat).")
    for name, fn in (("e1", e1), ("e2", e2), ("e3", e3), ("e4", e4), ("e5", e5)):
        if ARGS.only in (None, name):
            fn()
            say()
    open(results_path("part_e_summary.txt"), "w").write("\n".join(SUMMARY) + "\n")


if __name__ == "__main__":
    main()
