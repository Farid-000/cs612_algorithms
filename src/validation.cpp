#include "validation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace routeopt {

ValidationReport validate_instance_size(std::size_t n) {
    ValidationReport report;
    if (n == 0) {
        report.ok = false;
        report.message = "instance size n=0 is invalid";
        return report;
    }
    report.ok = true;
    report.message = "ok";
    return report;
}

ValidationReport validate_matrix(const DistanceMatrix& dist, double tolerance) {
    ValidationReport report;
    const std::size_t n = dist.size();
    const auto size_check = validate_instance_size(n);
    if (!size_check.ok) {
        return size_check;
    }

    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            const double value = dist(i, j);
            if (!std::isfinite(value)) {
                report.ok = false;
                std::ostringstream oss;
                oss << "non-finite distance at (" << i << "," << j << ")";
                report.message = oss.str();
                return report;
            }
            if (value < -tolerance) {
                report.ok = false;
                std::ostringstream oss;
                oss << "negative distance at (" << i << "," << j << ")";
                report.message = oss.str();
                return report;
            }
            if (i == j && std::fabs(value) > tolerance) {
                report.ok = false;
                std::ostringstream oss;
                oss << "nonzero diagonal at (" << i << "," << j << ")";
                report.message = oss.str();
                return report;
            }
            if (!nearly_equal(value, dist(j, i), tolerance)) {
                report.ok = false;
                std::ostringstream oss;
                oss << "asymmetric distances at (" << i << "," << j << ") and ("
                    << j << "," << i << ")";
                report.message = oss.str();
                return report;
            }
        }
    }

    report.ok = true;
    report.message = "ok";
    return report;
}

double tour_cost(const DistanceMatrix& dist, const std::vector<int>& tour) {
    if (tour.size() < 2) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    double cost = 0.0;
    for (std::size_t i = 0; i + 1 < tour.size(); ++i) {
        const int a = tour[i];
        const int b = tour[i + 1];
        if (a < 0 || b < 0 ||
            static_cast<std::size_t>(a) >= dist.size() ||
            static_cast<std::size_t>(b) >= dist.size()) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        cost += dist(static_cast<std::size_t>(a), static_cast<std::size_t>(b));
    }
    return cost;
}

ValidationReport validate_tour(const DistanceMatrix& dist,
                               const std::vector<int>& tour,
                               double reported_cost,
                               double tolerance) {
    ValidationReport report;
    const std::size_t n = dist.size();
    if (n == 0) {
        report.message = "cannot validate a tour on an empty instance";
        return report;
    }
    if (tour.size() != n + 1) {
        std::ostringstream oss;
        oss << "tour length must be n+1=" << (n + 1) << ", got " << tour.size();
        report.message = oss.str();
        return report;
    }
    if (tour.front() != 0 || tour.back() != 0) {
        report.message = "tour must start and end at depot 0";
        return report;
    }

    std::vector<int> seen(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        const int city = tour[i];
        if (city < 0 || static_cast<std::size_t>(city) >= n) {
            std::ostringstream oss;
            oss << "tour index out of range: " << city;
            report.message = oss.str();
            return report;
        }
        if (seen[static_cast<std::size_t>(city)] != 0) {
            std::ostringstream oss;
            oss << "location " << city << " is visited more than once";
            report.message = oss.str();
            return report;
        }
        seen[static_cast<std::size_t>(city)] = 1;
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (seen[i] == 0) {
            std::ostringstream oss;
            oss << "location " << i << " is missing from the tour";
            report.message = oss.str();
            return report;
        }
    }

    const double recomputed = tour_cost(dist, tour);
    if (!std::isfinite(recomputed) || !std::isfinite(reported_cost) ||
        !nearly_equal(recomputed, reported_cost, tolerance)) {
        std::ostringstream oss;
        oss << "reported tour cost " << reported_cost
            << " does not match independent recomputation " << recomputed;
        report.message = oss.str();
        return report;
    }

    report.ok = true;
    report.message = "ok";
    return report;
}

MetricCheckResult check_triangle_inequality(const DistanceMatrix& dist,
                                            double tolerance) {
    MetricCheckResult result;
    const std::size_t n = dist.size();
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            for (std::size_t k = 0; k < n; ++k) {
                const double lhs = dist(i, j);
                const double rhs = dist(i, k) + dist(k, j);
                if (lhs > rhs + tolerance * std::max(1.0, std::fabs(rhs))) {
                    result.is_metric = false;
                    result.has_violation = true;
                    result.i = static_cast<int>(i);
                    result.j = static_cast<int>(j);
                    result.k = static_cast<int>(k);
                    result.lhs = lhs;
                    result.rhs = rhs;
                    std::ostringstream oss;
                    oss << "triangle inequality violated: D[" << i << "][" << j
                        << "]=" << lhs << " > D[" << i << "][" << k << "]+D["
                        << k << "][" << j << "]=" << rhs;
                    result.message = oss.str();
                    return result;
                }
            }
        }
    }
    result.is_metric = true;
    result.has_violation = false;
    result.message = "triangle inequality holds within tolerance";
    return result;
}

std::optional<double> approximation_ratio(double tour_cost_value, double optimal_cost,
                                          double tolerance) {
    if (!std::isfinite(tour_cost_value) || !std::isfinite(optimal_cost)) {
        return std::nullopt;
    }
    if (optimal_cost < 0.0) {
        return std::nullopt;
    }
    if (nearly_equal(optimal_cost, 0.0, tolerance)) {
        if (nearly_equal(tour_cost_value, 0.0, tolerance)) {
            return 1.0;
        }
        return std::nullopt;
    }
    return tour_cost_value / optimal_cost;
}

std::optional<double> optimality_gap_percent(double tour_cost_value, double optimal_cost,
                                             double tolerance) {
    if (!std::isfinite(tour_cost_value) || !std::isfinite(optimal_cost)) {
        return std::nullopt;
    }
    if (nearly_equal(optimal_cost, 0.0, tolerance)) {
        if (nearly_equal(tour_cost_value, 0.0, tolerance)) {
            return 0.0;
        }
        return std::nullopt;
    }
    return 100.0 * (tour_cost_value - optimal_cost) / optimal_cost;
}

}  // namespace routeopt
