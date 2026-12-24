#pragma once

#include "tsp.hpp"

namespace routeopt {

TSPResult brute_force(const DistanceMatrix& dist);
TSPResult brute_force(const DistanceMatrix& dist, const AlgorithmOptions& options);

TSPResult held_karp(const DistanceMatrix& dist);
TSPResult held_karp(const DistanceMatrix& dist, const AlgorithmOptions& options);

TSPResult mst_double_tree(const DistanceMatrix& dist);
TSPResult mst_double_tree(const DistanceMatrix& dist, const AlgorithmOptions& options);

TSPResult nearest_neighbor(const DistanceMatrix& dist);
TSPResult nearest_neighbor(const DistanceMatrix& dist, const AlgorithmOptions& options);

// Estimate bytes required by Held–Karp DP tables for a problem of size n.
bool held_karp_memory_estimate(std::size_t n, std::size_t& bytes_out, std::string& error);

}  // namespace routeopt
