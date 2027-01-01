// SymC++ src/core/numeric_sign.cpp
// Sign of a numeric expression, by enclosing the value in rational intervals.
//
// sympy answers `is_extended_positive` / `is_extended_negative` for numbers in
// `Expr._eval_is_extended_positive_negative` (expr.py) by evaluating to a
// two-digit Float and comparing.  This file computes the same answers exactly
// for the slice this port models: integers, rationals, sums and products of
// them, and rational powers of positive rationals.  Anything outside that slice
// - or too close to zero to be separated at 128 fractional bits - reports
// Unknown rather than guessing.
#include "core/numeric_sign_internal.hpp"

#include <cstddef>

#include "symcpp/core/add.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "core/mpf_internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace detail {

namespace {

const int kFracBits = 128;
const long long kMpfPrec = kFracBits + 64;
// Exponents at or beyond these bounds would need numbers that dwarf the
// interval precision, so they are left undecided.
const int kMaxIntExponent = 32;
const long kMaxRoot = 16;

const cpp_int& scale() {
    static const cpp_int s = cpp_int(1) << kFracBits;
    return s;
}

// Floor of a / b for b > 0 (cpp_int division truncates toward zero).
cpp_int floor_div(const cpp_int& a, const cpp_int& b) {
    cpp_int q = a / b;
    if (a % b != 0 && a < 0) --q;
    return q;
}

cpp_int ceil_div(const cpp_int& a, const cpp_int& b) {
    cpp_int q = a / b;
    if (a % b != 0 && a > 0) ++q;
    return q;
}

// Closed interval [lo, hi] of numbers scaled by 2^kFracBits.
struct Iv {
    cpp_int lo;
    cpp_int hi;
};

Iv iv_zero() {
    Iv out;
    out.lo = 0;
    out.hi = 0;
    return out;
}

Iv iv_one() {
    Iv out;
    out.lo = scale();
    out.hi = scale();
    return out;
}

Iv iv_from_parts(cpp_int p, cpp_int q) {
    if (q < 0) {
        p = -p;
        q = -q;
    }
    Iv out;
    out.lo = floor_div(p * scale(), q);
    out.hi = ceil_div(p * scale(), q);
    return out;
}

bool mpf_exact_parts(const Mpf& x, cpp_int& p, cpp_int& q) {
    if (mpf_is_nan(x) || mpf_is_inf(x)) return false;
    if (mpf_is_zero(x)) {
        p = 0;
        q = 1;
        return true;
    }
    // Never shift a limb buffer by an arbitrary binary exponent: interval
    // refinement only needs moderate exponents and reports Unknown outside.
    if (x.exp > 10000000 || x.exp < -10000000) return false;
    p = x.man;
    if (x.sign) p = -p;
    if (x.exp >= 0) {
        p <<= static_cast<unsigned long>(x.exp);
        q = 1;
    } else {
        q = cpp_int(1) << static_cast<unsigned long>(-x.exp);
    }
    return true;
}

bool iv_from_mpf_bounds(const Mpf& lo, const Mpf& hi, Iv& out) {
    cpp_int pl, ql, ph, qh;
    if (!mpf_exact_parts(lo, pl, ql) || !mpf_exact_parts(hi, ph, qh)) return false;
    out.lo = floor_div(pl * scale(), ql);
    out.hi = ceil_div(ph * scale(), qh);
    return true;
}

Mpf mpf_from_scaled(const cpp_int& v) {
    return from_man_exp(v, -kFracBits, 0, RoundNearest);
}

Iv iv_add(const Iv& a, const Iv& b) {
    Iv out;
    out.lo = a.lo + b.lo;
    out.hi = a.hi + b.hi;
    return out;
}

Iv iv_mul(const Iv& a, const Iv& b) {
    const cpp_int products[4] = {a.lo * b.lo, a.lo * b.hi, a.hi * b.lo, a.hi * b.hi};
    cpp_int lowest = products[0];
    cpp_int highest = products[0];
    for (int i = 1; i < 4; ++i) {
        if (products[i] < lowest) lowest = products[i];
        if (products[i] > highest) highest = products[i];
    }
    Iv out;
    out.lo = floor_div(lowest, scale());
    out.hi = ceil_div(highest, scale());
    return out;
}

// Reciprocal of an interval that excludes zero.
bool iv_inv(const Iv& a, Iv& out) {
    if (a.lo <= 0 && a.hi >= 0) return false;
    const cpp_int& s = scale();
    const cpp_int lo_floor = floor_div(s, a.lo);
    const cpp_int lo_ceil = ceil_div(s, a.lo);
    const cpp_int hi_floor = floor_div(s, a.hi);
    const cpp_int hi_ceil = ceil_div(s, a.hi);
    out.lo = lo_floor < hi_floor ? lo_floor : hi_floor;
    out.hi = lo_ceil > hi_ceil ? lo_ceil : hi_ceil;
    return true;
}

Iv iv_pow_uint(const Iv& base, unsigned long exp) {
    Iv result = iv_one();
    Iv acc = base;
    unsigned long e = exp;
    while (e != 0) {
        if ((e & 1UL) != 0) result = iv_mul(result, acc);
        e >>= 1;
        if (e != 0) acc = iv_mul(acc, acc);
    }
    return result;
}

// `target` for an n-th root over the 2^kFracBits scale: a result r satisfies
// r**n = target, i.e. (r / 2^k)**n = v / 2^k with target = v * 2^(k*(n-1)).
cpp_int root_target(const cpp_int& v, unsigned long n) {
    cpp_int target = v;
    for (unsigned long i = 1; i < n; ++i) target *= scale();
    return target;
}

cpp_int root_floor(const cpp_int& target, unsigned long n) {
    if (target <= 1) return target;
    const unsigned long bits = static_cast<unsigned long>(boost::multiprecision::msb(target));
    cpp_int low = 1;
    cpp_int high = cpp_int(1) << (bits / n + 2);
    while (low + 1 < high) {
        const cpp_int mid = (low + high) / 2;
        if (pow_int(mid, cpp_int(n)) <= target) {
            low = mid;
        } else {
            high = mid;
        }
    }
    return low;
}

cpp_int root_ceil(const cpp_int& target, unsigned long n) {
    const cpp_int floor_root = root_floor(target, n);
    if (pow_int(floor_root, cpp_int(n)) == target) return floor_root;
    return floor_root + 1;
}

struct Value {
    bool real;     // false once the value is known to be non-real
    bool bounded;  // false when no interval could be produced
    Iv interval;
};

bool eval_value(const Basic& expr, Value& out);

bool eval_pow(const Basic& expr, Value& out) {
    const ExprPtr& base = expr.args()[0];
    const ExprPtr& exp = expr.args()[1];
    Value bv;
    Value xv;
    if (!eval_value(*base, bv) || !eval_value(*exp, xv)) return false;
    if (!bv.real || !xv.real) {
        out.real = false;
        out.bounded = true;
        return true;
    }
    if (!bv.bounded || !xv.bounded) return false;

    // The exponent has to be an exact rational to select a branch.
    if (!exp->is_Integer() && !exp->is_Rational()) return false;
    const RatData& xd = static_cast<const Rational&>(*exp).data();
    if (xd.q == 1) {
        if (xd.p > kMaxIntExponent || xd.p < -kMaxIntExponent) return false;
        const unsigned long magnitude =
            abs_int(xd.p).convert_to<unsigned long>();
        Iv powered = iv_pow_uint(bv.interval, magnitude);
        if (xd.p < 0) {
            Iv inverted;
            if (!iv_inv(powered, inverted)) return false;
            powered = inverted;
        }
        out.real = true;
        out.bounded = true;
        out.interval = powered;
        return true;
    }

    // Non-integer rational exponent: sympy takes the principal branch, so a
    // negative base gives a non-real value.
    if (bv.interval.hi < 0) {
        out.real = false;
        out.bounded = true;
        return true;
    }
    if (bv.interval.lo <= 0) return false;  // straddles zero
    if (xd.q > kMaxRoot || abs_int(xd.p) > kMaxIntExponent) return false;

    const unsigned long root = xd.q.convert_to<unsigned long>();
    const unsigned long numerator = abs_int(xd.p).convert_to<unsigned long>();
    Iv powered = iv_pow_uint(bv.interval, numerator);
    if (xd.p < 0) {
        Iv inverted;
        if (!iv_inv(powered, inverted)) return false;
        powered = inverted;
    }
    if (powered.lo < 0) return false;
    Iv rooted;
    rooted.lo = root_floor(root_target(powered.lo, root), root);
    rooted.hi = root_ceil(root_target(powered.hi, root), root);
    out.real = true;
    out.bounded = true;
    out.interval = rooted;
    return true;
}

bool eval_value(const Basic& expr, Value& out) {
    switch (expr.kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational: {
            const RatData& d = static_cast<const Rational&>(expr).data();
            out.real = true;
            out.bounded = true;
            out.interval = iv_from_parts(d.p, d.q);
            return true;
        }
        case NodeKind_Float: {
            // A binary Float is exactly p / q with q a power of two; the
            // rational bounds come straight from the mpf triple.
            cpp_int p;
            cpp_int q;
            int sign = 1;
            out.real = true;
            if (!numval_rational_bounds(expr, p, q, sign)) {
                out.bounded = false;
                return true;
            }
            if (sign < 0) p = -p;
            out.bounded = true;
            out.interval = iv_from_parts(p, q);
            return true;
        }
        case NodeKind_ImaginaryUnit: {
            out.real = false;
            out.bounded = true;
            return true;
        }
        case NodeKind_Add: {
            const std::vector<ExprPtr>& args = expr.args();
            Value acc;
            acc.real = true;
            acc.bounded = true;
            acc.interval = iv_zero();
            for (std::size_t i = 0; i < args.size(); ++i) {
                Value term;
                if (!eval_value(*args[i], term)) return false;
                if (!term.real) acc.real = false;
                if (!acc.real || !term.bounded) {
                    acc.bounded = false;
                    continue;
                }
                acc.interval = iv_add(acc.interval, term.interval);
            }
            out = acc;
            return true;
        }
        case NodeKind_Mul: {
            const std::vector<ExprPtr>& args = expr.args();
            Value acc;
            acc.real = true;
            acc.bounded = true;
            acc.interval = iv_one();
            for (std::size_t i = 0; i < args.size(); ++i) {
                Value factor;
                if (!eval_value(*args[i], factor)) return false;
                if (!factor.real) acc.real = false;
                if (!acc.real || !factor.bounded) {
                    acc.bounded = false;
                    continue;
                }
                acc.interval = iv_mul(acc.interval, factor.interval);
            }
            out = acc;
            return true;
        }
        case NodeKind_Pow:
            return eval_pow(expr, out);
        case NodeKind_Exp1: {
            const Mpf lo = mpf_e(kMpfPrec, RoundFloor);
            const Mpf hi = mpf_e(kMpfPrec, RoundCeiling);
            out.real = true;
            out.bounded = iv_from_mpf_bounds(lo, hi, out.interval);
            return true;
        }
        case NodeKind_Pi: {
            const Mpf lo = mpf_pi(kMpfPrec, RoundFloor);
            const Mpf hi = mpf_pi(kMpfPrec, RoundCeiling);
            out.real = true;
            out.bounded = iv_from_mpf_bounds(lo, hi, out.interval);
            return true;
        }
        case NodeKind_Exp: {
            Value av;
            if (!eval_value(*expr.args()[0], av)) return false;
            if (!av.real) {
                out.real = false;
                out.bounded = true;
                return true;
            }
            if (!av.bounded) {
                out.real = true;
                out.bounded = false;
                return true;
            }
            // exp(x) has binary exponent ~x/ln(2); keep interval refinement
            // within moderate magnitudes and leave extreme arguments
            // undecided (Unknown) as this file's contract requires.
            static const cpp_int max_exp_scaled = cpp_int(100000) << kFracBits;
            if (av.interval.lo > max_exp_scaled || av.interval.hi > max_exp_scaled ||
                av.interval.lo < -max_exp_scaled || av.interval.hi < -max_exp_scaled) {
                out.real = true;
                out.bounded = false;
                return true;
            }
            const Mpf xlo = mpf_from_scaled(av.interval.lo);
            const Mpf xhi = mpf_from_scaled(av.interval.hi);
            const Mpf lo = mpf_exp(xlo, kMpfPrec, RoundFloor);
            const Mpf hi = mpf_exp(xhi, kMpfPrec, RoundCeiling);
            out.real = true;
            out.bounded = iv_from_mpf_bounds(lo, hi, out.interval);
            return true;
        }
        case NodeKind_Log: {
            Value av;
            if (!eval_value(*expr.args()[0], av)) return false;
            if (!av.real) {
                out.real = false;
                out.bounded = true;
                return true;
            }
            if (!av.bounded) {
                out.real = true;
                out.bounded = false;
                return true;
            }
            if (av.interval.hi < 0) {
                out.real = false;
                out.bounded = true;
                return true;
            }
            if (av.interval.lo <= 0) {
                out.real = true;
                out.bounded = false;
                return true;
            }
            // Keep log interval refinement within arguments of size <= 2**4096
            // (lo > 0 already checked) so fixed-point shifts stay small.
            static const cpp_int max_log_scaled = cpp_int(1) << (4096 + kFracBits);
            if (av.interval.hi > max_log_scaled) {
                out.real = true;
                out.bounded = false;
                return true;
            }
            const Mpf xlo = mpf_from_scaled(av.interval.lo);
            const Mpf xhi = mpf_from_scaled(av.interval.hi);
            const Mpf lo = mpf_ln(xlo, kMpfPrec, RoundFloor);
            const Mpf hi = mpf_ln(xhi, kMpfPrec, RoundCeiling);
            out.real = true;
            out.bounded = iv_from_mpf_bounds(lo, hi, out.interval);
            return true;
        }
        case NodeKind_ComplexInfinity:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial:
        case NodeKind_Symbol:
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            break;
    }
    return false;
}

}  // namespace

NumericSign numeric_sign(const Basic& expr) {
    Value value;
    if (!eval_value(expr, value)) return NumericSign_Unknown;
    if (!value.real) return NumericSign_NonReal;
    if (!value.bounded) return NumericSign_Unknown;
    if (value.interval.lo > 0) return NumericSign_Positive;
    if (value.interval.hi < 0) return NumericSign_Negative;
    if (value.interval.lo == 0 && value.interval.hi == 0) return NumericSign_Zero;
    return NumericSign_Unknown;
}

}  // namespace detail
}  // namespace symcpp
