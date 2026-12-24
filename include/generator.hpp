#pragma once

#include "tsp.hpp"
#include "validation.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace routeopt {

inline constexpr const char* kGeneratorVersion = "1.0";

enum class InstanceFamily {
    UniformMetric,
    ClusteredMetric,
    GridMetric,
    EngineeredNonMetric
};

struct GeneratorConfig {
    InstanceFamily family = InstanceFamily::UniformMetric;
    std::size_t n = 10;
    std::uint64_t seed = 42;
    double square_size = 1000.0;
    int cluster_count = 0;          // 0 => automatic
    double cluster_spread = 40.0;
    double grid_jitter = 0.0;       // 0 => regular grid; >0 => irregular
    double violation_margin = 5.0;
};

struct GeneratedInstance {
    DistanceMatrix matrix;
    GeneratorConfig config;
    std::string instance_id;
    std::string family_name;
    std::string metric_status;
    MetricCheckResult metric_check;
    std::vector<std::pair<double, double>> coordinates;  // empty for non-metric
};

std::string family_to_string(InstanceFamily family);
bool parse_family(const std::string& name, InstanceFamily& family);

GeneratedInstance generate_instance(const GeneratorConfig& config);

void write_instance(const GeneratedInstance& instance, const std::string& output_dir);

}  // namespace routeopt
