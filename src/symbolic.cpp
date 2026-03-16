#include "symbolic.hpp"

#include <cmath>
#include <cctype>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace sym {

struct Node {
    virtual ~Node() = default;
    virtual long double evaluate(const Context& context) const = 0;
    virtual std::shared_ptr<const Node> differentiate(const std::string& variable) const = 0;
    virtual std::shared_ptr<const Node> simplify() const = 0;
    virtual std::string render(int parentPrecedence, bool isRightChild) const = 0;
    virtual int precedence() const = 0;
};

namespace {

constexpr long double kEpsilon = 1e-12L;

bool almostEqual(long double lhs, long double rhs) {
    return std::fabsl(lhs - rhs) <= kEpsilon;
}

bool isInteger(long double value) {
    return almostEqual(value, std::roundl(value));
}

enum class TokenKind {
    end,
    number,
    identifier,
    plus,
    minus,
    star,
    slash,
    caret,
    lparen,
    rparen
};

struct Token {
    TokenKind kind;
    std::string text;
    std::size_t column;
};

class Tokenizer {
public:
    explicit Tokenizer(std::string input) : input_(std::move(input)) {}

    Token next() {
        skipWhitespace();
        if (index_ >= input_.size()) {
            return {TokenKind::end, "", index_ + 1};
        }

        const std::size_t column = index_ + 1;
        const char ch = input_[index_];
        if (std::isdigit(static_cast<unsigned char>(ch)) || ch == '.') {
            return readNumber();
        }
        if (std::isalpha(static_cast<unsigned char>(ch)) || ch == '_') {
            return readIdentifier();
        }

        ++index_;
        switch (ch) {
        case '+': return {TokenKind::plus, "+", column};
        case '-': return {TokenKind::minus, "-", column};
        case '*': return {TokenKind::star, "*", column};
        case '/': return {TokenKind::slash, "/", column};
        case '^': return {TokenKind::caret, "^", column};
        case '(': return {TokenKind::lparen, "(", column};
        case ')': return {TokenKind::rparen, ")", column};
        default:
            throw std::runtime_error("Unexpected character at column " + std::to_string(column) + ": '" + ch + "'");
        }
    }

private:
    Token readNumber() {
        const std::size_t start = index_;
        bool sawDigit = false;
        bool sawDot = false;
        while (index_ < input_.size()) {
            const char ch = input_[index_];
            if (std::isdigit(static_cast<unsigned char>(ch))) {
                sawDigit = true;
                ++index_;
                continue;
            }
            if (ch == '.') {
                if (sawDot) {
                    break;
                }
                sawDot = true;
                ++index_;
                continue;
            }
            break;
        }
        if (!sawDigit) {
            throw std::runtime_error("Malformed number at column " + std::to_string(start + 1));
        }
        return {TokenKind::number, input_.substr(start, index_ - start), start + 1};
    }

    Token readIdentifier() {
        const std::size_t start = index_;
        while (index_ < input_.size()) {
            const char ch = input_[index_];
            if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_') {
                ++index_;
                continue;
            }
            break;
        }
        return {TokenKind::identifier, input_.substr(start, index_ - start), start + 1};
    }

    void skipWhitespace() {
        while (index_ < input_.size() && std::isspace(static_cast<unsigned char>(input_[index_]))) {
            ++index_;
        }
    }

    std::string input_;
    std::size_t index_ = 0;
};

enum class BinaryOp {
    add,
    sub,
    mul,
    div,
    pow
};

enum class UnaryOp {
    neg,
    sin,
    cos,
    ln,
    exp
};

using NodePtr = std::shared_ptr<const Node>;

struct ConstantNode final : Node {
    explicit ConstantNode(long double valueIn) : value(valueIn) {}

    long double evaluate(const Context&) const override {
        return value;
    }

    NodePtr differentiate(const std::string&) const override;
    NodePtr simplify() const override;
    std::string render(int parentPrecedence, bool isRightChild) const override;
    int precedence() const override {
        return 100;
    }

    long double value;
};

struct VariableNode final : Node {
    explicit VariableNode(std::string nameIn) : name(std::move(nameIn)) {}

    long double evaluate(const Context& context) const override;
    NodePtr differentiate(const std::string& variable) const override;
    NodePtr simplify() const override;
    std::string render(int parentPrecedence, bool isRightChild) const override;
    int precedence() const override {
        return 100;
    }

    std::string name;
};

