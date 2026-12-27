// SymC++ core/mpf.cpp
// Port of mpmath/libmp/libmpf.py (mpmath 1.4.1) subset used by evalf.
#include "core/mpf_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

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

// mpmath round_int (libmpf.py:86).
cpp_int round_int(const cpp_int& x, long long n, Round rnd) {
    if (rnd == RoundNearest) {
        if (x >= 0) {
            cpp_int t = x >> (n - 1);
            bool up = (t & 1) != 0 &&
                      (((t & 2) != 0) || ((x & ((cpp_int(1) << (n - 1)) - 1)) != 0));
            if (up) return (t >> 1) + 1;
            return t >> 1;
        }
        return -round_int(-x, n, rnd);
    }
    if (rnd == RoundFloor) return x >> n;
    if (rnd == RoundCeiling) return -((-x) >> n);
    if (rnd == RoundDown) {
        if (x >= 0) return x >> n;
        return -((-x) >> n);
    }
    // RoundUp
    if (x >= 0) return -((-x) >> n);
    return x >> n;
}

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
        e += n;
    }
    if (m == 0) return fzero();
    // Strip trailing zero bits.
    if (!boost::multiprecision::bit_test(m, 0)) {
        long long t = static_cast<long long>(boost::multiprecision::lsb(m));
        m >>= t;
        e += t;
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
    if (n >= 0) return x << static_cast<unsigned long long>(n);
    return x >> static_cast<unsigned long long>(-n);
}

cpp_int shr(const cpp_int& x, long long n) { return shl(x, -n); }

cpp_int floor_div(const cpp_int& a, const cpp_int& b) {
    cpp_int q = a / b;
    if (a < 0 && (a % b) != 0) q -= 1;
    return q;
}

cpp_int floor_mod(const cpp_int& a, const cpp_int& b) { return a - floor_div(a, b) * b; }

cpp_int isqrt_int(const cpp_int& x) {
    if (x <= 0) return cpp_int(0);
    return boost::multiprecision::sqrt(x);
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
    static const double blog2_10 = 3.3219280948873626;
    const long long v = static_cast<long long>(std::nearbyint(static_cast<double>(n + 1) * blog2_10));
    return v < 1 ? 1 : v;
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
    if (rnd == kRoundFast) {
        cpp_int v = s.man >> (-s.exp);
        return s.sign ? -v : v;
    }
    if (s.sign) return round_int(-s.man, -s.exp, rnd);
    return round_int(s.man, -s.exp, rnd);
}

