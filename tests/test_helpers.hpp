#pragma once

#include "generator.hpp"
#include "tsp.hpp"
#include "validation.hpp"

#include <cmath>
#include <vector>

inline routeopt::DistanceMatrix matrix_from_rows(const std::vector<std::vector<double>>& rows) {
    const std::size_t n = rows.size();
    routeopt::DistanceMatrix dist(n);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            dist(i, j) = rows[i][j];
        }
    }
    return dist;
}

inline routeopt::DistanceMatrix complete_equal(std::size_t n, double weight) {
    routeopt::DistanceMatrix dist(n);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            dist(i, j) = (i == j) ? 0.0 : weight;
        }
    }
    return dist;
}

inline bool tours_equal(const std::vector<int>& a, const std::vector<int>& b) {
    return a == b;
}
