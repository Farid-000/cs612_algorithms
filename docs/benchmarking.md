# Benchmarking methodology

## Purpose

The experimental framework compares the four TSP solvers on identical matrices, under recorded resource limits, with unsuccessful executions preserved.

## Measurement boundaries

Algorithm runtime is measured inside the C++ solver with `std::chrono::steady_clock`. The timed region contains algorithm execution only.

Excluded from `runtime_ms`:

- matrix generation
- matrix file reading
- structural validation performed before the solver call
- JSON serialization
- plotting
- Python orchestration

The experiment runner launches a **fresh process** for every measured execution. Peak memory is collected with GNU `/usr/bin/time -f '%M'` when that tool is available. `%M` reports peak resident set size in kilobytes; RouteOpt converts that value to bytes.

**Important:** process RSS includes the distance matrix, C++ runtime overhead, and the solver’s working memory. It is not an allocation-only measurement of the algorithm. The CSV fields `memory_measurement_method` and `measurement_scope` record this limitation.

## Repetition and order

Default campaigns use at least five measured repetitions. Warm-up runs may be executed first and are not written as measured rows. Algorithm order is shuffled independently for each instance and repetition using a recorded seed. The CSV stores both `repetition` and `run_order`.

## Timeouts and resource limits

Each algorithm has a configurable `max_n` and `timeout_ms`. Held–Karp also has a memory budget. Outcomes are recorded with one of:

- `success`
- `timeout`
- `memory_limit`
- `invalid_input`
- `error`

If `n` exceeds an algorithm’s configured `max_n`, the runner still writes a row with `status=error` and an explanatory `error_message`. The execution is not silently dropped. Missing numeric measurements remain empty; they are never replaced by zero.

## Exact references

For small instances the runner computes an optimum in a separate, untimed reference step:

1. brute force, if `n` is within the brute-force limit
2. otherwise Held–Karp, if `n` is within the Held–Karp limit

If no exact solver succeeds, `optimal_cost`, `approximation_ratio`, and `optimality_gap_percent` stay empty. No synthetic reference value is inserted. Lower bounds are left empty unless a documented method is later added.

## Validation after each run

Successful tours are checked independently in Python:

- start and end at depot 0
- every city appears once
- indices are in range
- reported cost matches recomputation

Exact solvers are compared with the stored reference cost. On metric instances with a known optimum, MST Double-Tree is checked against the factor-2 bound. Nearest Neighbor is never required to be optimal.

## Environment record

Before a campaign, `scripts/collect_environment.py` writes OS, CPU, memory, and toolchain metadata. Optional sensors that are unavailable are stored as `null`.
