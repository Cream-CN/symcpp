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

#include <map>
#include <stdexcept>
#include <string>
#include <utility>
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

typedef std::map<std::string, ExprPtr> SolutionMap;

// Relational operators for the inequalities submodule (core has no Relational
// nodes yet; callers pass lhs - rhs and one of these operators).
enum class RelationalOp {
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual
};

// solve(equation, symbol): returns the distinct solutions of equation == 0
// for symbol, sorted by default_sort_key (matching upstream solve()).
std::vector<ExprPtr> solve(const ExprPtr& equation, const ExprPtr& symbol);

// solve(equation): infer the single free Symbol of the equation; raises
// SolverNotImplementedError when there is no free symbol or multiple symbols.
std::vector<ExprPtr> solve(const ExprPtr& equation);

// Linear systems: solve equations == 0 for symbols.  Returns a list with one
// solution map when the system has a unique solution, an empty list when it
// is inconsistent, and raises SolverNotImplementedError when underdetermined
// or nonlinear.
std::vector<SolutionMap> solve(const std::vector<ExprPtr>& equations,
                               const std::vector<ExprPtr>& symbols);

// Univariate inequalities over the reals: solve expr op 0 for symbol.
// Returns a core sets expression (Interval / FiniteSet / Union / EmptySet /
// UniversalSet / Complement).  Supported expressions are rational functions
// with rational coefficients whose numerator and denominator split over Q
// into rational linear factors (repeated roots allowed); see
// docs/symcpp-mapping.md for unbounded-set representation boundaries.
ExprPtr solve_univariate_inequality(const ExprPtr& expr,
                                    const ExprPtr& symbol,
                                    RelationalOp op);

// Intersection of several univariate inequalities for one symbol.
ExprPtr reduce_inequalities(
    const std::vector<std::pair<ExprPtr, RelationalOp> >& inequalities,
    const ExprPtr& symbol);

// First-order ODE submodule: solve dy/dx = rhs(x, y) for explicit y(x)
// solutions in terms of the integration constant (default Symbol("C1")).
// The core has no Function/Derivative nodes yet, so this slice takes the
// right-hand side expression instead of an Eq(Derivative(...), ...) node.
// Supported RHS forms: independent of y (integration), homogeneous linear
// p(x)*y with polynomial/constant p, and constant-coefficient linear a*y+b.
std::vector<ExprPtr> dsolve(const ExprPtr& rhs, const ExprPtr& x,
                            const ExprPtr& y);
std::vector<ExprPtr> dsolve(const ExprPtr& rhs, const ExprPtr& x,
                            const ExprPtr& y, const ExprPtr& constant);

}  // namespace symcpp

#endif  // SYMCPP_SOLVERS_SOLVERS_HPP
