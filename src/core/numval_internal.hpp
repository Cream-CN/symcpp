// Source-private numeric coefficient helpers shared by Float, Add.flatten,
// Mul.flatten, Pow, printing and the assumption handlers.
//
// A NumVal is the C++ counterpart of the Python Number used as an
// associative-operator coefficient: either an exact rational p/q or a Float
// (mpf tuple + binary precision).  Its arithmetic mirrors sympy operator
// dispatch, e.g. Rational(Rational, Float) reflects to Float.__add__, so the
// Float operand decides the working precision.
#ifndef SYMCPP_SRC_CORE_NUMVAL_INTERNAL_HPP
#define SYMCPP_SRC_CORE_NUMVAL_INTERNAL_HPP

#include <string>

#include "core/mpf_internal.hpp"

namespace symcpp {
namespace detail {

// Internal storage behind Float (sympy Float._mpf_ and Float._prec).
struct FloatData {
    Mpf mpf;
    long long prec;
};

const FloatData& float_data(const Basic& e);
const FloatData& float_data(const ExprPtr& e);

// sympy Float._new(mpf, prec, zero=...): `zero` collapses fzero to S.Zero
// (the Integer zero singleton).  Non-finite tuples throw BaseCoreError since
// Infinity / NegativeInfinity / NaN are not part of this slice.
ExprPtr float_from_mpf(const Mpf& mpf, long long prec, bool zero = true);

// Coefficient value: exact rational (is_float == false, p/q in lowest terms,
// q > 0) or binary Float (is_float == true, mpf + prec).  A float result
// that rounds to zero collapses to the exact rational zero, just like
// Float._new(..., zero=True) returns S.Zero.
struct NumVal {
    bool is_float;
    cpp_int p;
    cpp_int q;
    Mpf mpf;
    long long prec;
};

NumVal nv_zero();
NumVal nv_one();
NumVal nv_rat(const cpp_int& p, const cpp_int& q);
NumVal nv_from_expr(const ExprPtr& e);  // Integer / Rational / Float
ExprPtr nv_to_expr(const NumVal& v);    // Float node or exact Rational

bool nv_is_zero(const NumVal& v);  // exact zero
bool nv_is_one(const NumVal& v);   // exactly S.One (Float(1.0) is not)
int nv_sign(const NumVal& v);      // -1, 0, +1

// Arithmetic following sympy operator dispatch: a <op> b evaluates
// a.__op__(b); a Rational left operand reflects to Float.__op__.
NumVal nv_add(const NumVal& a, const NumVal& b);
NumVal nv_mul(const NumVal& a, const NumVal& b);
NumVal nv_neg(const NumVal& a);

// Exact comparisons between Number expressions (Integer/Rational/Float).
int numval_cmp_expr(const ExprPtr& a, const ExprPtr& b);
int numval_sign_expr(const ExprPtr& e);
bool numval_is_negative_expr(const ExprPtr& e);
bool numval_is_zero_expr(const ExprPtr& e);
bool numval_is_one_expr(const ExprPtr& e);
// Negation of a Number expression (sympy -x).
ExprPtr numval_neg_expr(const ExprPtr& e);

// Exact rational value of a finite Number: value = sign * num / den with
// den > 0.  Returns false if the binary exponent is too large to expand.
bool numval_rational_bounds(const ExprPtr& e, cpp_int& num, cpp_int& den, int& sign);
bool numval_rational_bounds(const Basic& e, cpp_int& num, cpp_int& den, int& sign);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_NUMVAL_INTERNAL_HPP