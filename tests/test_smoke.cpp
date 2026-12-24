#include "algorithms.hpp"
#include "generator.hpp"
#include "matrix_io.hpp"
#include "test_framework.hpp"
#include "validation.hpp"

#include <filesystem>

using namespace routeopt;

int main() {
    GeneratorConfig cfg;
    cfg.family = InstanceFamily::UniformMetric;
    cfg.n = 7;
    cfg.seed = 123;
    const auto inst = generate_instance(cfg);

    const auto dir = std::filesystem::temp_directory_path() / "routeopt_smoke";
    write_instance(inst, dir.string());
    const auto loaded = load_matrix_csv((dir / "matrix.csv").string());
    CHECK(validate_matrix(loaded).ok);

    const auto bf = brute_force(loaded);
    const auto hk = held_karp(loaded);
    const auto mst = mst_double_tree(loaded);
    const auto nn = nearest_neighbor(loaded);

    CHECK(bf.success && hk.success && mst.success && nn.success);
    CHECK(validate_tour(loaded, bf.tour, bf.total_cost).ok);
    CHECK(validate_tour(loaded, hk.tour, hk.total_cost).ok);
    CHECK(validate_tour(loaded, mst.tour, mst.total_cost).ok);
    CHECK(validate_tour(loaded, nn.tour, nn.total_cost).ok);
    CHECK_NEAR(bf.total_cost, hk.total_cost, 1e-8);
    CHECK(bf.tour.front() == 0 && hk.tour.front() == 0 && mst.tour.front() == 0 && nn.tour.front() == 0);
    CHECK(mst.total_cost <= 2.0 * bf.total_cost + 1e-8);

    return testfw::report("test_smoke");
}
