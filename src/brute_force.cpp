#include "algorithms.hpp"
#include "validation.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <numeric>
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

TSPResult brute_force(const DistanceMatrix& dist) {
    return brute_force(dist, AlgorithmOptions{});
}

TSPResult brute_force(const DistanceMatrix& dist, const AlgorithmOptions& options) {
    const auto matrix_check = validate_matrix(dist, options.tolerance);
    if (!matrix_check.ok) {
        return make_failure("invalid_input", matrix_check.message);
    }

    const std::size_t n = dist.size();
    if (n == 1) {
        TSPResult result;
        result.tour = {0, 0};
        result.total_cost = 0.0;
        result.success = true;
        result.status = "success";
        result.message = "trivial instance";
        return result;
    }

    // Enumerate permutations of {1, ..., n-1} in lexicographic order.
    // The first strictly better tour is retained; later equal-cost tours are ignored,
    // which yields a deterministic lowest-index / lexicographic tie break.
    std::vector<int> perm(n - 1);
    std::iota(perm.begin(), perm.end(), 1);

    std::vector<int> current_tour(n + 1, 0);
    std::vector<int> best_tour(n + 1, 0);
    double best_cost = std::numeric_limits<double>::infinity();

    const auto start = std::chrono::steady_clock::now();
    std::size_t iterations = 0;

    do {
        current_tour[0] = 0;
        for (std::size_t i = 0; i < perm.size(); ++i) {
            current_tour[i + 1] = perm[i];
        }
        current_tour[n] = 0;

        double cost = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            cost += dist(static_cast<std::size_t>(current_tour[i]),
                         static_cast<std::size_t>(current_tour[i + 1]));
        }

        if (cost < best_cost) {
            best_cost = cost;
            best_tour = current_tour;
        }

        ++iterations;
        if ((iterations & 0x3FFFu) == 0 && timed_out(start, options.timeout_ms)) {
            return make_failure("timeout", "brute-force enumeration exceeded the time limit");
        }
    } while (std::next_permutation(perm.begin(), perm.end()));

    TSPResult result;
    result.tour = std::move(best_tour);
    result.total_cost = best_cost;
    result.success = true;
    result.status = "success";
    result.message = "optimal tour by exhaustive enumeration";
    return result;
}

}  // namespace routeopt
