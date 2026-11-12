# Pandemic Simulation (CSE600 Assignment 3)

A grid simulation of a disease spreading through a population, written in C++17. It runs in three ways (one thread, a new thread every day, a thread pool) and always gives exactly the same result. It can also save pictures in the background, run many simulations at once (a "sweep"), and measure performance.

GitHub: https://github.com/vikash26147/oopd_a3

## Branches

- `main`: Part A
- `part-b`: Part B
- `part-c`: Part C
- `part-d`: Part D
- `part-e`: Part E and final README

## Folder layout

- `include/pandemic/` : core logic (grid, RNG, thread pool, snapshot writer, etc.)
- `src/` : main programs (`pandemic` and `sweep`)
- `tests/` : unit tests and Python reference checks
- `scripts/` : performance benchmarks and epidemiology study scripts
- `Makefile` / `build.bat` / `test.bat` : build and test scripts

## Requirements

- `g++` with C++17
- Python 3 with `numpy`, `matplotlib`, `scipy` (for the tests and the scripts):

```powershell
pip install numpy matplotlib scipy
```

## Build

On Windows (PowerShell, from the project folder):

```powershell
.\build.bat
```

On Linux/macOS:

```bash
make
```

This creates `build\pandemic.exe` and `build\sweep.exe` (without `.exe` on Linux/macOS: `./build/pandemic`).

## Part A: Sequential version

```powershell
.\build\pandemic.exe --N 1000 --days 200
```

This writes `out.csv` with one line per day: `day,S,I,R,V,D,beta_eff,checksum`. At the end it prints `sim_time_sec` (time of the day computations only) and `total_time_sec` (whole loop including CSV and pictures).

Other examples:

```powershell
.\build\pandemic.exe --N 500 --days 100 --seed 7 --out my_run.csv
.\build\pandemic.exe --help
```

## Part B: Threaded version

Thread pool with 8 threads:

```powershell
.\build\pandemic.exe --N 1000 --days 200 --executor pool --T 8
```

A new thread every day, 4 threads, 16 chunks, blocks division:

```powershell
.\build\pandemic.exe --executor thread --T 4 --C 16 --grid-mode blocks
```

Other ways to divide the grid: `--grid-mode rows` and `--grid-mode interleaved`.

Run the tests (checks that the CSV is identical to the sequential one for T = 1, 2, 3, 4, 7, 8, 16, for all grid divisions, for thread-per-day and the pool):

```powershell
.\test.bat
```

On Linux/macOS: `make test`

## Part C: Asynchronous programming

**C1: background snapshots.** Write a picture (PPM file) every 10 days, in the background, with at most 4 pending writes and 50 ms extra delay per write:

```powershell
.\build\pandemic.exe --K 10 --snapshot-mode async --Q 4 --io-latency 50
```

Blocking version (the main loop writes the picture itself):

```powershell
.\build\pandemic.exe --K 10 --snapshot-mode block --io-latency 50
```

At the end the program waits for all pending writes and prints `snapshots_failed` (failed writes are listed).

**C2: parameter sweep.** Many independent runs, each an asynchronous task. Results are written to the CSV in the order they finish, with progress like `37/100 runs done`:

```powershell
.\build\sweep.exe --N 100 --parallel 4 --threads 1 --out sweep_results.csv
```

With a time limit (runs that have not started are cancelled, running ones are waited for, and the missing runs are listed):

```powershell
.\build\sweep.exe --N 100 --parallel 4 --threads 1 --time-limit 60 --out sweep_results.csv
```

By default it runs every combination of beta, v and seed (5 x 4 x 5 = 100 runs). See all options with `.\build\sweep.exe --help`.

## Part D: Performance study

Run these on the machine you describe in the report, with other programs closed. Replace `8` and `4` with your own number of logical and physical cores.

```powershell
python scripts\bench.py hardware
python scripts\bench.py d1 --logical 8 --phys 4
python scripts\bench.py d2 --logical 8
python scripts\bench.py d3 --phys 4
python scripts\bench.py d4 --phys 4
python scripts\bench.py d5 --phys 4
python scripts\plots.py all
```

| Command | Experiment |
|---|---|
| `d1` | strong scaling |
| `d2` | weak scaling |
| `d3` | number of chunks, ways to divide the grid, small grids |
| `d4` | R runs at once, each with T threads (R x T = physical cores) |
| `d5` | hiding I/O time with background pictures |
| `plots.py all` | makes the graphs |

Only the simulation loop is timed (`sim_time_sec`), not setup, CSV or snapshots. D5 uses `total_time_sec` because it must include the writing. Every measurement is repeated several times (3 to 5, see the report) and the graphs use the median.

## Part E: Epidemiology

```powershell
python scripts\part_e.py
```

It uses N = 500 and 10 seeds for each setting and makes the results for E1 to E5 (default run, vary beta, vary vaccination, masks and lockdown, SIR comparison).

## Options

| Option | Meaning | Default |
|---|---|---|
| `--N` | grid is N x N | 1000 |
| `--days` | maximum days | 200 |
| `--seed` | random seed | 42 |
| `--beta` `--d` `--mu` `--I0` | transmission, days infectious, mortality, first infected | 0.08, 7, 0.01, 10 |
| `--v` | vaccinated fraction | 0 |
| `--m` | mask factor | 1 (off) |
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

### Lockdown

Lockdown is ON by default, with the values from the assignment table. To switch it off use `--lambda 1`. `part_e.py` switches it off for E2, E3 and E5.

## Tests

`.\test.bat` (or `make test`) checks:

- **Unit tests:** random numbers, every cell belongs to exactly one chunk, start state, rules (8 neighbours, no wrap around, d days, R/D/V never change).
- **Determinism:** the CSV is byte for byte the same for T = 1, 2, 3, 4, 7, 8, 16, for rows / blocks / interleaved, for thread-per-day and the pool (42 combinations), plus harder cases (N=97, C bigger than T, vaccination, masks, lockdown).
- **Snapshots:** blocking and asynchronous snapshots give identical pictures and the same CSV.
- **Sweep:** gives the same results for any `--parallel` / `--threads`. The time limit lists missing runs.
- **Independent model:** a second Python model gives the same S, I, R, V, D numbers every day.

## Notes for the report

- **Why there are no data races:** There are two grids. During a day threads only READ `current` and each thread WRITES only the cells of its own chunk of `next`. Chunks never overlap, so nobody writes memory that another thread reads or writes. The grids are swapped by the main thread after every thread has been joined.
- **Same result for any thread count:** Random numbers are a hash of `(seed, day, cell, stream)`, so a cell gets the same number whichever thread computes it.
- **Why the grid is copied for a background snapshot:** The simulation overwrites the grid every day. A background task that read the live grid would see a half-updated picture and would race with the simulation. The copy belongs to the task alone.
- **The one place with a mutex:** The thread pool needs a queue shared by its workers, so `thread_pool.hpp` uses a `std::mutex` and a `std::condition_variable`. The simulation code itself uses neither.
- **Finish order vs submission order (sweep):** Handling results in finish order reports each result as soon as it exists and keeps the CSV up to date; waiting for submission order would mean one slow run delays all progress.
- **Vaccination** picks exactly `round(v*N*N)` different cells.