struct UnaryNode final : Node {
    UnaryNode(UnaryOp opIn, NodePtr operandIn) : op(opIn), operand(std::move(operandIn)) {}

    long double evaluate(const Context& context) const override;
    NodePtr differentiate(const std::string& variable) const override;
    NodePtr simplify() const override;
    std::string render(int parentPrecedence, bool isRightChild) const override;
    int precedence() const override {
        return op == UnaryOp::neg ? 40 : 50;
    }

    UnaryOp op;
    NodePtr operand;
};

struct BinaryNode final : Node {
    BinaryNode(BinaryOp opIn, NodePtr leftIn, NodePtr rightIn)
        : op(opIn), left(std::move(leftIn)), right(std::move(rightIn)) {}

    long double evaluate(const Context& context) const override;
    NodePtr differentiate(const std::string& variable) const override;
    NodePtr simplify() const override;
    std::string render(int parentPrecedence, bool isRightChild) const override;
    int precedence() const override;

    BinaryOp op;
    NodePtr left;
    NodePtr right;
};

NodePtr makeConstant(long double value) {
    return std::make_shared<ConstantNode>(value);
}

NodePtr makeVariable(const std::string& name) {
    return std::make_shared<VariableNode>(name);
}

NodePtr makeUnary(UnaryOp op, NodePtr operand) {
    return std::make_shared<UnaryNode>(op, std::move(operand));
}

NodePtr makeBinary(BinaryOp op, NodePtr left, NodePtr right) {
    return std::make_shared<BinaryNode>(op, std::move(left), std::move(right));
}

bool isConstant(const NodePtr& node, long double* value = nullptr) {
    const auto constant = dynamic_cast<const ConstantNode*>(node.get());
    if (constant == nullptr) {
        return false;
    }
    if (value != nullptr) {
        *value = constant->value;
    }
    return true;
}

bool isZero(const NodePtr& node) {
    long double value = 0.0L;
    return isConstant(node, &value) && almostEqual(value, 0.0L);
}

bool isOne(const NodePtr& node) {
    long double value = 0.0L;
    return isConstant(node, &value) && almostEqual(value, 1.0L);
}

bool isMinusOne(const NodePtr& node) {
    long double value = 0.0L;
    return isConstant(node, &value) && almostEqual(value, -1.0L);
}

NodePtr negate(const NodePtr& node) {
    return makeUnary(UnaryOp::neg, node);
}

std::string wrapIfNeeded(const std::string& text, bool needWrap) {
    return needWrap ? "(" + text + ")" : text;
}

NodePtr ConstantNode::differentiate(const std::string&) const {
    return makeConstant(0.0L);
}

NodePtr ConstantNode::simplify() const {
    return makeConstant(value);
}

std::string ConstantNode::render(int parentPrecedence, bool isRightChild) const {
    (void) parentPrecedence;
    (void) isRightChild;
    return formatNumber(value);
}

long double VariableNode::evaluate(const Context& context) const {
    const auto it = context.find(name);
    if (it == context.end()) {
        throw std::runtime_error("Missing value for variable '" + name + "'");
    }
    return it->second;
}

NodePtr VariableNode::differentiate(const std::string& variable) const {
    return makeConstant(name == variable ? 1.0L : 0.0L);
}

NodePtr VariableNode::simplify() const {
    return makeVariable(name);
}

std::string VariableNode::render(int parentPrecedence, bool isRightChild) const {
    (void) parentPrecedence;
    (void) isRightChild;
    return name;
}

long double UnaryNode::evaluate(const Context& context) const {
    const long double value = operand->evaluate(context);
    switch (op) {
    case UnaryOp::neg:
        return -value;
    case UnaryOp::sin:
        return std::sinl(value);
    case UnaryOp::cos:
        return std::cosl(value);
    case UnaryOp::ln:
        if (value <= 0.0L) {
            throw std::runtime_error("ln is undefined for non-positive values");
        }
        return std::logl(value);
    case UnaryOp::exp:
        return std::expl(value);
    }
    throw std::runtime_error("Unsupported unary operation");
}

