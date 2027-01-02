// SymC++ core/evalf.cpp
// Port of sympy/core/evalf.py plus the EvalfMixin / AssocOp / Mul / Pow
// `_eval_evalf` chain (frozen upstream
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Numerical evaluation is a direct transliteration of the upstream code:
// every intermediate value is an mpmath-style raw tuple (detail::Mpf) with
// the same rounding defaults (round_fast / RoundDown unless the Python source
// passes round_nearest).  Python's ``None`` slots are modelled with
// OptMpf::has and ``None`` accuracies with kAccNone; the ``INF`` /
// ``MINUS_INF`` float constants of evalf.py are the sentinels below.
//
// Non-finite mpmath values (NaN / Infinity / ComplexInfinity) never become
// expression nodes in this slice: where upstream would return S.NaN, oo or
// S.ComplexInfinity (or evaluate an Add/Mul containing them) we raise
// BaseCoreError.  Those branches are noted inline.
#include "symcpp/core/evalf.hpp"

#include "core/cache_internal.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/printing/str.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/mpf_internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace {
const unsigned kMaxEvalfDepth = 512;
thread_local unsigned t_evalf_depth = 0;

struct EvalfDepthGuard {
    EvalfDepthGuard() {
        if (t_evalf_depth >= kMaxEvalfDepth) {
            throw BaseCoreError("evalf: maximum recursion depth exceeded");
        }
        ++t_evalf_depth;
    }
    ~EvalfDepthGuard() { --t_evalf_depth; }
    EvalfDepthGuard(const EvalfDepthGuard&) = delete;
    EvalfDepthGuard& operator=(const EvalfDepthGuard&) = delete;
};


using detail::cpp_int;
using detail::Mpf;
using detail::Mpc;
using detail::RoundNearest;
using detail::fzero;
using detail::fone;
using detail::fnone;
using detail::fhalf;

// evalf.py: INF = float('inf'), MINUS_INF = float('-inf').  Sized so that
// sums and differences of two sentinels cannot overflow a long long.
const long long kInf = static_cast<long long>(1) << 50;
const long long kMinusInf = -kInf;
// Accuracy slot for Python's None (marker only; never compared numerically).
const long long kAccNone = -(static_cast<long long>(1) << 51);
// evalf.py DEFAULT_MAXPREC
const long long kDefaultMaxPrec = 333;
// evalf.py LG10 = math.log2(10)
const double kLg10 = 3.321928094887362;

// One slot of an evalf result tuple: absent (Python None) or an mpf.  A
// "scaled zero" (evalf.scaled_zero) is an mpf with `scaled` set: its value is
// (sign, 1, exp, 1) used only for accuracy bookkeeping until unpacked.
struct OptMpf {
    bool has;
    bool scaled;
    Mpf v;
    OptMpf() : has(false), scaled(false), v(detail::fzero()) {}
};

OptMpf some_mpf(const Mpf& value) {
    OptMpf o;
    o.has = true;
    o.v = value;
    return o;
}

// evalf TMP_RES: (re, im, re_acc, im_acc).
struct EvalRes {
    OptMpf re;
    OptMpf im;
    long long re_acc;
    long long im_acc;
    EvalRes() : re(), im(), re_acc(kAccNone), im_acc(kAccNone) {}
    EvalRes(const OptMpf& r, const OptMpf& i, long long ra, long long ia)
        : re(r), im(i), re_acc(ra), im_acc(ia) {}
};

// The Python `options` dict threaded through the evalf helpers.
struct EvalOptions {
    long long maxprec;
    bool chop;
    bool strict;
    bool verbose;
    EvalOptions()
        : maxprec(kDefaultMaxPrec), chop(false), strict(false), verbose(false) {}
};

// Control-flow stand-in for Python's NotImplementedError raised inside the
// evalf helpers; EvalfMixin.evalf catches it and falls back to _eval_evalf.
struct EvalNotImplemented {};

// ---------------------------------------------------------------------------
// Accuracy bookkeeping helpers (evalf.py lines 112-360)
// ---------------------------------------------------------------------------

// evalf.py fastlog
long long fastlog(const OptMpf& x) {
    if (!x.has || detail::mpf_eq(x.v, detail::fzero())) return kMinusInf;
    return x.v.exp + x.v.bc;
}

// evalf.py iszero(mpf, scaled=False)
bool iszero_mpf(const OptMpf& x) {
    if (!x.has) return true;
    return x.v.man == 0 && x.v.bc == 0;
}

// evalf.py iszero(mpf, scaled=True): a scaled_zero tuple has man == bc == 1.
bool iszero_scaled(const OptMpf& x) {
    return x.has && x.scaled && x.v.man == 1 && x.v.bc == 1;
}

bool is_inf_nan(const Mpf& x) {
    return detail::mpf_is_nan(x) || detail::mpf_is_inf(x);
}

// evalf.py complex_accuracy
long long complex_accuracy(const EvalRes& result) {
    if (!result.im.has) {
        if (!result.re.has) return kInf;
        return result.re_acc;
    }
    if (!result.re.has) return result.im_acc;
    const long long re_size = fastlog(result.re);
    const long long im_size = fastlog(result.im);
    const long long absolute_error =
        std::max(re_size - result.re_acc, im_size - result.im_acc);
    const long long relative_error = absolute_error - std::max(re_size, im_size);
    return -relative_error;
}

// evalf.py finalize_complex
EvalRes finalize_complex(const Mpf& re, const Mpf& im, long long prec) {
    if (detail::mpf_eq(re, detail::fzero()) && detail::mpf_eq(im, detail::fzero())) {
        // upstream: ValueError("got complex zero with unknown accuracy")
        throw BaseCoreError("evalf: got complex zero with unknown accuracy");
    }
    if (detail::mpf_eq(re, detail::fzero())) {
        return EvalRes(OptMpf(), some_mpf(im), kAccNone, prec);
    }
    if (detail::mpf_eq(im, detail::fzero())) {
        return EvalRes(some_mpf(re), OptMpf(), prec, kAccNone);
    }
    const long long size_re = fastlog(some_mpf(re));
    const long long size_im = fastlog(some_mpf(im));
    long long re_acc;
    long long im_acc;
    if (size_re > size_im) {
        re_acc = prec;
        im_acc = prec + std::min(-(size_re - size_im), 0LL);
    } else {
        im_acc = prec;
        re_acc = prec + std::min(-(size_im - size_re), 0LL);
    }
    return EvalRes(some_mpf(re), some_mpf(im), re_acc, im_acc);
}

// evalf.py chop_parts (chop is bool in this slice -> chop_prec == prec)
EvalRes chop_parts(const EvalRes& value, long long prec) {
    EvalRes r = value;
    // Method 1: chop based on absolute value
    if (r.re.has && !is_inf_nan(r.re.v) && fastlog(r.re) < -prec + 4) {
        r.re = OptMpf();
        r.re_acc = kAccNone;
    }
    if (r.im.has && !is_inf_nan(r.im.v) && fastlog(r.im) < -prec + 4) {
        r.im = OptMpf();
        r.im_acc = kAccNone;
    }
    // Method 2: chop if inaccurate and relatively small
    if (r.re.has && r.im.has) {
        const long long delta = fastlog(r.re) - fastlog(r.im);
        if (r.re_acc < 2 && (delta - r.re_acc <= -prec + 4)) {
            r.re = OptMpf();
            r.re_acc = kAccNone;
        }
        if (r.im_acc < 2 && (delta - r.im_acc >= prec - 4)) {
            r.im = OptMpf();
            r.im_acc = kAccNone;
        }
    }
    return r;
}

// evalf.py check_target
void check_target(const ExprPtr& expr, const EvalRes& result, long long prec) {
    const long long a = complex_accuracy(result);
    if (a < prec) {
        throw PrecisionExhausted(
            "Failed to distinguish the expression: \n\n" + printing::sstr(expr) +
            "\n\nfrom zero. Try simplifying the input, using chop=True, or providing "
            "a higher maxn for evalf");
    }
}

// ---------------------------------------------------------------------------
// add_terms (evalf.py lines 499-582)
// ---------------------------------------------------------------------------

struct EvalTerm {
    OptMpf mpf;
    long long acc;
};

