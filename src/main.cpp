#include "algorithms.hpp"
#include "benchmark.hpp"
#include "build_info.hpp"
#include "generator.hpp"
#include "json_util.hpp"
#include "matrix_io.hpp"
#include "tsp.hpp"
#include "validation.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using routeopt::AlgorithmOptions;
using routeopt::DistanceMatrix;
using routeopt::GeneratorConfig;
using routeopt::InstanceFamily;
using routeopt::TSPResult;
using routeopt::TimedResult;

void print_help() {
    std::cout
        << "RouteOpt TSP toolkit\n"
        << "Usage:\n"
        << "  routeopt generate --family <name> --n <int> --seed <int> --output <dir>\n"
        << "  routeopt solve --algorithm <id> --input <matrix.csv> [--timeout-ms N]\n"
        << "                 [--memory-budget-bytes N] [--tolerance T] [--human]\n"
        << "  routeopt validate --input <matrix.csv> [--check-metric] [--tolerance T]\n"
        << "  routeopt info\n"
        << "  routeopt help\n"
        << "\nAlgorithms: brute_force, held_karp, mst_double_tree, nearest_neighbor\n"
        << "Families: uniform_metric, clustered_metric, grid_metric, engineered_non_metric\n";
}

std::map<std::string, std::string> parse_flags(int argc, char** argv, int start) {
    std::map<std::string, std::string> flags;
    for (int i = start; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("--", 0) != 0) {
            throw std::runtime_error("unexpected argument: " + arg);
        }
        const std::string key = arg.substr(2);
        if (key == "human" || key == "check-metric") {
            flags[key] = "true";
            continue;
        }
        if (i + 1 >= argc) {
            throw std::runtime_error("missing value for --" + key);
        }
        flags[key] = argv[++i];
    }
    return flags;
}

std::string require_flag(const std::map<std::string, std::string>& flags, const std::string& key) {
    const auto it = flags.find(key);
    if (it == flags.end() || it->second.empty()) {
        throw std::runtime_error("missing required flag --" + key);
    }
    return it->second;
}

std::string optional_flag(const std::map<std::string, std::string>& flags,
                          const std::string& key,
                          const std::string& fallback) {
    const auto it = flags.find(key);
    if (it == flags.end()) {
        return fallback;
    }
    return it->second;
}

void emit_solve_json(const std::string& algorithm,
                     const TimedResult& timed,
                     bool validation_ok,
                     const std::string& validation_message,
                     bool human) {
    const TSPResult& result = timed.result;
    if (human) {
        std::cout << "algorithm: " << algorithm << "\n"
                  << "status: " << result.status << "\n"
                  << "success: " << (result.success ? "true" : "false") << "\n"
                  << "message: " << result.message << "\n"
                  << "algorithm_runtime_ms: " << timed.algorithm_runtime_ms << "\n"
                  << "validation_ok: " << (validation_ok ? "true" : "false") << "\n"
                  << "validation_message: " << validation_message << "\n";
        if (result.success) {
            std::cout << "tour_cost: " << result.total_cost << "\n"
                      << "tour:";
            for (int city : result.tour) {
                std::cout << ' ' << city;
            }
            std::cout << "\n";
        }
        return;
    }

    std::cout << "{\n";
    std::cout << "  \"algorithm\": \"" << routeopt::json_escape(algorithm) << "\",\n";
    std::cout << "  \"status\": \"" << routeopt::json_escape(result.status) << "\",\n";
    std::cout << "  \"success\": " << (result.success ? "true" : "false") << ",\n";
    std::cout << "  \"message\": \"" << routeopt::json_escape(result.message) << "\",\n";
    std::cout << "  \"tour\": " << routeopt::json_int_array(result.tour) << ",\n";
    if (result.success) {
        std::cout << "  \"tour_cost\": " << routeopt::json_number(result.total_cost) << ",\n";
    } else {
        std::cout << "  \"tour_cost\": null,\n";
    }
    std::cout << "  \"algorithm_runtime_ms\": " << routeopt::json_number(timed.algorithm_runtime_ms) << ",\n";
    std::cout << "  \"validation_ok\": " << (validation_ok ? "true" : "false") << ",\n";
    std::cout << "  \"validation_message\": \"" << routeopt::json_escape(validation_message) << "\"\n";
    std::cout << "}\n";
}

int cmd_generate(const std::map<std::string, std::string>& flags) {
    GeneratorConfig config;
    const std::string family_name = require_flag(flags, "family");
    if (!routeopt::parse_family(family_name, config.family)) {
        throw std::runtime_error("unknown family: " + family_name);
    }
    config.n = static_cast<std::size_t>(std::stoul(require_flag(flags, "n")));
    config.seed = static_cast<std::uint64_t>(std::stoull(require_flag(flags, "seed")));
    const std::string output = require_flag(flags, "output");
    config.square_size = std::stod(optional_flag(flags, "square-size", "1000"));
    if (flags.count("clusters")) {
        config.cluster_count = std::stoi(flags.at("clusters"));
    }
    if (flags.count("cluster-spread")) {
        config.cluster_spread = std::stod(flags.at("cluster-spread"));
    }
    if (flags.count("grid-jitter")) {
        config.grid_jitter = std::stod(flags.at("grid-jitter"));
    }

    const auto instance = routeopt::generate_instance(config);
    routeopt::write_instance(instance, output);
    std::cout << "{\n"
              << "  \"status\": \"success\",\n"
              << "  \"instance_id\": \"" << routeopt::json_escape(instance.instance_id) << "\",\n"
              << "  \"family\": \"" << routeopt::json_escape(instance.family_name) << "\",\n"
              << "  \"n\": " << instance.config.n << ",\n"
              << "  \"seed\": " << instance.config.seed << ",\n"
              << "  \"metric_status\": \"" << routeopt::json_escape(instance.metric_status) << "\",\n"
              << "  \"output\": \"" << routeopt::json_escape(output) << "\"\n"
              << "}\n";
    return 0;
}

