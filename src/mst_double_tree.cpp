#include "algorithms.hpp"
#include "validation.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <vector>

namespace routeopt {
namespace {

bool timed_out(const std::chrono::steady_clock::time_point& start, long timeout_ms) {
    if (timeout_ms <= 0) {
        return false;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - start)
                             .count();
    return elapsed >= timeout_ms;
}

}  // namespace

TSPResult mst_double_tree(const DistanceMatrix& dist) {
    return mst_double_tree(dist, AlgorithmOptions{});
}

TSPResult mst_double_tree(const DistanceMatrix& dist, const AlgorithmOptions& options) {
    const auto matrix_check = validate_matrix(dist, options.tolerance);
    if (!matrix_check.ok) {
        return make_failure("invalid_input", matrix_check.message);
    }

    const std::size_t n = dist.size();
    TSPResult result;
    if (n == 1) {
        result.tour = {0, 0};
        result.total_cost = 0.0;
        result.success = true;
        result.status = "success";
        result.message = "trivial instance";
        return result;
    }

    const auto start = std::chrono::steady_clock::now();
    const double inf = std::numeric_limits<double>::infinity();

    // Prim's algorithm on a dense adjacency-matrix graph, O(n^2).
    // Tie-breaking: among equal key values, the lowest vertex index is selected.
    std::vector<double> key(n, inf);
    std::vector<int> parent(n, -1);
    std::vector<char> in_tree(n, 0);
    key[0] = 0.0;

    for (std::size_t added = 0; added < n; ++added) {
        int u = -1;
        double best_key = inf;
        for (std::size_t v = 0; v < n; ++v) {
            if (!in_tree[v] && key[v] < best_key) {
                best_key = key[v];
                u = static_cast<int>(v);
            }
        }
        if (u < 0) {
            return make_failure("error", "Prim MST failed to select the next vertex");
        }
        in_tree[static_cast<std::size_t>(u)] = 1;
        for (std::size_t v = 0; v < n; ++v) {
            if (in_tree[v]) {
                continue;
            }
            const double weight = dist(static_cast<std::size_t>(u), v);
            if (weight < key[v]) {
                key[v] = weight;
                parent[v] = u;
            }
        }
        if (timed_out(start, options.timeout_ms)) {
            return make_failure("timeout", "MST construction exceeded the time limit");
        }
    }

    std::vector<std::vector<int>> adj(n);
    for (std::size_t v = 1; v < n; ++v) {
        if (parent[v] < 0) {
            return make_failure("error", "MST is missing a parent pointer");
        }
        const int p = parent[v];
        adj[static_cast<std::size_t>(p)].push_back(static_cast<int>(v));
        adj[v].push_back(p);
    }
    for (auto& neighbors : adj) {
        std::sort(neighbors.begin(), neighbors.end());  // lowest-index child first
    }

    // DFS preorder from the depot records first visits. This is equivalent to an
    // Euler walk of the doubled tree followed by shortcutting repeated vertices:
    // each first visit corresponds to the first time the Euler tour enters a vertex.
    std::vector<int> order;
    order.reserve(n);
    std::vector<char> seen(n, 0);
    std::vector<std::pair<int, std::size_t>> stack;
    stack.push_back({0, 0});
    seen[0] = 1;
    order.push_back(0);

    while (!stack.empty()) {
        auto& frame = stack.back();
        const int u = frame.first;
        auto& next_child = frame.second;
        if (next_child >= adj[static_cast<std::size_t>(u)].size()) {
            stack.pop_back();
            continue;
        }
        const int v = adj[static_cast<std::size_t>(u)][next_child++];
        if (seen[static_cast<std::size_t>(v)]) {
            continue;
        }
        seen[static_cast<std::size_t>(v)] = 1;
        order.push_back(v);
        stack.push_back({v, 0});
    }

    if (order.size() != n) {
        return make_failure("error", "MST preorder did not visit every location");
    }

    result.tour = order;
    result.tour.push_back(0);
    result.total_cost = tour_cost(dist, result.tour);
    result.success = true;
    result.status = "success";
    result.message = "MST double-tree tour via Prim + DFS preorder shortcutting";
    return result;
}

}  // namespace routeopt