std::pair<OptMpf, long long> add_terms(const std::vector<EvalTerm>& raw_terms,
                                       long long prec, long long target_prec) {
    std::vector<EvalTerm> terms;
    terms.reserve(raw_terms.size());
    for (const EvalTerm& t : raw_terms) {
        if (!iszero_mpf(t.mpf)) terms.push_back(t);
    }
    if (terms.empty()) {
        return std::make_pair(OptMpf(), kAccNone);
    }
    if (terms.size() == 1) {
        return std::make_pair(terms[0].mpf, terms[0].acc);
    }

    // "see if any argument is NaN or oo and thus warrants a special return"
    // Upstream builds Float._new(t[0], 1) and evaluates Add(*special); those
    // special values (NaN / +-Infinity) are not part of this slice.
    for (const EvalTerm& t : terms) {
        if (is_inf_nan(t.mpf.v)) {
            throw BaseCoreError(
                "evalf: non-finite summand (NaN/Infinity) is not supported in this slice");
        }
    }

    const long long working_prec = 2 * prec;
    cpp_int sum_man = 0;
    long long sum_exp = 0;
    std::vector<long long> absolute_err;
    absolute_err.reserve(terms.size());

    for (const EvalTerm& t : terms) {
        const Mpf& x = t.mpf.v;
        const long long accuracy = t.acc;
        cpp_int man = x.man;
        if (x.sign) man = -man;
        const long long exp = x.exp;
        const long long bc = x.bc;
        absolute_err.push_back(bc + exp - accuracy);
        long long delta = exp - sum_exp;
        if (exp >= sum_exp) {
            // x much larger than existing sum?
            // first: quick test
            const cpp_int abs_sum = sum_man < 0 ? -sum_man : sum_man;
            if ((delta > working_prec) &&
                (sum_man == 0 || delta - detail::bitlen(abs_sum) > working_prec)) {
                sum_man = man;
                sum_exp = exp;
            } else {
                sum_man += detail::shl(man, delta);
            }
        } else {
            delta = -delta;
            // x much smaller than existing sum?
            if (delta - bc > working_prec) {
                if (sum_man == 0) {
                    sum_man = man;
                    sum_exp = exp;
                }
            } else {
                sum_man = detail::shl(sum_man, delta) + man;
                sum_exp = exp;
            }
        }
    }
    const long long absolute_error =
        *std::max_element(absolute_err.begin(), absolute_err.end());
    if (sum_man == 0) {
        // return scaled_zero(absolute_error): (((sign=0), 1, mag, 1), -1)
        OptMpf sz;
        sz.has = true;
        sz.scaled = true;
        sz.v.sign = 0;
        sz.v.man = 1;
        sz.v.exp = absolute_error;
        sz.v.bc = 1;
        return std::make_pair(sz, -1LL);
    }
    int sum_sign = 0;
    if (sum_man < 0) {
        sum_sign = 1;
        sum_man = -sum_man;
    }
    const long long sum_bc = detail::bitlen(sum_man);
    const long long sum_accuracy = sum_exp + sum_bc - absolute_error;
    const Mpf r = detail::normalize(sum_sign, sum_man, sum_exp, sum_bc, target_prec,
                                    RoundNearest);
    return std::make_pair(some_mpf(r), sum_accuracy);
}

// ---------------------------------------------------------------------------
// Expression helpers (expr.py as_coeff_Add / as_coeff_Mul / as_independent)
// ---------------------------------------------------------------------------

// Python truthiness of an expression: Float.__bool__ compares its mpf with
// fzero, Zero.__bool__ is False and every other node is truthy.
bool expr_truthy(const ExprPtr& e) {
    if (e->is_Float()) {
        return !detail::mpf_eq(detail::float_data(e).mpf, detail::fzero());
    }
    if (e->is_Integer()) return detail::rat_data(e).p != 0;
    return true;
}

// evalf.py pure_complex(v, or_real=False):
// return a, b if v matches a + I*b where a and b are Numbers, else None.
bool pure_complex(const ExprPtr& v, ExprPtr& a_out, ExprPtr& b_out,
                  bool or_real = false) {
    // h, t = v.as_coeff_Add()
    ExprPtr h;
    ExprPtr t;
    if (v->is_Add()) {
        const std::vector<ExprPtr>& args = v->args();
        if (!args.empty() && args[0]->is_Number()) {
            h = args[0];
            if (args.size() == 2) {
                t = args[1];
            } else {
                // self._new_rawargs(*args[1:])
                t = Add::from_canonical_args(
                    std::vector<ExprPtr>(args.begin() + 1, args.end()));
            }
        } else {
            h = zero();
            t = v;
        }
    } else {
        h = zero();
        t = v;
    }
    if (expr_truthy(t)) {
        // c, i = t.as_coeff_Mul()
        const std::pair<ExprPtr, ExprPtr> ci = detail::as_coeff_mul(t);
        if (ci.second->is_ImaginaryUnit()) {
            a_out = h;
            b_out = ci.first;
            return true;
        }
    } else if (or_real) {
        a_out = h;
        b_out = zero();
        return true;
    }
    return false;
}

bool has_symbol(const ExprPtr& e) {
    if (e->is_Symbol()) return true;
    if (e->is_Atom()) return false;
    for (const ExprPtr& a : e->args()) {
        if (has_symbol(a)) return true;
    }
    return false;
}

// Expr.as_independent(Symbol, AppliedUndef) for the Add/Mul cases: splits
// into (x, tail) where x carries no symbols.  `_unevaluated_Add` /
// `_unevaluated_Mul` of the dependent subset equals the evaluating
// constructor here because the subset of canonical args has no Numbers and
// nothing to recombine.
std::pair<ExprPtr, ExprPtr> as_independent_symbols(const ExprPtr& self) {
    if (self->is_Integer() && detail::rat_data(self).p == 0) {
        return std::make_pair(self, self);
    }
    if (self->is_Add()) {
        std::vector<ExprPtr> depend;
        std::vector<ExprPtr> indep;
        for (const ExprPtr& a : self->args()) {
            if (has_symbol(a)) {
                depend.push_back(a);
            } else {
                indep.push_back(a);
            }
        }
        const ExprPtr x = indep.empty() ? zero() : Add::make(indep);
        const ExprPtr tail = depend.empty() ? zero() : Add::make(depend);
        return std::make_pair(x, tail);
    }
    if (self->is_Mul()) {
        std::vector<ExprPtr> depend;
        std::vector<ExprPtr> indep;
        for (const ExprPtr& a : self->args()) {
            if (has_symbol(a)) {
                depend.push_back(a);
            } else {
                indep.push_back(a);
            }
        }
        const ExprPtr x = indep.empty() ? one() : Mul::make(indep);
        const ExprPtr tail = depend.empty() ? one() : Mul::make(depend);
        return std::make_pair(x, tail);
    }
    if (has_symbol(self)) return std::make_pair(one(), self);
    return std::make_pair(self, one());
}

// self.func.make_args(tail)
std::vector<ExprPtr> make_args_for(bool is_add, const ExprPtr& tail) {
    if (is_add && tail->is_Add()) return tail->args();
    if (!is_add && tail->is_Mul()) return tail->args();
    std::vector<ExprPtr> out;
    out.push_back(tail);
    return out;
}

// Expr._eval_evalf / Expr._evalf
ExprPtr eval_evalf(const ExprPtr& x, long long prec);

ExprPtr eval_x_evalf(const ExprPtr& x, long long prec) {
    const ExprPtr r = eval_evalf(x, prec);
    return r ? r : x;
}

// evalf.py: as_real_imag()[1].is_zero.  In this slice im(e) reduces to zero
// exactly when e.is_extended_real is True (re/im function nodes are absent).
bool as_real_imag_im_is_zero(const ExprPtr& e) {
    return detail::ask_fact(*e, detail::fact_ids().extended_real) == Tri_True;
}

// ---------------------------------------------------------------------------
// evalf_add / _ExactComplex / evalf_mul / evalf_pow (evalf.py 585-945)
// ---------------------------------------------------------------------------

EvalRes evalf_impl(const ExprPtr& x, long long prec, EvalOptions& options);

// evalf.py evalf_add
EvalRes evalf_add(const ExprPtr& v, long long prec, EvalOptions& options) {
    ExprPtr h;
    ExprPtr c;
    if (pure_complex(v, h, c, false)) {
        const EvalRes rh = evalf_impl(h, prec, options);
        const EvalRes rc = evalf_impl(c, prec, options);
        return EvalRes(rh.re, rc.re, rh.re_acc, rc.re_acc);
    }

    const long long oldmaxprec = options.maxprec;
    long long i = 0;
    const long long target_prec = prec;
    OptMpf re;
    OptMpf im;
    long long re_acc = kAccNone;
    long long im_acc = kAccNone;
    while (true) {
        options.maxprec = std::min(oldmaxprec, 2 * prec);

        std::vector<EvalRes> results;
        results.reserve(v->args().size());
        for (const ExprPtr& arg : v->args()) {
            results.push_back(evalf_impl(arg, prec + 10, options));
        }
        std::vector<EvalTerm> re_terms;
        std::vector<EvalTerm> im_terms;
        for (const EvalRes& a : results) {
            if (a.re.has) {
                EvalTerm t;
                t.mpf = a.re;
                t.acc = a.re_acc;
                re_terms.push_back(t);
            }
            if (a.im.has) {
                EvalTerm t;
                t.mpf = a.im;
                t.acc = a.im_acc;
                im_terms.push_back(t);
            }
        }
        const std::pair<OptMpf, long long> rp = add_terms(re_terms, prec, target_prec);
        const std::pair<OptMpf, long long> ip = add_terms(im_terms, prec, target_prec);
        re = rp.first;
        re_acc = rp.second;
        im = ip.first;
        im_acc = ip.second;

        const long long acc = complex_accuracy(EvalRes(re, im, re_acc, im_acc));
        if (acc >= target_prec) break;
        if ((prec - target_prec) > options.maxprec) break;

        const long long step1 =
            10 + (i < 40 ? (static_cast<long long>(1) << i)
                         : (static_cast<long long>(1) << 40));
        prec = prec + std::max(step1, target_prec - acc);
        ++i;
    }
    options.maxprec = oldmaxprec;
    // if iszero(re, scaled=True): re = scaled_zero(re)  (drop the wrapper)
    if (iszero_scaled(re)) re.scaled = false;
    if (iszero_scaled(im)) im.scaled = false;
    return EvalRes(re, im, re_acc, im_acc);
}

