#include "generator.hpp"
#include "test_framework.hpp"
#include "validation.hpp"

#include <cmath>

using namespace routeopt;

namespace {

bool matrices_equal(const DistanceMatrix& a, const DistanceMatrix& b, double tol) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        for (std::size_t j = 0; j < a.size(); ++j) {
            if (!nearly_equal(a(i, j), b(i, j), tol)) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace

int main() {
    const InstanceFamily families[] = {
        InstanceFamily::UniformMetric,
        InstanceFamily::EngineeredNonMetric,
    };

    for (auto family : families) {
        GeneratorConfig cfg;
        cfg.family = family;
        cfg.n = 8;
        cfg.seed = 42;
        const auto a = generate_instance(cfg);
        const auto b = generate_instance(cfg);
        CHECK(matrices_equal(a.matrix, b.matrix, 0.0));
        CHECK(a.instance_id == b.instance_id);

        cfg.seed = 43;
        const auto c = generate_instance(cfg);
        CHECK(!matrices_equal(a.matrix, c.matrix, 1e-15));

        CHECK(validate_matrix(a.matrix).ok);
        const auto metric = check_triangle_inequality(a.matrix);
        if (family == InstanceFamily::EngineeredNonMetric) {
            CHECK(metric.has_violation);
            CHECK(a.metric_status == "non_metric_engineered");
        } else {
            CHECK(metric.is_metric);
            CHECK(a.metric_status == "metric_by_construction");
        }
    }

    {
        GeneratorConfig cfg;
        cfg.family = InstanceFamily::EngineeredNonMetric;
        cfg.n = 2;
        cfg.seed = 1;
        bool threw = false;
        try {
            generate_instance(cfg);
        } catch (const std::exception&) {
            threw = true;
        }
        CHECK(threw);
    }

    {
        InstanceFamily family = InstanceFamily::UniformMetric;
        CHECK(parse_family("uniform_metric", family));
        CHECK(family == InstanceFamily::UniformMetric);
        CHECK(parse_family("engineered_non_metric", family));
        CHECK(family == InstanceFamily::EngineeredNonMetric);
        CHECK(!parse_family("clustered_metric", family));
        CHECK(!parse_family("grid_metric", family));
    }

    return testfw::report("test_generator");
}
