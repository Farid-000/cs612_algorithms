# RouteOpt

RouteOpt is an algorithm-engineering study of the symmetric Travelling Salesman Problem (TSP). It implements and experimentally compares four methods:

1. Brute-force enumeration (exact)
2. Held–Karp subset dynamic programming (exact)
3. MST Double-Tree approximation
4. Nearest Neighbor heuristic

The repository provides deterministic instance generation, correctness checks, runtime and memory measurement, environment collection, CSV/JSON result files, plots, and automated tests. There is no GUI.

## Mathematical problem

Let `V = {0, 1, ..., n-1}` and fix location `0` as the depot. The input is an `n × n` matrix `D` with:

- `D[i][j] = D[j][i]`
- `D[i][j] ≥ 0`
- `D[i][i] = 0`
- a finite distance for every pair

A feasible solution is a closed tour that starts at `0`, visits every location exactly once, and returns to `0`. The objective is to minimize

```
TourCost = sum D[tour[i]][tour[i+1]]
```

The triangle inequality

```
D[i][j] ≤ D[i][k] + D[k][j]
```

is required only for experiments or claims that use the metric-TSP approximation guarantee. Non-metric instances are accepted and are part of the study.

For a given experiment, all four algorithms receive exactly the same matrix. Equal-cost choices are broken by selecting the lowest location index. Floating-point comparisons use a configurable tolerance, default `1e-9`.

## Algorithms and complexity

| Algorithm | Time | Auxiliary space | Solution property |
| --- | --- | --- | --- |
| Brute force | `O(n!)` | `O(n)` | Optimal |
| Held–Karp | `O(n² 2^n)` | `O(n 2^n)` | Optimal |
| MST Double-Tree | `O(n²)` | `O(n)` | 2-approximation for metric TSP only |
| Nearest Neighbor | `O(n²)` | `O(n)` | Feasible heuristic; no optimality guarantee |

The input matrix itself occupies `O(n²)` memory. Complexity statements exclude matrix loading and generation.

MST Double-Tree guarantee:

```
C ≤ 2 · OPT    for complete symmetric metric TSP
```

This guarantee is **not** claimed for engineered non-metric inputs. Nearest Neighbor is never described as optimal.

See [docs/algorithms.md](docs/algorithms.md) for the recurrences, Prim/DFS details, and the relationship between DFS preorder and the doubled-tree Euler tour.

## Project structure

```
RouteOpt/
  CMakeLists.txt
  README.md
  include/          public C++ headers
  src/              algorithm, generator, I/O, and CLI sources
  tests/            CTest executables
  datasets/         small/medium/large placeholders and generated instances
  results/          schemas, raw runs, summaries, plots
  scripts/          environment, generation, experiments, summaries, plots
  configs/          smoke and default experiment configurations
  docs/             hypotheses, schema, algorithms, benchmarking notes
```

## Requirements

Ubuntu packages:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake g++ python3 python3-venv python3-pip time
```

Python packages for plotting and summaries:

```bash
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
```

## Build

Release:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Debug:

```bash
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug -j
```

The default flags enable warnings and do **not** enable `-ffast-math`.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

The suite covers algorithm correctness, edge cases, metric checks, the MST factor-2 bound on small metric instances, generator reproducibility, and a smoke test that solves one generated matrix with all four algorithms.

## Dataset generation

Generate one instance:

```bash
./build/routeopt generate \
  --family uniform_metric \
  --n 10 \
  --seed 42 \
  --output datasets/generated/example/
```

Supported families:

- `uniform_metric`
- `clustered_metric`
- `grid_metric`
- `engineered_non_metric`

Batch generation:

```bash
.venv/bin/python scripts/generate_instances.py \
  --family uniform_metric --n 10 --seed 42 \
  --output-root datasets/generated