// evalf.py _ExactComplex: accumulates (a + i*b)/q exactly.
struct ExactComplex {
    cpp_int a;
    cpp_int b;
    cpp_int q;
    ExactComplex() : a(1), b(0), q(1) {}
    void imul(const ExprPtr& r, const ExprPtr& i) {
        const detail::RatData& rd = detail::rat_data(r);
        const detail::RatData& id = detail::rat_data(i);
        const cpp_int c = rd.p * id.q;
        const cpp_int d = id.p * rd.q;
        const cpp_int s = rd.q * id.q;
        const cpp_int real = a * c - b * d;
        const cpp_int imag = a * d + b * c;
        const cpp_int denom = q * s;
        const cpp_int g = detail::gcd_int(
            detail::gcd_int(detail::abs_int(real), detail::abs_int(imag)),
            detail::abs_int(denom));
        a = real / g;
        b = imag / g;
        q = denom / g;
    }
};

// evalf.py evalf_mul
EvalRes evalf_mul(const ExprPtr& v, long long prec, EvalOptions& options) {
    ExprPtr pc_h;
    ExprPtr pc_c;
    if (pure_complex(v, pc_h, pc_c, false)) {
        // the only pure complex that is a mul is h*I
        const EvalRes rh = evalf_impl(pc_c, prec, options);
        return EvalRes(OptMpf(), rh.re, kAccNone, rh.re_acc);
    }

    std::vector<ExprPtr> args(v->args().begin(), v->args().end());
    std::vector<ExprPtr> flat_factors;
    ExactComplex coeff;
    bool have_exact = false;
    for (std::size_t idx = 0; idx < args.size(); ++idx) {
        const ExprPtr arg = args[idx];
        if (arg->is_Mul()) {
            args.insert(args.end(), arg->args().begin(), arg->args().end());
            continue;
        }
        ExprPtr pa;
        ExprPtr pb;
        if (pure_complex(arg, pa, pb, false) && expr_truthy(pa) &&
            pa->is_Rational() && pb->is_Rational()) {
            coeff.imul(pa, pb);
            have_exact = true;
            continue;
        }
        flat_factors.push_back(arg);
    }

    // XXX: big overestimate (upstream comment)
    const long long working_prec =
        prec + static_cast<long long>(flat_factors.size()) + (have_exact ? 1 : 0) + 5;
    std::vector<EvalRes> results;
    results.reserve(flat_factors.size() + 1);

    // see if any argument is NaN or oo and thus warrants a special return
    bool has_zero = false;
    for (const ExprPtr& arg : flat_factors) {
        const EvalRes result = evalf_impl(arg, working_prec, options);
        results.push_back(result);
        if (result.re.has) {
            const Mpf& m = result.re.v;
            // num = Float._new(result[0], 1): NaN returns fnan upstream and
            // infinity is collected as `special`; neither node exists here.
            if (detail::mpf_is_nan(m)) {
                throw BaseCoreError("evalf: NaN factor is not supported in this slice");
            }
            if (detail::mpf_is_inf(m)) {
                throw BaseCoreError("evalf: infinite factor is not supported in this slice");
            }
        } else if (!result.im.has) {
            has_zero = true;
        }
    }
    if (has_zero) {
        return EvalRes();
    }

    // With guard digits, multiplication in the real case does not destroy
    // accuracy.  acc tracks the overall accuracy of the product.
    long long acc = prec;
    // Empty product is 1
    cpp_int man = 1;
    long long exp = 0;
    long long bc = 1;

    // First, multiply all pure real or pure imaginary numbers.  `direction`
    // tells us that the result should be multiplied by I**direction; all
    // other numbers go into complex_factors.
    int direction = 0;
    std::vector<EvalRes> complex_factors;
    if (have_exact) {
        const ExprPtr real = detail::make_rat(coeff.a, coeff.q);
        const ExprPtr imag = detail::make_rat(coeff.b, coeff.q);
        const EvalRes rr = evalf_impl(real, working_prec, options);
        const EvalRes ri = evalf_impl(imag, working_prec, options);
        results.push_back(EvalRes(rr.re, ri.re, rr.re_acc, ri.re_acc));
    }

    for (const EvalRes& r : results) {
        int s = 0;
        cpp_int m = 0;
        long long e = 0;
        long long b = 0;
        long long w_acc = kAccNone;
        if (r.re.has && r.im.has) {
            complex_factors.push_back(r);
            continue;
        } else if (r.re.has) {
            s = r.re.v.sign;
            m = r.re.v.man;
            e = r.re.v.exp;
            b = r.re.v.bc;
            w_acc = r.re_acc;
        } else if (r.im.has) {
            s = r.im.v.sign;
            m = r.im.v.man;
            e = r.im.v.exp;
            b = r.im.v.bc;
            w_acc = r.im_acc;
            direction += 1;
        } else {
            return EvalRes();
        }
        direction += 2 * s;
        man *= m;
        exp += e;
        bc += b;
        while (bc > 3 * working_prec) {
            man = detail::shr(man, working_prec);
            exp += working_prec;
            bc -= working_prec;
        }
        acc = std::min(acc, w_acc);
    }
    const int sign = (direction & 2) >> 1;
    if (complex_factors.empty()) {
        const Mpf values =
            detail::normalize(sign, man, exp, detail::bitlen(man), prec, RoundNearest);
        // multiply by i
        if (direction & 1) {
            return EvalRes(OptMpf(), some_mpf(values), kAccNone, acc);
        }
        return EvalRes(some_mpf(values), OptMpf(), acc, kAccNone);
    }

    // initialize with the first term
    Mpf re_v;
    Mpf im_v;
    std::size_t i0 = 0;
    if (!(man == 1 && exp == 0 && bc == 1)) {
        // there was a real part; give it an imaginary part
        re_v.sign = sign;
        re_v.man = man;
        re_v.exp = exp;
        re_v.bc = detail::bitlen(man);
        im_v = detail::fzero();
        i0 = 0;
    } else {
        // there is no real part to start (other than the starting 1)
        const EvalRes& f0 = complex_factors[0];
        acc = std::min(acc, complex_accuracy(f0));
        re_v = f0.re.v;
        im_v = f0.im.v;
        i0 = 1;
    }
    for (std::size_t j = i0; j < complex_factors.size(); ++j) {
        const EvalRes& wf = complex_factors[j];
        acc = std::min(acc, complex_accuracy(wf));
        const long long use_prec = working_prec;
        const Mpf A = detail::mpf_mul(re_v, wf.re.v, use_prec);
        const Mpf B = detail::mpf_mul(detail::mpf_neg(im_v), wf.im.v, use_prec);
        const Mpf C = detail::mpf_mul(re_v, wf.im.v, use_prec);
        const Mpf D = detail::mpf_mul(im_v, wf.re.v, use_prec);
        re_v = detail::mpf_add(A, B, use_prec);
        im_v = detail::mpf_add(C, D, use_prec);
    }
    // multiply by I
    if (direction & 1) {
        const Mpf tmp = detail::mpf_neg(im_v);
        im_v = re_v;
        re_v = tmp;
    }
    return EvalRes(some_mpf(re_v), some_mpf(im_v), acc, acc);
}

// math.log2(abs(p)) truncated to int, for a nonzero big integer p.
long long floor_log2_abs(const cpp_int& p) {
    const cpp_int a = p < 0 ? -p : p;
    if (a <= 1) return 0;
    return static_cast<long long>(boost::multiprecision::msb(a));
}

