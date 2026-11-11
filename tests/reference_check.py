"""A second, independent implementation of the model (numpy, no threads).
Used by run_tests.py to check the C++ numbers. It follows the assignment text:
8 neighbours, no wrap, P(k) = 1-(1-beta)^k, d days then death/recovery, lockdown.
Setup (which cells are vaccinated / infected) uses the same seeded hash as C++.
"""
import numpy as np

np.seterr(all="ignore")
M = np.uint64
MASK = (1 << 64) - 1


def sm_np(x):
    x = x + M(0x9E3779B97F4A7C15)
    x = (x ^ (x >> M(30))) * M(0xBF58476D1CE4E5B9)
    x = (x ^ (x >> M(27))) * M(0x94D049BB133111EB)
    return x ^ (x >> M(31))


def sm_int(x):
    x = (x + 0x9E3779B97F4A7C15) & MASK
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & MASK
    return x ^ (x >> 31)


def rand01(seed, day, ids, stream):
    h = np.full(ids.shape, M(seed), dtype=np.uint64)
    h ^= sm_np(M(day) + M(0x100000001B3))
    h ^= sm_np(ids + M(0xCBF29CE484222325))
    h ^= sm_np(M(stream) + M(0x9E3779B97F4A7C15))
    h = sm_np(h)
    return (h >> M(11)).astype(np.float64) * (1.0 / 9007199254740992.0)


def run(N, days, seed, beta=0.08, d=7, mu=0.01, I0=10, v=0.0, m=1.0,
        lam=0.3, on=0.02, off=0.005):
    S, I, R, V, D = range(5)
    total = N * N
    state = np.zeros(total, dtype=np.int8)
    count = np.zeros(total, dtype=np.int32)

    vacc = min(max(int(np.floor(v * total + 0.5)), 0), total)   # round to nearest
    if vacc:
        idx = list(range(total))                                # partial Fisher-Yates
        for n in range(vacc):
            r = sm_int(seed ^ 0xABCD ^ n)
            j = n + r % (total - n)
            idx[n], idx[j] = idx[j], idx[n]
            state[idx[n]] = V
    want, got, c = min(I0, total - vacc), 0, 0
    while got < want:
        cell = sm_int(seed ^ 0x1234 ^ c) % total
        c += 1
        if state[cell] == S:
            state[cell] = I
            got += 1

    ids = np.arange(total, dtype=np.uint64)
    tally = lambda: [int((state == k).sum()) for k in range(5)]
    rows = [[0] + tally()]
    beta_eff, locked = beta * m, False
    for day in range(days):
        if rows[-1][2] == 0:
            break
        grid = np.pad((state == I).reshape(N, N).astype(np.int32), 1)
        k = sum(grid[1 + a:1 + a + N, 1 + b:1 + b + N]
                for a in (-1, 0, 1) for b in (-1, 0, 1) if (a, b) != (0, 0)).ravel()
        prob = 1 - (1 - beta_eff) ** k
        new_state, new_count = state.copy(), count.copy()
        newly = (state == S) & (k > 0) & (rand01(seed, day, ids, 0) < prob)
        new_state[newly], new_count[newly] = I, 0
        sick = state == I
        ending = sick & (count + 1 == d)
        going = sick & ~ending
        new_count[going] = count[going] + 1
        dies = ending & (rand01(seed, day, ids, 1) < mu)
        new_state[ending], new_state[dies], new_count[ending] = R, D, 0
        state, count = new_state, new_count
        rows.append([day + 1] + tally())
        frac = rows[-1][2] / total
        if not locked and frac > on:
            locked = True
        elif locked and frac < off:
            locked = False
        beta_eff = beta * m * (lam if locked else 1.0)
    return rows
