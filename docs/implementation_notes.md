# Implementation notes

## Engineering decisions

- The distance matrix is stored in a contiguous row-major `std::vector<double>` with O(1) access.
- Algorithm code does not load files, generate instances, or print results.
- JSON output is produced by a small in-tree writer; the C++ library has no third-party dependencies.
- Tests use a lightweight in-tree assertion helper rather than an external framework.
- Python 3 is used only for environment collection, campaign orchestration, summaries, and plotting.
- Matplotlib is the only plotting dependency.

## Held–Karp memory

Held–Karp stores both DP values and predecessor indices. For `n` locations the table has `2^(n-1) * n` entries of each kind. The implementation estimates this storage before allocating and returns `memory_limit` when the estimate exceeds `--memory-budget-bytes` (default 1 GiB). This limit is a practical safeguard. The exponential memory growth is an inherent property of the algorithm and is not hidden.

`n > 32` is also refused because a 32-bit mask cannot represent more than 31 non-depot cities in this implementation, and the table would be infeasible anyway.

## Brute-force practicality

Brute force is exact and is the preferred small-instance oracle. Its factorial growth makes it unsuitable as a general solver. Experiment configs therefore apply a `max_n` limit. The solver itself will still attempt a requested instance unless a timeout is set.

## MST implementation

Prim’s algorithm is used because the input is a dense matrix. Equal key values are broken by scanning vertices in increasing index order. DFS children are also visited in increasing index order so the produced tour is deterministic.

The 2-approximation statement is conditional on metric distances. Validation of that bound is performed only for metric instances with a known optimum.

## Non-metric generation

Engineered non-metric instances begin as Euclidean matrices and then inflate one edge so that a two-edge path becomes strictly cheaper. Generation fails unless an explicit triangle-inequality violation is detected. These instances require `n ≥ 3`.

## Metric generation

Uniform, clustered, and grid families are generated from 2D coordinates and Euclidean distances. The metric property is therefore obtained by construction, then rechecked with the O(n³) triangle test.

## Memory measurement limitation

Peak RSS is a process-level measurement. It includes the matrix, allocator overhead, and the C++ runtime. It is useful for comparative scaling, especially for Held–Karp, but it is not exact algorithm-only memory.

## Reproducibility

A generated instance is determined by family, `n`, and seed. Campaign order shuffling is determined by `order_seed`. CSV round-trips use `max_digits10` so binary64 distances can be recovered exactly in normal cases.

## Known limitations

- Exact solvers remain exponential and are intentionally limited in default campaigns.
- Process-level timeouts can still occur if the C++ solver does not reach an internal timeout check promptly; the runner records those cases as `timeout`.
- Git commit hashes are recorded only when the workspace is a Git repository with at least one commit.
- CPU temperature and frequency governor are reported only when the corresponding sysfs files exist.
- The CLI does not provide a GUI.

## What this repository does not contain

The initial `results/` tree contains schemas, templates, and documentation only. Comparative findings must come from executed campaigns, not from placeholders.
