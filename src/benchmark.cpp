#include "benchmark.hpp"

#include <chrono>

namespace routeopt {

bool is_known_algorithm(const std::string& algorithm) {
    return algorithm == "brute_force" || algorithm == "held_karp" ||
           algorithm == "mst_double_tree" || algorithm == "nearest_neighbor";
}

TSPResult run_algorithm(const std::string& algorithm,
                        const DistanceMatrix& dist,
                        const AlgorithmOptions& options) {
    if (algorithm == "brute_force") {
        return brute_force(dist, options);
    }
    if (algorithm == "held_karp") {
        return held_karp(dist, options);
    }
    if (algorithm == "mst_double_tree") {
        return mst_double_tree(dist, options);
    }
    if (algorithm == "nearest_neighbor") {
        return nearest_neighbor(dist, options);
    }
    return make_failure("error", "unknown algorithm: " + algorithm);
}

TimedResult run_algorithm_timed(const std::string& algorithm,
                                const DistanceMatrix& dist,
                                const AlgorithmOptions& options) {
    TimedResult timed;
    const auto start = std::chrono::steady_clock::now();
    timed.result = run_algorithm(algorithm, dist, options);
    const auto end = std::chrono::steady_clock::now();
    timed.algorithm_runtime_ms =
        std::chrono::duration<double, std::milli>(end - start).count();
    return timed;
}

}  // namespace routeopt