// evalf.py evalf_pow
EvalRes evalf_pow(const ExprPtr& v, long long prec, EvalOptions& options) {
    const long long target_prec = prec;
    const ExprPtr& base = v->args()[0];
    const ExprPtr& exp = v->args()[1];

    // We handle x**n separately: no evalf of the exponent and exact zero
    // real/imaginary parts.
    if (exp->is_Integer()) {
        const cpp_int& p = detail::rat_data(exp).p;
        // Exact
        if (p == 0) {
            return EvalRes(some_mpf(fone()), OptMpf(), prec, kAccNone);
        }
        // Exponentiation by p magnifies relative error by |p|
        prec += floor_log2_abs(p);
        const EvalRes result = evalf_impl(base, prec + 5, options);
        // Real to integer power
        if (result.re.has && !result.im.has) {
            return EvalRes(some_mpf(detail::mpf_pow_int(result.re.v, p, target_prec)),
                           OptMpf(), target_prec, kAccNone);
        }
        // (x*I)**n = I**n * x**n
        if (result.im.has && !result.re.has) {
            const Mpf z = detail::mpf_pow_int(result.im.v, p, target_prec);
            const cpp_int rem = p % 4;
            int case4 = static_cast<int>(rem.convert_to<long long>());
            if (case4 < 0) case4 += 4;
            if (case4 == 0) {
                return EvalRes(some_mpf(z), OptMpf(), target_prec, kAccNone);
            }
            if (case4 == 1) {
                return EvalRes(OptMpf(), some_mpf(z), kAccNone, target_prec);
            }
            if (case4 == 2) {
                return EvalRes(some_mpf(detail::mpf_neg(z)), OptMpf(), target_prec, kAccNone);
            }
            return EvalRes(OptMpf(), some_mpf(detail::mpf_neg(z)), kAccNone, target_prec);
        }
        // Zero raised to an integer power
        if (!result.re.has) {
            if (p < 0) {
                // upstream: return S.ComplexInfinity (zoo)
                throw BaseCoreError(
                    "evalf: 0**negative yields ComplexInfinity, which is not supported in this slice");
            }
            return EvalRes();
        }
        // General complex number to arbitrary integer power
        const Mpc z = detail::mpc_pow_int(Mpc{result.re.v, result.im.v}, p, prec);
        // Assumes full accuracy in input
        return finalize_complex(z.re, z.im, target_prec);
    }

    EvalRes result = evalf_impl(base, prec + 5, options);

    // Pure square root
    bool exp_is_half = false;
    if (exp->kind() == NodeKind_Rational) {
        const detail::RatData& ed = detail::rat_data(exp);
        exp_is_half = (ed.p == 1 && ed.q == 2);
    }
    if (exp_is_half) {
        if (result.im.has && result.re.has &&
            detail::mpf_lt(result.re.v, detail::fzero()) && result.im_acc != kAccNone &&
            result.im_acc < 2) {
            if (as_real_imag_im_is_zero(base)) {
                return EvalRes(OptMpf(),
                               some_mpf(detail::mpf_sqrt(detail::mpf_neg(result.re.v), prec)),
                               kAccNone, prec);
            }
        }
        // General complex square root
        if (result.im.has) {
            const Mpf xre = result.re.has ? result.re.v : detail::fzero();
            const Mpc z = detail::mpc_sqrt(Mpc{xre, result.im.v}, prec);
            return finalize_complex(z.re, z.im, prec);
        }
        if (!result.re.has) {
            return EvalRes();
        }
        // Square root of a negative real number
        if (detail::mpf_lt(result.re.v, detail::fzero())) {
            return EvalRes(OptMpf(),
                           some_mpf(detail::mpf_sqrt(detail::mpf_neg(result.re.v), prec)),
                           kAccNone, prec);
        }
        // Positive square root
        return EvalRes(some_mpf(detail::mpf_sqrt(result.re.v, prec)), OptMpf(), prec,
                       kAccNone);
    }

    // We first evaluate the exponent to find its magnitude.  This determines
    // the working precision that must be used.
    prec += 10;
    result = evalf_impl(exp, prec, options);
    // Special cases: x**0
    if (!result.re.has && !result.im.has) {
        return EvalRes(some_mpf(fone()), OptMpf(), prec, kAccNone);
    }
    const long long ysize = fastlog(result.re);
    // Restart if too big
    if (ysize > 5) {
        prec += ysize;
        result = evalf_impl(exp, prec, options);
    }
    if (result.im.has && result.im_acc != kAccNone && result.im_acc < 2) {
        if (as_real_imag_im_is_zero(exp)) result.im = OptMpf();
    }
    if (!result.re.has && !result.im.has) {
        return EvalRes(some_mpf(fone()), OptMpf(), target_prec, kAccNone);
    }

    // (base is S.Exp1 pure-exponential shortcut is not part of this slice.)

    EvalRes bres = evalf_impl(base, prec + 5, options);
    if (bres.im.has && bres.im_acc != kAccNone && bres.im_acc < 2) {
        if (as_real_imag_im_is_zero(base)) bres.im = OptMpf();
    }
    // 0**y
    if (!bres.re.has && !bres.im.has) {
        if (result.im.has) {
            // upstream: return fnan, None, prec, None  (NaN)
            throw BaseCoreError("evalf: 0**complex yields NaN, which is not supported in this slice");
        }
        if (result.re.v.sign == 1) {  // y < 0
            // upstream: return S.ComplexInfinity
            throw BaseCoreError(
                "evalf: 0**negative yields ComplexInfinity, which is not supported in this slice");
        }
        return EvalRes();
    }

    // (real ** complex) or (complex ** complex)
    if (result.im.has) {
        const Mpc z = detail::mpc_pow(
            Mpc{bres.re.has ? bres.re.v : detail::fzero(),
                bres.im.has ? bres.im.v : detail::fzero()},
            Mpc{result.re.has ? result.re.v : detail::fzero(), result.im.v},
            target_prec);
        return finalize_complex(z.re, z.im, target_prec);
    }
    // complex ** real
    if (bres.im.has) {
        const Mpc z = detail::mpc_pow_mpf(
            Mpc{bres.re.has ? bres.re.v : detail::fzero(), bres.im.v}, result.re.v,
            target_prec);
        return finalize_complex(z.re, z.im, target_prec);
    }
    // negative ** real
    if (detail::mpf_lt(bres.re.v, detail::fzero())) {
        const Mpc z = detail::mpc_pow_mpf(Mpc{bres.re.v, detail::fzero()}, result.re.v,
                                          target_prec);
        return finalize_complex(z.re, z.im, target_prec);
    }
    // positive ** real
    return EvalRes(some_mpf(detail::mpf_pow(bres.re.v, result.re.v, target_prec)),
                   OptMpf(), target_prec, kAccNone);
}

// evalf.py evalf_exp: the Pure-exponential shortcut of evalf_pow (identical
// to evalf_pow(Pow(S.Exp1, arg, evaluate=False), prec, options)).
EvalRes evalf_exp(const ExprPtr& v, long long prec, EvalOptions& options) {
    const long long target_prec = prec;
    const ExprPtr& arg = v->args()[0];
    prec += 10;
    EvalRes result = evalf_impl(arg, prec, options);
    OptMpf yre = result.re;
    OptMpf yim = result.im;
    long long yim_acc = result.im_acc;
    if (!yre.has && !yim.has) {
        return EvalRes(some_mpf(fone()), OptMpf(), prec, kAccNone);
    }
    const long long ysize = fastlog(yre);
    if (ysize > 5) {
        prec += ysize;
        result = evalf_impl(arg, prec, options);
        yre = result.re;
        yim = result.im;
        yim_acc = result.im_acc;
    }
    if (yim.has && yim_acc != kAccNone && yim_acc < 2) {
        if (as_real_imag_im_is_zero(arg)) yim = OptMpf();
    }
    if (!yre.has && !yim.has) {
        return EvalRes(some_mpf(fone()), OptMpf(), target_prec, kAccNone);
    }
    if (yim.has) {
        const Mpc z = detail::mpc_exp(
            Mpc{yre.has ? yre.v : detail::fzero(), yim.v}, prec);
        return finalize_complex(z.re, z.im, target_prec);
    }
    // evalf.py: mpf_exp(yre, target_prec) uses mpmath's default round_fast.
    return EvalRes(some_mpf(detail::mpf_exp(yre.has ? yre.v : detail::fzero(),
                                            target_prec)),
                   OptMpf(), target_prec, kAccNone);
}

// evalf.py evalf_log (single-argument log).
EvalRes evalf_log(const ExprPtr& v, long long prec, EvalOptions& options) {
    const ExprPtr& arg = v->args()[0];
    const long long workprec = prec + 10;
    const EvalRes result = evalf_impl(arg, workprec, options);
    OptMpf xre = result.re;
    OptMpf xim = result.im;
    if (xim.has) {
        const Mpc z{xre.has ? xre.v : detail::fzero(), xim.v};
        const Mpf mag = detail::mpc_abs(z, workprec, RoundNearest);
        const Mpf re = detail::mpf_ln(mag, prec, RoundNearest);
        const Mpf im = detail::mpf_atan2(xim.v, xre.has ? xre.v : detail::fzero(),
                                         prec);
        return EvalRes(some_mpf(re), some_mpf(im), prec, prec);
    }
    if (!xre.has) {
        // log(0) would produce ComplexInfinity upstream, not modelled here.
        throw BaseCoreError(
            "evalf: log(0) yields ComplexInfinity, which is not supported in this slice");
    }
    const bool imaginary_term = detail::mpf_cmp(xre.v, detail::fzero()) < 0;
    const Mpf re = detail::mpf_ln(detail::mpf_abs(xre.v), prec, RoundNearest);
    if (imaginary_term) {
        return EvalRes(some_mpf(re), some_mpf(detail::mpf_pi(prec)),
                       prec, prec);
    }
    return EvalRes(some_mpf(re), OptMpf(), prec, kAccNone);
}

// ---------------------------------------------------------------------------
// _eval_evalf chain (operations.py / mul.py / power.py / numbers.py)
// ---------------------------------------------------------------------------

// Number._as_mpf_val (Integer/Rational/Float, all rounding round_nearest)
Mpf number_as_mpf_val(const ExprPtr& x, long long prec) {
    if (x->is_Float()) return detail::mpf_norm(detail::float_data(x).mpf, prec);
    const detail::RatData& d = detail::rat_data(x);
    if (x->is_Integer()) return detail::from_int(d.p, prec, RoundNearest);
    return detail::from_rational(d.p, d.q, prec, RoundNearest);
}

// Number._eval_evalf: Float._new(self._as_mpf_val(prec), prec)
ExprPtr number_eval_evalf(const ExprPtr& x, long long prec) {
    const Mpf m = number_as_mpf_val(x, prec);
    return detail::float_from_mpf(m, prec);
}