NodePtr UnaryNode::differentiate(const std::string& variable) const {
    const NodePtr innerDerivative = operand->differentiate(variable);
    switch (op) {
    case UnaryOp::neg:
        return negate(innerDerivative);
    case UnaryOp::sin:
        return makeBinary(BinaryOp::mul, makeUnary(UnaryOp::cos, operand), innerDerivative);
    case UnaryOp::cos:
        return makeBinary(BinaryOp::mul, negate(makeUnary(UnaryOp::sin, operand)), innerDerivative);
    case UnaryOp::ln:
        return makeBinary(BinaryOp::div, innerDerivative, operand);
    case UnaryOp::exp:
        return makeBinary(BinaryOp::mul, makeUnary(UnaryOp::exp, operand), innerDerivative);
    }
    throw std::runtime_error("Unsupported unary operation");
}

NodePtr UnaryNode::simplify() const {
    NodePtr simplifiedOperand = operand->simplify();
    if (op == UnaryOp::neg) {
        long double value = 0.0L;
        if (isConstant(simplifiedOperand, &value)) {
            return makeConstant(-value);
        }
        if (const auto nested = dynamic_cast<const UnaryNode*>(simplifiedOperand.get());
            nested != nullptr && nested->op == UnaryOp::neg) {
            return nested->operand;
        }
        return negate(simplifiedOperand);
    }

    long double value = 0.0L;
    if (isConstant(simplifiedOperand, &value)) {
        return makeConstant(UnaryNode(op, simplifiedOperand).evaluate({}));
    }
    return makeUnary(op, simplifiedOperand);
}

std::string UnaryNode::render(int parentPrecedence, bool isRightChild) const {
    (void) isRightChild;
    if (op == UnaryOp::neg) {
        const std::string inner = operand->render(precedence(), true);
        return wrapIfNeeded("-" + inner, precedence() < parentPrecedence);
    }

    std::string functionName;
    switch (op) {
    case UnaryOp::sin: functionName = "sin"; break;
    case UnaryOp::cos: functionName = "cos"; break;
    case UnaryOp::ln: functionName = "ln"; break;
    case UnaryOp::exp: functionName = "exp"; break;
    case UnaryOp::neg: break;
    }
    const std::string text = functionName + "(" + operand->render(0, false) + ")";
    return wrapIfNeeded(text, precedence() < parentPrecedence);
}

long double BinaryNode::evaluate(const Context& context) const {
    const long double lhs = left->evaluate(context);
    const long double rhs = right->evaluate(context);
    switch (op) {
    case BinaryOp::add:
        return lhs + rhs;
    case BinaryOp::sub:
        return lhs - rhs;
    case BinaryOp::mul:
        return lhs * rhs;
    case BinaryOp::div:
        if (almostEqual(rhs, 0.0L)) {
            throw std::runtime_error("Division by zero");
        }
        return lhs / rhs;
    case BinaryOp::pow:
        if (lhs < 0.0L && !isInteger(rhs)) {
            throw std::runtime_error("Negative base with non-integer exponent is unsupported");
        }
        return std::powl(lhs, rhs);
    }
    throw std::runtime_error("Unsupported binary operation");
}

NodePtr BinaryNode::differentiate(const std::string& variable) const {
    const NodePtr dl = left->differentiate(variable);
    const NodePtr dr = right->differentiate(variable);
    switch (op) {
    case BinaryOp::add:
        return makeBinary(BinaryOp::add, dl, dr);
    case BinaryOp::sub:
        return makeBinary(BinaryOp::sub, dl, dr);
    case BinaryOp::mul:
        return makeBinary(
            BinaryOp::add,
            makeBinary(BinaryOp::mul, dl, right),
            makeBinary(BinaryOp::mul, left, dr));
    case BinaryOp::div:
        return makeBinary(
            BinaryOp::div,
            makeBinary(
                BinaryOp::sub,
                makeBinary(BinaryOp::mul, dl, right),
                makeBinary(BinaryOp::mul, left, dr)),
            makeBinary(BinaryOp::pow, right, makeConstant(2.0L)));
    case BinaryOp::pow: {
        long double exponentValue = 0.0L;
        if (isConstant(right, &exponentValue)) {
            return makeBinary(
                BinaryOp::mul,
                makeBinary(
                    BinaryOp::mul,
                    makeConstant(exponentValue),
                    makeBinary(BinaryOp::pow, left, makeConstant(exponentValue - 1.0L))),
                dl);
        }
        const NodePtr logarithm = makeUnary(UnaryOp::ln, left);
        const NodePtr bracket = makeBinary(
            BinaryOp::add,
            makeBinary(BinaryOp::mul, dr, logarithm),
            makeBinary(BinaryOp::mul, right, makeBinary(BinaryOp::div, dl, left)));
        return makeBinary(BinaryOp::mul, makeBinary(BinaryOp::pow, left, right), bracket);
    }
    }
    throw std::runtime_error("Unsupported binary operation");
}

