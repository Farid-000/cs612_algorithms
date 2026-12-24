# Experimental hypotheses

These hypotheses were recorded before the benchmark campaign. They must not be rewritten after seeing results. Any later claim should be labeled **exploratory** or **post hoc**.

## H1

**Hypothesis.** Held–Karp will solve larger instances than brute force under the same configured runtime and memory budgets.

**Experimental test.** Increase `n` on matched instances and record the largest `n` for which each exact solver returns `status=success` within the configured timeout and Held–Karp memory budget.

**Required data.** Raw rows for `brute_force` and `held_karp`, including `n`, `status`, `runtime_ms`, `memory_bytes`, and configured limits from `config_used.json`.

**Possible refutation.** Held–Karp does not extend the feasible exact-solution range beyond brute force under the declared budgets. Timeouts and memory-limit outcomes count as unsuccessful, not as omitted data.

## H2

**Hypothesis.** Nearest Neighbor will have lower runtime than the exact algorithms as `n` grows.

**Experimental test.** Compare runtime distributions of `nearest_neighbor` against `brute_force` and `held_karp` on the same matrices, using successful measured runs only.

**Required data.** `runtime_ms`, `n`, `algorithm`, `instance_id`, and unsuccessful-run counts.

**Possible refutation.** On the tested configurations, nearest-neighbor median runtime is not lower than the exact methods for growing `n`.

## H3

**Hypothesis.** MST Double-Tree will return tours costing no more than `2 * OPT` on metric instances.

**Experimental test.** On validated metric instances with a trustworthy exact optimum, check `tour_cost <= 2 * optimal_cost + numerical_tolerance`.

**Required data.** Metric instances, exact `optimal_cost`, MST `tour_cost`, and `validation_ok`.

**Possible refutation.** Any valid metric test with ratio above 2 indicates a bug, an invalid metric assumption, or a measurement/validation error that must be investigated. This is treated as an implementation failure until explained.

## H4

**Hypothesis.** Nearest Neighbor and MST Double-Tree solution quality will vary across instance families.

**Experimental test.** Compare approximation ratios or optimality gaps of the two non-exact methods across uniform, clustered, and grid metric families, and separately on engineered non-metric instances.

**Required data.** `tour_cost`, `approximation_ratio`, `optimality_gap_percent`, `instance_family`, and `metric_status`.

**Possible refutation.** The observed quality distributions show no meaningful family effect under the chosen analysis.

## H5

**Hypothesis.** The metric 2-approximation guarantee cannot be assumed for engineered non-metric instances.

**Experimental test.** Confirm that engineered instances contain an explicit triangle-inequality violation, then report MST ratios without presenting them as bounded by 2.

**Required data.** `metric_status`, triangle-violation metadata, MST `tour_cost`, and `optimal_cost` when available.

**Possible refutation.** H5 is a claim about the scope of a theorem, not an empirical performance claim. It is unsupported to cite the 2-approximation guarantee when the metric condition fails. Observed ratios on non-metric inputs may be below or above 2; neither outcome restores the guarantee.
