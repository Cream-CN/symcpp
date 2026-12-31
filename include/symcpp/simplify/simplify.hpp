// SymC++ simplify/simplify.hpp
// Port surface of sympy/simplify/simplify.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice: logcombine() and inversecombine() for the expression core currently
// available (Symbol, exact Rational, Add, Mul, Pow, exp, log).  The main
// simplify() pipeline, trigsimp(), signsimp(), radsimp(), and the rest of
// simplify.py are not ported yet.
#ifndef SYMCPP_SIMPLIFY_SIMPLIFY_HPP
#define SYMCPP_SIMPLIFY_SIMPLIFY_HPP

#include "symcpp/core/basic.hpp"

namespace symcpp {

// logcombine(expr, force=False): combine logarithms through
//   log(x) + log(y) -> log(x*y)  for positive arguments
//   a*log(x) -> log(x**a)        for positive x and real a
// Following the upstream implementation, the rewrite is a bottom-up pass over
// every Add/Mul node in the expression, including Add/Mul arguments nested
// inside log(), exp() and Pow().
//
// Boundary: the upstream leading Mul branch that pushes a non-unit Rational
// coefficient into an Add factor containing logarithms is unreachable here
// because canonical Mul never keeps a Rational * Add unevaluated.  Upstream's
// `log(..., evaluate=False)` calls are represented by evaluated log::make()
// calls since the core has no evaluate flag.
ExprPtr logcombine(const ExprPtr& expr, bool force = false);

// inversecombine(expr): cancel compositions of functions with their inverses.
// In the currently ported core this covers log(exp(x)) / log(E**x) and
// exp(log(x)) / E**log(x); the other inverse pairs (trigonometric and
// hyperbolic functions) are not part of the core yet.
ExprPtr inversecombine(const ExprPtr& expr);

}  // namespace symcpp

#endif  // SYMCPP_SIMPLIFY_SIMPLIFY_HPP
