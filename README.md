# Pandemic Simulation (CSE600 Assignment 3)

A grid simulation of a disease spreading through a population, written in C++17. It runs in three ways (one thread, a new thread every day, a thread pool) and always gives exactly the same result. It can also save pictures in the background, run many simulations at once (a "sweep"), and measure performance.

## Folder layout

- `include/pandemic/` : Core logic (grid, RNG, thread pool, snapshot writer, etc.)
- `src/` : Main programs (`pandemic` and `sweep`)
- `tests/` : Unit tests and Python reference checks
- `scripts/` : Performance benchmarks and epidemiology study scripts
- `Makefile` / `build.bat` / `test.bat` : Build and test scripts

## How to Build

On Windows (requires g++):

```powershell
.\build.bat
```

On Linux/macOS (requires make):

```bash
make
```

## How to Run

Run the simulation (sequential):

```powershell
.\build\pandemic.exe --N 1000 --days 200
```

Run with thread pool (8 threads):

```powershell
.\build\pandemic.exe --N 1000 --days 200 --executor pool --T 8
```

Run with thread-per-day and blocks division:

```powershell
.\build\pandemic.exe --executor thread --T 4 --C 16 --grid-mode blocks
```

Run with asynchronous snapshots:

```powershell
.\build\pandemic.exe --K 10 --snapshot-mode async --Q 4 --io-latency 50
```

Run the parameter sweep:

```powershell
.\build\sweep.exe --N 100 --parallel 4
```

Run the tests:

```powershell
.\test.bat
```

## Options

| Option | Meaning | Default |
|---|---|---|
| `--N` | grid is N x N | 1000 |
| `--days` | maximum days | 200 |
| `--seed` | random seed | 42 |
| `--beta` `--d` `--mu` `--I0` | transmission, days infectious, mortality, first infected | 0.08, 7, 0.01, 10 |
| `--v` | vaccinated fraction | 0 |
| `--m` | mask factor | 1 |
| `--lambda` `--theta-on` `--theta-off` | lockdown factor and thresholds | 0.3, 0.02, 0.005 |
| `--executor` | `seq`, `thread` or `pool` | seq |
| `--T` | number of threads | 1 |
| `--C` | chunks per day (0 means same as T) | 0 |
| `--grid-mode` | `rows`, `blocks`, `interleaved` | rows |
| `--snapshot-mode` | `none`, `block`, `async` | none |
| `--K` | picture every K days | - |
| `--Q` | max pending background writes | 4 |
| `--io-latency` | extra delay per write in ms | 0 |
| `--out` | CSV file | out.csv |

## The Sweep

```powershell
.\build\sweep.exe --N 100 --parallel 4 --threads 1 --time-limit 60 --out sweep_results.csv
```

Runs every combination of beta, v and seed (default 5 x 4 x 5 = 100 runs). Each run is an asynchronous task. Results are written in the order they finish.

## Tests

On Windows:

```powershell
.\test.bat
```

On Linux/macOS:

```bash
make test
```

What is checked:

- **Unit tests:** random numbers, every cell belongs to exactly one chunk, start state, rules (8 neighbours, no wrap around, d days, R/D/V never change).
- **Determinism:** The CSV is byte for byte the same for T = 1, 2, 3, 4, 7, 8, 16, for rows / blocks / interleaved, for thread-per-day and the pool (42 combinations), plus harder cases (N=97, C bigger than T, vaccination, masks, lockdown).
- **Snapshots:** Blocking and asynchronous snapshots give identical pictures and the same CSV.
- **Sweep:** Gives the same results for any `--parallel` / `--threads`. The time limit lists missing runs.
- **Independent model:** A second Python model gives the same S, I, R, V, D numbers every day.

## Experiments for the report (Part D & E)

Run these on the machine you will describe in the report, with other programs closed.

```powershell
python scripts\bench.py hardware
python scripts\bench.py d1 --logical 8 --phys 4
python scripts\bench.py d2 --logical 8
python scripts\bench.py d3 --phys 4
python scripts\bench.py d4 --phys 4
python scripts\bench.py d5 --phys 4
python scripts\plots.py all
python scripts\part_e.py
```

Only the simulation loop is timed (`sim_time_sec`), not setup, CSV or snapshots. D5 uses `total_time_sec` because it must include the writing. Every measurement is repeated 5 times; the graphs use the median.

## Notes for the report

- **Why there are no data races:** There are two grids. During a day threads only READ `current` and each thread WRITES only the cells of its own chunk of `next`. Chunks never overlap, so nobody writes memory that another thread reads or writes. The grids are swapped by the main thread after every thread has been joined.
- **Same result for any thread count:** Random numbers are a hash of `(seed, day, cell, stream)`, so a cell gets the same number whichever thread computes it.
- **Why the grid is copied for a background snapshot:** The simulation overwrites the grid every day. A background task that read the live grid would see a half-updated picture and would race with the simulation. The copy belongs to the task alone.
- **The one place with a mutex:** The thread pool needs a queue shared by its workers, so `thread_pool.hpp` uses a `std::mutex` and a `std::condition_variable`. The simulation code itself uses neither.
- **Finish order vs submission order (sweep):** Handling results in finish order reports each result as soon as it exists and keeps the CSV up to date; waiting for submission order would mean one slow run delays all progress.
- **Vaccination** picks exactly `round(v*N*N)` different cells.
- **Lockdown:** The default parameters include the lockdown. `part_e.py` switches it off (`--lambda 1`) for E2, E3 and E5.