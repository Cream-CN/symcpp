// SymC++ core/numval.cpp
// Numeric coefficient arithmetic shared by Add/Mul/Pow/printing/assumptions.
// The semantics mirror sympy's Number operator dispatch:
//   Rational + Float  -> Float.__add__(Rational)  (prec = Float._prec)
//   Float + Rational  -> Float.__add__(Rational)
//   Float + Float     -> prec = max(prec_a, prec_b), both mpfs used as-is
//   Rational * Float  -> Float.__mul__(Rational)
// and every Float arithmetic result goes through Float._new(..., zero=True):
// an exact zero result collapses to the Integer zero.
#include "core/numval_internal.hpp"

#include <algorithm>
#include <climits>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"

namespace symcpp {
namespace detail {

namespace {

NumVal make_rat_val(cpp_int p, cpp_int q) {
    if (q < 0) {
        p = -p;
        q = -q;
    }
    if (p == 0) return nv_zero();
    cpp_int g = gcd_int(p, q);
    if (g != 1) {
        p /= g;
        q /= g;
    }
    NumVal v;
    v.is_float = false;
    v.p = p;
    v.q = q;
    v.mpf = fzero();
    v.prec = 0;
    return v;
}

// Float._new(r, prec, zero=True) as a NumVal: zero collapses to exact 0.
NumVal float_result(const Mpf& r, long long prec) {
    if (mpf_eq(r, fzero())) return nv_zero();
    NumVal v;
    v.is_float = true;
    v.mpf = mpf_norm(r, prec);
    v.prec = prec;
    v.p = 0;
    v.q = 1;
    return v;
}

// Compare the exact rational p/q (q > 0) with the finite mpf m.
int cmp_rat_mpf(const cpp_int& p, const cpp_int& q, const Mpf& m) {
    const int rs = (p > 0) - (p < 0);
    if (m.man == 0) return rs;
    const int ms = m.sign ? -1 : 1;
    if (rs == 0) return ms > 0 ? -1 : 1;
    if (rs != ms) return rs < ms ? -1 : 1;
    cpp_int a = p < 0 ? -p : p;
    const cpp_int& b = m.man;
    const long long e = m.exp;
    const cpp_int bq = b * q;  // b > 0, q > 0
    const long long ba = bitlen(a);
    const long long bb = bitlen(bq);
    int mag = 0;
    if (e >= 0) {
        // bits(bq * 2^e) = bb + e
        if (e > ba) {
            mag = -1;
        } else {
            const long long rb = bb + e;  // no overflow: e <= ba
            if (rb > ba) {
                mag = -1;
            } else if (rb < ba) {
                mag = 1;
            } else {
                cpp_int rhs = bq << static_cast<unsigned long long>(e);
                mag = a < rhs ? -1 : (a > rhs ? 1 : 0);
            }
        }
    } else {
        if (e == LLONG_MIN) {
            mag = 1;
        } else {
            const long long ne = -e;
            if (ne > bb) {
                mag = 1;
            } else {
                const long long lb = ba + ne;
                if (lb > bb) {
                    mag = 1;
                } else if (lb < bb) {
                    mag = -1;
                } else {
                    cpp_int lhs = a << static_cast<unsigned long long>(ne);
                    mag = lhs < bq ? -1 : (lhs > bq ? 1 : 0);
                }
            }
        }
    }
    return ms > 0 ? mag : -mag;
}

}  // namespace

NumVal nv_zero() {
    NumVal v;
    v.is_float = false;
    v.p = 0;
    v.q = 1;
    v.mpf = fzero();
    v.prec = 0;
    return v;
}

NumVal nv_one() {
    NumVal v;
    v.is_float = false;
    v.p = 1;
    v.q = 1;
    v.mpf = fzero();
    v.prec = 0;
    return v;
}

NumVal nv_rat(const cpp_int& p, const cpp_int& q) { return make_rat_val(p, q); }

NumVal nv_from_expr(const ExprPtr& e) {
    if (e->is_Float()) {
        const FloatData& d = float_data(e);
        NumVal v;
        v.is_float = true;
        v.mpf = d.mpf;
        v.prec = d.prec;
        v.p = 0;
        v.q = 1;
        return v;
    }
    const RatData& rd = rat_data(e);
    NumVal v;
    v.is_float = false;
    v.p = rd.p;
    v.q = rd.q;
    v.mpf = fzero();
    v.prec = 0;
    return v;
}

ExprPtr nv_to_expr(const NumVal& v) {
    if (v.is_float) {
        return float_from_mpf(v.mpf, v.prec, false);
    }
    return make_rat(v.p, v.q);
}

bool nv_is_zero(const NumVal& v) { return !v.is_float && v.p == 0; }
bool nv_is_one(const NumVal& v) { return !v.is_float && v.p == 1 && v.q == 1; }

int nv_sign(const NumVal& v) {
    if (v.is_float) return mpf_sign(v.mpf);
    return (v.p > 0) - (v.p < 0);
}

NumVal nv_add(const NumVal& a, const NumVal& b) {
    if (!a.is_float && !b.is_float) {
        return make_rat_val(a.p * b.q + b.p * a.q, a.q * b.q);
    }
    if (a.is_float && !b.is_float) {
        const long long prec = a.prec;
        const Mpf rhs = from_rational(b.p, b.q, prec, RoundNearest);
        return float_result(mpf_add(a.mpf, rhs, prec, RoundNearest), prec);
    }
    if (!a.is_float && b.is_float) {
        // Rational.__add__(Float) reflects to Float.__add__(Rational)
        const long long prec = b.prec;
        const Mpf rhs = from_rational(a.p, a.q, prec, RoundNearest);
        return float_result(mpf_add(b.mpf, rhs, prec, RoundNearest), prec);
    }
    const long long prec = std::max(a.prec, b.prec);
    return float_result(mpf_add(a.mpf, b.mpf, prec, RoundNearest), prec);
}

NumVal nv_mul(const NumVal& a, const NumVal& b) {
    if (!a.is_float && !b.is_float) {
        return make_rat_val(a.p * b.p, a.q * b.q);
    }
    if (a.is_float && !b.is_float) {
        const long long prec = a.prec;
        const Mpf rhs = from_rational(b.p, b.q, prec, RoundNearest);
        return float_result(mpf_mul(a.mpf, rhs, prec, RoundNearest), prec);
    }
    if (!a.is_float && b.is_float) {
        // Rational.__mul__(Float) reflects to Float.__mul__(Rational)
        const long long prec = b.prec;
        const Mpf rhs = from_rational(a.p, a.q, prec, RoundNearest);
        return float_result(mpf_mul(b.mpf, rhs, prec, RoundNearest), prec);
    }
    const long long prec = std::max(a.prec, b.prec);
    return float_result(mpf_mul(a.mpf, b.mpf, prec, RoundNearest), prec);
}

NumVal nv_neg(const NumVal& a) {
    if (!a.is_float) return make_rat_val(-a.p, a.q);
    // Float.__neg__: if not self: return self
    if (mpf_sign(a.mpf) == 0) return a;
    NumVal v = a;
    v.mpf = mpf_neg(a.mpf);
    return v;
}

int numval_cmp_expr(const ExprPtr& a, const ExprPtr& b) {
    const bool af = a->is_Float();
    const bool bf = b->is_Float();
    if (!af && !bf) return rat_cmp(a, b);
    if (af && bf) return mpf_cmp(float_data(a).mpf, float_data(b).mpf);
    if (af) {
        const RatData& rd = rat_data(b);
        return -cmp_rat_mpf(rd.p, rd.q, float_data(a).mpf);
    }
    const RatData& rd = rat_data(a);
    return cmp_rat_mpf(rd.p, rd.q, float_data(b).mpf);
}

int numval_sign_expr(const ExprPtr& e) {
    if (e->is_Float()) return mpf_sign(float_data(e).mpf);
    return rat_sign(e);
}

bool numval_is_negative_expr(const ExprPtr& e) { return numval_sign_expr(e) < 0; }
bool numval_is_zero_expr(const ExprPtr& e) { return numval_sign_expr(e) == 0; }
bool numval_is_one_expr(const ExprPtr& e) {
    return e->is_Integer() && rat_is_one(e);
}

ExprPtr numval_neg_expr(const ExprPtr& e) {
    if (e->is_Float()) {
        const FloatData& d = float_data(e);
        if (mpf_sign(d.mpf) == 0) return e;
        return float_from_mpf(mpf_neg(d.mpf), d.prec, true);
    }
    const RatData& rd = rat_data(e);
    return make_rat(-rd.p, rd.q);
}

namespace {

bool bounds_from_float(const FloatData& d, cpp_int& num, cpp_int& den, int& sign) {
    const Mpf& m = d.mpf;
    sign = mpf_sign(m);
    if (sign == 0) {
        num = 0;
        den = 1;
        return true;
    }
    num = m.man;
    if (m.sign) num = -num;
    // keep exact expansion bounded: 2^|exp| bits must fit comfortably
    const long long kMaxShift = 4000000;
    if (m.exp >= 0) {
        if (m.exp > kMaxShift) return false;
        num <<= static_cast<unsigned long long>(m.exp);
        den = 1;
    } else {
        if (-m.exp > kMaxShift) return false;
        den = cpp_int(1) << static_cast<unsigned long long>(-m.exp);
    }
    return true;
}

}  // namespace

bool numval_rational_bounds(const ExprPtr& e, cpp_int& num, cpp_int& den, int& sign) {
    if (!e->is_Float()) {
        const RatData& rd = rat_data(e);
        num = rd.p;
        den = rd.q;
        sign = (rd.p > 0) - (rd.p < 0);
        return true;
    }
    return bounds_from_float(float_data(e), num, den, sign);
}

bool numval_rational_bounds(const Basic& e, cpp_int& num, cpp_int& den, int& sign) {
    if (!e.is_Float()) {
        const RatData& rd = static_cast<const Rational&>(e).data();
        num = rd.p;
        den = rd.q;
        sign = (rd.p > 0) - (rd.p < 0);
        return true;
    }
    return bounds_from_float(float_data(e), num, den, sign);
}

}  // namespace detail
}  // namespace symcpp