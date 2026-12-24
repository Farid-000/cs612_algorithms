#include "generator.hpp"
#include "json_util.hpp"
#include "matrix_io.hpp"
#include "validation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace routeopt {
namespace {

using Coord = std::pair<double, double>;

double euclidean(const Coord& a, const Coord& b) {
    const double dx = a.first - b.first;
    const double dy = a.second - b.second;
    return std::hypot(dx, dy);
}

DistanceMatrix distances_from_coords(const std::vector<Coord>& coords) {
    const std::size_t n = coords.size();
    DistanceMatrix dist(n);
    for (std::size_t i = 0; i < n; ++i) {
        dist(i, i) = 0.0;
        for (std::size_t j = i + 1; j < n; ++j) {
            const double d = euclidean(coords[i], coords[j]);
            dist(i, j) = d;
            dist(j, i) = d;
        }
    }
    return dist;
}

std::vector<Coord> uniform_coords(const GeneratorConfig& config, std::mt19937_64& rng) {
    std::uniform_real_distribution<double> uni(0.0, config.square_size);
    std::vector<Coord> coords;
    coords.reserve(config.n);
    for (std::size_t i = 0; i < config.n; ++i) {
        coords.emplace_back(uni(rng), uni(rng));
    }
    return coords;
}

std::vector<Coord> clustered_coords(const GeneratorConfig& config, std::mt19937_64& rng) {
    const int clusters = config.cluster_count > 0
                             ? config.cluster_count
                             : std::max(2, static_cast<int>(std::lround(std::sqrt(static_cast<double>(config.n)))));
    std::uniform_real_distribution<double> center_dist(0.0, config.square_size);
    std::normal_distribution<double> offset(0.0, config.cluster_spread);

    std::vector<Coord> centers;
    centers.reserve(static_cast<std::size_t>(clusters));
    for (int c = 0; c < clusters; ++c) {
        centers.emplace_back(center_dist(rng), center_dist(rng));
    }

    std::vector<Coord> coords;
    coords.reserve(config.n);
    for (std::size_t i = 0; i < config.n; ++i) {
        const Coord& center = centers[i % centers.size()];
        coords.emplace_back(center.first + offset(rng), center.second + offset(rng));
    }
    return coords;
}

std::vector<Coord> grid_coords(const GeneratorConfig& config, std::mt19937_64& rng) {
    const std::size_t n = config.n;
    std::size_t side = 1;
    while (side * side < n) {
        ++side;
    }

    std::vector<Coord> lattice;
    lattice.reserve(side * side);
    const double spacing = (side <= 1) ? 0.0 : config.square_size / static_cast<double>(side - 1);
    for (std::size_t r = 0; r < side; ++r) {
        for (std::size_t c = 0; c < side; ++c) {
            lattice.emplace_back(static_cast<double>(c) * spacing,
                                 static_cast<double>(r) * spacing);
        }
    }

    std::shuffle(lattice.begin(), lattice.end(), rng);
    lattice.resize(n);

    if (config.grid_jitter > 0.0) {
        std::uniform_real_distribution<double> jitter(-config.grid_jitter, config.grid_jitter);
        for (auto& p : lattice) {
            p.first += jitter(rng);
            p.second += jitter(rng);
        }
    }
    return lattice;
}

void force_triangle_violation(DistanceMatrix& dist, double margin, MetricCheckResult& check) {
    const std::size_t n = dist.size();
    if (n < 3) {
        throw std::runtime_error("engineered non-metric instances require n >= 3");
    }

    // Inflate a single undirected edge so that the path through an intermediate
    // vertex becomes strictly cheaper, guaranteeing a triangle-inequality violation.
    const std::size_t i = 0;
    const std::size_t j = 1;
    const std::size_t k = 2;
    const double inflated = dist(i, k) + dist(k, j) + std::max(margin, 1e-6);
    dist(i, j) = inflated;
    dist(j, i) = inflated;

    check = check_triangle_inequality(dist);
    if (!check.has_violation) {
        throw std::runtime_error("failed to engineer a triangle-inequality violation");
    }
}

std::string make_instance_id(const std::string& family, std::size_t n, std::uint64_t seed) {
    std::ostringstream oss;
    oss << family << "_n" << n << "_seed" << seed;
    return oss.str();
}

}  // namespace