```

Each instance directory contains `matrix.csv` and `instance.json`. A campaign or batch generation also writes `datasets/generated/manifest.csv`.

## Solving and validation

Machine-readable solve:

```bash
./build/routeopt solve --algorithm brute_force --input datasets/generated/example/matrix.csv
./build/routeopt solve --algorithm held_karp --input datasets/generated/example/matrix.csv
./build/routeopt solve --algorithm mst_double_tree --input datasets/generated/example/matrix.csv
./build/routeopt solve --algorithm nearest_neighbor --input datasets/generated/example/matrix.csv
```

Human-readable solve:

```bash
./build/routeopt solve --algorithm held_karp --input datasets/generated/example/matrix.csv --human
```

Validate a matrix, optionally checking the triangle inequality:

```bash
./build/routeopt validate --input datasets/generated/example/matrix.csv --check-metric
```

Held–Karp memory budget and timeouts:

```bash
./build/routeopt solve \
  --algorithm held_karp \
  --input datasets/generated/example/matrix.csv \
  --memory-budget-bytes 1073741824 \
  --timeout-ms 10000
```

## Benchmark execution

Smoke campaign:

```bash
./scripts/run_experiments.sh configs/smoke_experiments.json
```

Default campaign:

```bash
./scripts/run_experiments.sh configs/default_experiments.json
```

Or run the stages separately:

```bash
.venv/bin/python scripts/run_experiments.py --config configs/smoke_experiments.json
.venv/bin/python scripts/summarize_results.py --run-id <run_id>
.venv/bin/python scripts/generate_plots.py --run-id <run_id>
```

The runner:

- collects environment metadata first
- generates missing instances
- uses the same matrix for every algorithm
- repeats measured executions
- randomizes algorithm order with a recorded seed
- records timeouts, memory limits, and errors
- leaves unknown optima empty rather than inventing them

## Environment collection

```bash
.venv/bin/python scripts/collect_environment.py
```

This writes `results/raw/environment.json` and prints a readable summary. Missing optional sensors are stored as `null`.

## Plot generation

```bash
.venv/bin/python scripts/generate_plots.py --run-id <run_id>
```

Plots are written to `results/plots/<run_id>/`. Empty CSVs do not produce fabricated charts.

## Result files

| File | Contents |
| --- | --- |
| `results/raw/<run_id>/benchmark_runs.csv` | One row per measured execution |
| `results/raw/<run_id>/benchmark_runs.jsonl` | Equivalent JSON records |
| `results/raw/<run_id>/config_used.json` | Campaign configuration and measurement notes |
| `results/raw/<run_id>/run_manifest.json` | Run identity, timestamps, build, and dataset references |
| `results/processed/<run_id>/benchmark_summary.csv` | Aggregated statistics |
| `results/processed/<run_id>/benchmark_summary.md` | Report-oriented table |

Every field is documented in [docs/data_schema.md](docs/data_schema.md).

## Status values

| Status | Meaning |
| --- | --- |
| `success` | The solver returned a tour that passed validation |
| `timeout` | The configured time limit was exceeded |
| `memory_limit` | Held–Karp refused the instance because the DP tables exceed the memory budget |
| `invalid_input` | The matrix failed structural validation |
| `error` | Another failure, including configured `n` limits recorded by the runner |

Unsuccessful rows are retained. Missing runtime, memory, cost, or ratio values are empty cells, not zeros.

## Reproducibility

- Instances are determined by family, `n`, and seed.
- Campaign order is determined by `order_seed`.
- Build type, compiler, and flags are recorded in `routeopt info` and in each run manifest.
- Hypotheses H1–H5 are frozen in [docs/hypotheses.md](docs/hypotheses.md) until measurements exist.
- Do not treat process RSS as exact algorithm-only memory. See [docs/benchmarking.md](docs/benchmarking.md).

## Additional documentation

- [docs/algorithms.md](docs/algorithms.md)
- [docs/benchmarking.md](docs/benchmarking.md)
- [docs/data_schema.md](docs/data_schema.md)
- [docs/implementation_notes.md](docs/implementation_notes.md)
- [docs/hypotheses.md](docs/hypotheses.md)
