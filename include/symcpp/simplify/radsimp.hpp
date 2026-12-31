// SymC++ simplify/radsimp.hpp
// Port surface of the fraction/numer/denom section of
// sympy/simplify/radsimp.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// First slice: fraction(expr, exact=False), numer(expr, exact=False) and
// denom(expr, exact=False).  radsimp(), rad_rationalize() and split_surds()
// depend on simplification passes not ported yet and are intentionally not
// declared here.
#ifndef SYMCPP_SIMPLIFY_RADSIMP_HPP
#define SYMCPP_SIMPLIFY_RADSIMP_HPP

#include <utility>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// fraction(expr, exact=False) -> (numerator, denominator).
std::pair<ExprPtr, ExprPtr> fraction(const ExprPtr& expr, bool exact = false);

// numer(expr, exact=False) == fraction(expr, exact).first.
ExprPtr numer(const ExprPtr& expr, bool exact = false);

// denom(expr, exact=False) == fraction(expr, exact).second.
ExprPtr denom(const ExprPtr& expr, bool exact = false);

}  // namespace symcpp

#endif  // SYMCPP_SIMPLIFY_RADSIMP_HPP
