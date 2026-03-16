# Symbolic Differentiation in C++

This project is a fresh C++ implementation of a symbolic differentiator. It can parse algebraic expressions, evaluate them for concrete variable values, compute derivatives, and simplify the resulting expression tree.

## Features

- Recursive-descent parser for expressions with `+`, `-`, `*`, `/`, `^`, and parentheses
- Built-in functions `sin`, `cos`, `ln`, and `exp`
- Symbolic differentiation for constants, variables, products, quotients, powers, and supported functions
- Expression simplification with constant folding and basic algebraic identities
- Command-line interface for evaluation and differentiation
- Self-contained test runner without external dependencies

## Build

```bash
make
make test
```

## Usage

Evaluate an expression:

```bash
./build/symbolic_diff --eval "2*x + sin(y)" x=3 y=0
```

Differentiate by a variable:

```bash
./build/symbolic_diff --diff "x^3 + 2*x" --by x
```

You can also use the helper targets:

```bash
make eval expression="2*x + 3" variables="x=4"
make diff expression="sin(x) * exp(x)" variable="x"
```

## Supported Syntax

- Numbers: `12`, `3.14`, `.5`
- Variables: `x`, `velocity`, `value_2`
- Functions: `sin(expr)`, `cos(expr)`, `ln(expr)`, `exp(expr)`
- Operators: `+`, `-`, `*`, `/`, `^`

## Project Layout

- `include/symbolic.hpp` public API
- `src/symbolic.cpp` parser, AST, simplifier, and differentiation rules
- `src/main.cpp` command-line entry point
- `src/tests.cpp` lightweight automated checks
