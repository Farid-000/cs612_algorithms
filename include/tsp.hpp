#pragma once

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace routeopt {

// Default absolute/relative tolerance used for floating-point comparisons.
inline constexpr double kDefaultTolerance = 1e-9;

// Default Held–Karp DP memory budget (1 GiB). Allocation is refused above this.
inline constexpr std::size_t kDefaultMemoryBudgetBytes = 1ULL << 30;

struct TSPResult {
    std::vector<int> tour;
    double total_cost = 0.0;
    bool success = false;
    std::string status = "error";
    std::string message;
};

struct AlgorithmOptions {
    double tolerance = kDefaultTolerance;
    std::size_t memory_budget_bytes = kDefaultMemoryBudgetBytes;
    long timeout_ms = 0;  // 0 means unlimited
};

class DistanceMatrix {
public:
    DistanceMatrix() : n_(0) {}

    explicit DistanceMatrix(std::size_t n)
        : n_(n), data_(n * n, 0.0) {}

    std::size_t size() const { return n_; }

    double operator()(std::size_t i, std::size_t j) const {
        return data_[i * n_ + j];
    }

    double& operator()(std::size_t i, std::size_t j) {
        return data_[i * n_ + j];
    }

    const std::vector<double>& data() const { return data_; }
    std::vector<double>& data() { return data_; }

private:
    std::size_t n_;
    std::vector<double> data_;
};

inline bool nearly_equal(double a, double b, double tol = kDefaultTolerance) {
    if (a == b) {
        return true;
    }
    const double diff = std::fabs(a - b);
    const double scale = std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
    return diff <= tol * scale;
}

inline bool less_with_tol(double a, double b, double tol = kDefaultTolerance) {
    return a < b && !nearly_equal(a, b, tol);
}

inline TSPResult make_failure(const std::string& status, const std::string& message) {
    TSPResult result;
    result.success = false;
    result.status = status;
    result.message = message;
    result.total_cost = std::numeric_limits<double>::quiet_NaN();
    return result;
}

}  // namespace routeopt
