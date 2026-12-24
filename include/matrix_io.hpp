#pragma once

#include "tsp.hpp"

#include <string>

namespace routeopt {

// CSV format: n lines, each with n comma-separated IEEE-754 doubles.
// Values are written with max_digits10 precision. No header row.
DistanceMatrix load_matrix_csv(const std::string& path);
void save_matrix_csv(const DistanceMatrix& dist, const std::string& path);

std::string matrix_to_csv_string(const DistanceMatrix& dist);

}  // namespace routeopt
