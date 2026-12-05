#pragma once

#include <cmath>
#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace aura::testing {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& Registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) {
        Registry().push_back({name, std::move(fn)});
    }
};

class AssertionFailure : public std::exception {
public:
    explicit AssertionFailure(std::string msg) : msg_(std::move(msg)) {}
    const char* what() const noexcept override { return msg_.c_str(); }
private:
    std::string msg_;
};

inline void Require(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        throw AssertionFailure(
            std::string(file) + ":" + std::to_string(line) + " assertion failed: " + expr);
    }
}

inline void RequireNear(double a, double b, double eps, const char* expr, const char* file, int line) {
    if (std::abs(a - b) > eps) {
        throw AssertionFailure(
            std::string(file) + ":" + std::to_string(line) + " near-assertion failed: " + expr +
            " (" + std::to_string(a) + " vs " + std::to_string(b) + ")");
    }
}

inline int RunAllTests(const char* suiteName) {
    int passed = 0;
    int failed = 0;
    std::cout << "=== Running " << suiteName << " (" << Registry().size() << " test cases) ===\n";
    for (const auto& tc : Registry()) {
        try {
            tc.fn();
            std::cout << "  [PASS] " << tc.name << "\n";
            ++passed;
        } catch (const std::exception& ex) {
            std::cerr << "  [FAIL] " << tc.name << " -> " << ex.what() << "\n";
            ++failed;
        } catch (...) {
            std::cerr << "  [FAIL] " << tc.name << " -> unknown exception\n";
            ++failed;
        }
    }
    std::cout << "=== Summary (" << suiteName << "): " << passed << " passed, " << failed << " failed ===\n";
    return (failed == 0) ? 0 : 1;
}

} // namespace aura::testing

#define AURA_TEST(name) \
    static void Test_##name(); \
    static ::aura::testing::Registrar Reg_##name(#name, &Test_##name); \
    static void Test_##name()

#define AURA_REQUIRE(expr) \
    ::aura::testing::Require(static_cast<bool>(expr), #expr, __FILE__, __LINE__)

#define AURA_REQUIRE_NEAR(a, b, eps) \
    ::aura::testing::RequireNear(static_cast<double>(a), static_cast<double>(b), static_cast<double>(eps), #a " ~= " #b, __FILE__, __LINE__)