// AssocOp._eval_evalf (operations.py)
ExprPtr assoc_eval_evalf(const ExprPtr& self, long long prec) {
    const bool is_add = self->is_Add();
    const std::pair<ExprPtr, ExprPtr> split = as_independent_symbols(self);
    const ExprPtr x_ind = split.first;
    const ExprPtr tail = split.second;
    const ExprPtr identity = is_add ? zero() : one();
    const bool tail_is_identity = eq(tail, identity);
    // isinstance(x, AssocOp) and x.is_Function: Pow is not an AssocOp and no
    // Function nodes exist in this slice.
    const bool x_is_assoc = x_ind->is_Add() || x_ind->is_Mul();
    const bool x_is_function = false;
    const bool x_is_identity = eq(x_ind, identity);
    const bool tail_is_assoc = tail->is_Add() || tail->is_Mul();
    if (!(tail_is_identity || (x_is_assoc && x_is_function) ||
          (x_is_identity && tail_is_assoc))) {
        // here we have a number so we just call to _evalf with prec
        const ExprPtr x = x_is_identity ? identity : eval_x_evalf(x_ind, prec);
        const std::vector<ExprPtr> tail_args = make_args_for(is_add, tail);
        std::vector<ExprPtr> out;
        out.reserve(tail_args.size() + 1);
        out.push_back(x);
        for (const ExprPtr& a : tail_args) {
            const ExprPtr newa = eval_evalf(a, prec);
            if (newa) {
                out.push_back(newa);
            } else {
                out.push_back(a);
            }
        }
        return is_add ? Add::make(out) : Mul::make(out);
    }

    // this is the same as above, but there were no pure-number args to deal
    // with
    std::vector<ExprPtr> out;
    out.reserve(self->args().size());
    for (const ExprPtr& a : self->args()) {
        const ExprPtr newa = eval_evalf(a, prec);
        if (newa) {
            out.push_back(newa);
        } else {
            out.push_back(a);
        }
    }
    return is_add ? Add::make(out) : Mul::make(out);
}

ExprPtr neg_expr(const ExprPtr& e) { return mul(negative_one(), e); }

// ---------------------------------------------------------------------------
// Numeric expand() (mul.py: Mul._eval_evalf returns rv.expand() when
// rv.is_number).  The node kinds of this slice are restricted to numbers,
// Add, Mul, Pow and I, so Expr.expand (expr.py) is transliterated for them:
// hints run in the order multinomial, power_base, power_exp, mul, followed
// by the multinomial + mul fixpoint loop.  Each hint is deep-recursed by
// _expand_hint exactly like the Python helper.
// ---------------------------------------------------------------------------

bool is_rat_like(const ExprPtr& e) { return e->is_Integer() || e->is_Rational(); }

ExprPtr expand_multinomial_pow(const ExprPtr& e);

// ntheory.multinomial.binomial_coefficients / multinomial_coefficients in
// dict insertion order, consumed by polys.polyutils.expr_from_dict.
ExprPtr multinomial_expand_generic(const ExprPtr& base, long long n) {
    const std::vector<ExprPtr>& p = base->args();
    const std::size_t m = p.size();
    std::vector<std::pair<std::vector<long long>, cpp_int> > entries;
    std::map<std::vector<long long>, std::size_t> index;
    // r[key] = value with Python dict assignment semantics (an existing key
    // keeps its position and takes the new value).
    auto insert_entry = [&](const std::vector<long long>& key, const cpp_int& value) {
        std::map<std::vector<long long>, std::size_t>::iterator it = index.find(key);
        if (it != index.end()) {
            entries[it->second].second = value;
        } else {
            index[key] = entries.size();
            entries.push_back(std::make_pair(key, value));
        }
    };
    if (m == 2) {
        // binomial_coefficients(n)
        std::vector<long long> k0(2, 0);
        k0[0] = 0;
        k0[1] = n;
        insert_entry(k0, cpp_int(1));
        std::vector<long long> kn(2, 0);
        kn[0] = n;
        kn[1] = 0;
        insert_entry(kn, cpp_int(1));
        cpp_int a = 1;
        for (long long k = 1; k <= n / 2; ++k) {
            a = (a * (n - k + 1)) / k;
            std::vector<long long> k1(2, 0);
            k1[0] = k;
            k1[1] = n - k;
            insert_entry(k1, a);
            std::vector<long long> k2(2, 0);
            k2[0] = n - k;
            k2[1] = k;
            insert_entry(k2, a);
        }
    } else {
        // General co-lexicographic recurrence (identical tuple order and
        // coefficients to the iterator fast path used when m >= 2*n).
        std::vector<long long> t(m, 0);
        t[0] = n;
        insert_entry(t, cpp_int(1));
        std::size_t j = 0;
        while (j < m - 1) {
            const long long tj = t[j];
            if (j) {
                t[j] = 0;
                t[0] = tj;
            }
            std::size_t start;
            cpp_int v;
            if (tj > 1) {
                t[j + 1] += 1;
                j = 0;
                start = 1;
                v = 0;
            } else {
                j += 1;
                start = j + 1;
                v = entries[index[t]].second;
                t[j] += 1;
            }
            for (std::size_t k = start; k < m; ++k) {
                if (t[k]) {
                    t[k] -= 1;
                    v += entries[index[t]].second;
                    t[k] += 1;
                }
            }
            t[0] -= 1;
            insert_entry(t, (v * tj) / (n - t[0]));
        }
    }

    // expr_from_dict: term = Mul(coeff, *(Pow(g, m) for m in monom if m))
    std::vector<ExprPtr> result;
    result.reserve(entries.size());
    for (std::size_t e = 0; e < entries.size(); ++e) {
        std::vector<ExprPtr> term;
        term.push_back(detail::make_int(entries[e].second));
        for (std::size_t i = 0; i < m; ++i) {
            if (entries[e].first[i] != 0) {
                term.push_back(symcpp::pow(p[i], detail::make_int(cpp_int(entries[e].first[i]))));
            }
        }
        result.push_back(mul(term));
    }
    return Add::make(result);
}

// power.py _eval_expand_multinomial fast path for (a + b*I)**n with both
// parts exact rationals (pure_complex(base, or_real=True)).
ExprPtr multinomial_expand_pure_rational(const ExprPtr& a, const ExprPtr& b, long long n) {
    const detail::RatData& ad = detail::rat_data(a);
    const detail::RatData& bd = detail::rat_data(b);
    cpp_int A;
    cpp_int B;
    cpp_int k = 1;
    const cpp_int nbig = n;
    if (!a->is_Integer()) {
        if (!b->is_Integer()) {
            k = detail::pow_int(ad.q * bd.q, nbig);
            A = ad.p * bd.q;
            B = ad.q * bd.p;
        } else {
            k = detail::pow_int(ad.q, nbig);
            A = ad.p;
            B = ad.q * bd.p;
        }
    } else if (!b->is_Integer()) {
        k = detail::pow_int(bd.q, nbig);
        A = ad.p * bd.q;
        B = bd.p;
    } else {
        A = ad.p;
        B = bd.p;
    }
    cpp_int c = 1;
    cpp_int d = 0;
    long long nn = n;
    while (nn) {
        if (nn & 1) {
            const cpp_int nc = A * c - B * d;
            const cpp_int nd = B * c + A * d;
            c = nc;
            d = nd;
            nn -= 1;
        }
        const cpp_int nA = A * A - B * B;
        const cpp_int nB = 2 * A * B;
        A = nA;
        B = nB;
        nn /= 2;
    }
    if (k == 1) {
        return add(std::vector<ExprPtr>{
            detail::make_int(c),
            mul(std::vector<ExprPtr>{imaginary_unit(), detail::make_int(d)})});
    }
    return add(std::vector<ExprPtr>{
        detail::make_rat(c, k),
        mul(std::vector<ExprPtr>{imaginary_unit(), detail::make_rat(d, k)})});
}

// power.py Pow._eval_expand_multinomial (numeric Pow nodes only).
ExprPtr expand_multinomial_pow(const ExprPtr& e) {
    if (!e->is_Pow()) return e;
    const ExprPtr& base = e->args()[0];
    const ExprPtr& exp = e->args()[1];
    if (!(base->is_Add() && is_rat_like(exp))) return e;
    const detail::RatData& ed = detail::rat_data(exp);
    if (ed.p > 0) {
        if (!exp->is_Integer()) {
            const cpp_int nbig = ed.p / ed.q;
            if (nbig == 0) return e;
            const ExprPtr radical =
                symcpp::pow(base, add(std::vector<ExprPtr>{exp, detail::make_int(-nbig)}));
            ExprPtr expanded_base_n = symcpp::pow(base, detail::make_int(nbig));
            if (expanded_base_n->is_Pow()) {
                expanded_base_n = expand_multinomial_pow(expanded_base_n);
            }
            std::vector<ExprPtr> terms;
            if (expanded_base_n->is_Add()) {
                terms = expanded_base_n->args();
            } else {
                terms.push_back(expanded_base_n);
            }
            std::vector<ExprPtr> result;
            result.reserve(terms.size());
            for (std::size_t i = 0; i < terms.size(); ++i) {
                result.push_back(mul(terms[i], radical));
            }
            return Add::make(result);
        }
        const cpp_int nbig = ed.p;
        // Upstream has no bound; this slice rejects exponents whose expansion
        // would be pathological.
        if (nbig > cpp_int(10000)) {
            throw BaseCoreError("evalf: expand: exponent is too large in this slice");
        }
        const long long n = nbig.convert_to<long long>();
        ExprPtr pa;
        ExprPtr pb;
        if (pure_complex(base, pa, pb, true) && is_rat_like(pa) && is_rat_like(pb)) {
            return multinomial_expand_pure_rational(pa, pb, n);
        }
        return multinomial_expand_generic(base, n);
    }
    if (ed.p < 0 && detail::abs_int(ed.p) > ed.q) {
        // 1 / Pow(base, -exp)._eval_expand_multinomial()
        const ExprPtr pos = symcpp::pow(base, detail::numval_neg_expr(exp));
        const ExprPtr expanded = expand_multinomial_pow(pos);
        return div(one(), expanded);
    }
    return e;
}

