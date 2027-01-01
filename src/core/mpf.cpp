// SymC++ core/mpf.cpp
// Port of mpmath/libmp/libmpf.py (mpmath 1.4.1) subset used by evalf.
#include "core/mpf_internal.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <vector>

#include "symcpp/core/coreerrors.hpp"

namespace symcpp {
namespace detail {

namespace {

Mpf make_mpf(int sign, const cpp_int& man, long long exp, long long bc) {
    Mpf r;
    r.sign = sign;
    r.man = man;
    r.exp = exp;
    r.bc = bc;
    return r;
}

bool shifts_down(Round rnd, int sign) {
    switch (rnd) {
        case RoundFloor:
            return sign == 0;
        case RoundCeiling:
            return sign == 1;
        case RoundDown:
            return true;
        case RoundUp:
            return false;
        default:
            return true;
    }
}

// Upper bound for a single left shift (in bits, ~12 MB).  Right shifts of a
// cpp_int never allocate larger than the input and are left unrestricted.
const long long kMaxLeftShiftBits = 100000000LL;

// mpmath round_int (libmpf.py:86), made safe for n <= 0 and LLONG_MIN.
cpp_int round_int(const cpp_int& x, long long n, Round rnd) {
    if (n == 0) return x;
    if (n < 0) {
        if (n == std::numeric_limits<long long>::min()) {
            throw BaseCoreError("mpf: shift exponent overflow");
        }
        return shl(x, -n);
    }
    const long long half = n - 1;  // n > 0 so half >= 0
    if (rnd == RoundNearest) {
        if (x >= 0) {
            cpp_int t = shr(x, half);
            bool up = (t & 1) != 0 &&
                      (((t & 2) != 0) || ((x & (shl(cpp_int(1), half) - 1)) != 0));
            if (up) return (t >> 1) + 1;
            return t >> 1;
        }
        return -round_int(-x, n, rnd);
    }
    if (rnd == RoundFloor) return shr(x, n);
    if (rnd == RoundCeiling) return -shr(-x, n);
    if (rnd == RoundDown) {
        if (x >= 0) return shr(x, n);
        return -shr(-x, n);
    }
    // RoundUp
    if (x >= 0) return -shr(-x, n);
    return shr(x, n);
}

}  // namespace

// Checked exponent arithmetic: Mpf stores the binary exponent in a signed
// 64-bit integer, while SymPy/mpmath support arbitrary Python integer
// exponents.  Overflowing inputs (e.g. crafted Float strings such as
// "1e9223372036854775807") must report a domain error instead of invoking
// signed-overflow UB or wrapping to a wrong finite value.
long long checked_add_exp(long long a, long long b) {
    if ((b > 0 && a > std::numeric_limits<long long>::max() - b) ||
        (b < 0 && a < std::numeric_limits<long long>::min() - b)) {
        throw BaseCoreError("mpf: exponent overflow");
    }
    return a + b;
}

long long checked_sub_exp(long long a, long long b) {
    if ((b > 0 && a < std::numeric_limits<long long>::min() + b) ||
        (b < 0 && a > std::numeric_limits<long long>::max() + b)) {
        throw BaseCoreError("mpf: exponent overflow");
    }
    return a - b;
}

long long checked_cpp_to_ll(const cpp_int& v, long long margin) {
    const cpp_int lo = std::numeric_limits<long long>::min() + margin;
    const cpp_int hi = std::numeric_limits<long long>::max() - margin;
    if (v < lo || v > hi) {
        throw BaseCoreError("mpf: exponent overflow");
    }
    return v.convert_to<long long>();
}

long long checked_mul_exp(long long a, long long b) {
    if (a == 0 || b == 0) return 0;
    const cpp_int v = cpp_int(a) * cpp_int(b);
    if (v > std::numeric_limits<long long>::max() ||
        v < std::numeric_limits<long long>::min()) {
        throw BaseCoreError("mpf: exponent overflow");
    }
    return v.convert_to<long long>();
}

long long checked_mul_exp_cpp(long long a, const cpp_int& b) {
    if (a == 0 || b == 0) return 0;
    const cpp_int v = cpp_int(a) * b;
    if (v > std::numeric_limits<long long>::max() ||
        v < std::numeric_limits<long long>::min()) {
        throw BaseCoreError("mpf: exponent overflow");
    }
    return v.convert_to<long long>();
}

namespace {

// mpmath supports arbitrary Python integer decimal exponents; this slice
// keeps a signed 64-bit binary exponent and bounds the decimal exponent to a
// range whose binary exponent (about 3.32 * exp) leaves ample headroom.
const long long kMaxDecimalExponent = 1000000000000000LL;

// libmpf.py:132 _normalize.  bc must be the exact bit length of man.
Mpf normalize_impl(int sign, const cpp_int& man, long long exp, long long bc, long long prec,
                   Round rnd) {
    if (man == 0) return fzero();
    cpp_int m = man;
    long long e = exp;
    if (bc > prec) {
        long long n = bc - prec;
        if (rnd == RoundNearest) {
            cpp_int t = m >> (n - 1);
            bool up = (t & 1) != 0 &&
                      (((t & 2) != 0) ||
                       ((m & ((cpp_int(1) << (n - 1)) - 1)) != 0));
            if (up) {
                m = (t >> 1) + 1;
            } else {
                m = t >> 1;
            }
        } else if (shifts_down(rnd, sign)) {
            m >>= n;
        } else {
            m = -((-m) >> n);
        }
        e = checked_add_exp(e, n);
    }
    if (m == 0) return fzero();
    // Strip trailing zero bits.
    if (!boost::multiprecision::bit_test(m, 0)) {
        long long t = static_cast<long long>(boost::multiprecision::lsb(m));
        m >>= t;
        e = checked_add_exp(e, t);
    }
    return make_mpf(sign, m, e, bitlen(m));
}

}  // namespace

// ---- integer helpers --------------------------------------------------------

long long bitlen(const cpp_int& x) {
    if (x == 0) return 0;
    return static_cast<long long>(boost::multiprecision::msb(x)) + 1;
}

cpp_int shl(const cpp_int& x, long long n) {
    if (n >= 0) {
        if (n > kMaxLeftShiftBits) {
            throw BaseCoreError("mpf: left shift exceeds slice size budget");
        }
        return x << static_cast<unsigned long long>(n);
    }
    if (n == std::numeric_limits<long long>::min()) return cpp_int(0);
    return x >> static_cast<unsigned long long>(-n);
}

cpp_int shr(const cpp_int& x, long long n) {
    if (n >= 0) return x >> static_cast<unsigned long long>(n);
    if (n == std::numeric_limits<long long>::min()) {
        throw BaseCoreError("mpf: shift exponent overflow");
    }
    return shl(x, -n);
}

cpp_int floor_div(const cpp_int& a, const cpp_int& b) {
    cpp_int q = a / b;
    if (a < 0 && (a % b) != 0) q -= 1;
    return q;
}

cpp_int floor_mod(const cpp_int& a, const cpp_int& b) { return a - floor_div(a, b) * b; }

namespace {

std::vector<long long> isqrt_giant_steps(long long start, long long target) {
    std::vector<long long> out;
    out.push_back(target);
    while (out.back() > start * 2) {
        out.push_back(out.back() / 2 + 2);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

}  // namespace

cpp_int isqrt_int(const cpp_int& x) {
    if (x <= 0) return cpp_int(0);
    const long long bl = bitlen(x);
    // boost::multiprecision::sqrt uses bit-by-bit non-restoring square root
    // (O(N^2) limb shifts per call), which stalls for multi-hundred-thousand-bit
    // radicands (e.g. log_agm/agm_fixed/exp_series at Float('1e100000') precision).
    // Keep it only for small radicands and use Newton's method above.
    if (bl <= 1024) return boost::multiprecision::sqrt(x);

    // Division-free Newton iteration for 1/sqrt(x) at doubling precision
    // (mirrors mpmath isqrt_fast), followed by exact Heron refinement and a
    // floor correction so the result is mathematically exact floor(sqrt(x)).
    const long long guard_bits = 10;
    const cpp_int xx = x << (2 * guard_bits);
    long long bc = bl + 2 * guard_bits;
    bc += (bc & 1);
    const long long hbc = bc / 2;
    const long long startprec = std::min(50LL, hbc);

    const cpp_int top = xx >> static_cast<unsigned long long>(bc - 2 * startprec);
    const double xd = top.convert_to<double>();
    const double rd = std::ldexp(1.0, static_cast<int>(2 * startprec)) * std::pow(xd, -0.5);
    cpp_int r = static_cast<long long>(std::floor(rd + 0.5));
    if (r < 1) r = 1;

    long long pp = startprec;
    long long last_p = startprec;
    const std::vector<long long> steps = isqrt_giant_steps(startprec, hbc);
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const long long p = steps[i];
        const long long r2sh = 2 * pp - p;
        const cpp_int rr = r * r;
        cpp_int r2;
        if (r2sh >= 0) r2 = rr >> static_cast<unsigned long long>(r2sh);
        else r2 = rr << static_cast<unsigned long long>(-r2sh);
        const long long xsh = bc - p;
        cpp_int xs;
        if (xsh >= 0) xs = xx >> static_cast<unsigned long long>(xsh);
        else xs = xx << static_cast<unsigned long long>(-xsh);
        cpp_int xr2 = xs * r2;
        if (p >= 0) xr2 = xr2 >> static_cast<unsigned long long>(p);
        else xr2 = xr2 << static_cast<unsigned long long>(-p);
        r = (r * ((cpp_int(3) << static_cast<unsigned long long>(p)) - xr2)) >>
            static_cast<unsigned long long>(pp + 1);
        pp = p;
        last_p = p;
    }
    cpp_int s = (r * (xx >> static_cast<unsigned long long>(hbc))) >>
                static_cast<unsigned long long>(last_p + guard_bits);
    if (s < 1) s = 1;

    // Exact floor(sqrt(x)) correction.  Reciprocal Newton computes s to ~hbc
    // bits of precision, so s is within a few integer units of isqrt(x).  Keep
    // s2 = s*s updated incrementally ((s+-1)^2 = s^2 +- 2s + 1) to avoid any
    // O(N^2) long division.  Fall back to exact Heron only in pathological cases.
    cpp_int s2 = s * s;
    long long corr_steps = 0;
    while (s2 > x) {
        if (++corr_steps > 4096) break;
        --s;
        if (s < 0) { s = 0; s2 = 0; break; }
        s2 -= (s << 1) + 1;
    }
    while (s2 + (s << 1) + 1 <= x) {
        if (++corr_steps > 8192) break;
        s2 += (s << 1) + 1;
        ++s;
    }
    if (corr_steps > 4096) {
        // Rare defensive fallback (never expected on converged Newton result).
        s = (s + x / s) >> 1;
        for (;;) {
            const cpp_int t = (s + x / s) >> 1;
            if (t >= s) break;
            s = t;
        }
        while (s * s > x) --s;
        while ((s + 1) * (s + 1) <= x) ++s;
    }
    return s;
}

// ---- named constants --------------------------------------------------------

Mpf fzero() { return make_mpf(0, cpp_int(0), 0, 0); }
Mpf fone() { return make_mpf(0, cpp_int(1), 0, 1); }
Mpf fnone() { return make_mpf(1, cpp_int(1), 0, 1); }
Mpf ftwo() { return make_mpf(0, cpp_int(1), 1, 1); }
Mpf fhalf() { return make_mpf(0, cpp_int(1), -1, 1); }
Mpf ften() { return make_mpf(0, cpp_int(5), 1, 3); }
Mpf fnan() { return make_mpf(0, cpp_int(0), -123, -1); }
Mpf finf() { return make_mpf(0, cpp_int(0), -456, -2); }
Mpf fninf() { return make_mpf(1, cpp_int(0), -789, -3); }

bool mpf_eq(const Mpf& s, const Mpf& t) {
    return s.sign == t.sign && s.exp == t.exp && s.bc == t.bc && s.man == t.man;
}

bool mpf_is_zero(const Mpf& x) { return x.man == 0 && x.bc == 0; }
bool mpf_is_nan(const Mpf& x) { return x.bc == -1; }
bool mpf_is_inf(const Mpf& x) { return x.bc == -2 || x.bc == -3; }
bool mpf_is_special(const Mpf& x) { return x.man == 0 && x.exp != 0; }

// ---- precision conversions --------------------------------------------------

long long prec_to_dps(long long n) {
    static const double blog2_10 = 3.3219280948873626;
    const long long v = static_cast<long long>(std::nearbyint(static_cast<double>(n) / blog2_10)) - 1;
    return v < 1 ? 1 : v;
}

long long dps_to_prec(long long n) {
    static const long double blog2_10 = 3.32192809488736234787L;
    if (n < 1) return 1;
    const long double scaled = std::nearbyint((static_cast<long double>(n) + 1.0L) * blog2_10);
    if (scaled > static_cast<long double>(std::numeric_limits<long long>::max()) / 4.0L) {
        throw BaseCoreError("mpf: precision exceeds slice range");
    }
    return static_cast<long long>(scaled);
}

long long repr_dps(long long n) {
    const long long dps = prec_to_dps(n);
    if (dps == 15) return 17;
    return dps + 3;
}

Round reciprocal_rnd(Round r) {
    switch (r) {
        case RoundDown: return RoundUp;
        case RoundUp: return RoundDown;
        case RoundFloor: return RoundCeiling;
        case RoundCeiling: return RoundFloor;
        default: return RoundNearest;
    }
}

Round negative_rnd(Round r) {
    switch (r) {
        case RoundFloor: return RoundCeiling;
        case RoundCeiling: return RoundFloor;
        default: return r;
    }
}

// ---- constructors -----------------------------------------------------------

Mpf normalize(int sign, const cpp_int& man, long long exp, long long bc, long long prec, Round rnd) {
    return normalize_impl(sign, man, exp, bc, prec, rnd);
}

Mpf from_man_exp(const cpp_int& man_signed, long long exp, long long prec, Round rnd) {
    int sign = 0;
    cpp_int man = man_signed;
    if (man < 0) {
        sign = 1;
        man = -man;
    }
    if (man == 0) return fzero();
    if (prec <= 0) {
        // Exact: strip trailing zero bits.
        long long t = static_cast<long long>(boost::multiprecision::lsb(man));
        man >>= t;
        exp += t;
        return make_mpf(sign, man, exp, bitlen(man));
    }
    return normalize_impl(sign, man, exp, bitlen(man), prec, rnd);
}

Mpf from_int(const cpp_int& n, long long prec, Round rnd) {
    return from_man_exp(n, 0, prec, rnd);
}

Mpf from_rational(const cpp_int& p, const cpp_int& q, long long prec, Round rnd) {
    return mpf_div(from_int(p), from_int(q), prec, rnd);
}

Mpf from_double(double x, long long prec, Round rnd) {
    if (x != x) return fnan();
    if (x == HUGE_VAL) return finf();
    if (x == -HUGE_VAL) return fninf();
    int e = 0;
    const double m = std::frexp(x, &e);  // x = m * 2^e, 0.5 <= |m| < 1
    const double scaled = std::ldexp(m, 53);
    const long long mant = static_cast<long long>(scaled);
    return from_man_exp(cpp_int(mant), static_cast<long long>(e) - 53, prec, rnd);
}

Mpf mpf_norm(const Mpf& x, long long prec) {
    if (x.man == 0) {
        if (x.bc == 0) return fzero();
        return x;
    }
    return normalize_impl(x.sign, x.man, x.exp, x.bc, prec, RoundNearest);
}

cpp_int to_int(const Mpf& s, Round rnd) {
    if (s.man == 0 && s.exp != 0) {
        if (mpf_is_nan(s)) throw std::domain_error("cannot convert nan to int");
        throw std::overflow_error("cannot convert infinity to int");
    }
    if (s.exp >= 0) {
        cpp_int v = shl(s.man, s.exp);
        return s.sign ? -v : v;
    }
    const long long pos_exp = checked_sub_exp(0, s.exp);
    if (rnd == kRoundFast) {
        cpp_int v = shr(s.man, pos_exp);
        return s.sign ? -v : v;
    }
    if (s.sign) return round_int(-s.man, pos_exp, rnd);
    return round_int(s.man, pos_exp, rnd);
}

cpp_int to_fixed(const Mpf& s, long long prec) {
    const long long offset = checked_add_exp(s.exp, prec);
    cpp_int v = shl(s.man, offset);
    return s.sign ? -v : v;
}

// ---- predicates & comparisons -----------------------------------------------

int mpf_sign(const Mpf& s) {
    if (s.man == 0) {
        if (mpf_eq(s, finf())) return 1;
        if (mpf_eq(s, fninf())) return -1;
        return 0;
    }
    return s.sign ? -1 : 1;
}

Mpf mpf_pos(const Mpf& s, long long prec, Round rnd) {
    if (prec != 0) {
        if (s.man == 0 && s.exp != 0) return s;
        return normalize_impl(s.sign, s.man, s.exp, s.bc, prec, rnd);
    }
    return s;
}

Mpf mpf_neg(const Mpf& s, long long prec, Round rnd) {
    if (s.man == 0) {
        if (s.exp != 0) {
            if (mpf_eq(s, finf())) return fninf();
            if (mpf_eq(s, fninf())) return finf();
        }
        return s;
    }
    if (prec == 0) return make_mpf(1 - s.sign, s.man, s.exp, s.bc);
    return normalize_impl(1 - s.sign, s.man, s.exp, s.bc, prec, rnd);
}

Mpf mpf_abs(const Mpf& s, long long prec, Round rnd) {
    if (s.man == 0 && s.exp != 0) {
        if (mpf_eq(s, fninf())) return finf();
        return s;
    }
    if (prec == 0) {
        if (s.sign) return make_mpf(0, s.man, s.exp, s.bc);
        return s;
    }
    return normalize_impl(0, s.man, s.exp, s.bc, prec, rnd);
}

Mpf mpf_shift(const Mpf& s, long long n) {
    if (s.man == 0) return s;
    return make_mpf(s.sign, s.man, checked_add_exp(s.exp, n), s.bc);
}

int mpf_cmp(const Mpf& s, const Mpf& t) {
    const bool sz = mpf_eq(s, fzero());
    const bool tz = mpf_eq(t, fzero());
    if (s.man == 0 || t.man == 0) {
        if (sz) return -mpf_sign(t);
        if (tz) return mpf_sign(s);
        if (mpf_eq(s, t)) return 0;
        if (mpf_eq(t, fnan())) return 1;
        if (mpf_eq(s, finf())) return 1;
        if (mpf_eq(t, fninf())) return 1;
        return -1;
    }
    if (s.sign != t.sign) {
        if (!s.sign) return 1;
        return -1;
    }
    if (s.exp == t.exp) {
        if (s.man == t.man) return 0;
        if (s.man > t.man) return s.sign ? -1 : 1;
        return s.sign ? 1 : -1;
    }
    const long long a = s.bc + s.exp;
    const long long b = t.bc + t.exp;
    if (s.sign) {
        if (a < b) return 1;
        if (a > b) return -1;
    } else {
        if (a < b) return -1;
        if (a > b) return 1;
    }
    const Mpf delta = mpf_sub(s, t, 5, RoundFloor);
    if (delta.sign) return -1;
    return 1;
}

bool mpf_lt(const Mpf& s, const Mpf& t) {
    if (mpf_is_nan(s) || mpf_is_nan(t)) return false;
    return mpf_cmp(s, t) < 0;
}

bool mpf_le(const Mpf& s, const Mpf& t) {
    if (mpf_is_nan(s) || mpf_is_nan(t)) return false;
    return mpf_cmp(s, t) <= 0;
}

bool mpf_gt(const Mpf& s, const Mpf& t) {
    if (mpf_is_nan(s) || mpf_is_nan(t)) return false;
    return mpf_cmp(s, t) > 0;
}

bool mpf_ge(const Mpf& s, const Mpf& t) {
    if (mpf_is_nan(s) || mpf_is_nan(t)) return false;
    return mpf_cmp(s, t) >= 0;
}

// ---- arithmetic -------------------------------------------------------------

namespace {

Mpf mpf_add_impl(const Mpf& s, const Mpf& t_in, long long prec, Round rnd, bool sub) {
    int ssign = s.sign;
    const cpp_int& sman = s.man;
    const long long sexp = s.exp;
    const long long sbc = s.bc;
    int tsign = t_in.sign ^ (sub ? 1 : 0);
    const cpp_int& tman = t_in.man;
    const long long texp = t_in.exp;
    const long long tbc = t_in.bc;

    if (sman != 0 && tman != 0) {
        const long long offset = checked_sub_exp(sexp, texp);
        if (offset > 0) {
            if (offset > 100 && prec != 0) {
                const long long delta = checked_sub_exp(
                    checked_sub_exp(checked_add_exp(sbc, sexp), tbc), texp);
                if (delta > prec + 4) {
                    const long long off = checked_add_exp(prec, 4);
                    cpp_int sm = shl(sman, off);
                    if (tsign == ssign) sm += 1;
                    else sm -= 1;
                    return normalize_impl(ssign, sm, checked_sub_exp(sexp, off), bitlen(sm), prec, rnd);
                }
            }
            cpp_int man;
            if (ssign == tsign) {
                man = tman + shl(sman, offset);
            } else {
                if (ssign) man = tman - shl(sman, offset);
                else man = shl(sman, offset) - tman;
                if (man >= 0) ssign = 0;
                else {
                    man = -man;
                    ssign = 1;
                }
            }
            const long long bc = bitlen(man);
            return normalize_impl(ssign, man, texp, bc, prec != 0 ? prec : bc, rnd);
        }
        if (offset < 0) {
            if (offset < -100 && prec != 0) {
                const long long delta = checked_sub_exp(
                    checked_sub_exp(checked_add_exp(tbc, texp), sbc), sexp);
                if (delta > prec + 4) {
                    const long long off = checked_add_exp(prec, 4);
                    cpp_int tm = shl(tman, off);
                    if (ssign == tsign) tm += 1;
                    else tm -= 1;
                    return normalize_impl(tsign, tm, checked_sub_exp(texp, off), bitlen(tm), prec, rnd);
                }
            }
            const long long nshift = checked_sub_exp(0, offset);
            cpp_int man;
            if (ssign == tsign) {
                man = sman + shl(tman, nshift);
            } else {
                if (tsign) man = sman - shl(tman, nshift);
                else man = shl(tman, nshift) - sman;
                if (man >= 0) ssign = 0;
                else {
                    man = -man;
                    ssign = 1;
                }
            }
            const long long bc = bitlen(man);
            return normalize_impl(ssign, man, sexp, bc, prec != 0 ? prec : bc, rnd);
        }
        cpp_int man;
        if (ssign == tsign) {
            man = tman + sman;
        } else {
            if (ssign) man = tman - sman;
            else man = sman - tman;
            if (man >= 0) ssign = 0;
            else {
                man = -man;
                ssign = 1;
            }
        }
        const long long bc = bitlen(man);
        return normalize_impl(ssign, man, texp, bc, prec != 0 ? prec : bc, rnd);
    }

    // Handle zeros and special numbers.
    const Mpf t = sub ? mpf_neg(t_in) : t_in;
    if (sman == 0) {
        if (sexp != 0) {
            if (mpf_eq(s, t) || t.man != 0 || t.exp == 0) return s;
            return fnan();
        }
        if (t.man != 0) {
            return normalize_impl(tsign, t.man, t.exp, t.bc, prec != 0 ? prec : t.bc, rnd);
        }
        return t;
    }
    if (texp != 0) return t;
    if (sman != 0) {
        return normalize_impl(ssign, sman, sexp, sbc, prec != 0 ? prec : sbc, rnd);
    }
    return s;
}

}  // namespace

Mpf mpf_add(const Mpf& s, const Mpf& t, long long prec, Round rnd) {
    return mpf_add_impl(s, t, prec, rnd, false);
}

Mpf mpf_sub(const Mpf& s, const Mpf& t, long long prec, Round rnd) {
    return mpf_add_impl(s, t, prec, rnd, true);
}

Mpf mpf_mul(const Mpf& s, const Mpf& t, long long prec, Round rnd) {
    const int sign = s.sign ^ t.sign;
    cpp_int man = s.man * t.man;
    if (man != 0) {
        const long long bc = bitlen(man);
        const long long sum_exp = checked_add_exp(s.exp, t.exp);
        if (prec != 0) {
            return normalize_impl(sign, man, sum_exp, bc, prec, rnd);
        }
        return make_mpf(sign, man, sum_exp, bc);
    }
    const bool s_special = s.man == 0 && s.exp != 0;
    const bool t_special = t.man == 0 && t.exp != 0;
    if (!s_special && !t_special) return fzero();
    if (mpf_is_nan(s) || mpf_is_nan(t)) return fnan();
    Mpf a = s;
    Mpf b = t;
    if (b.man == 0 && b.exp != 0) std::swap(a, b);  // now b is the non-special
    if (mpf_eq(b, fzero())) return fnan();
    return (mpf_sign(a) * mpf_sign(b) > 0) ? finf() : fninf();
}

Mpf mpf_mul_int(const Mpf& s, const cpp_int& n, long long prec, Round rnd) {
    if (s.man == 0) {
        return mpf_mul(s, from_int(n), prec, rnd);
    }
    if (n == 0) return fzero();
    int sign = s.sign;
    cpp_int nn = n;
    if (nn < 0) {
        sign ^= 1;
        nn = -nn;
    }
    cpp_int man = s.man * nn;
    return normalize_impl(sign, man, s.exp, bitlen(man), prec, rnd);
}

Mpf mpf_div(const Mpf& s, const Mpf& t, long long prec, Round rnd) {
    if (s.man == 0 || t.man == 0) {
        if (mpf_eq(s, fzero())) {
            if (mpf_eq(t, fzero())) throw ZeroDivisionError("division by zero");
            if (mpf_is_nan(t)) return fnan();
            return fzero();
        }
        if (mpf_eq(t, fzero())) throw ZeroDivisionError("division by zero");
        const bool s_special = s.man == 0 && s.exp != 0;
        const bool t_special = t.man == 0 && t.exp != 0;
        if (s_special && t_special) return fnan();
        if (mpf_is_nan(s) || mpf_is_nan(t)) return fnan();
        if (!t_special) {
            if (mpf_eq(t, fzero())) return fnan();
            return (mpf_sign(s) * mpf_sign(t) > 0) ? finf() : fninf();
        }
        return fzero();
    }
    const int sign = s.sign ^ t.sign;
    if (t.man == 1) {
        return normalize_impl(sign, s.man, checked_sub_exp(s.exp, t.exp), s.bc, prec, rnd);
    }
    long long extra;
    if (prec == 0) {
        extra = std::max(s.bc, t.bc) - s.bc + t.bc + 5;
    } else {
        extra = prec - s.bc + t.bc + 5;
    }
    if (extra < 5) extra = 5;
    const cpp_int num = s.man << static_cast<unsigned long long>(extra);
    cpp_int quot = num / t.man;
    const bool has_rem = (num % t.man) != 0;
    if (has_rem) {
        quot = (quot << 1) + 1;
        extra += 1;
    }
    const long long bc = bitlen(quot);
    return normalize_impl(sign, quot,
                          checked_sub_exp(checked_sub_exp(s.exp, t.exp), extra),
                          bc, prec != 0 ? prec : bc, rnd);
}

Mpf mpf_rdiv_int(const cpp_int& n, const Mpf& t, long long prec, Round rnd) {
    if (n == 0 || t.man == 0) {
        return mpf_div(from_int(n), t, prec, rnd);
    }
    int sign = t.sign;
    cpp_int nn = n;
    if (nn < 0) {
        sign ^= 1;
        nn = -nn;
    }
    const long long extra = prec + t.bc + 5;
    const cpp_int num = nn << static_cast<unsigned long long>(extra);
    cpp_int quot = num / t.man;
    const bool has_rem = (num % t.man) != 0;
    const long long neg_texp = checked_sub_exp(0, t.exp);
    if (has_rem) {
        quot = (quot << 1) + 1;
        return normalize_impl(sign, quot,
                              checked_sub_exp(checked_sub_exp(neg_texp, extra), 1),
                              bitlen(quot), prec, rnd);
    }
    return normalize_impl(sign, quot, checked_sub_exp(neg_texp, extra), bitlen(quot), prec, rnd);
}

Mpf mpf_pow_int(const Mpf& s, const cpp_int& n, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (s.man == 0 && s.exp != 0) {
        if (mpf_eq(s, finf())) {
            if (n > 0) return s;
            if (n == 0) return fone();
            return fzero();
        }
        if (mpf_eq(s, fninf())) {
            if (n > 0) return boost::multiprecision::bit_test(n, 0) ? fninf() : finf();
            if (n == 0) return fone();
            return fzero();
        }
        if (n == 0) return fone();
        return fnan();
    }
    if (n == 0) return fone();
    if (n == 1) return mpf_pos(s, prec, rnd);
    if (n == 2) {
        if (s.man == 0) return fzero();
        cpp_int man = s.man * s.man;
        const long long exp2 = checked_add_exp(s.exp, s.exp);
        if (man == 1) return make_mpf(0, cpp_int(1), exp2, 1);
        return normalize_impl(0, man, exp2, bitlen(man), prec, rnd);
    }
    if (n == -1) return mpf_div(fone(), s, prec, rnd);
    if (n < 0) {
        const Mpf inverse = mpf_pow_int(s, -n, checked_add_exp(prec, 5), reciprocal_rnd(rnd));
        return mpf_div(fone(), inverse, prec, rnd);
    }

    const int result_sign = s.sign & (boost::multiprecision::bit_test(n, 0) ? 1 : 0);
    if (s.man == 1) {
        return make_mpf(result_sign, cpp_int(1), checked_mul_exp_cpp(s.exp, n), 1);
    }
    long long bc = s.bc;
    cpp_int man = s.man;
    long long exp = s.exp;
    if (bc < 1000 && n <= cpp_int(999 / bc)) {
        cpp_int m = pow_int(man, n);
        const long long en = checked_mul_exp(exp, n.convert_to<long long>());
        return normalize_impl(result_sign, m, en, bitlen(m), prec, rnd);
    }

    const bool rounds_down = (rnd == RoundNearest) || shifts_down(rnd, result_sign);
    const long long workprec = checked_add_exp(
        checked_mul_exp(4, bitlen(n)), checked_add_exp(prec, 4));
    cpp_int pm = 1;
    long long pe = 0;
    long long pbc = 1;
    cpp_int nn = n;
    long long ebc = bc;
    while (true) {
        if (boost::multiprecision::bit_test(nn, 0)) {
            pm = pm * man;
            pe = checked_add_exp(pe, exp);
            pbc = bitlen(pm);
            if (pbc > workprec) {
                if (rounds_down) {
                    pm = pm >> (pbc - workprec);
                } else {
                    pm = -((-pm) >> (pbc - workprec));
                }
                pe = checked_add_exp(pe, pbc - workprec);
                pbc = workprec;
            }
            nn -= 1;
            if (nn == 0) break;
        }
        man = man * man;
        exp = checked_add_exp(exp, exp);
        ebc = bitlen(man);
        if (ebc > workprec) {
            if (rounds_down) {
                man = man >> (ebc - workprec);
            } else {
                man = -((-man) >> (ebc - workprec));
            }
            exp = checked_add_exp(exp, ebc - workprec);
            ebc = workprec;
        }
        nn >>= 1;
    }
    return normalize_impl(result_sign, pm, pe, pbc, prec, rnd);
}

Mpf mpf_perturb(const Mpf& x, int eps_sign, long long prec, Round rnd) {
    if (rnd == RoundNearest) return mpf_pos(x, prec, rnd);
    const Mpf eps = make_mpf(eps_sign, cpp_int(1), checked_sub_exp(checked_sub_exp(checked_add_exp(x.exp, x.bc), prec), 1), 1);
    bool away;
    if (x.sign) {
        away = (rnd == RoundDown || rnd == RoundCeiling) ^ (eps_sign != 0);
    } else {
        away = (rnd == RoundUp || rnd == RoundCeiling) ^ (eps_sign != 0);
    }
    if (away) return mpf_add(x, eps, prec, rnd);
    return mpf_pos(x, prec, rnd);
}

void check_mpf_work_prec(long long prec) {
    if (prec > kMaxMpfWorkPrec) {
        throw BaseCoreError("mpf: working precision exceeds slice limit");
    }
}

Mpf mpf_sqrt(const Mpf& s, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (s.sign) throw ComplexResult("square root of a negative number");
    if (s.man == 0) return s;
    cpp_int man = s.man;
    long long exp = s.exp;
    long long bc = s.bc;
    if ((exp & 1) != 0) {
        exp -= 1;
        man <<= 1;
        bc += 1;
    } else if (man == 1) {
        return normalize_impl(s.sign, man, exp / 2, bc, prec, rnd);
    }
    long long shift = std::max(4LL, 2 * prec - bc + 4);
    shift += shift & 1;
    if (rnd == RoundFloor || rnd == RoundDown) {
        man = isqrt_int(man << static_cast<unsigned long long>(shift));
    } else {
        const cpp_int rad = man << static_cast<unsigned long long>(shift);
        cpp_int root = isqrt_int(rad);
        const cpp_int rem = rad - root * root;
        man = root;
        if (rem != 0) {
            man = (man << 1) + 1;
            shift += 2;
        }
    }
    return from_man_exp(man, checked_sub_exp(exp, shift) / 2, prec, rnd);
}

Mpf mpf_hypot(const Mpf& x, const Mpf& y, long long prec, Round rnd) {
    if (mpf_eq(y, fzero())) return mpf_abs(x, prec, rnd);
    if (mpf_eq(x, fzero())) return mpf_abs(y, prec, rnd);
    const Mpf sum = mpf_add(mpf_mul(x, x), mpf_mul(y, y), prec + 4);
    return mpf_sqrt(sum, prec, rnd);
}

// ---- radix conversion -------------------------------------------------------

namespace {

// to_digits_exp for base 10 (libmpf.py:1044).
void to_digits_exp10(const Mpf& s_in, long long dps, char& sign, std::string& digits,
                     long long& exponent) {
    Mpf s = s_in;
    if (s.sign) {
        sign = '-';
        s = mpf_neg(s);
    } else {
        sign = '\0';
    }
    if (s.man == 0) {
        sign = '\0';
        digits = std::string(static_cast<std::size_t>(dps), '0');
        exponent = 0;
        return;
    }
    static const double blog2_10 = 3.3219280948873626;
    if (dps < 1 || dps > 1000000) {
        throw BaseCoreError("mpf: to_str precision out of slice range");
    }
    const long long bitprec = static_cast<long long>(static_cast<long double>(dps) * blog2_10) + 10;
    const long long exp_from_1 = checked_add_exp(s.exp, s.bc);
    cpp_int abs_exp_from_1 = cpp_int(exp_from_1);
    if (abs_exp_from_1 < 0) abs_exp_from_1 = -abs_exp_from_1;
    if (abs_exp_from_1 > 3500) {
        cpp_int abs_sexp = cpp_int(s.exp);
        if (abs_sexp < 0) abs_sexp = -abs_sexp;
        const long long expprec = bitlen(abs_sexp) + 5;
        Mpf tmp = from_int(cpp_int(s.exp));
        tmp = mpf_mul(tmp, mpf_ln2(expprec));
        tmp = mpf_div(tmp, mpf_ln10(expprec), expprec);
        const cpp_int b = to_int(tmp);
        s = mpf_div(s, mpf_pow_int(ften(), b, bitprec), bitprec);
        exponent = checked_cpp_to_ll(b, 1000000);
    } else {
        exponent = 0;
    }
    const long long fixprec = std::max(checked_sub_exp(checked_sub_exp(bitprec, s.exp), s.bc), 0LL);
    const long long fixdps = static_cast<long long>(fixprec / blog2_10 + 0.5);
    const cpp_int sf = to_fixed(s, fixprec);
    // Binary-exponentiation 10**fixdps instead of a quadratic O(fixdps) loop;
    // detail::pow_int also enforces a bit-length budget.
    const cpp_int p10 = pow_int(cpp_int(10), cpp_int(fixdps));
    const cpp_int sb = shr(sf * p10, fixprec);
    digits = sb.convert_to<std::string>();
    exponent = checked_add_exp(exponent, static_cast<long long>(digits.size()) - fixdps - 1);
}

// round_digits for base 10 (libmpf.py:1104); returns exponent shift.
std::string round_digits10(bool negative, const std::string& digits_in, long long dps,
                           Round rnd, long long& exponent) {
    std::string digits = digits_in;
    exponent = 0;
    if (rnd == RoundCeiling) rnd = negative ? RoundDown : RoundUp;
    else if (rnd == RoundFloor) rnd = negative ? RoundUp : RoundDown;

    if (rnd == RoundDown) return digits.substr(0, static_cast<std::size_t>(dps));

    const char rnd_digs = (rnd == RoundNearest) ? '5' : '1';
    bool tie_down = false;
    bool tie_up = false;
    if (rnd == RoundNearest) {
        if (digits[static_cast<std::size_t>(dps)] == rnd_digs) {
            tie_down = true;
            for (std::size_t i = static_cast<std::size_t>(dps) + 1; i < digits.size(); ++i) {
                if (digits[i] != '0') {
                    tie_down = false;
                    break;
                }
            }
            const char prev = digits[static_cast<std::size_t>(dps - 1)];
            if ((prev - '0') % 2 == 1) tie_down = false;
        }
    } else if (rnd == RoundUp) {
        if (digits[static_cast<std::size_t>(dps)] == '0') {
            for (std::size_t i = static_cast<std::size_t>(dps) + 1; i < digits.size(); ++i) {
                if (digits[i] != '0') {
                    tie_up = true;
                    break;
                }
            }
        }
    }
    if (tie_down) {
        digits = digits.substr(0, static_cast<std::size_t>(dps)) +
                 static_cast<char>(digits[static_cast<std::size_t>(dps)] - 1);
    } else if (tie_up) {
        digits = digits.substr(0, static_cast<std::size_t>(dps)) + '1';
    }

    const char first = digits[static_cast<std::size_t>(dps)];
    const bool round_up_digit = (rnd == RoundNearest) ? (first >= '5') : (first >= '1');
    if (round_up_digit) {
        digits = digits.substr(0, static_cast<std::size_t>(dps));
        long long i = dps - 1;
        while (i >= 0 && digits[static_cast<std::size_t>(i)] == '9') --i;
        if (i >= 0) {
            digits = digits.substr(0, static_cast<std::size_t>(i)) +
                     static_cast<char>(digits[static_cast<std::size_t>(i)] + 1) +
                     std::string(static_cast<std::size_t>(dps - i - 1), '0');
        } else {
            digits = "1" + std::string(static_cast<std::size_t>(dps - 1), '0');
            exponent += 1;
        }
    } else {
        digits = digits.substr(0, static_cast<std::size_t>(dps));
    }
    return digits;
}

}  // namespace

std::string to_str(const Mpf& s, long long dps, bool strip_zeros) {
    return to_str(s, dps, strip_zeros, false, 0.0, false, 0.0);
}

std::string to_str(const Mpf& s, long long dps, bool strip_zeros,
                   bool has_min_fixed, double min_fixed,
                   bool has_max_fixed, double max_fixed) {
    if (s.man == 0) {
        if (mpf_eq(s, fzero())) {
            if (dps != 0) return "0.0";
            return ".0";
        }
        if (mpf_eq(s, finf())) return "inf";
        if (mpf_eq(s, fninf())) return "-inf";
        if (mpf_eq(s, fnan())) return "nan";
        throw std::domain_error("invalid mpf");
    }
    const double min_fixed_eff = has_min_fixed
        ? min_fixed
        : static_cast<double>(std::min(-(dps / 3), -5LL));
    const double max_fixed_eff = has_max_fixed
        ? max_fixed
        : static_cast<double>(dps);

    char sign = '\0';
    std::string digits;
    long long exponent = 0;
    to_digits_exp10(s, dps + 10, sign, digits, exponent);
    std::string signbuf;
    if (sign == '-') signbuf = "-";

    if (dps == 0) {
        if (digits[0] >= '5') exponent += 1;
        return signbuf + ".0e" + (exponent >= 0 ? "+" : "") + std::to_string(exponent);
    }

    long long exp_add = 0;
    digits = round_digits10(sign == '-', digits, dps, RoundNearest, exp_add);
    exponent += exp_add;

    long long split = 1;
    if (min_fixed_eff < static_cast<double>(exponent) &&
        static_cast<double>(exponent) < max_fixed_eff) {
        if (exponent < 0) {
            digits = std::string(static_cast<std::size_t>(-exponent), '0') + digits;
            split = 1;
        } else {
            split = exponent + 1;
            if (split > dps) {
                digits += std::string(static_cast<std::size_t>(split - dps), '0');
            }
        }
        exponent = 0;
    }
    std::string withdot = digits.substr(0, static_cast<std::size_t>(split)) + "." +
                          digits.substr(static_cast<std::size_t>(split));
    if (strip_zeros) {
        std::size_t end = withdot.find_last_not_of('0');
        if (end != std::string::npos) withdot = withdot.substr(0, end + 1);
        if (!withdot.empty() && withdot[withdot.size() - 1] == '.') withdot += "0";
    }
    if (exponent == 0) return signbuf + withdot;
    return signbuf + withdot + "e" + (exponent >= 0 ? "+" : "") + std::to_string(exponent);
}

// ---- from_str (base 10 decimal literals) ------------------------------------

namespace {

cpp_int parse_digits(const std::string& s, char base_char) {
    cpp_int v = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '_') continue;
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else throw std::invalid_argument("invalid digit in float literal: " + s);
        v = v * base_char + d;
    }
    return v;
}

void str_to_man_exp10(const std::string& text, cpp_int& man, long long& exp) {
    std::string x = text;
    std::transform(x.begin(), x.end(), x.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    // strip trailing 'l' and underscores (mpmath does the same).
    while (!x.empty() && x[x.size() - 1] == 'l') x.erase(x.size() - 1);
    std::string clean;
    for (std::size_t i = 0; i < x.size(); ++i) {
        if (x[i] != '_') clean.push_back(x[i]);
    }
    x = clean;
    const std::size_t epos = x.find('e');
    if (epos == std::string::npos) {
        exp = 0;
    } else {
        if (x.find('e', epos + 1) != std::string::npos) {
            throw std::invalid_argument("couldn't convert a str to mpf");
        }
        const std::string ex = x.substr(epos + 1);
        std::size_t k = 0;
        if (k < ex.size() && (ex[k] == '+' || ex[k] == '-')) ++k;
        if (k == ex.size()) throw std::invalid_argument("couldn't convert a str to mpf");
        for (std::size_t j = k; j < ex.size(); ++j) {
            if (ex[j] < '0' || ex[j] > '9') {
                throw std::invalid_argument("couldn't convert a str to mpf");
            }
        }
        errno = 0;
        char* end = nullptr;
        const long long ev = std::strtoll(ex.c_str(), &end, 10);
        if (errno == ERANGE || end != ex.c_str() + ex.size() || ev == std::numeric_limits<long long>::min()) {
            throw BaseCoreError("Float: decimal exponent out of range");
        }
        exp = ev;
        x = x.substr(0, epos);
    }
    const std::size_t dot = x.find('.');
    if (dot != std::string::npos) {
        std::string a = x.substr(0, dot);
        std::string b = x.substr(dot + 1);
        while (!b.empty() && b[b.size() - 1] == '0') b.erase(b.size() - 1);
        if (b.size() > static_cast<std::size_t>(std::numeric_limits<long long>::max())) {
            throw BaseCoreError("Float: decimal exponent out of range");
        }
        exp = checked_add_exp(exp, -static_cast<long long>(b.size()));
        if (a.empty()) a = "0";
        x = a + b;
    }
    int neg = 0;
    if (!x.empty() && (x[0] == '-' || x[0] == '+')) {
        neg = (x[0] == '-');
        x = x.substr(1);
    }
    man = parse_digits(x, 10);
    if (neg) man = -man;
}

}  // namespace

Mpf from_str(const std::string& text_in, long long prec, Round rnd) {
    std::string x = text_in;
    while (!x.empty() && std::isspace(static_cast<unsigned char>(x[0]))) x.erase(0, 1);
    while (!x.empty() && std::isspace(static_cast<unsigned char>(x[x.size() - 1]))) {
        x.erase(x.size() - 1);
    }
    std::transform(x.begin(), x.end(), x.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (x == "inf" || x == "+inf" || x == "oo" || x == "+oo") return finf();
    if (x == "-inf" || x == "-oo") return fninf();
    if (x == "nan") return fnan();

    const std::size_t slash = x.find('/');
    if (slash != std::string::npos) {
        cpp_int p = parse_digits(x.substr(0, slash), 10);
        cpp_int q = parse_digits(x.substr(slash + 1), 10);
        return from_rational(p, q, prec, rnd);
    }
    cpp_int man = 0;
    long long exp = 0;
    str_to_man_exp10(x, man, exp);
    if (exp > kMaxDecimalExponent || exp < -kMaxDecimalExponent) {
        throw BaseCoreError("Float: decimal exponent out of range");
    }
    const long long abs_exp = exp < 0 ? -exp : exp;
    if (abs_exp > 400) {
        Mpf s = from_int(man, prec + 10);
        s = mpf_mul(s, mpf_pow_int(ften(), cpp_int(exp), prec + 10), prec, rnd);
        return s;
    }
    if (exp >= 0) {
        cpp_int p10 = 1;
        for (long long i = 0; i < exp; ++i) p10 *= 10;
        return from_int(man * p10, prec, rnd);
    }
    cpp_int p10 = 1;
    for (long long i = 0; i < -exp; ++i) p10 *= 10;
    return from_rational(man, p10, prec, rnd);
}

}  // namespace detail
}  // namespace symcpp