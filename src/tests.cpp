#include "symbolic.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

bool almostEqual(long double lhs, long double rhs) {
    return std::fabsl(lhs - rhs) < 1e-9L;
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void testEvaluation() {
    const sym::Expression expression = sym::parse("2*x + 3");
    const long double result = expression.evaluate({{"x", 4.0L}});
    require(almostEqual(result, 11.0L), "linear evaluation failed");
}

void testPolynomialDerivative() {
    const sym::Expression expression = sym::parse("x^3 + 2*x");
    const sym::Expression derivative = expression.differentiate("x").simplify();
    const long double result = derivative.evaluate({{"x", 2.0L}});
    require(almostEqual(result, 14.0L), "polynomial derivative failed");
}

void testTrigDerivative() {
    const sym::Expression expression = sym::parse("sin(x)");
    const sym::Expression derivative = expression.differentiate("x").simplify();
    const long double result = derivative.evaluate({{"x", 0.0L}});
    require(almostEqual(result, 1.0L), "trigonometric derivative failed");
}

void testGeneralPowerDerivative() {
    const sym::Expression expression = sym::parse("x^x");
    const sym::Expression derivative = expression.differentiate("x").simplify();
    const long double result = derivative.evaluate({{"x", 2.0L}});
    const long double expected = 4.0L * (std::logl(2.0L) + 1.0L);
    require(almostEqual(result, expected), "general power derivative failed");
}

void testSimplification() {
    const sym::Expression expression = sym::parse("(x * 1) + 0");
    const std::string result = expression.simplify().toString();
    require(result == "x", "simplification failed");
}

void testAssignments() {
    const sym::Context context = sym::parseAssignments({"x=2.5", "y=4"});
    require(almostEqual(context.at("x"), 2.5L), "assignment parsing for x failed");
    require(almostEqual(context.at("y"), 4.0L), "assignment parsing for y failed");
}

}  // namespace

int main() {
    const std::vector<std::pair<std::string, std::function<void()>>> tests = {
        {"evaluation", testEvaluation},
        {"polynomial derivative", testPolynomialDerivative},
        {"trigonometric derivative", testTrigDerivative},
        {"general power derivative", testGeneralPowerDerivative},
        {"simplification", testSimplification},
        {"assignments", testAssignments},
    };

    std::size_t passed = 0;
    for (const auto& [name, test] : tests) {
        try {
            test();
            ++passed;
            std::cout << "[PASS] " << name << '\n';
        } catch (const std::exception& error) {
            std::cerr << "[FAIL] " << name << ": " << error.what() << '\n';
            return 1;
        }
    }

    std::cout << "Passed " << passed << " tests\n";
    return 0;
}
