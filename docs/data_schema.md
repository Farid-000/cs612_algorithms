# Data schema

Schema version: `1.0`.

Unavailable or inapplicable values are stored as empty CSV cells or JSON `null`. Zero is used only when the measured quantity is actually zero.

## Instance files

Each generated instance lives in:

```
datasets/generated/<family>/n_<n>/seed_<seed>/
    matrix.csv
    instance.json
```

### `matrix.csv`

- Raw `n × n` numeric matrix
- Delimiter: comma
- No header row
- Precision: `max_digits10` for IEEE-754 binary64
- Row `i` column `j` is `D[i][j]`

### `instance.json`

| Field | Meaning |
| --- | --- |
| `schema_version` | Instance metadata schema version |
| `instance_id` | Stable identifier `<family>_n<n>_seed<seed>` |
| `family` | `uniform_metric`, `clustered_metric`, `grid_metric`, or `engineered_non_metric` |
| `n` | Number of locations |
| `seed` | Deterministic generator seed |
| `metric_status` | `metric_by_construction` or `non_metric_engineered` |
| `generator_version` | Generator implementation version |
| `square_size` | Generation window / scale parameter |
| `matrix_file` | Relative matrix filename |
| `csv_delimiter` | Documented delimiter |
| `csv_precision` | Documented precision policy |
| `triangle_violation` | Present for engineered non-metric instances; stores a violating triple |

### `datasets/generated/manifest.csv`

One row per generated instance: `instance_id`, `family`, `n`, `seed`, `metric_status`, `relative_dir`, `matrix_file`, `instance_file`.

## Raw benchmark CSV

Path: `results/raw/<run_id>/benchmark_runs.csv`  
One row per measured execution, including unsuccessful executions.

| Column | Meaning |
| --- | --- |
| `run_id` | Campaign identifier |
| `timestamp_utc` | UTC timestamp of the measured execution |
| `algorithm` | Solver identifier |
| `instance_id` | Instance identifier |
| `instance_family` | Generator family |
| `metric_status` | Metric classification recorded with the instance |
| `n` | Number of locations |
| `seed` | Instance seed |
| `repetition` | Measured repetition index, starting at 1 |
| `run_order` | Position of the algorithm in the shuffled order for that repetition |
| `runtime_ms` | Algorithm-only runtime in milliseconds |
| `memory_bytes` | Peak process RSS in bytes, if measured |
| `memory_measurement_method` | Example: `gnu_time_peak_rss_kb` |
| `measurement_scope` | Documents that RSS includes matrix and process overhead |
| `tour_cost` | Independently recomputed tour cost |
| `optimal_cost` | Exact reference cost, if obtained |
| `reference_method` | `brute_force` or `held_karp` when a reference exists |
| `lower_bound` | Optional documented lower bound; unused in the initial implementation |
| `lower_bound_method` | Method name for `lower_bound` |
| `approximation_ratio` | `tour_cost / optimal_cost` when both exist |
| `optimality_gap_percent` | `100 * (tour_cost - optimal_cost) / optimal_cost` |
| `status` | `success`, `timeout`, `memory_limit`, `invalid_input`, or `error` |
| `validation_ok` | Whether post-run validation succeeded |
| `compiler` | Compiler identifier recorded from the build |
| `build_type` | CMake build type |
| `environment_file` | Path to the environment JSON for the run |
| `error_message` | Explanation for unsuccessful or invalid executions |

## Raw JSONL

Path: `results/raw/<run_id>/benchmark_runs.jsonl`  
One JSON object per CSV row, with the same fields. Empty CSV cells become JSON `null`.

## Run configuration

Path: `results/raw/<run_id>/config_used.json`

Records families, sizes, seeds, repetitions, warmup count, algorithm limits, timeouts, Held–Karp memory budget, generator settings, compiler/build settings, and the measurement methodology.

## Run manifest

Path: `results/raw/<run_id>/run_manifest.json`

| Field | Meaning |
| --- | --- |
| `run_id` | Campaign identifier |
| `started_at_utc` / `ended_at_utc` | Campaign window |
| `environment_file` | Environment snapshot |
| `config_file` | Copied configuration |
| `dataset_manifest` | Dataset manifest used by the campaign |
| `git_commit` | Commit hash when the workspace is a Git repository |
| `build` | Compiler and flag metadata |
| `raw_csv` / `raw_jsonl` | Raw result paths |
| `measured_rows` | Number of recorded execution rows |

## Environment JSON

Path: `results/raw/environment.json` and `results/raw/<run_id>/environment.json`

Contains OS, CPU, memory, and development-environment fields. Missing optional values are `null`. The collection timestamp is UTC.

## Processed summary CSV

Path: `results/processed/<run_id>/benchmark_summary.csv`  
One row per algorithm / family / `n` combination.

Statistics (`median_runtime_ms`, min/max/mean/stddev runtime, median memory, median tour cost, median ratio, median gap) use successful measured runs only. `successful_runs`, `timeout_count`, `memory_limit_count`, `invalid_input_count`, and `error_count` report the outcome mix.

## Templates

Header-only templates live in `results/schema/`. They contain column names and no fabricated measurements.
