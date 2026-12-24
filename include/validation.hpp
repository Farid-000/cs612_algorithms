#pragma once

#include "tsp.hpp"

#include <optional>
#include <string>
#include <tuple>

namespace routeopt {

struct ValidationReport {
    bool ok = false;
    std::string message;
};

struct MetricCheckResult {
    bool is_metric = false;
    bool has_violation = false;
    int i = -1;
    int j = -1;
    int k = -1;
    double lhs = 0.0;
    double rhs = 0.0;
    std::string message;
};

// Structural validation: square dimensions are implicit in DistanceMatrix,
// plus finite values, symmetry, nonnegativity, and zero diagonal.
ValidationReport validate_matrix(const DistanceMatrix& dist,
                                 double tolerance = kDefaultTolerance);

// n = 0 is not representable as a useful instance and is rejected by callers
// that load matrices; this helper rejects n == 0 after construction checks.
ValidationReport validate_instance_size(std::size_t n);

ValidationReport validate_tour(const DistanceMatrix& dist,
                               const std::vector<int>& tour,
                               double reported_cost,
                               double tolerance = kDefaultTolerance);

double tour_cost(const DistanceMatrix& dist, const std::vector<int>& tour);

// O(n^3) triangle-inequality check. Optionally returns a violating triple (i,j,k)
// meaning D[i][j] > D[i][k] + D[k][j] + tolerance.
MetricCheckResult check_triangle_inequality(const DistanceMatrix& dist,
                                            double tolerance = kDefaultTolerance);

std::optional<double> approximation_ratio(double tour_cost_value, double optimal_cost,
                                          double tolerance = kDefaultTolerance);

std::optional<double> optimality_gap_percent(double tour_cost_value, double optimal_cost,
                                             double tolerance = kDefaultTolerance);

}  // namespace routeopt
