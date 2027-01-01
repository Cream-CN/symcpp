// SymC++ core/expand.hpp
// Port of sympy/core/expr.py::Expr.expand, sympy/core/function.py
// (expand_* wrappers), sympy/core/mul.py::Mul._eval_expand_mul,
// sympy/core/power.py (Pow._eval_expand_*),
// sympy/functions/elementary/exponential.py (exp/log expand hooks) and
// sympy/functions/combinatorial/factorials.py (binomial expand_func)
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice: default distributive/multinomial/power/log expansion over the
// node classes already ported to SymC++ (Add, Mul, Pow, exp, log, binomial),
// plus the Python-level wrappers expand_mul, expand_multinomial, expand_log,
// expand_power_base, expand_power_exp and expand_func.  `complex`, `trig`
// and `subproduct` hints depend on function classes outside this slice and
// are intentionally not exposed here; `basic` is accepted for signature
// compatibility and is a no-op because no ported node defines
// `_eval_expand_basic`.
#ifndef SYMCPP_CORE_EXPAND_HPP
#define SYMCPP_CORE_EXPAND_HPP

#include "symcpp/core/basic.hpp"

namespace symcpp {

// Options mirroring the keyword arguments of sympy Expr.expand().
// `has_modulus` distinguishes Python's modulus=None from an integer value;
// `modulus` must be positive when `has_modulus` is true.
struct ExpandOptions {
    bool deep;
    bool power_base;
    bool power_exp;
    bool mul;
    bool log;
    bool multinomial;
    bool basic;
    bool func;
    bool force;
    bool factor;
    bool exact;
    bool frac;
    bool numer;
    bool denom;
    bool has_modulus;
    long long modulus;

    ExpandOptions();
};

// sympy.core.expr.Expr.expand.
// Throws BaseCoreError when `has_modulus` is set and `modulus <= 0`.
ExprPtr expand(const ExprPtr& expr, const ExpandOptions& options);
ExprPtr expand(const ExprPtr& expr);

// Wrappers from sympy/core/function.py.
ExprPtr expand_mul(const ExprPtr& expr, bool deep = true);
ExprPtr expand_multinomial(const ExprPtr& expr, bool deep = true);
ExprPtr expand_log(const ExprPtr& expr, bool deep = true, bool force = false,
                   bool factor = false);
ExprPtr expand_power_base(const ExprPtr& expr, bool deep = true,
                          bool force = false);
ExprPtr expand_power_exp(const ExprPtr& expr, bool deep = true);
ExprPtr expand_func(const ExprPtr& expr, bool deep = true);

}  // namespace symcpp

#endif  // SYMCPP_CORE_EXPAND_HPP
