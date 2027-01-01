// SymC++ core/mpfc.cpp
// Port of mpmath/libmp/libelefun.py and libmpc.py (mpmath 1.4.1) subset
// needed by sympy.core.evalf.  All fixed-point routines keep mpmath's
// floor-rounding shift semantics.
#include "core/mpf_internal.hpp"
#include "symcpp/core/coreerrors.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

namespace symcpp {
namespace detail {

// ---- fixed-point helpers ----------------------------------------------------

cpp_int rshift(const cpp_int& x, long long n) {
    return shr(x, n);
}

cpp_int lshift(const cpp_int& x, long long n) {
    return shl(x, n);
}

namespace {

std::vector<long long> giant_steps(long long start, long long target, long long n = 2) {
    std::vector<long long> out;
    out.push_back(target);
    while (out.back() > start * n) {
        out.push_back(out.back() / n + 2);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

typedef std::pair<cpp_int, cpp_int> IntPair;

// Defined after the mpf_cos_sin section (libelefun.py:1416).
IntPair cos_sin_fixed(const cpp_int& x, long long prec);

// bsp_acot (libelefun.py:118): binary splitting for acot / acoth.
struct AcotTriple {
    cpp_int p, q, r;
};

AcotTriple bsp_acot(const cpp_int& q, long long a, long long b, bool hyperbolic) {
    if (b - a == 1) {
        const cpp_int a1 = cpp_int(2 * a + 3);
        AcotTriple t;
        if (hyperbolic || (a & 1)) t.p = 1;
        else t.p = -1;
        t.q = a1 * q * q;
        t.r = a1;
        return t;
    }
    const long long m = (a + b) / 2;
    const AcotTriple t1 = bsp_acot(q, a, m, hyperbolic);
    const AcotTriple t2 = bsp_acot(q, m, b, hyperbolic);
    AcotTriple out;
    out.p = t2.q * t1.p + t1.r * t2.p;
    out.q = t1.q * t2.q;
    out.r = t1.r * t2.r;
    return out;
}

cpp_int acot_fixed(const cpp_int& a, long long prec, bool hyperbolic) {
    const long long N = static_cast<long long>(0.35 * static_cast<double>(prec) / std::log(a.convert_to<double>()) + 20);
    const AcotTriple t = bsp_acot(a, 0, N, hyperbolic);
    return floor_div((t.p + t.q) << static_cast<unsigned long long>(prec), t.q * a);
}

cpp_int machin(const std::vector<std::pair<long long, long long> >& coefs, long long prec, bool hyperbolic) {
    const long long extraprec = 10;
    cpp_int s = 0;
    for (std::size_t i = 0; i < coefs.size(); ++i) {
        s += cpp_int(coefs[i].first) * acot_fixed(cpp_int(coefs[i].second), prec + extraprec, hyperbolic);
    }
    return s >> extraprec;
}

struct FixedMemo {
    long long prec;
    cpp_int value;
    FixedMemo() : prec(-1) {}
};

bool memo_lookup(const FixedMemo& m, long long prec, cpp_int& out) {
    if (prec <= m.prec) {
        out = m.value >> static_cast<unsigned long long>(m.prec - prec);
        return true;
    }
    return false;
}

cpp_int ln2_compute(long long prec) {
    std::vector<std::pair<long long, long long> > coefs;
    coefs.push_back(std::make_pair(18LL, 26LL));
    coefs.push_back(std::make_pair(-2LL, 4801LL));
    coefs.push_back(std::make_pair(8LL, 8749LL));
    return machin(coefs, prec, true);
}

cpp_int ln10_compute(long long prec) {
    std::vector<std::pair<long long, long long> > coefs;
    coefs.push_back(std::make_pair(46LL, 31LL));
    coefs.push_back(std::make_pair(34LL, 49LL));
    coefs.push_back(std::make_pair(20LL, 161LL));
    return machin(coefs, prec, true);
}

// bs_chudnovsky (libelefun.py:206).
struct ChudTriple {
    cpp_int g, p, q;
};

ChudTriple bs_chudnovsky(long long a, long long b) {
    static const cpp_int CHUD_A(13591409);
    static const cpp_int CHUD_B(545140134);
    static const cpp_int CHUD_C(640320);
    if (b - a == 1) {
        ChudTriple t;
        t.g = cpp_int((6 * b - 5) * (2 * b - 1) * (6 * b - 1));
        const cpp_int bb(b);
        t.p = bb * bb * bb * CHUD_C * CHUD_C * CHUD_C / 24;
        t.q = ((b & 1) ? -1 : 1) * t.g * (CHUD_A + CHUD_B * bb);
        return t;
    }
    const long long mid = (a + b) / 2;
    const ChudTriple t1 = bs_chudnovsky(a, mid);
    const ChudTriple t2 = bs_chudnovsky(mid, b);
    ChudTriple out;
    out.p = t1.p * t2.p;
    out.g = t1.g * t2.g;
    out.q = t1.q * t2.p + t2.q * t1.g;
    return out;
}

cpp_int pi_compute(long long prec) {
    static const cpp_int CHUD_A(13591409);
    static const cpp_int CHUD_C(640320);
    static const cpp_int CHUD_D(12);
    const long long N = static_cast<long long>(static_cast<double>(prec) / 3.3219280948 / 14.181647462 + 2);
    const ChudTriple t = bs_chudnovsky(0, N);
    const cpp_int sqrtC = isqrt_int(CHUD_C << static_cast<unsigned long long>(2 * prec));
    return floor_div(t.p * CHUD_C * sqrtC, (t.q + CHUD_A * t.p) * CHUD_D);
}

// bspe (libelefun.py:248).
IntPair bspe(long long a, long long b) {
    if (b - a == 1) return IntPair(cpp_int(1), cpp_int(b));
    const long long m = (a + b) / 2;
    const IntPair t1 = bspe(a, m);
    const IntPair t2 = bspe(m, b);
    return IntPair(t1.first * t2.second + t2.first, t1.second * t2.second);
}

cpp_int e_compute(long long prec) {
    const long long N = static_cast<long long>(1.1 * static_cast<double>(prec) / std::log(static_cast<double>(prec)) + 20);
    const IntPair t = bspe(0, N);
    return floor_div((t.first + t.second) << static_cast<unsigned long long>(prec), t.second);
}

// def_mpf_constant (libelefun.py:101).
Mpf constant_mpf(cpp_int (*fixed)(long long), long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    const long long wp = prec + 20;
    cpp_int v = fixed(wp);
    if (rnd == RoundUp || rnd == RoundCeiling) v += 1;
    return normalize(0, v, -wp, bitlen(v), prec, rnd);
}

long long cache_prec_step(long long prec) {
    // cache_prec_steps (libelefun.py:69): next power of two + 20.
    if (prec <= 1) return 22;
    long long p = 2;
    while (p < prec) p <<= 1;
    if (p > 2500) p = 2500;
    return p + 20;
}

// log_taylor (libelefun.py:591).
cpp_int log_taylor(cpp_int x, long long prec, long long r = 0) {
    for (long long i = 0; i < r; ++i) {
        x = isqrt_int(x << static_cast<unsigned long long>(prec));
    }
    const cpp_int one = cpp_int(1) << static_cast<unsigned long long>(prec);
    cpp_int v = floor_div((x - one) << static_cast<unsigned long long>(prec), x + one);
    const bool sign = v < 0;
    if (sign) v = -v;
    const cpp_int v2 = (v * v) >> static_cast<unsigned long long>(prec);
    const cpp_int v4 = (v2 * v2) >> static_cast<unsigned long long>(prec);
    cpp_int s0 = v;
    cpp_int s1 = v / 3;
    v = (v * v4) >> static_cast<unsigned long long>(prec);
    cpp_int k = 5;
    while (v != 0) {
        s0 += v / k;
        k += 2;
        s1 += v / k;
        v = (v * v4) >> static_cast<unsigned long long>(prec);
        k += 2;
    }
    s1 = (s1 * v2) >> static_cast<unsigned long long>(prec);
    cpp_int s = (s0 + s1) << static_cast<unsigned long long>(1 + r);
    if (sign) return -s;
    return s;
}

// log_taylor_cached (libelefun.py:625); the cache itself is only a speed
// optimization, so log_a is recomputed with the same precision step.
cpp_int log_taylor_cached(const cpp_int& x, long long prec) {
    const long long kShift = 9;
    const cpp_int n = x >> static_cast<unsigned long long>(prec - kShift);
    const long long cached_prec = cache_prec_step(prec);
    const long long dprec = cached_prec - prec;
    cpp_int a = n << static_cast<unsigned long long>(cached_prec - kShift);
    cpp_int log_a = log_taylor(a, cached_prec, 8);
    a >>= static_cast<unsigned long long>(dprec);
    log_a >>= static_cast<unsigned long long>(dprec);
    cpp_int u = floor_div((x - a) << static_cast<unsigned long long>(prec), a);
    const cpp_int two = cpp_int(2) << static_cast<unsigned long long>(prec);
    cpp_int v = floor_div(u << static_cast<unsigned long long>(prec), two + u);
    const cpp_int v2 = (v * v) >> static_cast<unsigned long long>(prec);
    const cpp_int v4 = (v2 * v2) >> static_cast<unsigned long long>(prec);
    cpp_int s0 = v;
    cpp_int s1 = v / 3;
    v = (v * v4) >> static_cast<unsigned long long>(prec);
    cpp_int k = 5;
    while (v != 0) {
        s0 += v / k;
        k += 2;
        s1 += v / k;
        v = (v * v4) >> static_cast<unsigned long long>(prec);
        k += 2;
    }
    s1 = (s1 * v2) >> static_cast<unsigned long long>(prec);
    const cpp_int s = (s0 + s1) << 1;
    return log_a + s;
}

// agm_fixed (libelefun.py:529).
cpp_int agm_fixed(cpp_int a, cpp_int b, long long prec) {
    (void)prec;
    long long i = 0;
    while (true) {
        const cpp_int anew = (a + b) >> 1;
        if (i > 4 && abs_int(a - anew) < 8) return a;
        b = isqrt_int(a * b);
        a = anew;
        ++i;
    }
}

// log_agm (libelefun.py:544).
cpp_int log_agm(const cpp_int& x, long long prec) {
    const cpp_int x2 = (x * x) >> static_cast<unsigned long long>(prec);
    cpp_int s = x2;
    cpp_int a = x2;
    cpp_int b = x2;
    while (a != 0) {
        b = (b * x2) >> static_cast<unsigned long long>(prec);
        a = (a * b) >> static_cast<unsigned long long>(prec);
        s += a;
    }
    s += cpp_int(1) << static_cast<unsigned long long>(prec);
    s = (s * s) >> static_cast<unsigned long long>(prec - 2);
    s = (s * isqrt_int(x << static_cast<unsigned long long>(prec))) >> static_cast<unsigned long long>(prec);
    cpp_int t = x;
    a = x;
    b = x;
    while (a != 0) {
        b = (b * x2) >> static_cast<unsigned long long>(prec);
        a = (a * b) >> static_cast<unsigned long long>(prec);
        t += a;
    }
    t = (cpp_int(1) << static_cast<unsigned long long>(prec)) + (t << 1);
    t = (t * t) >> static_cast<unsigned long long>(prec);
    const cpp_int p = agm_fixed(s, t, prec);
    return floor_div(pi_fixed(prec) << static_cast<unsigned long long>(prec), p);
}

// atan_newton (libelefun.py:799).
cpp_int atan_newton(const cpp_int& x, long long prec) {
    double r;
    if (prec >= 100) {
        const cpp_int top = x >> static_cast<unsigned long long>(prec - 53);
        r = std::atan(top.convert_to<double>() / 9007199254740992.0);
    } else {
        r = std::atan(x.convert_to<double>() / std::ldexp(1.0, static_cast<int>(prec)));
    }
    long long prevp = 50;
    // r = MPZ(int(r * 2.0**53) >> (53-prevp))
    const double scaled = r * 9007199254740992.0;
    cpp_int ri = static_cast<long long>(scaled);
    ri >>= (53 - prevp);
    const long long extra_p = 50;
    const std::vector<long long> steps = giant_steps(prevp, prec);
    for (std::size_t i = 0; i < steps.size(); ++i) {
        long long wp = steps[i] + extra_p;
        ri <<= static_cast<unsigned long long>(wp - prevp);
        const IntPair cs = cos_sin_fixed(ri, wp);
        const cpp_int& cosv = cs.first;
        const cpp_int& sinv = cs.second;
        const cpp_int tanv = floor_div(sinv << static_cast<unsigned long long>(wp), cosv);
        const cpp_int one = cpp_int(1) << static_cast<unsigned long long>(wp);
        const cpp_int num = (tanv - rshift(x, prec - wp)) << static_cast<unsigned long long>(wp);
        const cpp_int den = one + ((tanv * tanv) >> static_cast<unsigned long long>(wp));
        const cpp_int aa = floor_div(num, den);
        ri = ri - aa;
        prevp = wp;
    }
    return rshift(ri, prevp - prec);
}

// atan_taylor_get_cached (libelefun.py:817).  The grid values are recomputed
// at the same precision step (identical values, no global cache).
IntPair atan_taylor_get(const cpp_int& n, long long prec) {
    const long long kShift = 7;
    // prec2 = (1 << (prec - 1).bit_length()) + 20
    const long long bl = (prec - 1) <= 0 ? 0 : bitlen(cpp_int(prec - 1));
    const long long prec2 = (1LL << bl) + 20;
    const long long dprec = prec2 - prec;
    const cpp_int a = n << static_cast<unsigned long long>(prec2 - kShift);
    cpp_int atan_a = atan_newton(a, prec2);
    return IntPair(a >> static_cast<unsigned long long>(dprec),
                   atan_a >> static_cast<unsigned long long>(dprec));
}

// atan_taylor (libelefun.py:832).
cpp_int atan_taylor(const cpp_int& x, long long prec) {
    const long long kShift = 7;
    const cpp_int n = x >> static_cast<unsigned long long>(prec - kShift);
    const IntPair grid = atan_taylor_get(n, prec);
    const cpp_int& a = grid.first;
    const cpp_int& atan_a = grid.second;
    const cpp_int d = x - a;
    cpp_int s0 = floor_div(d << static_cast<unsigned long long>(prec),
                           ((a * a) >> static_cast<unsigned long long>(prec)) +
                               ((a * d) >> static_cast<unsigned long long>(prec)) +
                               (cpp_int(1) << static_cast<unsigned long long>(prec)));
    cpp_int v = s0;
    const cpp_int v2 = (v * v) >> static_cast<unsigned long long>(prec);
    const cpp_int v4 = (v2 * v2) >> static_cast<unsigned long long>(prec);
    cpp_int s1 = v / 3;
    v = (v * v4) >> static_cast<unsigned long long>(prec);
    cpp_int k = 5;
    while (v != 0) {
        s0 += v / k;
        k += 2;
        s1 += v / k;
        v = (v * v4) >> static_cast<unsigned long long>(prec);
        k += 2;
    }
    s1 = (s1 * v2) >> static_cast<unsigned long long>(prec);
    const cpp_int s = s0 - s1;
    return atan_a + s;
}

Mpf atan_inf(int sign, long long prec, Round rnd) {
    if (!sign) return mpf_shift(mpf_pi(prec, rnd), -1);
    return mpf_neg(mpf_shift(mpf_pi(prec, negative_rnd(rnd)), -1));
}

// exponential_series (libelefun.py:1036): cos/sin (type=2) and exp (type=0)
// variants.  Both share the polynomial part that builds `c`.
cpp_int series_c(const cpp_int& xin, long long prec, bool alt, long long r, long long extra,
                 long long wp) {
    cpp_int x = xin;
    x <<= static_cast<unsigned long long>(extra - r);
    const cpp_int one = cpp_int(1) << static_cast<unsigned long long>(wp);
    if (prec < 1500) {
        cpp_int a = (x * x) >> static_cast<unsigned long long>(wp);
        const cpp_int x2 = a;
        const cpp_int x4 = (x2 * x2) >> static_cast<unsigned long long>(wp);
        cpp_int s0 = 0;
        cpp_int s1 = 0;
        cpp_int k = 2;
        while (a != 0) {
            a = floor_div(a, cpp_int((k - 1) * k));
            s0 += a;
            k += 2;
            a = floor_div(a, cpp_int((k - 1) * k));
            s1 += a;
            k += 2;
            a = (a * x4) >> static_cast<unsigned long long>(wp);
        }
        s1 = (x2 * s1) >> static_cast<unsigned long long>(wp);
        if (alt) return s1 - s0 + one;
        return s1 + s0 + one;
    }
    const long long u = static_cast<long long>(0.3 * std::pow(static_cast<double>(prec), 0.35));
    cpp_int x2 = (x * x) >> static_cast<unsigned long long>(wp);
    cpp_int a = x2;
    std::vector<cpp_int> xpowers;
    xpowers.push_back(one);
    xpowers.push_back(x2);
    for (long long i = 1; i < u; ++i) {
        xpowers.push_back((xpowers.back() * x2) >> static_cast<unsigned long long>(wp));
    }
    std::vector<cpp_int> sums(static_cast<std::size_t>(u), cpp_int(0));
    cpp_int k = 2;
    while (a != 0) {
        for (long long i = 0; i < u; ++i) {
            a = floor_div(a, cpp_int((k - 1) * k));
            if (alt && (k & 2)) sums[static_cast<std::size_t>(i)] -= a;
            else sums[static_cast<std::size_t>(i)] += a;
            k += 2;
        }
        a = (a * xpowers.back()) >> static_cast<unsigned long long>(wp);
    }
    cpp_int total = 0;
    for (long long i = 1; i < u; ++i) {
        sums[static_cast<std::size_t>(i)] =
            (sums[static_cast<std::size_t>(i)] * xpowers[static_cast<std::size_t>(i)]) >>
            static_cast<unsigned long long>(wp);
    }
    for (long long i = 0; i < u; ++i) total += sums[static_cast<std::size_t>(i)];
    return total + one;
}

// exponential_series(type=0) returning exp(x)*2**prec.
cpp_int exp_series(const cpp_int& xin, long long prec) {
    cpp_int x = xin;
    bool sign = false;
    if (x < 0) {
        x = -x;
        sign = true;
    }
    const long long r0 = static_cast<long long>(0.5 * std::sqrt(static_cast<double>(prec)));
    const long long xmag = bitlen(x) - prec;
    const long long r = std::max(0LL, xmag + r0);
    const long long extra = 10 + 2 * std::max(r, -xmag);
    const long long wp = prec + extra;
    const cpp_int c = series_c(x, prec, false, r, extra, wp);
    cpp_int s = isqrt_int(c * c - (cpp_int(1) << static_cast<unsigned long long>(2 * wp)));
    cpp_int v;
    if (sign) v = c - s;
    else v = c + s;
    for (long long i = 0; i < r; ++i) {
        v = (v * v) >> static_cast<unsigned long long>(wp);
    }
    return v >> static_cast<unsigned long long>(extra);
}

// exponential_series(type=2) returning (cos(x), sin(x)) * 2**prec.
IntPair cos_sin_series(const cpp_int& xin, long long prec) {
    cpp_int x = xin;
    bool sign = false;
    if (x < 0) {
        x = -x;
        sign = true;
    }
    const long long r0 = static_cast<long long>(0.5 * std::sqrt(static_cast<double>(prec)));
    const long long xmag = bitlen(x) - prec;
    const long long r = std::max(0LL, xmag + r0);
    const long long extra = 10 + 2 * std::max(r, -xmag);
    const long long wp = prec + extra;
    cpp_int c = series_c(x, prec, true, r, extra, wp);
    const cpp_int one = cpp_int(1) << static_cast<unsigned long long>(wp);
    const long long pshift = wp - 1;
    for (long long i = 0; i < r; ++i) {
        c = ((c * c) >> static_cast<unsigned long long>(pshift)) - one;
    }
    cpp_int s = isqrt_int(abs_int((one << static_cast<unsigned long long>(wp)) - c * c));
    if (sign) s = -s;
    return IntPair(c >> static_cast<unsigned long long>(extra),
                   s >> static_cast<unsigned long long>(extra));
}

// exp_basecase (libelefun.py:1111).
cpp_int exp_basecase(const cpp_int& x, long long prec) {
    if (prec > 600) return exp_series(x, prec);
    long long r = static_cast<long long>(std::sqrt(static_cast<double>(prec)));
    long long p = prec + r;
    cpp_int s0 = cpp_int(1) << static_cast<unsigned long long>(p);
    cpp_int s1 = s0;
    cpp_int k = 2;
    cpp_int x2 = (x * x) >> static_cast<unsigned long long>(p);
    cpp_int a = x2;
    while (a != 0) {
        a = floor_div(a, k);
        s0 += a;
        k += 1;
        a = floor_div(a, k);
        s1 += a;
        k += 1;
        a = (a * x2) >> static_cast<unsigned long long>(p);
    }
    s1 = (s1 * x) >> static_cast<unsigned long long>(p);
    cpp_int s = s0 + s1;
    const long long u = r;
    while (r > 0) {
        s = (s * s) >> static_cast<unsigned long long>(p);
        --r;
    }
    return s >> static_cast<unsigned long long>(u);
}

// cos_sin_basecase (libelefun.py:1147).
IntPair cos_sin_basecase(const cpp_int& xin, long long prec) {
    const long long kCachePrec = 400;
    const long long kCacheStep = 8;
    if (prec > kCachePrec) return cos_sin_series(xin, prec);
    const long long precs = prec - kCacheStep;
    const cpp_int t = xin >> static_cast<unsigned long long>(precs);
    const unsigned long long n = t.convert_to<unsigned long long>();
    static std::map<unsigned long long, IntPair> cache;
    std::map<unsigned long long, IntPair>::iterator it = cache.find(n);
    if (it == cache.end()) {
        const cpp_int w = t << static_cast<unsigned long long>(10 + kCachePrec - kCacheStep);
        const IntPair cs = cos_sin_series(w, 10 + kCachePrec);
        it = cache.insert(std::make_pair(
                              n, IntPair(cs.first >> 10, cs.second >> 10)))
                 .first;
    }
    cpp_int cos_t = it->second.first;
    cpp_int sin_t = it->second.second;
    const long long offset = kCachePrec - prec;
    cos_t >>= static_cast<unsigned long long>(offset);
    sin_t >>= static_cast<unsigned long long>(offset);
    cpp_int x = xin - (t << static_cast<unsigned long long>(precs));
    cpp_int cosv = cpp_int(1) << static_cast<unsigned long long>(prec);
    cpp_int sinv = x;
    cpp_int k = 2;
    cpp_int a = -((x * x) >> static_cast<unsigned long long>(prec));
    while (a != 0) {
        a = floor_div(a, k);
        cosv += a;
        k += 1;
        a = (a * x) >> static_cast<unsigned long long>(prec);
        a = floor_div(a, k);
        sinv += a;
        k += 1;
        a = -((a * x) >> static_cast<unsigned long long>(prec));
    }
    return IntPair((cosv * cos_t - sinv * sin_t) >> static_cast<unsigned long long>(prec),
                   (sinv * cos_t + cosv * sin_t) >> static_cast<unsigned long long>(prec));
}

// mod_pi2 (libelefun.py:1288).
void mod_pi2(const cpp_int& man, long long exp, long long mag, long long wp, cpp_int& t_out,
             cpp_int& n_out, long long& wp_out) {
    // Argument reduction for sin/cos/tan needs roughly mag extra bits of pi to
    // recover precision after cancelling x's integer part.  Without a budget,
    // a tiny input string like "sin(1e1000000000)" (mag ~ 3.3e9 bits) would try
    // to compute pi to billions of bits and hang/OOM.  Bound working precision
    // and convergence iterations (also avoiding 20LL << i shift UB for i>=59).
    if (mag > 2000000LL || wp > 2000000LL) {
        throw BaseCoreError("mpf: trig argument reduction precision exceeds slice budget");
    }
    if (mag > 0) {
        long long i = 0;
        while (true) {
            if (i >= 20) {
                throw BaseCoreError("mpf: trig argument reduction failed to converge");
            }
            const long long cancellation_prec = 20LL * (1LL << i);
            const long long wpmod = checked_add_exp(checked_add_exp(wp, mag), cancellation_prec);
            if (wpmod > 8000000LL) {
                throw BaseCoreError("mpf: trig argument reduction precision exceeds slice budget");
            }
            const cpp_int pi2 = pi_fixed(wpmod - 1);
            const cpp_int pi4 = pi2 >> 1;
            const long long offset = checked_add_exp(wpmod, exp);
            cpp_int t = shl(man, offset);
            const cpp_int n = t / pi2;
            const cpp_int y = t - n * pi2;
            cpp_int small = (y > pi4) ? (pi2 - y) : y;
            const long long sh_mag = checked_sub_exp(checked_add_exp(wp, mag), 10);
            if (shr(small, sh_mag) != 0) {
                n_out = n;
                t_out = shr(y, mag);
                wp_out = checked_sub_exp(wpmod, mag);
                return;
            }
            ++i;
        }
    }
    wp = checked_sub_exp(wp, mag);
    const long long offset = checked_add_exp(exp, wp);
    t_out = shl(man, offset);
    n_out = 0;
    wp_out = wp;
}

}  // namespace

// ---- constants --------------------------------------------------------------

cpp_int ln2_fixed(long long prec) {
    check_mpf_work_prec(prec + 10000);
    static FixedMemo memo;
    cpp_int out;
    if (memo_lookup(memo, prec, out)) return out;
    const long long newprec = static_cast<long long>(prec * 1.05 + 10);
    memo.value = ln2_compute(newprec);
    memo.prec = newprec;
    return memo.value >> static_cast<unsigned long long>(newprec - prec);
}

cpp_int ln10_fixed(long long prec) {
    check_mpf_work_prec(prec + 10000);
    static FixedMemo memo;
    cpp_int out;
    if (memo_lookup(memo, prec, out)) return out;
    const long long newprec = static_cast<long long>(prec * 1.05 + 10);
    memo.value = ln10_compute(newprec);
    memo.prec = newprec;
    return memo.value >> static_cast<unsigned long long>(newprec - prec);
}

cpp_int pi_fixed(long long prec) {
    check_mpf_work_prec(prec + 10000);
    static FixedMemo memo;
    cpp_int out;
    if (memo_lookup(memo, prec, out)) return out;
    const long long newprec = static_cast<long long>(prec * 1.05 + 10);
    memo.value = pi_compute(newprec);
    memo.prec = newprec;
    return memo.value >> static_cast<unsigned long long>(newprec - prec);
}

cpp_int e_fixed(long long prec) {
    check_mpf_work_prec(prec + 10000);
    static FixedMemo memo;
    cpp_int out;
    if (memo_lookup(memo, prec, out)) return out;
    const long long newprec = static_cast<long long>(prec * 1.05 + 10);
    memo.value = e_compute(newprec);
    memo.prec = newprec;
    return memo.value >> static_cast<unsigned long long>(newprec - prec);
}

Mpf mpf_ln2(long long prec, Round rnd) { return constant_mpf(&ln2_fixed, prec, rnd); }
Mpf mpf_ln10(long long prec, Round rnd) { return constant_mpf(&ln10_fixed, prec, rnd); }
Mpf mpf_pi(long long prec, Round rnd) { return constant_mpf(&pi_fixed, prec, rnd); }
Mpf mpf_e(long long prec, Round rnd) { return constant_mpf(&e_fixed, prec, rnd); }

// ---- elementary functions ---------------------------------------------------

Mpf mpf_pow(const Mpf& s, const Mpf& t, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (s.sign && t.exp < 0) {
        throw ComplexResult("negative number raised to a fractional power");
    }
    if (t.exp >= 0) {
        cpp_int e = t.man << static_cast<unsigned long long>(t.exp);
        if (t.sign) e = -e;
        return mpf_pow_int(s, e, prec, rnd);
    }
    if (t.exp == -1) {
        if (t.man == 1) {
            if (t.sign) {
                return mpf_div(fone(), mpf_sqrt(s, prec + 10, reciprocal_rnd(rnd)), prec, rnd);
            }
            return mpf_sqrt(s, prec, rnd);
        }
        if (t.sign) {
            return mpf_pow_int(mpf_sqrt(s, prec + 10, reciprocal_rnd(rnd)), -t.man, prec, rnd);
        }
        return mpf_pow_int(mpf_sqrt(s, prec + 10, rnd), t.man, prec, rnd);
    }
    if (mpf_eq(s, fone())) return fone();
    const Mpf c = mpf_ln(s, prec + 10, rnd);
    return mpf_exp(mpf_mul(t, c), prec, rnd);
}

Mpf mpf_ln(const Mpf& x, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (x.man == 0) {
        if (mpf_eq(x, fzero())) return fninf();
        if (mpf_eq(x, finf())) return finf();
        if (mpf_is_nan(x)) return fnan();
    }
    if (x.sign) throw ComplexResult("logarithm of a negative number");
    long long wp = checked_add_exp(prec, 20);
    if (x.man == 1) {
        if (x.exp == 0) return fzero();
        return from_man_exp(cpp_int(x.exp) * ln2_fixed(wp), -wp, prec, rnd);
    }
    const long long mag = checked_add_exp(x.exp, x.bc);
    if (mag == std::numeric_limits<long long>::min()) {
        throw BaseCoreError("mpf: exponent overflow");
    }
    const long long abs_mag = mag < 0 ? -mag : mag;
    if (abs_mag <= 1) {
        const int tsign = static_cast<int>(1 - abs_mag);
        cpp_int tman;
        if (tsign) tman = (cpp_int(1) << static_cast<unsigned long long>(x.bc)) - x.man;
        else tman = x.man - (cpp_int(1) << static_cast<unsigned long long>(x.bc - 1));
        const long long tbc = bitlen(tman);
        const long long cancellation = x.bc - tbc;
        if (cancellation > wp) {
            const Mpf t = normalize(tsign, tman, checked_sub_exp(abs_mag, x.bc), tbc, tbc, RoundNearest);
            return mpf_perturb(t, tsign, prec, rnd);
        }
        wp = checked_add_exp(wp, cancellation);
        const long long wpb = bitlen(cpp_int(wp));
        if (wpb <= cancellation) {
            const cpp_int a = to_fixed(x, wp);
            const cpp_int s = log_taylor(a, wp);
            return from_man_exp(s, -wp, prec, rnd);
        }
    }
    if (abs_mag > 10000) {
        if (bitlen(cpp_int(abs_mag)) > wp) {
            return from_man_exp(cpp_int(x.exp) * ln2_fixed(wp), -wp, prec, rnd);
        }
    }
    cpp_int m;
    if (wp <= 2500) {
        m = log_taylor_cached(lshift(x.man, checked_sub_exp(wp, x.bc)), wp);
        if (mag != 0) m += cpp_int(mag) * ln2_fixed(wp);
    } else {
        const long long optimal_mag = -wp / 20;
        const long long n = checked_sub_exp(optimal_mag, mag);
        Mpf xs = mpf_shift(x, n);
        wp = checked_add_exp(wp, -optimal_mag);
        m = -log_agm(to_fixed(xs, wp), wp);
        m -= cpp_int(n) * ln2_fixed(wp);
    }
    return from_man_exp(m, -wp, prec, rnd);
}

Mpf mpf_exp(const Mpf& x, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (x.man != 0) {
        // mag = bc + exp is the binary order of magnitude of x (bit length of
        // the integer part for |x| >= 1).  Use checked 64-bit exponent math
        // throughout so crafted exponents cannot wrap long long.
        const long long mag = checked_add_exp(x.bc, x.exp);
        const long long wp = checked_add_exp(prec, 14);
        // exp(x) has binary exponent about x / ln(2).  Once |x| >= 2**50 the
        // exponent exceeds ~1.6e15, beyond this slice's fixed-width Mpf
        // exponent budget (cf. kMaxDecimalExponent in mpf.cpp) and dangerous
        // for fixed-point shifts.  Reject as a domain error before shifting.
        if (mag > 50) {
            throw BaseCoreError("mpf: exponent overflow");
        }
        cpp_int man = x.sign ? -x.man : x.man;
        if (prec > 600 && x.exp >= 0) {
            const cpp_int extra = (cpp_int(mag) * 145) / 100;
            const long long eprec = checked_add_exp(wp, checked_cpp_to_ll(extra));
            const Mpf e = mpf_e(eprec);
            return mpf_pow_int(e, man << static_cast<unsigned long long>(x.exp), prec, rnd);
        }
        if (mag < -wp) return mpf_perturb(fone(), x.sign, prec, rnd);
        cpp_int t;
        cpp_int n = 0;
        if (mag > 1) {
            const long long wpmod = checked_add_exp(wp, mag);
            const long long offset = checked_add_exp(x.exp, wpmod);
            t = lshift(man, offset);
            const cpp_int lg2 = ln2_fixed(wpmod);
            n = floor_div(t, lg2);
            t = floor_mod(t, lg2);
            t = lshift(t, -mag);
        } else {
            const long long offset = checked_add_exp(x.exp, wp);
            t = lshift(man, offset);
        }
        const cpp_int r = exp_basecase(t, wp);
        const long long n_ll = checked_cpp_to_ll(n);
        return from_man_exp(r, checked_sub_exp(n_ll, wp), prec, rnd);
    }
    if (x.exp == 0) return fone();
    if (mpf_eq(x, fninf())) return fzero();
    return x;
}

Mpf mpf_log_hypot(const Mpf& a_in, const Mpf& b_in, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    Mpf a = a_in;
    Mpf b = b_in;
    if (b.man == 0) std::swap(a, b);
    if (a.man == 0) {
        if (b.man == 0) {
            if (mpf_eq(a, fzero()) && mpf_eq(b, fzero())) return fninf();
            if (mpf_is_nan(a) || mpf_is_nan(b)) return fnan();
            return finf();
        }
        if (mpf_eq(a, fzero())) return mpf_ln(mpf_abs(b), prec, rnd);
        if (mpf_is_nan(a)) return fnan();
        return finf();
    }
    Mpf a2 = mpf_mul(a, a);
    Mpf b2 = mpf_mul(b, b);
    const long long extra = 20;
    const long long wp0 = checked_add_exp(prec, extra);
    Mpf h2 = mpf_add(a2, b2, wp0);
    const Mpf cancelled = mpf_add(h2, fnone(), 10);
    const long long mag_cancelled = cancelled.exp + cancelled.bc;
    if (mpf_eq(cancelled, fzero()) || mag_cancelled < -extra / 2) {
        long long wp_c = checked_sub_exp(wp0, std::min(a2.exp, b2.exp));
        if (wp_c > kMaxMpfWorkPrec) wp_c = kMaxMpfWorkPrec;
        if (wp_c < 1) wp_c = 1;
        h2 = mpf_add(a2, b2, wp_c);
    }
    return mpf_shift(mpf_ln(h2, prec, rnd), -1);
}

Mpf mpf_atan(const Mpf& x, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (x.man == 0) {
        if (mpf_eq(x, fzero())) return fzero();
        if (mpf_eq(x, finf())) return atan_inf(0, prec, rnd);
        if (mpf_eq(x, fninf())) return atan_inf(1, prec, rnd);
        return fnan();
    }
    const long long mag = checked_add_exp(x.exp, x.bc);
    const long long prec_bound = checked_add_exp(prec, 20);
    if (mag > prec_bound) return atan_inf(x.sign, prec, rnd);
    if (mag < -prec_bound) return mpf_perturb(x, 1 - x.sign, prec, rnd);
    long long wp = checked_add_exp(checked_add_exp(prec, 30), (mag < 0 ? -mag : mag));
    Mpf xx = x;
    bool reciprocal = false;
    if (mag >= 2) {
        xx = mpf_rdiv_int(cpp_int(1), x, wp);
        reciprocal = true;
    }
    long long sign = x.sign;
    cpp_int t = to_fixed(xx, wp);
    if (sign) t = -t;
    cpp_int a;
    if (wp < 3000) a = atan_taylor(t, wp);
    else a = atan_newton(t, wp);
    if (reciprocal) a = ((pi_fixed(wp) >> 1) + 1) - a;
    if (sign) a = -a;
    return from_man_exp(a, -wp, prec, rnd);
}

Mpf mpf_atan2(const Mpf& y, const Mpf& x, long long prec, Round rnd) {
    check_mpf_work_prec(prec);
    if (y.man == 0) {
        if (mpf_eq(y, fzero()) && !mpf_is_nan(x)) {
            if (mpf_sign(x) >= 0) return fzero();
            return mpf_pi(prec, rnd);
        }
        if (mpf_eq(y, finf()) || mpf_eq(y, fninf())) {
            if (mpf_eq(x, finf())) {
                if (mpf_eq(y, finf())) return mpf_shift(mpf_pi(prec, rnd), -2);
                const Round r = negative_rnd(rnd);
                return mpf_neg(mpf_shift(mpf_pi(prec, r), -2));
            }
            if (mpf_eq(x, fninf())) {
                if (mpf_eq(y, finf())) {
                    return mpf_shift(mpf_mul_int(mpf_pi(prec, rnd), cpp_int(3), prec, rnd), -2);
                }
                const Round r = negative_rnd(rnd);
                return mpf_neg(mpf_shift(mpf_mul_int(mpf_pi(prec, r), cpp_int(3), prec, r), -2));
            }
            if (mpf_eq(y, finf())) return mpf_shift(mpf_pi(prec, rnd), -1);
            return mpf_neg(mpf_shift(mpf_pi(prec, negative_rnd(rnd)), -1));
        }
        return fnan();
    }
    if (y.sign) return mpf_neg(mpf_atan2(mpf_neg(y), x, prec, negative_rnd(rnd)));
    if (x.man == 0) {
        if (mpf_is_nan(x)) return fnan();
        if (mpf_eq(x, finf())) return fzero();
        if (mpf_eq(x, fninf())) return mpf_pi(prec, rnd);
        if (mpf_eq(y, fzero())) return fzero();
        return mpf_shift(mpf_pi(prec, rnd), -1);
    }
    const Mpf tquo = mpf_atan(mpf_div(y, x, prec + 4), prec + 4);
    if (x.sign) return mpf_add(mpf_pi(prec + 4), tquo, prec, rnd);
    return mpf_pos(tquo, prec, rnd);
}

namespace {

Mpf cos_sin_impl(const Mpf& x, long long prec, Round rnd, int which) {
    check_mpf_work_prec(prec);
    if (x.man == 0) {
        if (which == 1 || which == 3) return fone();
        return fzero();
    }
    const long long mag = checked_add_exp(x.bc, x.exp);
    long long wp = checked_add_exp(prec, 10);
    if (mag < 0 && mag < -wp) {
        if (which == 1) return mpf_perturb(fone(), 1, prec, rnd);
        return mpf_perturb(x, 1 - x.sign, prec, rnd);
    }
    cpp_int t;
    cpp_int n;
    mod_pi2(x.man, x.exp, mag, wp, t, n, wp);
    IntPair cs = cos_sin_basecase(t, wp);
    cpp_int c = cs.first;
    cpp_int s = cs.second;
    const unsigned long long m = (n & 3).convert_to<unsigned long long>();
    if (m == 1) {
        cpp_int oldc = c;
        c = -s;
        s = oldc;
    } else if (m == 2) {
        c = -c;
        s = -s;
    } else if (m == 3) {
        cpp_int oldc = c;
        c = s;
        s = -oldc;
    }
    if (x.sign) s = -s;
    if (which == 1) return from_man_exp(c, -wp, prec, rnd);
    if (which == 2) return from_man_exp(s, -wp, prec, rnd);
    return from_rational(s, c, prec, rnd);
}

}  // namespace

std::pair<Mpf, Mpf> mpf_cos_sin(const Mpf& x, long long prec, Round rnd, int which) {
    check_mpf_work_prec(prec);
    if (which == 1) return std::make_pair(cos_sin_impl(x, prec, rnd, 1), fzero());
    if (which == 2) return std::make_pair(cos_sin_impl(x, prec, rnd, 2), fzero());
    if (which == 3) return std::make_pair(cos_sin_impl(x, prec, rnd, 3), fzero());
    if (x.man == 0) return std::make_pair(fone(), fzero());
    const long long mag = checked_add_exp(x.bc, x.exp);
    long long wp = checked_add_exp(prec, 10);
    if (mag < 0 && mag < -wp) {
        return std::make_pair(mpf_perturb(fone(), 1, prec, rnd),
                              mpf_perturb(x, 1 - x.sign, prec, rnd));
    }
    cpp_int t;
    cpp_int n;
    mod_pi2(x.man, x.exp, mag, wp, t, n, wp);
    IntPair cs = cos_sin_basecase(t, wp);
    cpp_int c = cs.first;
    cpp_int s = cs.second;
    const unsigned long long m = (n & 3).convert_to<unsigned long long>();
    if (m == 1) {
        cpp_int oldc = c;
        c = -s;
        s = oldc;
    } else if (m == 2) {
        c = -c;
        s = -s;
    } else if (m == 3) {
        cpp_int oldc = c;
        c = s;
        s = -oldc;
    }
    if (x.sign) s = -s;
    return std::make_pair(from_man_exp(c, -wp, prec, rnd),
                          from_man_exp(s, -wp, prec, rnd));
}

Mpf mpf_cos(const Mpf& x, long long prec, Round rnd) { return cos_sin_impl(x, prec, rnd, 1); }
Mpf mpf_sin(const Mpf& x, long long prec, Round rnd) { return cos_sin_impl(x, prec, rnd, 2); }
Mpf mpf_tan(const Mpf& x, long long prec, Round rnd) { return cos_sin_impl(x, prec, rnd, 3); }

// cos_sin_fixed (libelefun.py:1416), used by atan_newton.
namespace {
IntPair cos_sin_fixed(const cpp_int& x, long long prec) {
    const cpp_int pi2 = pi_fixed(prec - 1);
    const cpp_int n = floor_div(x, pi2);
    const cpp_int t = floor_mod(x, pi2);
    IntPair cs = cos_sin_basecase(t, prec);
    const unsigned long long m = floor_mod(n, cpp_int(4)).convert_to<unsigned long long>();
    if (m == 0) return cs;
    if (m == 1) return IntPair(-cs.second, cs.first);
    if (m == 2) return IntPair(-cs.first, -cs.second);
    return IntPair(cs.second, -cs.first);
}
}  // namespace

// ---- libmpc.py --------------------------------------------------------------

Mpc mpc_make(const Mpf& re, const Mpf& im) {
    Mpc z;
    z.re = re;
    z.im = im;
    return z;
}

bool mpc_is_inf(const Mpc& z) {
    return mpf_eq(z.re, finf()) || mpf_eq(z.re, fninf()) || mpf_eq(z.im, finf()) ||
           mpf_eq(z.im, fninf());
}

Mpc mpc_add(const Mpc& z, const Mpc& w, long long prec, Round rnd) {
    return mpc_make(mpf_add(z.re, w.re, prec, rnd), mpf_add(z.im, w.im, prec, rnd));
}

Mpc mpc_sub(const Mpc& z, const Mpc& w, long long prec, Round rnd) {
    return mpc_make(mpf_sub(z.re, w.re, prec, rnd), mpf_sub(z.im, w.im, prec, rnd));
}

Mpc mpc_pos(const Mpc& z, long long prec, Round rnd) {
    return mpc_make(mpf_pos(z.re, prec, rnd), mpf_pos(z.im, prec, rnd));
}

Mpc mpc_neg(const Mpc& z, long long prec, Round rnd) {
    return mpc_make(mpf_neg(z.re, prec, rnd), mpf_neg(z.im, prec, rnd));
}

Mpf mpc_abs(const Mpc& z, long long prec, Round rnd) { return mpf_hypot(z.re, z.im, prec, rnd); }

Mpf mpc_arg(const Mpc& z, long long prec, Round rnd) { return mpf_atan2(z.im, z.re, prec, rnd); }

Mpc mpc_mul(const Mpc& z, const Mpc& w, long long prec, Round rnd) {
    const Mpf p = mpf_mul(z.re, w.re);
    const Mpf q = mpf_mul(z.im, w.im);
    const Mpf r = mpf_mul(z.re, w.im);
    const Mpf s = mpf_mul(z.im, w.re);
    return mpc_make(mpf_sub(p, q, prec, rnd), mpf_add(r, s, prec, rnd));
}

Mpc mpc_square(const Mpc& z, long long prec, Round rnd) {
    const Mpf p = mpf_mul(z.re, z.re);
    const Mpf q = mpf_mul(z.im, z.im);
    const Mpf r = mpf_mul(z.re, z.im, prec, rnd);
    return mpc_make(mpf_sub(p, q, prec, rnd), mpf_shift(r, 1));
}

Mpc mpc_mul_mpf(const Mpc& z, const Mpf& p, long long prec, Round rnd) {
    return mpc_make(mpf_mul(z.re, p, prec, rnd), mpf_mul(z.im, p, prec, rnd));
}

Mpc mpc_mul_int(const Mpc& z, const cpp_int& n, long long prec, Round rnd) {
    return mpc_make(mpf_mul_int(z.re, n, prec, rnd), mpf_mul_int(z.im, n, prec, rnd));
}

Mpc mpc_div(const Mpc& z, const Mpc& w, long long prec, Round rnd) {
    if (mpc_is_inf(w) && !(mpc_is_inf(w) || mpf_is_inf(z.re) || mpf_is_inf(z.im) ||
                           mpf_is_nan(z.re) || mpf_is_nan(z.im))) {
        return mpc_make(fzero(), fzero());
    }
    const long long wp = prec + 10;
    const Mpf mag = mpf_add(mpf_mul(w.re, w.re), mpf_mul(w.im, w.im), wp);
    const Mpf t = mpf_add(mpf_mul(z.re, w.re), mpf_mul(z.im, w.im), wp);
    const Mpf u = mpf_sub(mpf_mul(z.im, w.re), mpf_mul(z.re, w.im), wp);
    return mpc_make(mpf_div(t, mag, prec, rnd), mpf_div(u, mag, prec, rnd));
}

Mpc mpc_reciprocal(const Mpc& z, long long prec, Round rnd) {
    if (mpc_is_inf(z)) return mpc_make(fzero(), fzero());
    const Mpf m = mpf_add(mpf_mul(z.re, z.re), mpf_mul(z.im, z.im), prec + 10);
    return mpc_make(mpf_div(z.re, m, prec, rnd), mpf_neg(mpf_div(z.im, m, prec, rnd)));
}

std::pair<cpp_int, cpp_int> complex_int_pow(const cpp_int& a_in, const cpp_int& b_in,
                                            const cpp_int& n_in) {
    cpp_int a = a_in;
    cpp_int b = b_in;
    cpp_int n = n_in;
    cpp_int wre = 1;
    cpp_int wim = 0;
    while (n != 0) {
        if (boost::multiprecision::bit_test(n, 0)) {
            const cpp_int nre = wre * a - wim * b;
            const cpp_int nim = wim * a + wre * b;
            wre = nre;
            wim = nim;
            n -= 1;
        }
        const cpp_int na = a * a - b * b;
        const cpp_int nb = 2 * a * b;
        a = na;
        b = nb;
        n >>= 1;
    }
    return std::make_pair(wre, wim);
}

Mpc mpc_pow(const Mpc& z, const Mpc& w, long long prec, Round rnd) {
    if (mpf_eq(w.im, fzero())) return mpc_pow_mpf(z, w.re, prec, rnd);
    return mpc_exp(mpc_mul(mpc_ln(z, prec + 10), w, prec + 10), prec, rnd);
}

Mpc mpc_pow_mpf(const Mpc& z, const Mpf& p, long long prec, Round rnd) {
    if (p.exp >= 0) {
        cpp_int e = p.man << static_cast<unsigned long long>(p.exp);
        if (p.sign) e = -e;
        return mpc_pow_int(z, e, prec, rnd);
    }
    if (p.exp == -1) {
        const Mpc sqrtz = mpc_sqrt(z, prec + 10);
        cpp_int e = p.man;
        if (p.sign) e = -e;
        return mpc_pow_int(sqrtz, e, prec, rnd);
    }
    return mpc_exp(mpc_mul_mpf(mpc_ln(z, prec + 10), p, prec + 10), prec, rnd);
}

Mpc mpc_pow_int(const Mpc& z, const cpp_int& n, long long prec, Round rnd) {
    if (mpf_eq(z.im, fzero())) return mpc_make(mpf_pow_int(z.re, n, prec, rnd), fzero());
    if (mpf_eq(z.re, fzero())) {
        const Mpf v = mpf_pow_int(z.im, n, prec, rnd);
        cpp_int nn = floor_mod(n, cpp_int(4));
        const unsigned long long m = nn.convert_to<unsigned long long>();
        if (m == 0) return mpc_make(v, fzero());
        if (m == 1) return mpc_make(fzero(), v);
        if (m == 2) return mpc_make(mpf_neg(v), fzero());
        return mpc_make(fzero(), mpf_neg(v));
    }
    if (n == 0) return mpc_make(fone(), fzero());
    if (n == 1) return mpc_pos(z, prec, rnd);
    if (n == 2) return mpc_square(z, prec, rnd);
    if (n == -1) return mpc_reciprocal(z, prec, rnd);
    if (n < 0) return mpc_reciprocal(mpc_pow_int(z, -n, prec + 4), prec, rnd);
    cpp_int aman = z.re.sign ? -z.re.man : z.re.man;
    cpp_int bman = z.im.sign ? -z.im.man : z.im.man;
    const cpp_int de_cpp = cpp_int(z.re.exp) - cpp_int(z.im.exp);
    const cpp_int abs_de_cpp = de_cpp < 0 ? -de_cpp : de_cpp;
    const long long ab = std::max(z.re.bc, z.im.bc);
    const bool small_n = n < 1000000 && n > -1000000;
    const cpp_int exact_size = n * (abs_de_cpp + cpp_int(ab));
    if (small_n && exact_size >= 0 && exact_size < 10000 &&
        abs_de_cpp < cpp_int(100000) && ab < 100000 &&
        std::min(z.re.bc, z.im.bc) >= 0) {
        const long long de = de_cpp.convert_to<long long>();
        const long long abs_de = abs_de_cpp.convert_to<long long>();
        (void)abs_de;
        long long aexp = z.re.exp;
        long long bexp = z.im.exp;
        if (de > 0) {
            aman = aman << static_cast<unsigned long long>(de);
            aexp = bexp;
        } else {
            bman = bman << static_cast<unsigned long long>(-de);
            bexp = aexp;
        }
        const std::pair<cpp_int, cpp_int> ri = complex_int_pow(aman, bman, n);
        const cpp_int ne = n * cpp_int(aexp);
        const cpp_int nb = n * cpp_int(bexp);
        const long long ne_ll = checked_cpp_to_ll(ne);
        const long long nb_ll = checked_cpp_to_ll(nb);
        return mpc_make(from_man_exp(ri.first, ne_ll, prec, rnd),
                        from_man_exp(ri.second, nb_ll, prec, rnd));
    }
    return mpc_exp(mpc_mul_int(mpc_ln(z, prec + 10), n, prec + 10), prec, rnd);
}

Mpc mpc_sqrt(const Mpc& z, long long prec, Round rnd) {
    if (mpf_eq(z.im, fzero())) {
        if (mpf_eq(z.re, fzero())) return z;
        if (z.re.sign) return mpc_make(fzero(), mpf_sqrt(mpf_neg(z.re), prec, rnd));
        return mpc_make(mpf_sqrt(z.re, prec, rnd), fzero());
    }
    if (mpf_eq(z.im, finf()) || mpf_eq(z.im, fninf())) return mpc_make(finf(), z.im);
    const long long wp = prec + 20;
    Mpf re;
    Mpf im;
    if (!z.re.sign) {
        const Mpf t = mpf_add(mpc_abs(z, wp), z.re, wp);
        const Mpf u = mpf_shift(t, -1);
        re = mpf_sqrt(u, prec, rnd);
        const Mpf v = mpf_shift(t, 1);
        const Mpf w = mpf_sqrt(v, wp);
        im = mpf_div(z.im, w, prec, rnd);
    } else {
        const Mpf t = mpf_sub(mpc_abs(z, wp), z.re, wp);
        const Mpf u = mpf_shift(t, -1);
        im = mpf_sqrt(u, prec, rnd);
        const Mpf v = mpf_shift(t, 1);
        const Mpf w = mpf_sqrt(v, wp);
        re = mpf_div(z.im, w, prec, rnd);
        if (z.im.sign) {
            re = mpf_neg(re);
            im = mpf_neg(im);
        }
    }
    return mpc_make(re, im);
}

Mpc mpc_exp(const Mpc& z, long long prec, Round rnd) {
    if (mpf_eq(z.re, fzero())) {
        const std::pair<Mpf, Mpf> cs = mpf_cos_sin(z.im, prec, rnd);
        return mpc_make(cs.first, cs.second);
    }
    if (mpf_eq(z.im, fzero())) return mpc_make(mpf_exp(z.re, prec, rnd), fzero());
    const Mpf mag = mpf_exp(z.re, prec + 4, rnd);
    const std::pair<Mpf, Mpf> cs = mpf_cos_sin(z.im, prec + 4, rnd);
    return mpc_make(mpf_mul(mag, cs.first, prec, rnd), mpf_mul(mag, cs.second, prec, rnd));
}

Mpc mpc_ln(const Mpc& z, long long prec, Round rnd) {
    return mpc_make(mpf_log_hypot(z.re, z.im, prec, rnd), mpc_arg(z, prec, rnd));
}

}  // namespace detail
}  // namespace symcpp