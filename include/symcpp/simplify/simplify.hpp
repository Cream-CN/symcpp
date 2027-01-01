// SymC++ simplify/simplify.hpp
// Port surface of sympy/simplify/simplify.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice: logcombine(), inversecombine(), signsimp() and clear_coefficients()
// for the expression
// core currently available (Symbol, exact Rational, Add, Mul, Pow, exp, log,
// plus the factorial family).  The main simplify() pipeline, trigsimp(),
// radsimp(), and the rest of simplify.py are not ported yet.
#ifndef SYMCPP_SIMPLIFY_SIMPLIFY_HPP
#define SYMCPP_SIMPLIFY_SIMPLIFY_HPP

#include <utility>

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

// signsimp(expr): make Add sub-expressions canonical with respect to sign
// (sympy.simplify.simplify.signsimp, default evaluate=True).  Add factors of
// Mul and Add bases of integer/rational Pow are rewritten through their
// could_extract_minus_sign() sign choice, e.g. x*(y - x) -> -x*(x - y),
// (y - x)**2 -> (x - y)**2 and (y - x)**3 -> -(x - y)**3.
//
// Boundary: the upstream keyword `evaluate=False` uses an unevaluated
// Mul(NegativeOne, Add(...)) marker to preserve a hollow sign; the core has
// no general evaluate=False constructor yet, so that keyword is not exposed
// here.  Traversal rebuilds Add/Mul/Pow/exp/log and the factorial/binomial
// node family; other function-like nodes are left unchanged.
ExprPtr signsimp(const ExprPtr& expr);

// clear_coefficients(expr, rhs=0): strip rational additive and multiplicative
// coefficients from expr (sympy.simplify.simplify.clear_coefficients).  The
// same coefficient operations are applied to rhs; returns (primitive_expr,
// new_rhs).  Uses the default radical=False, clear=True path of
// Expr.as_content_primitive() and signsimp() sign normalization.
//
// Boundary: the symbol-free branch of upstream uses factor_terms() before
// as_coeff_Mul(); this slice uses the same rational content/primitive
// extraction (sufficient for rational/sqrt/pi/E constant sums but not full
// symbolic gcd_terms factoring of constant Expressions), and the
// radical=True path of as_content_primitive is not exposed.
std::pair<ExprPtr, ExprPtr> clear_coefficients(const ExprPtr& expr);
std::pair<ExprPtr, ExprPtr> clear_coefficients(const ExprPtr& expr,
                                               const ExprPtr& rhs);

}  // namespace symcpp

#endif  // SYMCPP_SIMPLIFY_SIMPLIFY_HPP
