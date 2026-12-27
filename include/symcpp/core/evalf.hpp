// SymC++ core/evalf.hpp
// Port of sympy/core/evalf.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Numerical evaluation of expressions to `n` decimal digits, mirroring
// EvalfMixin.evalf / N.  This slice covers the built-in node kinds only
// (Integer, Rational, Float, ImaginaryUnit, Symbol, Add, Mul, Pow); function
// classes (sin, exp, ...), `subs`, `quad` and `verbose` are not ported yet,
// and `chop` is accepted as a bool only.
#ifndef SYMCPP_CORE_EVALF_HPP
#define SYMCPP_CORE_EVALF_HPP

#include <string>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/coreerrors.hpp"

namespace symcpp {

// Raised when evalf(strict=True) cannot reach the requested accuracy
// (sympy.core.evalf.PrecisionExhausted, an ArithmeticError upstream).
class PrecisionExhausted : public BaseCoreError {
public:
    explicit PrecisionExhausted(const std::string& message) : BaseCoreError(message) {}
};

// EvalfMixin.evalf(n=15, maxn=100, chop=False, strict=False).
//
// Returns a new expression: a Float / Integer zero, or `re + im*I` for
// complex results; expressions that contain symbols are returned with their
// numeric subexpressions evaluated (e.g. (x + 1).evalf() -> 1.0 + x).
ExprPtr evalf(const ExprPtr& expr, int n = 15, int maxn = 100, bool chop = false,
              bool strict = false);

// sympy.core.evalf.N: N(x, n=15).
ExprPtr N(const ExprPtr& expr, int n = 15);

}  // namespace symcpp

#endif  // SYMCPP_CORE_EVALF_HPP