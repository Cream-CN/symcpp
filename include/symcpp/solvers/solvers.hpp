// SymC++ solvers/solvers.hpp
// Port of the first single-equation slice of sympy/solvers/solvers.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice: solve() for one equation assumed equal to zero, in one Symbol.
// Supported equations are rational/linear equations with rational or
// symbolic coefficients, univariate polynomial equations over Q that factor
// into rational linear factors and at most one irreducible quadratic factor,
// and simple elementary inversions for pow (sqrt), exp and log.  Systems,
// inequalities, ODEs and the full solve() heuristic pipeline are later slices;
// see docs/symcpp-mapping.md for exact boundaries.
#ifndef SYMCPP_SOLVERS_SOLVERS_HPP
#define SYMCPP_SOLVERS_SOLVERS_HPP

#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// C++ analogue of Python's NotImplementedError raised by solve() when no
// supported algorithm applies.
class SolverNotImplementedError : public std::runtime_error {
public:
    explicit SolverNotImplementedError(const std::string& message)
        : std::runtime_error(message) {}
};

// solve(equation, symbol): returns the distinct solutions of equation == 0
// for symbol, sorted by default_sort_key (matching upstream solve()).
std::vector<ExprPtr> solve(const ExprPtr& equation, const ExprPtr& symbol);

// solve(equation): infer the single free Symbol of the equation; raises
// SolverNotImplementedError when there is no free symbol or multiple symbols
// (systems are outside this slice).
std::vector<ExprPtr> solve(const ExprPtr& equation);

}  // namespace symcpp

#endif  // SYMCPP_SOLVERS_SOLVERS_HPP
