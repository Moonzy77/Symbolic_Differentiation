#include "symbolic.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    try {
        if (argc < 3) {
            std::cerr << sym::usageText();
            return 1;
        }

        const std::string mode = argv[1];
        const std::string expressionText = argv[2];
        const sym::Expression expression = sym::parse(expressionText);

        if (mode == "--eval") {
            std::vector<std::string> assignments;
            for (int i = 3; i < argc; ++i) {
                assignments.emplace_back(argv[i]);
            }
            const sym::Context context = sym::parseAssignments(assignments);
            const long double value = expression.simplify().evaluate(context);
            std::cout << "EVAL[" << expression.toString() << "] = " << sym::formatNumber(value) << '\n';
            return 0;
        }

        if (mode == "--diff") {
            if (argc != 5 || std::string(argv[3]) != "--by") {
                std::cerr << sym::usageText();
                return 1;
            }
            const std::string variable = argv[4];
            const sym::Expression derivative = expression.differentiate(variable).simplify();
            std::cout << "DIFF[" << expression.toString() << "] = " << derivative.toString() << '\n';
            return 0;
        }

        std::cerr << sym::usageText();
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
