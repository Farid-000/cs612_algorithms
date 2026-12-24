# Algorithms

This note records the mathematical model and the implementation decisions used by RouteOpt.

## Problem model

The input is a complete undirected weighted graph given by an `n × n` distance matrix `D`. Location `0` is the depot. A feasible solution is a closed tour

```
0 → v1 → v2 → … → v(n-1) → 0
```

that visits every location exactly once. The objective is to minimize the sum of the traversed edge costs.

Structural assumptions enforced for every algorithm:

- `D[i][j] = D[j][i]`
- `D[i][j] ≥ 0`
- `D[i][i] = 0`
- every pair has a finite distance

The triangle inequality is **not** required for a matrix to be accepted. It is required only for claims that rely on the metric-TSP approximation guarantee.

Tie-breaking is deterministic: when candidate locations have equal cost, the lowest index is selected.

## Common interface

All four solvers receive the same `DistanceMatrix` and return a `TSPResult` containing the tour, independently meaningful status fields, and a reported cost. Tour cost is always recomputed from the matrix after the algorithm returns.

Special cases:

- `n = 1` returns tour `[0, 0]` with cost `0`.
- `n = 2` returns tour `[0, 1, 0]`.
- `n = 0` and structurally invalid matrices are rejected as `invalid_input`.

## Brute-force enumeration

The depot is fixed. The solver enumerates every permutation of `{1, …, n-1}` in lexicographic order using `std::next_permutation`, evaluates the closed-tour cost, and retains a strictly cheaper tour. Equal-cost tours discovered later are ignored, so the first optimum in lexicographic order is kept.

Complexity: time `O(n!)`, auxiliary space `O(n)`. The implementation reuses tour buffers and does not allocate inside the permutation loop.

## Held–Karp subset dynamic programming

Non-depot cities `{1, …, n-1}` are represented by an `(n-1)`-bit mask. The state `DP[mask][j]` is the minimum cost of a path that starts at depot `0`, visits exactly the cities in `mask`, and ends at city `j`.

Base case:

```
DP[{j}][j] = D[0][j]
```

Recurrence:

```
DP[S][j] = min_{i in S \ {j}} DP[S \ {j}][i] + D[i][j]
```

The closed-tour optimum is

```
min_j DP[ALL][j] + D[j][0]
```

Predecessor indices are stored for every state. Reconstruction walks those predecessors from the best final city back to the depot. If two predecessors give the same candidate cost, the scan order keeps the first (lowest) index because a replacement occurs only on a strictly smaller value.

Before allocation, the implementation estimates

```
2^(n-1) * n * (sizeof(double) + sizeof(int))
```

and refuses the instance with `memory_limit` if the estimate exceeds the configured budget. The problem size is never silently reduced, and Held–Karp never returns an approximate substitute.

Complexity: time `O(n^2 2^n)`, space `O(n 2^n)`.

## MST Double-Tree approximation

1. Build an MST of the complete graph with Prim’s `O(n^2)` adjacency-matrix algorithm.
2. Store an undirected adjacency list for the tree.
3. Run a DFS from depot `0`, visiting children in increasing index order.
4. Record vertices in preorder and close the tour by returning to `0`.

### Relation to the doubled-tree Euler tour

The textbook description duplicates every MST edge, producing an Eulerian multigraph, walks an Euler tour, and shortcuts repeated vertices. A DFS preorder listing is the first-visit sequence of that Euler walk: the walk enters each subtree, explores it, and returns along the duplicated edges. Recording a vertex only on first visit is exactly the shortcutting step.

On a complete metric instance the guarantee is

```
C(MST-Double-Tree) ≤ 2 · w(MST) ≤ 2 · OPT
```

The proof uses `w(MST) ≤ OPT` and the triangle inequality during shortcutting. RouteOpt still returns the actual tour cost on non-metric inputs, but it does **not** claim the factor-2 guarantee in that case.

Complexity: time `O(n^2)`, auxiliary space `O(n)`.

## Nearest Neighbor

The heuristic starts at the depot and repeatedly moves to the nearest unvisited city, breaking ties by lowest index. After every city has been visited, it returns to the depot.

Complexity: time `O(n^2)`, auxiliary space `O(n)`.

Nearest Neighbor produces a feasible tour for a valid complete instance. It has no optimality guarantee and no constant-factor approximation guarantee in this project.

## Numerical policy

Distances and costs are IEEE-754 `double` values. Comparisons use a configurable tolerance, default `1e-9`. The project does not compile with `-ffast-math`.
