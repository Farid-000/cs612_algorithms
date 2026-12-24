#pragma once

#include "algorithms.hpp"
#include "tsp.hpp"

#include <string>

namespace routeopt {

struct TimedResult {
    TSPResult result;
    double algorithm_runtime_ms = 0.0;
};

// Dispatch by algorithm identifier. Timing covers algorithm execution only.
TimedResult run_algorithm_timed(const std::string& algorithm,
                                const DistanceMatrix& dist,
                                const AlgorithmOptions& options);

bool is_known_algorithm(const std::string& algorithm);

TSPResult run_algorithm(const std::string& algorithm,
                        const DistanceMatrix& dist,
                        const AlgorithmOptions& options);

}  // namespace routeopt