std::string family_to_string(InstanceFamily family) {
    switch (family) {
        case InstanceFamily::UniformMetric: return "uniform_metric";
        case InstanceFamily::ClusteredMetric: return "clustered_metric";
        case InstanceFamily::GridMetric: return "grid_metric";
        case InstanceFamily::EngineeredNonMetric: return "engineered_non_metric";
    }
    return "unknown";
}

bool parse_family(const std::string& name, InstanceFamily& family) {
    if (name == "uniform_metric") {
        family = InstanceFamily::UniformMetric;
        return true;
    }
    if (name == "clustered_metric") {
        family = InstanceFamily::ClusteredMetric;
        return true;
    }
    if (name == "grid_metric") {
        family = InstanceFamily::GridMetric;
        return true;
    }
    if (name == "engineered_non_metric") {
        family = InstanceFamily::EngineeredNonMetric;
        return true;
    }
    return false;
}

GeneratedInstance generate_instance(const GeneratorConfig& config) {
    if (config.n == 0) {
        throw std::runtime_error("cannot generate an instance with n=0");
    }
    if (!(config.square_size > 0.0)) {
        throw std::runtime_error("square_size must be positive");
    }

    GeneratedInstance instance;
    instance.config = config;
    instance.family_name = family_to_string(config.family);
    instance.instance_id = make_instance_id(instance.family_name, config.n, config.seed);

    std::mt19937_64 rng(config.seed);

    if (config.family == InstanceFamily::EngineeredNonMetric) {
        instance.coordinates = uniform_coords(config, rng);
        instance.matrix = distances_from_coords(instance.coordinates);
        force_triangle_violation(instance.matrix, config.violation_margin, instance.metric_check);
        instance.metric_status = "non_metric_engineered";
        instance.coordinates.clear();  // distances are no longer Euclidean
        return instance;
    }

    if (config.family == InstanceFamily::UniformMetric) {
        instance.coordinates = uniform_coords(config, rng);
    } else if (config.family == InstanceFamily::ClusteredMetric) {
        instance.coordinates = clustered_coords(config, rng);
    } else if (config.family == InstanceFamily::GridMetric) {
        instance.coordinates = grid_coords(config, rng);
    } else {
        throw std::runtime_error("unknown instance family");
    }

    instance.matrix = distances_from_coords(instance.coordinates);
    instance.metric_status = "metric_by_construction";
    instance.metric_check = check_triangle_inequality(instance.matrix);
    if (!instance.metric_check.is_metric) {
        throw std::runtime_error("Euclidean instance failed the metric check: " +
                                 instance.metric_check.message);
    }
    return instance;
}

void write_instance(const GeneratedInstance& instance, const std::string& output_dir) {
    namespace fs = std::filesystem;
    fs::create_directories(output_dir);

    const fs::path dir(output_dir);
    const fs::path matrix_path = dir / "matrix.csv";
    const fs::path meta_path = dir / "instance.json";
    save_matrix_csv(instance.matrix, matrix_path.string());

    std::ofstream out(meta_path);
    if (!out) {
        throw std::runtime_error("failed to write " + meta_path.string());
    }

    out << "{\n";
    out << "  \"schema_version\": \"1.0\",\n";
    out << "  \"instance_id\": \"" << json_escape(instance.instance_id) << "\",\n";
    out << "  \"family\": \"" << json_escape(instance.family_name) << "\",\n";
    out << "  \"n\": " << instance.config.n << ",\n";
    out << "  \"seed\": " << instance.config.seed << ",\n";
    out << "  \"metric_status\": \"" << json_escape(instance.metric_status) << "\",\n";
    out << "  \"generator_version\": \"" << kGeneratorVersion << "\",\n";
    out << "  \"square_size\": " << json_number(instance.config.square_size) << ",\n";
    out << "  \"matrix_file\": \"matrix.csv\",\n";
    out << "  \"csv_delimiter\": \",\",\n";
    out << "  \"csv_precision\": \"max_digits10\"";
    if (instance.metric_check.has_violation) {
        out << ",\n  \"triangle_violation\": {"
            << "\"i\": " << instance.metric_check.i << ", "
            << "\"j\": " << instance.metric_check.j << ", "
            << "\"k\": " << instance.metric_check.k << ", "
            << "\"lhs\": " << json_number(instance.metric_check.lhs) << ", "
            << "\"rhs\": " << json_number(instance.metric_check.rhs) << "}";
    }
    out << "\n}\n";
}

}  // namespace routeopt
