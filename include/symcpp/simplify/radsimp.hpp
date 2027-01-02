// SymC++ simplify/radsimp.hpp
// Port surface of the fraction/numer/denom section of
// sympy/simplify/radsimp.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// First slice: fraction(expr, exact=False), numer(expr, exact=False),
// denom(expr, exact=False).

// Second slice: collect_sqrt(expr), collect_sqrt(expr, evaluate=False) as
// collect_sqrt_unevaluated(expr), split_surds(expr) and
// rad_rationalize(num, den).  Third slice: fraction_expand, numer_expand and
// denom_expand (plus their expand_* aliases), thin wrappers around the core
// expand() hints.  Fourth slice: collect_const(expr, *vars, Numbers=True).
// Fifth slice: radsimp(expr, symbolic=True, max_terms=4) main routine.
#ifndef SYMCPP_SIMPLIFY_RADSIMP_HPP
#define SYMCPP_SIMPLIFY_RADSIMP_HPP

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/expand.hpp"

namespace symcpp {

// fraction(expr, exact=False) -> (numerator, denominator).
std::pair<ExprPtr, ExprPtr> fraction(const ExprPtr& expr, bool exact = false);

// numer(expr, exact=False) == fraction(expr, exact).first.
ExprPtr numer(const ExprPtr& expr, bool exact = false);

// denom(expr, exact=False) == fraction(expr, exact).second.
ExprPtr denom(const ExprPtr& expr, bool exact = false);

// fraction_expand(expr, **hints) == expr.expand(frac=True, **hints).
// `hints` carries the core ExpandOptions keyword fields (deep, power_base,
// power_exp, mul, log, multinomial, basic, force, factor, exact, ...); the
// wrapper forces the frac hint on.
ExprPtr fraction_expand(const ExprPtr& expr,
                        const ExpandOptions& hints = ExpandOptions());

// numer_expand(expr, **hints): split with fraction(expr, exact=hints.exact),
// expand the numerator with the numer hint and divide by the denominator.
ExprPtr numer_expand(const ExprPtr& expr,
                     const ExpandOptions& hints = ExpandOptions());

// denom_expand(expr, **hints): split with fraction(expr, exact=hints.exact),
// expand the denominator with the denom hint and divide the numerator by it.
ExprPtr denom_expand(const ExprPtr& expr,
                     const ExpandOptions& hints = ExpandOptions());

// Upstream module aliases: expand_fraction, expand_numer, expand_denom.
ExprPtr expand_fraction(const ExprPtr& expr,
                        const ExpandOptions& hints = ExpandOptions());
ExprPtr expand_numer(const ExprPtr& expr,
                     const ExpandOptions& hints = ExpandOptions());
ExprPtr expand_denom(const ExprPtr& expr,
                     const ExpandOptions& hints = ExpandOptions());

// collect() / rcollect() from sympy.simplify.radsimp.
// `exact` mirrors the upstream tri-state: False collects non-exact
// exponents, True requires exact rational exponents, None additionally
// discovers compound generators from the terms (the C++ enum replaces
// Python's None/False/True keyword).  `func`, when set, is applied to each
// collected coefficient.
enum CollectExact {
    CollectExactFalse = 0,
    CollectExactTrue = 1,
    CollectExactNone = 2
};

struct CollectOptions {
    CollectExact exact;
    bool distribute_order_term;
    std::function<ExprPtr(const ExprPtr&)> func;

    CollectOptions();
};

ExprPtr collect(const ExprPtr& expr, const ExprPtr& sym,
                const CollectOptions& options = CollectOptions());
ExprPtr collect(const ExprPtr& expr, const std::vector<ExprPtr>& syms,
                const CollectOptions& options = CollectOptions());

// evaluate=False dictionary form.  The upstream Python dict preserves
// insertion order; the C++ vector is sorted by default_sort_key so callers
// and golden comparisons get a deterministic order.
typedef std::pair<ExprPtr, ExprPtr> CollectTerm;
typedef std::vector<CollectTerm> CollectDictionary;
CollectDictionary collect_dict(const ExprPtr& expr, const ExprPtr& sym,
                               const CollectOptions& options = CollectOptions());
CollectDictionary collect_dict(const ExprPtr& expr,
                               const std::vector<ExprPtr>& syms,
                               const CollectOptions& options = CollectOptions());

// rcollect(expr, *vars): recursively collect sums through Add/Mul/Pow/exp/log
// and the factorial/binomial node family, then apply collect() at Add nodes.
ExprPtr rcollect(const ExprPtr& expr, const ExprPtr& sym);
ExprPtr rcollect(const ExprPtr& expr, const std::vector<ExprPtr>& syms);

// collect_const(expr, *vars, Numbers=True): non-greedy collection of terms
// sharing factors in an Add expression.  With no explicit vars, numeric
// factors (including rational radicals) are discovered recursively from the
// terms; passing `numbers=false` drops Number targets.  Non-Add inputs are
// returned unchanged.
ExprPtr collect_const(const ExprPtr& expr);
ExprPtr collect_const(const ExprPtr& expr, const ExprPtr& var,
                      bool numbers = true);
ExprPtr collect_const(const ExprPtr& expr,
                      const std::vector<ExprPtr>& vars,
                      bool numbers = true);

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

// radsimp(expr, symbolic=True, max_terms=4): rationalize square-root
// denominators.  `symbolic=False` skips denominators containing free
// symbols; more than max_terms radical terms leave the expression unchanged.
ExprPtr radsimp(const ExprPtr& expr, bool symbolic = true, int max_terms = 4);

// rad_rationalize(num, den): remove square roots from den, where den is a sum
// of terms whose squares are positive rationals.  Non-Add denominators are
// returned unchanged.  Throws BaseCoreError when a denominator cannot be
// reduced (invalid symbolic inputs on which upstream recurses without bound).
std::pair<ExprPtr, ExprPtr> rad_rationalize(const ExprPtr& num,
                                            const ExprPtr& den);

}  // namespace symcpp

#endif  // SYMCPP_SIMPLIFY_RADSIMP_HPP
