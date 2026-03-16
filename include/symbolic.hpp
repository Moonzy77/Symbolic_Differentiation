#ifndef SYMBOLIC_HPP_INCLUDED
#define SYMBOLIC_HPP_INCLUDED

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace sym {

using Context = std::map<std::string, long double>;

struct Node;

class Expression {
public:
    Expression();

    long double evaluate(const Context& context) const;
    Expression differentiate(const std::string& variable) const;
    Expression simplify() const;
    std::string toString() const;
    bool isValid() const;

private:
    explicit Expression(std::shared_ptr<const Node> node);

    std::shared_ptr<const Node> node_;

    friend Expression parse(const std::string& input);
};

Expression parse(const std::string& input);
Context parseAssignments(const std::vector<std::string>& assignments);
std::string formatNumber(long double value);
std::string usageText();

}  // namespace sym

#endif