NodePtr BinaryNode::simplify() const {
    NodePtr lhs = left->simplify();
    NodePtr rhs = right->simplify();

    long double leftValue = 0.0L;
    long double rightValue = 0.0L;
    const bool leftConstant = isConstant(lhs, &leftValue);
    const bool rightConstant = isConstant(rhs, &rightValue);

    if (leftConstant && rightConstant) {
        return makeConstant(BinaryNode(op, lhs, rhs).evaluate({}));
    }

    switch (op) {
    case BinaryOp::add:
        if (isZero(lhs)) {
            return rhs;
        }
        if (isZero(rhs)) {
            return lhs;
        }
        break;
    case BinaryOp::sub:
        if (isZero(rhs)) {
            return lhs;
        }
        if (isZero(lhs)) {
            return negate(rhs)->simplify();
        }
        break;
    case BinaryOp::mul:
        if (isZero(lhs) || isZero(rhs)) {
            return makeConstant(0.0L);
        }
        if (isOne(lhs)) {
            return rhs;
        }
        if (isOne(rhs)) {
            return lhs;
        }
        if (isMinusOne(lhs)) {
            return negate(rhs)->simplify();
        }
        if (isMinusOne(rhs)) {
            return negate(lhs)->simplify();
        }
        break;
    case BinaryOp::div:
        if (isZero(lhs)) {
            return makeConstant(0.0L);
        }
        if (isOne(rhs)) {
            return lhs;
        }
        break;
    case BinaryOp::pow:
        if (isZero(rhs)) {
            return makeConstant(1.0L);
        }
        if (isOne(rhs)) {
            return lhs;
        }
        if (isZero(lhs)) {
            return makeConstant(0.0L);
        }
        if (isOne(lhs)) {
            return makeConstant(1.0L);
        }
        break;
    }

    return makeBinary(op, lhs, rhs);
}

int BinaryNode::precedence() const {
    switch (op) {
    case BinaryOp::add:
    case BinaryOp::sub:
        return 10;
    case BinaryOp::mul:
    case BinaryOp::div:
        return 20;
    case BinaryOp::pow:
        return 30;
    }
    return 0;
}

std::string BinaryNode::render(int parentPrecedence, bool isRightChild) const {
    std::string symbol;
    switch (op) {
    case BinaryOp::add: symbol = " + "; break;
    case BinaryOp::sub: symbol = " - "; break;
    case BinaryOp::mul: symbol = " * "; break;
    case BinaryOp::div: symbol = " / "; break;
    case BinaryOp::pow: symbol = "^"; break;
    }

    const int selfPrecedence = precedence();
    const bool tightenLeft = op == BinaryOp::pow;
    const bool tightenRight = op == BinaryOp::sub || op == BinaryOp::div || op == BinaryOp::pow;

    const std::string lhs = left->render(selfPrecedence + (tightenLeft ? 1 : 0), false);
    const std::string rhs = right->render(selfPrecedence + (tightenRight ? 1 : 0), true);
    const std::string text = lhs + symbol + rhs;

    const bool needWrap = selfPrecedence < parentPrecedence || (isRightChild && selfPrecedence == parentPrecedence &&
        (op == BinaryOp::add || op == BinaryOp::mul));
    return wrapIfNeeded(text, needWrap);
}

class Parser {
public:
    explicit Parser(const std::string& input) : tokenizer_(input), current_(tokenizer_.next()) {}

    NodePtr parseExpression() {
        NodePtr expression = parseAddSub();
        if (current_.kind != TokenKind::end) {
            throw std::runtime_error("Unexpected token '" + current_.text + "' at column " +
                                     std::to_string(current_.column));
        }
        return expression;
    }

private:
    NodePtr parseAddSub() {
        NodePtr node = parseMulDiv();
        while (current_.kind == TokenKind::plus || current_.kind == TokenKind::minus) {
            const TokenKind op = current_.kind;
            advance();
            NodePtr rhs = parseMulDiv();
            node = makeBinary(op == TokenKind::plus ? BinaryOp::add : BinaryOp::sub, node, rhs);
        }
        return node;
    }