int cmd_solve(const std::map<std::string, std::string>& flags) {
    const std::string algorithm = require_flag(flags, "algorithm");
    const std::string input = require_flag(flags, "input");
    const bool human = flags.count("human") != 0;

    AlgorithmOptions options;
    options.tolerance = std::stod(optional_flag(flags, "tolerance", "1e-9"));
    options.timeout_ms = std::stol(optional_flag(flags, "timeout-ms", "0"));
    options.memory_budget_bytes = static_cast<std::size_t>(
        std::stoull(optional_flag(flags, "memory-budget-bytes",
                                  std::to_string(routeopt::kDefaultMemoryBudgetBytes))));

    DistanceMatrix dist = routeopt::load_matrix_csv(input);
    const auto matrix_check = routeopt::validate_matrix(dist, options.tolerance);
    if (!matrix_check.ok) {
        TimedResult timed;
        timed.result = routeopt::make_failure("invalid_input", matrix_check.message);
        emit_solve_json(algorithm, timed, false, matrix_check.message, human);
        return 2;
    }

    if (!routeopt::is_known_algorithm(algorithm)) {
        throw std::runtime_error("unknown algorithm: " + algorithm);
    }

    // Timed region: algorithm execution only. Loading and validation are excluded.
    const TimedResult timed = routeopt::run_algorithm_timed(algorithm, dist, options);

    bool validation_ok = false;
    std::string validation_message = timed.result.message;
    if (timed.result.success) {
        const auto tour_check = routeopt::validate_tour(
            dist, timed.result.tour, timed.result.total_cost, options.tolerance);
        validation_ok = tour_check.ok;
        validation_message = tour_check.message;
        if (!tour_check.ok) {
            TimedResult failed = timed;
            failed.result.success = false;
            failed.result.status = "error";
            failed.result.message = "tour validation failed: " + tour_check.message;
            emit_solve_json(algorithm, failed, false, tour_check.message, human);
            return 3;
        }
    }

    emit_solve_json(algorithm, timed, validation_ok, validation_message, human);
    return timed.result.success ? 0 : 4;
}

int cmd_validate(const std::map<std::string, std::string>& flags) {
    const std::string input = require_flag(flags, "input");
    const double tolerance = std::stod(optional_flag(flags, "tolerance", "1e-9"));
    const bool check_metric = flags.count("check-metric") != 0;

    DistanceMatrix dist = routeopt::load_matrix_csv(input);
    const auto matrix_check = routeopt::validate_matrix(dist, tolerance);

    routeopt::MetricCheckResult metric;
    if (check_metric && matrix_check.ok) {
        metric = routeopt::check_triangle_inequality(dist, tolerance);
    }

    std::cout << "{\n";
    std::cout << "  \"status\": \"" << (matrix_check.ok ? "success" : "invalid_input") << "\",\n";
    std::cout << "  \"n\": " << dist.size() << ",\n";
    std::cout << "  \"structural_ok\": " << (matrix_check.ok ? "true" : "false") << ",\n";
    std::cout << "  \"structural_message\": \"" << routeopt::json_escape(matrix_check.message) << "\"";
    if (check_metric) {
        std::cout << ",\n  \"metric_checked\": true,\n";
        std::cout << "  \"is_metric\": " << (metric.is_metric ? "true" : "false") << ",\n";
        std::cout << "  \"metric_message\": \"" << routeopt::json_escape(metric.message) << "\"";
        if (metric.has_violation) {
            std::cout << ",\n  \"triangle_violation\": {\"i\": " << metric.i
                      << ", \"j\": " << metric.j << ", \"k\": " << metric.k << "}";
        }
    }
    std::cout << "\n}\n";
    return matrix_check.ok ? 0 : 2;
}

int cmd_info() {
    std::cout << "{\n"
              << "  \"project\": \"RouteOpt\",\n"
              << "  \"version\": \"" << ROUTEOPT_VERSION << "\",\n"
              << "  \"build_type\": \"" << ROUTEOPT_BUILD_TYPE << "\",\n"
              << "  \"compiler_id\": \"" << ROUTEOPT_CXX_COMPILER_ID << "\",\n"
              << "  \"compiler_version\": \"" << ROUTEOPT_CXX_COMPILER_VERSION << "\",\n"
              << "  \"compiler\": \"" << routeopt::json_escape(ROUTEOPT_CXX_COMPILER) << "\",\n"
              << "  \"cxx_standard\": \"" << ROUTEOPT_CXX_STANDARD << "\",\n"
              << "  \"cxx_flags\": \"" << routeopt::json_escape(ROUTEOPT_CXX_FLAGS) << "\"\n"
              << "}\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            print_help();
            return 1;
        }
        const std::string command = argv[1];
        if (command == "help" || command == "--help" || command == "-h") {
            print_help();
            return 0;
        }
        if (command == "info") {
            return cmd_info();
        }

        const auto flags = parse_flags(argc, argv, 2);
        if (command == "generate") {
            return cmd_generate(flags);
        }
        if (command == "solve") {
            return cmd_solve(flags);
        }
        if (command == "validate") {
            return cmd_validate(flags);
        }
        throw std::runtime_error("unknown command: " + command);
    } catch (const std::exception& ex) {
        std::cerr << "{\"status\":\"error\",\"message\":\"" << routeopt::json_escape(ex.what())
                  << "\"}\n";
        return 1;
    }
}
