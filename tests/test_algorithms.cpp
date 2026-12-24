#include "algorithms.hpp"
#include "generator.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "validation.hpp"

#include <cstdint>

using namespace routeopt;

int main() {
    // Euclidean metric instances must satisfy the triangle inequality.
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        GeneratorConfig cfg;
        cfg.family = InstanceFamily::UniformMetric;
        cfg.n = 7;
        cfg.seed = seed;
        const auto inst = generate_instance(cfg);
        const auto metric = check_triangle_inequality(inst.matrix);
        CHECK_MSG(metric.is_metric, metric.message);

        const auto bf = brute_force(inst.matrix);
        const auto hk = held_karp(inst.matrix);
        const auto mst = mst_double_tree(inst.matrix);
        const auto nn = nearest_neighbor(inst.matrix);
        CHECK(bf.success && hk.success && mst.success && nn.success);
        CHECK_NEAR(bf.total_cost, hk.total_cost, 1e-8);
        CHECK(validate_tour(inst.matrix, mst.tour, mst.total_cost).ok);
        CHECK(validate_tour(inst.matrix, nn.tour, nn.total_cost).ok);

        // Metric 2-approximation check: MST double-tree cost <= 2 OPT.
        CHECK(mst.total_cost <= 2.0 * bf.total_cost + 1e-8);
        const auto ratio = approximation_ratio(mst.total_cost, bf.total_cost);
        CHECK(ratio.has_value());
        CHECK(*ratio <= 2.0 + 1e-8);
    }

    {
        GeneratorConfig cfg;
        cfg.family = InstanceFamily::GridMetric;
        cfg.n = 9;
        cfg.seed = 3;
        const auto inst = generate_instance(cfg);
        CHECK(check_triangle_inequality(inst.matrix).is_metric);
        const auto bf = brute_force(inst.matrix);
        const auto mst = mst_double_tree(inst.matrix);
        CHECK(mst.total_cost <= 2.0 * bf.total_cost + 1e-8);
    }

    {
        GeneratorConfig cfg;
        cfg.family = InstanceFamily::EngineeredNonMetric;
        cfg.n = 6;
        cfg.seed = 11;
        const auto inst = generate_instance(cfg);
        const auto metric = check_triangle_inequality(inst.matrix);
        CHECK(metric.has_violation);
        CHECK(!metric.is_metric);
        CHECK(validate_matrix(inst.matrix).ok);

        const auto bf = brute_force(inst.matrix);
        const auto mst = mst_double_tree(inst.matrix);
        const auto nn = nearest_neighbor(inst.matrix);
        CHECK(bf.success && mst.success && nn.success);
        CHECK(validate_tour(inst.matrix, mst.tour, mst.total_cost).ok);
        CHECK(validate_tour(inst.matrix, nn.tour, nn.total_cost).ok);
        // Do not assert the 2-approximation bound on non-metric inputs.
    }

    {
        AlgorithmOptions tight;
        tight.memory_budget_bytes = 1024;  // far below Held-Karp needs for n=16
        GeneratorConfig cfg;
        cfg.n = 16;
        cfg.seed = 1;
        const auto inst = generate_instance(cfg);
        const auto hk = held_karp(inst.matrix, tight);
        CHECK(!hk.success);
        CHECK(hk.status == "memory_limit");
    }

    return testfw::report("test_algorithms");
}
