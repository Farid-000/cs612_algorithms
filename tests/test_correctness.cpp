#include "algorithms.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "validation.hpp"

#include <cmath>

using namespace routeopt;

int main() {
    // Square with unit edges: optimal tour cost is 4.
    const auto square = matrix_from_rows({
        {0, 1, 1.41421356237, 1},
        {1, 0, 1, 1.41421356237},
        {1.41421356237, 1, 0, 1},
        {1, 1.41421356237, 1, 0},
    });

    const auto bf = brute_force(square);
    const auto hk = held_karp(square);
    const auto mst = mst_double_tree(square);
    const auto nn = nearest_neighbor(square);

    CHECK(bf.success);
    CHECK(hk.success);
    CHECK(mst.success);
    CHECK(nn.success);
    CHECK(bf.tour.front() == 0 && bf.tour.back() == 0);
    CHECK(hk.tour.front() == 0 && hk.tour.back() == 0);
    CHECK(mst.tour.front() == 0 && mst.tour.back() == 0);
    CHECK(nn.tour.front() == 0 && nn.tour.back() == 0);

    CHECK(validate_tour(square, bf.tour, bf.total_cost).ok);
    CHECK(validate_tour(square, hk.tour, hk.total_cost).ok);
    CHECK(validate_tour(square, mst.tour, mst.total_cost).ok);
    CHECK(validate_tour(square, nn.tour, nn.total_cost).ok);

    CHECK_NEAR(bf.total_cost, 4.0, 1e-9);
    CHECK_NEAR(hk.total_cost, bf.total_cost, 1e-9);
    CHECK(mst.total_cost + 1e-9 >= bf.total_cost);
    CHECK(nn.total_cost + 1e-9 >= bf.total_cost);
    CHECK(mst.total_cost <= 2.0 * bf.total_cost + 1e-8);

    // Held-Karp must match brute force on a slightly larger random-looking metric instance.
    GeneratorConfig cfg;
    cfg.family = InstanceFamily::UniformMetric;
    cfg.n = 8;
    cfg.seed = 7;
    const auto inst = generate_instance(cfg);
    const auto bf8 = brute_force(inst.matrix);
    const auto hk8 = held_karp(inst.matrix);
    CHECK(bf8.success && hk8.success);
    CHECK_NEAR(bf8.total_cost, hk8.total_cost, 1e-8);
    CHECK(validate_tour(inst.matrix, bf8.tour, bf8.total_cost).ok);
    CHECK(validate_tour(inst.matrix, hk8.tour, hk8.total_cost).ok);

    return testfw::report("test_correctness");
}
