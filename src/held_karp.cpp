#include "algorithms.hpp"
#include "validation.hpp"

#include <chrono>
#include <cstdint>
#include <limits>
#include <sstream>
#include <vector>

namespace routeopt {
namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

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

bool held_karp_memory_estimate(std::size_t n, std::size_t& bytes_out, std::string& error) {
    bytes_out = 0;
    if (n == 0) {
        error = "n=0 is invalid";
        return false;
    }
    if (n == 1) {
        bytes_out = 0;
        return true;
    }

    const std::size_t m = n - 1;  // non-depot cities
    if (m >= 63) {
        error = "Held-Karp subset count overflows for this n";
        return false;
    }

    const std::uint64_t mask_count = 1ULL << m;
    // DP values and predecessor indices, both sized [2^(n-1)][n].
    const std::uint64_t cells = mask_count * static_cast<std::uint64_t>(n);
    if (n != 0 && cells / n != mask_count) {
        error = "Held-Karp allocation size overflow";
        return false;
    }

    const std::uint64_t bytes =
        cells * (sizeof(double) + sizeof(int)) + 64;  // small bookkeeping slack
    if (bytes > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
        error = "Held-Karp allocation size does not fit in size_t";
        return false;
    }
    bytes_out = static_cast<std::size_t>(bytes);
    return true;
}

TSPResult held_karp(const DistanceMatrix& dist) {
    return held_karp(dist, AlgorithmOptions{});
}

TSPResult held_karp(const DistanceMatrix& dist, const AlgorithmOptions& options) {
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
    if (n == 2) {
        TSPResult result;
        result.tour = {0, 1, 0};
        result.total_cost = dist(0, 1) + dist(1, 0);
        result.success = true;
        result.status = "success";
        result.message = "two-location instance";
        return result;
    }

    std::size_t estimated_bytes = 0;
    std::string estimate_error;
    if (!held_karp_memory_estimate(n, estimated_bytes, estimate_error)) {
        return make_failure("memory_limit", estimate_error);
    }
    if (estimated_bytes > options.memory_budget_bytes) {
        std::ostringstream oss;
        oss << "Held-Karp requires about " << estimated_bytes
            << " bytes, exceeding the memory budget of "
            << options.memory_budget_bytes << " bytes";
        return make_failure("memory_limit", oss.str());
    }

    const int m = static_cast<int>(n - 1);
    if (m >= 32) {
        return make_failure("memory_limit",
                            "Held-Karp is refused for n>32 because the subset table is infeasible");
    }
    const std::uint32_t mask_count = 1u << m;
    const std::size_t table_size = static_cast<std::size_t>(mask_count) * n;

    std::vector<double> dp;
    std::vector<int> parent;
    try {
        dp.assign(table_size, kInf);
        parent.assign(table_size, -1);
    } catch (const std::bad_alloc&) {
        return make_failure("memory_limit", "Held-Karp DP allocation failed");
    }

    auto index = [n](std::uint32_t mask, std::size_t city) {
        return static_cast<std::size_t>(mask) * n + city;
    };

    // Base case: DP[{j}][j] = D[0][j] for each non-depot city j.
    for (int bit = 0; bit < m; ++bit) {
        const std::uint32_t mask = 1u << bit;
        const std::size_t city = static_cast<std::size_t>(bit + 1);
        dp[index(mask, city)] = dist(0, city);
        parent[index(mask, city)] = 0;
    }

    const auto start = std::chrono::steady_clock::now();

    for (std::uint32_t mask = 1; mask < mask_count; ++mask) {
        if ((mask & (mask - 1u)) == 0) {
            continue;  // singleton subsets already filled
        }
        if ((mask & 0xFFu) == 0 && timed_out(start, options.timeout_ms)) {
            return make_failure("timeout", "Held-Karp DP exceeded the time limit");
        }

        for (int j_bit = 0; j_bit < m; ++j_bit) {
            const std::uint32_t j_flag = 1u << j_bit;
            if ((mask & j_flag) == 0) {
                continue;
            }
            const std::size_t j = static_cast<std::size_t>(j_bit + 1);
            const std::uint32_t prev = mask ^ j_flag;

            double best = kInf;
            int best_pred = -1;
            // Increasing predecessor index implements lowest-index tie-breaking.
            for (int i_bit = 0; i_bit < m; ++i_bit) {
                const std::uint32_t i_flag = 1u << i_bit;
                if ((prev & i_flag) == 0) {
                    continue;
                }
                const std::size_t i = static_cast<std::size_t>(i_bit + 1);
                const double candidate = dp[index(prev, i)] + dist(i, j);
                if (candidate < best) {
                    best = candidate;
                    best_pred = static_cast<int>(i);
                }
            }
            dp[index(mask, j)] = best;
            parent[index(mask, j)] = best_pred;
        }
    }

    const std::uint32_t full = mask_count - 1u;
    double best_cost = kInf;
    int best_end = -1;
    for (int j_bit = 0; j_bit < m; ++j_bit) {
        const std::size_t j = static_cast<std::size_t>(j_bit + 1);
        const double candidate = dp[index(full, j)] + dist(j, 0);
        if (candidate < best_cost) {
            best_cost = candidate;
            best_end = static_cast<int>(j);
        }
    }

    if (best_end < 0 || !std::isfinite(best_cost)) {
        return make_failure("error", "Held-Karp failed to identify a finite optimal tour");
    }

    std::vector<int> reverse_path;
    reverse_path.reserve(n);
    std::uint32_t mask = full;
    int city = best_end;
    while (city != 0) {
        reverse_path.push_back(city);
        const int pred = parent[index(mask, static_cast<std::size_t>(city))];
        if (pred < 0) {
            return make_failure("error", "Held-Karp predecessor reconstruction failed");
        }
        mask ^= (1u << (city - 1));
        city = pred;
    }

    TSPResult result;
    result.tour.reserve(n + 1);
    result.tour.push_back(0);
    for (auto it = reverse_path.rbegin(); it != reverse_path.rend(); ++it) {
        result.tour.push_back(*it);
    }
    result.tour.push_back(0);
    result.total_cost = best_cost;
    result.success = true;
    result.status = "success";
    result.message = "optimal tour by Held-Karp subset DP";
    return result;
}

}  // namespace routeopt