cpp_int to_fixed(const Mpf& s, long long prec) {
    const long long offset = s.exp + prec;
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
    return make_mpf(s.sign, s.man, s.exp + n, s.bc);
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
        const long long offset = sexp - texp;
        if (offset > 0) {
            if (offset > 100 && prec != 0) {
                const long long delta = sbc + sexp - tbc - texp;
                if (delta > prec + 4) {
                    const long long off = prec + 4;
                    cpp_int sm = sman << off;
                    if (tsign == ssign) sm += 1;
                    else sm -= 1;
                    return normalize_impl(ssign, sm, sexp - off, bitlen(sm), prec, rnd);
                }
            }
            cpp_int man;
            if (ssign == tsign) {
                man = tman + (sman << offset);
            } else {
                if (ssign) man = tman - (sman << offset);
                else man = (sman << offset) - tman;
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
                const long long delta = tbc + texp - sbc - sexp;
                if (delta > prec + 4) {
                    const long long off = prec + 4;
                    cpp_int tm = tman << off;
                    if (ssign == tsign) tm += 1;
                    else tm -= 1;
                    return normalize_impl(tsign, tm, texp - off, bitlen(tm), prec, rnd);
                }
            }
            cpp_int man;
            if (ssign == tsign) {
                man = sman + (tman << (-offset));
            } else {
                if (tsign) man = sman - (tman << (-offset));
                else man = (tman << (-offset)) - sman;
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
        if (prec != 0) {
            return normalize_impl(sign, man, s.exp + t.exp, bc, prec, rnd);
        }
        return make_mpf(sign, man, s.exp + t.exp, bc);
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
        return normalize_impl(sign, s.man, s.exp - t.exp, s.bc, prec, rnd);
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
    return normalize_impl(sign, quot, s.exp - t.exp - extra, bc, prec != 0 ? prec : bc, rnd);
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
    if (has_rem) {
        quot = (quot << 1) + 1;
        return normalize_impl(sign, quot, -t.exp - extra - 1, bitlen(quot), prec, rnd);
    }
    return normalize_impl(sign, quot, -t.exp - extra, bitlen(quot), prec, rnd);
}

Mpf mpf_pow_int(const Mpf& s, const cpp_int& n, long long prec, Round rnd) {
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
        if (man == 1) return make_mpf(0, cpp_int(1), s.exp + s.exp, 1);
        return normalize_impl(0, man, s.exp + s.exp, bitlen(man), prec, rnd);
    }
    if (n == -1) return mpf_div(fone(), s, prec, rnd);
    if (n < 0) {
        const Mpf inverse = mpf_pow_int(s, -n, prec + 5, reciprocal_rnd(rnd));
        return mpf_div(fone(), inverse, prec, rnd);
    }

    const int result_sign = s.sign & (boost::multiprecision::bit_test(n, 0) ? 1 : 0);
    if (s.man == 1) {
        return make_mpf(result_sign, cpp_int(1), s.exp * n.convert_to<long long>(), 1);
    }
    long long bc = s.bc;
    cpp_int man = s.man;
    long long exp = s.exp;
    if (bc < 1000 && n <= cpp_int(999 / bc)) {
        cpp_int m = pow_int(man, n);
        return normalize_impl(result_sign, m, exp * n.convert_to<long long>(), bitlen(m), prec, rnd);
    }

    const bool rounds_down = (rnd == RoundNearest) || shifts_down(rnd, result_sign);
    const long long workprec = prec + 4 * bitlen(n) + 4;
    cpp_int pm = 1;
    long long pe = 0;
    long long pbc = 1;
    cpp_int nn = n;
    long long ebc = bc;
    while (true) {
        if (boost::multiprecision::bit_test(nn, 0)) {
            pm = pm * man;
            pe = pe + exp;
            pbc = bitlen(pm);
            if (pbc > workprec) {
                if (rounds_down) {
                    pm = pm >> (pbc - workprec);
                } else {
                    pm = -((-pm) >> (pbc - workprec));
                }
                pe += pbc - workprec;
                pbc = workprec;
            }
            nn -= 1;
            if (nn == 0) break;
        }
        man = man * man;
        exp = exp + exp;
        ebc = bitlen(man);
        if (ebc > workprec) {
            if (rounds_down) {
                man = man >> (ebc - workprec);
            } else {
                man = -((-man) >> (ebc - workprec));
            }
            exp += ebc - workprec;
            ebc = workprec;
        }
        nn >>= 1;
    }
    return normalize_impl(result_sign, pm, pe, pbc, prec, rnd);
}

Mpf mpf_perturb(const Mpf& x, int eps_sign, long long prec, Round rnd) {
    if (rnd == RoundNearest) return mpf_pos(x, prec, rnd);
    const Mpf eps = make_mpf(eps_sign, cpp_int(1), x.exp + x.bc - prec - 1, 1);
    bool away;
    if (x.sign) {
        away = (rnd == RoundDown || rnd == RoundCeiling) ^ (eps_sign != 0);
    } else {
        away = (rnd == RoundUp || rnd == RoundCeiling) ^ (eps_sign != 0);
    }
    if (away) return mpf_add(x, eps, prec, rnd);
    return mpf_pos(x, prec, rnd);
}

Mpf mpf_sqrt(const Mpf& s, long long prec, Round rnd) {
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
    return from_man_exp(man, (exp - shift) / 2, prec, rnd);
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
    const long long bitprec = static_cast<long long>(dps * blog2_10) + 10;
    const long long exp_from_1 = s.exp + s.bc;
    if ((exp_from_1 < 0 ? -exp_from_1 : exp_from_1) > 3500) {
        const long long expprec = bitlen(cpp_int(s.exp)) + 5;
        Mpf tmp = from_int(cpp_int(s.exp));
        tmp = mpf_mul(tmp, mpf_ln2(expprec));
        tmp = mpf_div(tmp, mpf_ln10(expprec), expprec);
        const cpp_int b = to_int(tmp);
        s = mpf_div(s, mpf_pow_int(ften(), b, bitprec), bitprec);
        exponent = b.convert_to<long long>();
    } else {
        exponent = 0;
    }
    const long long fixprec = std::max(bitprec - s.exp - s.bc, 0LL);
    const long long fixdps = static_cast<long long>(fixprec / blog2_10 + 0.5);
    const cpp_int sf = to_fixed(s, fixprec);
    cpp_int p10 = 1;
    for (long long i = 0; i < fixdps; ++i) p10 *= 10;
    const cpp_int sb = (sf * p10) >> static_cast<unsigned long long>(fixprec);
    digits = sb.convert_to<std::string>();
    exponent += static_cast<long long>(digits.size()) - fixdps - 1;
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
        exp = std::strtol(x.substr(epos + 1).c_str(), nullptr, 10);
        x = x.substr(0, epos);
    }
    const std::size_t dot = x.find('.');
    if (dot != std::string::npos) {
        std::string a = x.substr(0, dot);
        std::string b = x.substr(dot + 1);
        while (!b.empty() && b[b.size() - 1] == '0') b.erase(b.size() - 1);
        exp -= static_cast<long long>(b.size());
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