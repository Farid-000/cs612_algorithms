#pragma once

#include <cmath>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testfw {

inline int g_failures = 0;
inline int g_checks = 0;

inline void check(bool condition, const std::string& message, const char* file, int line) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::cerr << file << ":" << line << " CHECK failed: " << message << "\n";
    }
}

inline void check_near(double a, double b, double tol, const std::string& message,
                       const char* file, int line) {
    ++g_checks;
    const double diff = std::fabs(a - b);
    const double scale = std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
    if (!(diff <= tol * scale) && a != b) {
        ++g_failures;
        std::cerr << file << ":" << line << " CHECK_NEAR failed: " << message
                  << " (" << a << " vs " << b << ")\n";
    }
}

inline int report(const std::string& suite) {
    if (g_failures == 0) {
        std::cout << suite << ": " << g_checks << " checks passed\n";
        return 0;
    }
    std::cerr << suite << ": " << g_failures << " / " << g_checks << " checks failed\n";
    return 1;
}

}  // namespace testfw

#define CHECK(cond) testfw::check(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define CHECK_MSG(cond, msg) testfw::check(static_cast<bool>(cond), (msg), __FILE__, __LINE__)
#define CHECK_NEAR(a, b, tol) testfw::check_near((a), (b), (tol), #a " ~= " #b, __FILE__, __LINE__)
