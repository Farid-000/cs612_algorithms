#include "algorithms.hpp"
#include "validation.hpp"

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

TSPResult nearest_neighbor(const DistanceMatrix& dist) {
    return nearest_neighbor(dist, AlgorithmOptions{});
}

TSPResult nearest_neighbor(const DistanceMatrix& dist, const AlgorithmOptions& options) {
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
    std::vector<char> visited(n, 0);
    result.tour.reserve(n + 1);
    result.tour.push_back(0);
    visited[0] = 1;
    std::size_t current = 0;

    for (std::size_t step = 1; step < n; ++step) {
        int best_city = -1;
        double best_dist = std::numeric_limits<double>::infinity();
        // Scan in increasing index order so equal distances keep the lowest index.
        for (std::size_t candidate = 0; candidate < n; ++candidate) {
            if (visited[candidate]) {
                continue;
            }
            const double d = dist(current, candidate);
            if (best_city < 0 || d < best_dist) {
                best_dist = d;
                best_city = static_cast<int>(candidate);
            }
        }
        if (best_city < 0) {
            return make_failure("error", "nearest neighbor failed to find an unvisited city");
        }
        visited[static_cast<std::size_t>(best_city)] = 1;
        result.tour.push_back(best_city);
        current = static_cast<std::size_t>(best_city);
        if (timed_out(start, options.timeout_ms)) {
            return make_failure("timeout", "nearest neighbor exceeded the time limit");
        }
    }

    result.tour.push_back(0);
    result.total_cost = tour_cost(dist, result.tour);
    result.success = true;
    result.status = "success";
    result.message = "nearest-neighbor greedy tour; no optimality guarantee";
    return result;
}

}  // namespace routeopt