// power.py Pow._eval_expand_power_exp: a**(n + m) -> a**n*a**m.
ExprPtr expand_power_exp(const ExprPtr& e) {
    if (!e->is_Pow()) return e;
    const ExprPtr& base = e->args()[0];
    const ExprPtr& exp = e->args()[1];
    if (!exp->is_Add()) return e;
    // b.is_zero is False or e._all_nonneg_or_nonppos(): the numeric Pow
    // nodes of this slice never carry a zero base here.
    if (base->is_Number() && detail::numval_is_zero_expr(base)) return e;
    std::vector<ExprPtr> res;
    res.reserve(exp->args().size());
    for (std::size_t i = 0; i < exp->args().size(); ++i) {
        res.push_back(symcpp::pow(base, exp->args()[i]));
    }
    return Mul::make(res);
}

// power.py Pow._eval_expand_power_base for commutative numeric Mul bases
// (nc is always empty for the numeric nodes of this slice).
ExprPtr expand_power_base(const ExprPtr& e) {
    if (!e->is_Pow()) return e;
    const ExprPtr& b = e->args()[0];
    const ExprPtr& ex = e->args()[1];
    if (!b->is_Mul()) return e;
    std::vector<ExprPtr> nonneg;
    std::vector<ExprPtr> neg;
    std::vector<ExprPtr> other;
    std::size_t imag_count = 0;
    for (std::size_t i = 0; i < b->args().size(); ++i) {
        const ExprPtr& x = b->args()[i];
        if (x->is_ImaginaryUnit()) {
            ++imag_count;
        } else if (x->is_Number()) {
            const int s = detail::numval_sign_expr(x);
            if (s < 0) {
                neg.push_back(x);
            } else {
                nonneg.push_back(x);
            }
        } else {
            other.push_back(x);
        }
    }
    const std::size_t ni = imag_count % 4;
    if (ni == 1) {
        other.push_back(imaginary_unit());
    } else if (ni == 2) {
        if (!neg.empty()) {
            const ExprPtr nonn = detail::numval_neg_expr(neg.back());
            neg.pop_back();
            if (!eq(nonn, one())) nonneg.push_back(nonn);
        } else {
            neg.push_back(negative_one());
        }
    } else if (ni == 3) {
        if (!neg.empty()) {
            const ExprPtr nonn = detail::numval_neg_expr(neg.back());
            neg.pop_back();
            if (!eq(nonn, one())) nonneg.push_back(nonn);
        } else {
            neg.push_back(negative_one());
        }
        other.push_back(imaginary_unit());
    }
    std::vector<ExprPtr> cargs;
    if (ex->is_Integer()) {
        cargs = nonneg;
        cargs.insert(cargs.end(), neg.begin(), neg.end());
        cargs.insert(cargs.end(), other.begin(), other.end());
        other.clear();
    } else {
        if (neg.size() > 1) {
            ExprPtr o = one();
            if (other.empty() && neg[0]->is_Number()) {
                o = mul(std::vector<ExprPtr>{o, neg[0]});
                neg.erase(neg.begin());
            }
            if ((neg.size() % 2) != 0) o = detail::numval_neg_expr(o);
            for (std::size_t i = 0; i < neg.size(); ++i) {
                nonneg.push_back(detail::numval_neg_expr(neg[i]));
            }
            if (!eq(o, one())) other.push_back(o);
        } else if (!neg.empty() && !other.empty()) {
            if (neg[0]->is_Number() && !eq(neg[0], negative_one())) {
                other.push_back(negative_one());
                nonneg.push_back(detail::numval_neg_expr(neg[0]));
            } else {
                other.insert(other.end(), neg.begin(), neg.end());
            }
        } else {
            other.insert(other.end(), neg.begin(), neg.end());
        }
        cargs = nonneg;
    }
    ExprPtr rv = one();
    if (!cargs.empty()) {
        // cargs only holds numeric atoms here, so the npow split is empty.
        std::vector<ExprPtr> raw;
        raw.reserve(cargs.size());
        for (std::size_t i = 0; i < cargs.size(); ++i) {
            raw.push_back(Pow::from_canonical_args(cargs[i], ex));
        }
        const ExprPtr part = raw.size() == 1 ? raw[0] : Mul::make(raw);
        rv = mul(rv, part);
    }
    if (!other.empty()) {
        rv = mul(rv, Pow::from_canonical_args(Mul::make(other), ex));
    }
    return rv;
}

// radsimp.fraction(expr, exact=False) + Mul._expandsums + Mul._eval_expand_mul
// for the numeric node kinds of this slice.
struct FracPair {
    ExprPtr n;
    ExprPtr d;
};

bool mul_could_extract_minus_sign(const ExprPtr& x) {
    // Mul.could_extract_minus_sign: c = args[0]; c.is_Number and
    // c.is_extended_negative.
    if (!x->is_Mul()) return false;
    const ExprPtr& c = x->args()[0];
    return c->is_Number() &&
           detail::ask_fact(*c, detail::fact_ids().extended_negative) == Tri_True;
}

FracPair fraction_numeric(const ExprPtr& expr) {
    std::vector<ExprPtr> numer;
    std::vector<ExprPtr> denom;
    std::vector<ExprPtr> terms;
    if (expr->is_Mul()) {
        terms = expr->args();
    } else {
        terms.push_back(expr);
    }
    const detail::FactIds& ids = detail::fact_ids();
    for (std::size_t i = 0; i < terms.size(); ++i) {
        const ExprPtr& term = terms[i];
        if (term->is_Pow()) {
            const ExprPtr& b = term->args()[0];
            const ExprPtr& ex = term->args()[1];
            if (detail::ask_fact(*ex, ids.negative) == Tri_True) {
                if (eq(ex, negative_one())) {
                    denom.push_back(b);
                } else {
                    denom.push_back(symcpp::pow(b, detail::numval_neg_expr(ex)));
                }
            } else if (detail::ask_fact(*ex, ids.positive) == Tri_True) {
                numer.push_back(term);
            } else if (ex->is_Mul()) {
                // term.as_numer_denom(): a negative leading number moves the
                // power into the denominator (Pow.as_numer_denom).
                if (mul_could_extract_minus_sign(ex)) {
                    denom.push_back(symcpp::pow(b, neg_expr(ex)));
                } else {
                    numer.push_back(term);
                }
            } else {
                numer.push_back(term);
            }
        } else if (term->is_Rational() && !term->is_Integer()) {
            const detail::RatData& rd = detail::rat_data(term);
            if (rd.p != 1) numer.push_back(detail::make_int(rd.p));
            denom.push_back(detail::make_int(rd.q));
        } else {
            numer.push_back(term);
        }
    }
    FracPair out;
    out.n = Mul::make(numer);
    out.d = Mul::make(denom);
    return out;
}

std::vector<ExprPtr> expand_sums(const std::vector<ExprPtr>& sums) {
    const std::size_t L = sums.size();
    if (L == 1) return sums[0]->args();
    const std::vector<ExprPtr> left(sums.begin(), sums.begin() + L / 2);
    const std::vector<ExprPtr> right(sums.begin() + L / 2, sums.end());
    const std::vector<ExprPtr> lt = expand_sums(left);
    const std::vector<ExprPtr> rt = expand_sums(right);
    std::vector<ExprPtr> terms;
    terms.reserve(lt.size() * rt.size());
    for (std::size_t i = 0; i < lt.size(); ++i) {
        for (std::size_t j = 0; j < rt.size(); ++j) {
            terms.push_back(mul(lt[i], rt[j]));
        }
    }
    const ExprPtr added = Add::make(terms);
    if (added->is_Add()) return added->args();
    std::vector<ExprPtr> one_term;
    one_term.push_back(added);
    return one_term;
}