    NodePtr parseMulDiv() {
        NodePtr node = parsePower();
        while (current_.kind == TokenKind::star || current_.kind == TokenKind::slash) {
            const TokenKind op = current_.kind;
            advance();
            NodePtr rhs = parsePower();
            node = makeBinary(op == TokenKind::star ? BinaryOp::mul : BinaryOp::div, node, rhs);
        }
        return node;
    }

    NodePtr parsePower() {
        NodePtr node = parseUnary();
        if (current_.kind == TokenKind::caret) {
            advance();
            node = makeBinary(BinaryOp::pow, node, parsePower());
        }
        return node;
    }

    NodePtr parseUnary() {
        if (current_.kind == TokenKind::minus) {
            advance();
            return negate(parseUnary());
        }
        return parsePrimary();
    }

    NodePtr parsePrimary() {
        if (current_.kind == TokenKind::number) {
            const long double value = std::stold(current_.text);
            advance();
            return makeConstant(value);
        }
        if (current_.kind == TokenKind::identifier) {
            const std::string name = current_.text;
            advance();
            if (current_.kind == TokenKind::lparen) {
                advance();
                NodePtr argument = parseAddSub();
                expect(TokenKind::rparen, "Expected ')' after function argument");
                if (name == "sin") {
                    return makeUnary(UnaryOp::sin, argument);
                }
                if (name == "cos") {
                    return makeUnary(UnaryOp::cos, argument);
                }
                if (name == "ln") {
                    return makeUnary(UnaryOp::ln, argument);
                }
                if (name == "exp") {
                    return makeUnary(UnaryOp::exp, argument);
                }
                throw std::runtime_error("Unknown function '" + name + "'");
            }
            return makeVariable(name);
        }
        if (current_.kind == TokenKind::lparen) {
            advance();
            NodePtr node = parseAddSub();
            expect(TokenKind::rparen, "Expected ')' after grouped expression");
            return node;
        }
        throw std::runtime_error("Unexpected token at column " + std::to_string(current_.column));
    }

    void advance() {
        current_ = tokenizer_.next();
    }

    void expect(TokenKind expected, const std::string& message) {
        if (current_.kind != expected) {
            throw std::runtime_error(message + " at column " + std::to_string(current_.column));
        }
        advance();
    }

    Tokenizer tokenizer_;
    Token current_;
};

}  // namespace

Expression::Expression() = default;

Expression::Expression(std::shared_ptr<const Node> node) : node_(std::move(node)) {}

long double Expression::evaluate(const Context& context) const {
    if (!node_) {
        throw std::runtime_error("Expression is empty");
    }
    return node_->evaluate(context);
}

Expression Expression::differentiate(const std::string& variable) const {
    if (!node_) {
        throw std::runtime_error("Expression is empty");
    }
    return Expression(node_->differentiate(variable));
}

Expression Expression::simplify() const {
    if (!node_) {
        throw std::runtime_error("Expression is empty");
    }
    return Expression(node_->simplify());
}

std::string Expression::toString() const {
    if (!node_) {
        return "";
    }
    return node_->render(0, false);
}

bool Expression::isValid() const {
    return static_cast<bool>(node_);
}

Expression parse(const std::string& input) {
    Parser parser(input);
    return Expression(parser.parseExpression());
}

Context parseAssignments(const std::vector<std::string>& assignments) {
    Context context;
    for (const std::string& assignment : assignments) {
        const std::size_t separator = assignment.find('=');
        if (separator == std::string::npos || separator == 0 || separator + 1 >= assignment.size()) {
            throw std::runtime_error("Invalid assignment '" + assignment + "', expected name=value");
        }
        const std::string name = assignment.substr(0, separator);
        const long double value = std::stold(assignment.substr(separator + 1));
        context[name] = value;
    }
    return context;
}

std::string formatNumber(long double value) {
    if (!std::isfinite(value)) {
        throw std::runtime_error("Cannot format non-finite value");
    }

    if (almostEqual(value, 0.0L)) {
        value = 0.0L;
    }

    std::ostringstream stream;
    if (isInteger(value)) {
        stream << std::fixed << std::setprecision(0) << value;
    } else {
        stream << std::setprecision(std::numeric_limits<long double>::digits10) << value;
    }
    return stream.str();
}

std::string usageText() {
    return
        "Usage:\n"
        "  symbolic_diff --eval \"<expression>\" [var=value ...]\n"
        "  symbolic_diff --diff \"<expression>\" --by <variable>\n";
}

}  // namespace sym
