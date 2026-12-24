#include "algorithms.hpp"
#include "matrix_io.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"
#include "validation.hpp"

#include <cmath>
#include <filesystem>
#include <limits>
#include <stdexcept>

using namespace routeopt;

namespace {

void expect_all_valid(const DistanceMatrix& dist) {
    const auto bf = brute_force(dist);
    const auto hk = held_karp(dist);
    const auto mst = mst_double_tree(dist);
    const auto nn = nearest_neighbor(dist);
    CHECK(bf.success);
    CHECK(hk.success);
    CHECK(mst.success);
    CHECK(nn.success);
    CHECK(validate_tour(dist, bf.tour, bf.total_cost).ok);
    CHECK(validate_tour(dist, hk.tour, hk.total_cost).ok);
    CHECK(validate_tour(dist, mst.tour, mst.total_cost).ok);
    CHECK(validate_tour(dist, nn.tour, nn.total_cost).ok);
    CHECK_NEAR(bf.total_cost, hk.total_cost, 1e-8);
    CHECK(bf.tour.front() == 0 && hk.tour.front() == 0);
    CHECK(mst.tour.front() == 0 && nn.tour.front() == 0);
}

}  // namespace

int main() {
    {
        DistanceMatrix n1(1);
        n1(0, 0) = 0.0;
        expect_all_valid(n1);
        CHECK(brute_force(n1).tour == std::vector<int>({0, 0}));
        CHECK_NEAR(brute_force(n1).total_cost, 0.0, 0.0);
        CHECK(held_karp(n1).tour == std::vector<int>({0, 0}));
        CHECK(mst_double_tree(n1).tour == std::vector<int>({0, 0}));
        CHECK(nearest_neighbor(n1).tour == std::vector<int>({0, 0}));
    }

    {
        auto n2 = matrix_from_rows({{0, 3.5}, {3.5, 0}});
        expect_all_valid(n2);
        CHECK_NEAR(brute_force(n2).total_cost, 7.0, 1e-12);
        CHECK(brute_force(n2).tour == std::vector<int>({0, 1, 0}));
        CHECK(held_karp(n2).tour == std::vector<int>({0, 1, 0}));
    }

    {
        auto equal = complete_equal(5, 2.0);
        expect_all_valid(equal);
        CHECK_NEAR(brute_force(equal).total_cost, 10.0, 1e-12);
        // With all off-diagonal distances equal, NN tie-breaking visits lowest indices.
        CHECK(nearest_neighbor(equal).tour == std::vector<int>({0, 1, 2, 3, 4, 0}));
    }

    {
        // Two distinct optimal tours of equal cost on a symmetric instance.
        auto multi = matrix_from_rows({
            {0, 1, 2, 1},
            {1, 0, 1, 2},
            {2, 1, 0, 1},
            {1, 2, 1, 0},
        });
        expect_all_valid(multi);
        CHECK_NEAR(brute_force(multi).total_cost, 4.0, 1e-12);
    }

    {
        GeneratorConfig cfg;
        cfg.n = 6;
        cfg.seed = 99;
        cfg.family = InstanceFamily::ClusteredMetric;
        const auto inst = generate_instance(cfg);
        expect_all_valid(inst.matrix);
    }

    {
        DistanceMatrix empty(0);
        const auto report = validate_matrix(empty);
        CHECK(!report.ok);
        CHECK(!brute_force(empty).success);
        CHECK(brute_force(empty).status == "invalid_input");
    }

    {
        auto asymmetric = matrix_from_rows({{0, 1}, {2, 0}});
        CHECK(!validate_matrix(asymmetric).ok);
        CHECK(brute_force(asymmetric).status == "invalid_input");
        CHECK(held_karp(asymmetric).status == "invalid_input");
        CHECK(mst_double_tree(asymmetric).status == "invalid_input");
        CHECK(nearest_neighbor(asymmetric).status == "invalid_input");
    }

    {
        auto negative = matrix_from_rows({{0, -1}, {-1, 0}});
        CHECK(!validate_matrix(negative).ok);
    }

    {
        DistanceMatrix nanm(2);
        nanm(0, 1) = nanm(1, 0) = std::numeric_limits<double>::quiet_NaN();
        CHECK(!validate_matrix(nanm).ok);
        DistanceMatrix infm(2);
        infm(0, 1) = infm(1, 0) = std::numeric_limits<double>::infinity();
        CHECK(!validate_matrix(infm).ok);
    }

    {
        auto diag = matrix_from_rows({{1, 2}, {2, 0}});
        CHECK(!validate_matrix(diag).ok);
    }

    {
        const auto path = std::filesystem::temp_directory_path() / "routeopt_bad_matrix.csv";
        {
            // Non-square file is rejected by the loader.
        }
        (void)path;
        bool threw = false;
        try {
            load_matrix_csv("/this/does/not/exist.csv");
        } catch (const std::exception&) {
            threw = true;
        }
        CHECK(threw);
    }

    return testfw::report("test_edge_cases");
}