ExprPtr expand_mul_node(const ExprPtr& self) {
    const FracPair frac = fraction_numeric(self);
    ExprPtr n = frac.n;
    ExprPtr d = frac.d;
    if (d->is_Mul()) {
        const ExprPtr n0 = n->is_Mul() ? expand_mul_node(n) : n;
        const ExprPtr d0 = expand_mul_node(d);
        n = n0;
        d = d0;
    }
    const ExprPtr expr = div(n, d);
    if (!expr->is_Mul()) return expr;
    std::vector<ExprPtr> plain;
    std::vector<ExprPtr> sums;
    bool rewrite = false;
    for (std::size_t i = 0; i < expr->args().size(); ++i) {
        const ExprPtr& factor = expr->args()[i];
        if (factor->is_Add()) {
            sums.push_back(factor);
            rewrite = true;
        } else {
            plain.push_back(factor);
        }
    }
    if (!rewrite) return expr;
    const ExprPtr plain_e = Mul::make(plain);
    if (!sums.empty()) {
        const std::vector<ExprPtr> terms = expand_sums(sums);
        std::vector<ExprPtr> args;
        args.reserve(terms.size());
        for (std::size_t i = 0; i < terms.size(); ++i) {
            // upstream: deep = hints.get("deep", False); expand() does not put
            // "deep" into hints, so the inner re-expansion never fires here.
            args.push_back(mul(plain_e, terms[i]));
        }
        return Add::make(args);
    }
    return plain_e;
}

enum ExpandHint { kHintMultinomial, kHintPowerBase, kHintPowerExp, kHintMul };

ExprPtr apply_expand_hint(const ExprPtr& e, ExpandHint hint) {
    switch (hint) {
        case kHintMultinomial:
            return expand_multinomial_pow(e);
        case kHintPowerBase:
            return expand_power_base(e);
        case kHintPowerExp:
            return expand_power_exp(e);
        case kHintMul:
            return expand_mul_node(e);
    }
    return e;
}

// Expr._expand_hint(expr, hint, deep=True)
std::pair<ExprPtr, bool> expand_hint_walk(const ExprPtr& e, ExpandHint hint) {
    bool hit = false;
    ExprPtr expr = e;
    if (!expr->is_Atom() && !expr->args().empty()) {
        std::vector<ExprPtr> sargs;
        sargs.reserve(expr->args().size());
        for (std::size_t i = 0; i < expr->args().size(); ++i) {
            const std::pair<ExprPtr, bool> r = expand_hint_walk(expr->args()[i], hint);
            hit = hit || r.second;
            sargs.push_back(r.first);
        }
        if (hit) {
            if (expr->is_Add()) {
                expr = Add::make(sargs);
            } else if (expr->is_Mul()) {
                expr = Mul::make(sargs);
            } else if (expr->is_Pow()) {
                expr = symcpp::pow(sargs[0], sargs[1]);
            }
        }
    }
    bool applies = false;
    switch (hint) {
        case kHintMultinomial:
        case kHintPowerBase:
        case kHintPowerExp:
            applies = expr->is_Pow();
            break;
        case kHintMul:
            applies = expr->is_Mul();
            break;
    }
    if (applies) {
        const ExprPtr newexpr = apply_expand_hint(expr, hint);
        if (!eq(newexpr, expr)) return std::make_pair(newexpr, true);
    }
    return std::make_pair(expr, hit);
}

ExprPtr expand_numeric(const ExprPtr& e) {
    ExprPtr expr = e;
    expr = expand_hint_walk(expr, kHintMultinomial).first;
    expr = expand_hint_walk(expr, kHintPowerBase).first;
    expr = expand_hint_walk(expr, kHintPowerExp).first;
    expr = expand_hint_walk(expr, kHintMul).first;
    while (true) {
        const ExprPtr was = expr;
        expr = expand_hint_walk(expr, kHintMultinomial).first;
        expr = expand_hint_walk(expr, kHintMul).first;
        if (eq(expr, was)) break;
    }
    return expr;
}

// Mul._eval_evalf (mul.py)
ExprPtr mul_eval_evalf(const ExprPtr& self, long long prec) {
    const std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(self);
    const ExprPtr c = cm.first;
    ExprPtr m = cm.second;
    ExprPtr rv;
    const bool c_is_neg_one = c->is_Integer() && detail::rat_data(c).p == -1;
    if (c_is_neg_one) {
        if (m->is_Mul()) {
            rv = neg_expr(assoc_eval_evalf(m, prec));
        } else {
            const ExprPtr mnew = eval_evalf(m, prec);
            if (mnew) m = mnew;
            rv = neg_expr(m);
        }
    } else {
        rv = assoc_eval_evalf(self, prec);
    }
    if (expr_is_number(*rv)) {
        // upstream: return rv.expand()
        return expand_numeric(rv);
    }
    return rv;
}

// Numeric conjugate(): Expr._eval_conjugate for the node kinds of this slice
// (numbers are real, I -> -I, Add/Mul distribute, Pow per power.py).
ExprPtr conjugate_numeric(const ExprPtr& e) {
    switch (e->kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
            return e;
        case NodeKind_ImaginaryUnit:
            return neg_expr(e);
        case NodeKind_Add: {
            std::vector<ExprPtr> out;
            out.reserve(e->args().size());
            for (std::size_t i = 0; i < e->args().size(); ++i) {
                out.push_back(conjugate_numeric(e->args()[i]));
            }
            return Add::make(out);
        }
        case NodeKind_Mul: {
            std::vector<ExprPtr> out;
            out.reserve(e->args().size());
            for (std::size_t i = 0; i < e->args().size(); ++i) {
                out.push_back(conjugate_numeric(e->args()[i]));
            }
            return Mul::make(out);
        }
        case NodeKind_Pow: {
            const ExprPtr& b = e->args()[0];
            const ExprPtr& ex = e->args()[1];
            if (ex->is_Integer()) {
                return symcpp::pow(conjugate_numeric(b), ex);
            }
            if (detail::ask_fact(*b, detail::fact_ids().positive) == Tri_True) {
                return symcpp::pow(b, conjugate_numeric(ex));
            }
            return symcpp::pow(conjugate_numeric(b), conjugate_numeric(ex));
        }
        default:
            return e;
    }
}

// Pow._eval_evalf (power.py)
ExprPtr pow_eval_evalf(const ExprPtr& self, long long prec) {
    // base, exp = self.as_base_exp(); the base == S.Exp1 shortcut is absent
    // from this slice.
    ExprPtr base = eval_x_evalf(self->args()[0], prec);
    ExprPtr exp = self->args()[1];
    if (!exp->is_Integer()) {
        exp = eval_x_evalf(exp, prec);
    }
    const detail::FactIds& ids = detail::fact_ids();
    if (detail::ask_fact(*exp, ids.negative) == Tri_True && expr_is_number(*base) &&
        detail::ask_fact(*base, ids.extended_real) == Tri_False) {
        // base = base.conjugate() / (base * base.conjugate())._evalf(prec)
        // exp = -exp
        // return self.func(base, exp).expand()
        const ExprPtr conj = conjugate_numeric(base);
        const ExprPtr denom = eval_x_evalf(mul(base, conj), prec);
        const ExprPtr newbase = div(conj, denom);
        const ExprPtr newexp = detail::numval_neg_expr(exp);
        return expand_numeric(symcpp::pow(newbase, newexp));
    }
    return symcpp::pow(base, exp);
}

// Generic Function._eval_evalf for factorial on rational half-integers:
// mpmath.factorial(x) == gamma(x + 1); for x = p/2 (p odd) this is an exact
// rational multiple of sqrt(pi), evaluated with the same mpf primitives as
// the exp/log slice.  Other rationals need gamma and stay unevaluated here.
ExprPtr factorial_eval_evalf(const ExprPtr& x, long long prec) {
    const ExprPtr& arg = x->args()[0];
    if (!arg->is_Rational() || arg->is_Integer()) return ExprPtr();
    const detail::RatData& d = detail::rat_data(arg);
    if (d.q != 2) return ExprPtr();
    const cpp_int m = (d.p + 1) / 2;
    cpp_int num = 1;
    cpp_int den = 1;
    if (m >= 0) {
        for (cpp_int j = 1; j <= m; ++j) {
            num *= (2 * j - 1);
            den *= 2;
        }
    } else {
        const cpp_int k = -m;
        for (cpp_int j = 1; j <= k; ++j) {
            num *= 2;
            den *= -(2 * j - 1);
        }
    }
    if (den < 0) {
        num = -num;
        den = -den;
    }
    const long long work = prec + 24;
    const Mpf piw = detail::mpf_pi(work, RoundNearest);
    const Mpf sq = detail::mpf_sqrt(piw, work, RoundNearest);
    const Mpf coeff = detail::from_rational(num, den, work, RoundNearest);
    const Mpf val = detail::mpf_mul(sq, coeff, work, RoundNearest);
    return detail::float_from_mpf(val, prec);
}

// Expr._eval_evalf dispatch for the node kinds of this slice.
ExprPtr eval_evalf(const ExprPtr& x, long long prec) {
    switch (x->kind()) {
        case NodeKind_Symbol:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_Exp:
        case NodeKind_Log:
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
            // EvalfMixin._eval_evalf default: None
            return ExprPtr();
        case NodeKind_ComplexInfinity:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial:
            return ExprPtr();
        case NodeKind_Factorial:
            return factorial_eval_evalf(x, prec);
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
            return number_eval_evalf(x, prec);
        case NodeKind_Add:
            return assoc_eval_evalf(x, prec);
        case NodeKind_Mul:
            return mul_eval_evalf(x, prec);
        case NodeKind_Pow:
            return pow_eval_evalf(x, prec);
    }
    return ExprPtr();
}

// ---------------------------------------------------------------------------
// evalf() table dispatch and fallback (evalf.py lines 1540-1625)
// ---------------------------------------------------------------------------

