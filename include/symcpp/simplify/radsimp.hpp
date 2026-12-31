// SymC++ simplify/radsimp.hpp
// Port surface of the fraction/numer/denom section of
// sympy/simplify/radsimp.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// First slice: fraction(expr, exact=False), numer(expr, exact=False),
// denom(expr, exact=False).

// Second slice: collect_sqrt(expr), collect_sqrt(expr, evaluate=False) as
// collect_sqrt_unevaluated(expr), split_surds(expr) and
// rad_rationalize(num, den).  radsimp() itself depends on simplification
// passes not ported yet and is intentionally not declared here.
#ifndef SYMCPP_SIMPLIFY_RADSIMP_HPP
#define SYMCPP_SIMPLIFY_RADSIMP_HPP

#include <cstddef>
#include <utility>
#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// fraction(expr, exact=False) -> (numerator, denominator).
std::pair<ExprPtr, ExprPtr> fraction(const ExprPtr& expr, bool exact = false);

// numer(expr, exact=False) == fraction(expr, exact).first.
ExprPtr numer(const ExprPtr& expr, bool exact = false);

// denom(expr, exact=False) == fraction(expr, exact).second.
ExprPtr denom(const ExprPtr& expr, bool exact = false);

// collect_sqrt(expr, evaluate=True): collect terms sharing a numeric square
// root (or I), mirroring sympy.simplify.radsimp.collect_sqrt.
ExprPtr collect_sqrt(const ExprPtr& expr);

// Result of collect_sqrt(expr, evaluate=False): the ordered terms and the
// number of terms containing a square root (or I).
struct CollectSqrtResult {
    std::vector<ExprPtr> args;
    std::size_t nrad;
};

CollectSqrtResult collect_sqrt_unevaluated(const ExprPtr& expr);

// split_surds(expr) -> (g, a, b).  The input must be an Add whose radical
// terms are rational multiples of sqrt(positive integer); this is the domain
// required by SymPy's split_surds/rad_rationalize helpers.  Throws
// BaseCoreError outside that domain.
struct SplitSurdsResult {
    ExprPtr g;
    ExprPtr a;
    ExprPtr b;
};

SplitSurdsResult split_surds(const ExprPtr& expr);

// rad_rationalize(num, den): remove square roots from den, where den is a sum
// of terms whose squares are positive rationals.  Non-Add denominators are
// returned unchanged.  Throws BaseCoreError when a denominator cannot be
// reduced (invalid symbolic inputs on which upstream recurses without bound).
std::pair<ExprPtr, ExprPtr> rad_rationalize(const ExprPtr& num,
                                            const ExprPtr& den);

}  // namespace symcpp

#endif  // SYMCPP_SIMPLIFY_RADSIMP_HPP
