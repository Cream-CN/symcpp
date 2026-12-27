// SymC++ src/core/numeric_sign_internal.hpp
// Exact sign of a numeric expression, used where sympy falls back to
// `Expr._eval_is_extended_positive_negative` (expr.py) for numbers.
#ifndef SYMCPP_SRC_CORE_NUMERIC_SIGN_INTERNAL_HPP
#define SYMCPP_SRC_CORE_NUMERIC_SIGN_INTERNAL_HPP

#include "symcpp/core/basic.hpp"

namespace symcpp {
namespace detail {

enum NumericSign {
    NumericSign_Zero = 0,
    NumericSign_Positive = 1,
    NumericSign_Negative = 2,
    NumericSign_NonReal = 3,
    NumericSign_Unknown = 4
};

// Decides the sign of a number built from integers, rationals and rational
// powers of rationals by enclosing it in rational intervals of 128 fractional
// bits.  Values whose sign cannot be separated from zero come back Unknown;
// sympy answers those through evalf(2), which this slice does not model.
NumericSign numeric_sign(const Basic& expr);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_NUMERIC_SIGN_INTERNAL_HPP