// evalf.py lines 1575-1604: no table entry -> x._eval_evalf(prec) and then
// as_real_imag() on the result.  Symbolic parts of as_real_imag would yield
// unevaluated re(...)/im(...) function nodes (rejected with
// NotImplementedError upstream); they do not exist in this slice, so only
// numeric results convert.
EvalRes evalf_fallback(const ExprPtr& x, long long prec) {
    const ExprPtr xe = eval_evalf(x, prec);
    if (!xe) throw EvalNotImplemented();

    ExprPtr re_e;
    ExprPtr im_e;
    if (xe->is_Number()) {
        re_e = xe;
        im_e = zero();
    } else if (!pure_complex(xe, re_e, im_e, false)) {
        throw EvalNotImplemented();
    }
    const bool re_truthy = expr_truthy(re_e);
    const bool im_truthy = expr_truthy(im_e);
    if (re_truthy && !re_e->is_Number()) throw EvalNotImplemented();
    if (im_truthy && !im_e->is_Number()) throw EvalNotImplemented();
    OptMpf re_out;
    OptMpf im_out;
    long long re_acc = kAccNone;
    long long im_acc = kAccNone;
    if (re_truthy) {
        re_out = some_mpf(number_as_mpf_val(re_e, prec));
        re_acc = prec;
    }
    if (im_truthy) {
        im_out = some_mpf(number_as_mpf_val(im_e, prec));
        im_acc = prec;
    }
    return EvalRes(re_out, im_out, re_acc, im_acc);
}

// evalf.py evalf(x, prec, options): table lookup + chop/strict post checks.
EvalRes evalf_impl(const ExprPtr& x, long long prec, EvalOptions& options) {
    EvalfDepthGuard depth_guard;
    EvalRes r;
    switch (x->kind()) {
        case NodeKind_Float:
            // evalf_float: expr._mpf_, None, prec, None
            r = EvalRes(some_mpf(detail::float_data(x).mpf), OptMpf(), prec, kAccNone);
            break;
        case NodeKind_Integer: {
            // Zero / One / NegativeOne / Integer entries of evalf_table
            const cpp_int& p = detail::rat_data(x).p;
            if (p == 0) {
                r = EvalRes(OptMpf(), OptMpf(), prec, kAccNone);
            } else if (p == 1) {
                r = EvalRes(some_mpf(fone()), OptMpf(), prec, kAccNone);
            } else if (p == -1) {
                r = EvalRes(some_mpf(fnone()), OptMpf(), prec, kAccNone);
            } else {
                r = EvalRes(some_mpf(detail::from_int(p, prec)), OptMpf(), prec, kAccNone);
            }
            break;
        }
        case NodeKind_Rational: {
            // Half / Rational entries of evalf_table
            const detail::RatData& d = detail::rat_data(x);
            if (d.p == 1 && d.q == 2) {
                r = EvalRes(some_mpf(fhalf()), OptMpf(), prec, kAccNone);
            } else {
                r = EvalRes(some_mpf(detail::from_rational(d.p, d.q, prec)), OptMpf(), prec,
                            kAccNone);
            }
            break;
        }
        case NodeKind_ImaginaryUnit:
            // lambda x, prec, options: (None, fone, None, prec)
            r = EvalRes(OptMpf(), some_mpf(fone()), kAccNone, prec);
            break;
        case NodeKind_Add:
            r = evalf_add(x, prec, options);
            break;
        case NodeKind_Mul:
            r = evalf_mul(x, prec, options);
            break;
        case NodeKind_Pow:
            r = evalf_pow(x, prec, options);
            break;
        case NodeKind_Exp1:
            // evalf_table Exp1: (mpf_e(prec), None, prec, None)
            r = EvalRes(some_mpf(detail::mpf_e(prec)), OptMpf(),
                        prec, kAccNone);
            break;
        case NodeKind_Pi:
            // evalf_table Pi: (mpf_pi(prec), None, prec, None)
            r = EvalRes(some_mpf(detail::mpf_pi(prec)), OptMpf(),
                        prec, kAccNone);
            break;
        case NodeKind_Exp:
            r = evalf_exp(x, prec, options);
            break;
        case NodeKind_Log:
            r = evalf_log(x, prec, options);
            break;
        case NodeKind_Symbol:
        default:
            // evalf_symbol needs options['subs']; without a subs dict the
            // KeyError triggers the generic fallback (which ends in
            // NotImplementedError, since Symbol._eval_evalf is None).
            r = evalf_fallback(x, prec);
            break;
    }
    // options.verbose debug printing is intentionally not modelled.
    if (options.chop) {
        r = chop_parts(r, prec);
    }
    if (options.strict) {
        check_target(x, r, prec);
    }
    return r;
}

}  // namespace

namespace detail {

ExprPtr expand_numeric_expr(const ExprPtr& e) {
    return expand_numeric(e);
}

}  // namespace detail

// ---------------------------------------------------------------------------
// EvalfMixin.evalf / N (evalf.py lines 1650-1841)
// ---------------------------------------------------------------------------

namespace {

struct EvalfKey {
    ExprPtr expr;
    int n;
    int maxn;
    bool chop;
    bool strict;
};

struct EvalfKeyHash {
    std::size_t operator()(const EvalfKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        seed = hash_combine(seed, static_cast<std::size_t>(key.n));
        seed = hash_combine(seed, static_cast<std::size_t>(key.maxn));
        seed = hash_combine(seed, static_cast<std::size_t>(key.chop ? 1 : 0));
        seed = hash_combine(seed, static_cast<std::size_t>(key.strict ? 1 : 0));
        return seed;
    }
};

struct EvalfKeyEq {
    bool operator()(const EvalfKey& a, const EvalfKey& b) const {
        return a.expr.get() == b.expr.get() && a.n == b.n &&
               a.maxn == b.maxn && a.chop == b.chop && a.strict == b.strict;
    }
};

typedef detail::MemoCache<EvalfKey, ExprPtr, EvalfKeyHash, EvalfKeyEq> EvalfCache;

EvalfCache& evalf_cache() {
    static EvalfCache* cache = new EvalfCache("evalf");
    return *cache;
}

}  // namespace

ExprPtr evalf(const ExprPtr& expr, int n, int maxn, bool chop, bool strict) {
    EvalfKey key{expr, n, maxn, chop, strict};
    return detail::cached_expr(evalf_cache(), key,
                               [&expr, n, maxn, chop, strict]() -> ExprPtr {
        if (!expr) {
            throw BaseCoreError("evalf: null expression");
        }
        // for sake of sage that doesn't like evalf(1): upstream special-cases
        // `n == 1 and isinstance(self, Number)` (round to 1 significant digit);
        // not modelled in this slice.
        // Bound user-requested decimal precision so hostile evalf(n=INT_MAX) calls
        // cannot force O(billions of bits) working precision (OOM / multi-minute
        // hang).  n <= 0 keeps upstream-like tiny precision behavior (dps_to_prec
        // returns 1); maxn <= 0 simply lets max(prec, maxn_prec) select prec.
        if (n > 100000) {
            throw BaseCoreError("evalf: requested precision exceeds slice limit of 100000 dps");
        }
        if (maxn > 1000000) {
            throw BaseCoreError("evalf: maxn exceeds slice limit of 1000000 digits");
        }
        const long long nn = n;
        const long long prec = detail::dps_to_prec(nn);
        EvalOptions options;
        const long long maxn_prec = static_cast<long long>(static_cast<double>(maxn) * kLg10);
        options.maxprec = std::max(prec, maxn_prec);
        options.chop = chop;
        options.strict = strict;

        EvalRes result;
        try {
            result = evalf_impl(expr, prec + 4, options);
        } catch (const EvalNotImplemented&) {
            // Fall back to the ordinary evalf
            const ExprPtr v = eval_evalf(expr, prec);
            if (!v) return expr;
            if (!expr_is_number(*v)) return v;
            try {
                // If the result is numerical, normalize it
                result = evalf_impl(v, prec, options);
            } catch (const EvalNotImplemented&) {
                // Probably contains symbols or unknown functions
                return v;
            }
        }

        // `if result is S.ComplexInfinity: return result` is handled where the
        // upstream code would create it (BaseCoreError in evalf_add/mul/pow).
        // `if re is S.NaN or im is S.NaN: return S.NaN`: NaN nodes do not exist.
        if (result.re.has && detail::mpf_is_nan(result.re.v)) {
            throw BaseCoreError("evalf: NaN result is not supported in this slice");
        }
        if (result.im.has && detail::mpf_is_nan(result.im.v)) {
            throw BaseCoreError("evalf: NaN result is not supported in this slice");
        }
        ExprPtr re_out;
        if (result.re.has) {
            const long long p = std::max(std::min(prec, result.re_acc), 1LL);
            re_out = detail::float_from_mpf(result.re.v, p);
        } else {
            re_out = zero();
        }
        if (result.im.has) {
            const long long p = std::max(std::min(prec, result.im_acc), 1LL);
            const ExprPtr im_out = detail::float_from_mpf(result.im.v, p);
            return add(re_out, mul(im_out, imaginary_unit()));
        }
        return re_out;
    });
}

ExprPtr N(const ExprPtr& expr, int n) { return evalf(expr, n); }

}  // namespace symcpp