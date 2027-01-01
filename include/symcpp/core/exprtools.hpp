// SymC++ core/exprtools.hpp
// Port surface of sympy/core/exprtools.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Current slice: gcd_terms(terms, isprimitive=False, clear=True,
// fraction=True), backed by the internal Factors/Term helpers.
#ifndef SYMCPP_CORE_EXPRTOOLS_HPP
#define SYMCPP_CORE_EXPRTOOLS_HPP

#include "symcpp/core/basic.hpp"

namespace symcpp {

// gcd_terms(terms, isprimitive=False, clear=True, fraction=True):
// factor out the common gcd of an Add expression and optionally put it over
// a common denominator.  Supports the commutative core nodes; non-Add
// expressions are recursively processed when they are Mul/Pow/exp/log or the
// factorial/binomial family (other non-arithmetic nodes are returned as-is).
ExprPtr gcd_terms(const ExprPtr& terms, bool isprimitive = false,
                  bool clear = true, bool fraction = true);

}  // namespace symcpp

#endif  // SYMCPP_CORE_EXPRTOOLS_HPP
