// SymC++ core/power.cpp
// Follows sympy/core/power.py Pow.__new__ / Pow._eval_power,
// sympy/core/mul.py Mul._eval_power + Pow._eval_expand_power_base, and
// Rational/Integer/NegativeOne/Zero/One/ImaginaryUnit._eval_power.
#include "symcpp/core/power.hpp"

#include <map>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

Pow::Pow(const ExprPtr& base, const ExprPtr& exp)
    : Expr(std::vector<ExprPtr>{base, exp}) {}

ExprPtr Pow::from_canonical_args(const ExprPtr& base, const ExprPtr& exp) {
    if (!base || !exp) {
        throw BaseCoreError("Pow::from_canonical_args: null argument");
    }
    return ExprPtr(new Pow(base, exp));
}

namespace {

typedef detail::cpp_int cpp_int;

// Python divmod for p / q with q > 0: quotient is floor(p/q), remainder is
// in [0, q).
void floor_divmod(const cpp_int& p, const cpp_int& q, cpp_int& quotient, cpp_int& rem) {
    quotient = p / q;
    rem = p % q;
    if (rem != 0 && rem < 0) {
        rem += q;
        quotient -= 1;
    }
}

bool is_odd(const cpp_int& v) {
    cpp_int m = v % 2;
    return m != 0;
}

cpp_int abs_cpp(const cpp_int& v) { return v < 0 ? -v : v; }

int tri_nonnegative(const ExprPtr& e);

bool definitely_nonreal(const ExprPtr& e) {
    if (!e) return false;
    if (e->is_ImaginaryUnit()) return true;
    if (e->is_Pow()) {
        const ExprPtr& b = e->args()[0];
        const ExprPtr& x = e->args()[1];
        if (b->is_Rational() && detail::rat_data(b).p < 0 &&
            x->is_Rational() && !x->is_Integer()) {
            return true;
        }
    }
    if (e->is_Mul()) {
        const std::vector<ExprPtr>& a = e->args();
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (definitely_nonreal(a[i])) return true;
        }
    }
    return false;
}

// Approximation of Expr.is_extended_nonnegative for the classes in this slice:
// 1 = True, -1 = False, 0 = None.
int tri_nonnegative(const ExprPtr& e) {
    if (!e) return 0;
    if (e->is_Number()) {
        return detail::numval_sign_expr(e) >= 0 ? 1 : -1;
    }
    if (e->is_ImaginaryUnit()) return -1;
    if (e->is_Pow()) {
        const ExprPtr& b = e->args()[0];
        const ExprPtr& x = e->args()[1];
        if (b->is_Rational() && x->is_Rational()) {
            const detail::RatData& bd = detail::rat_data(b);
            const detail::RatData& xd = detail::rat_data(x);
            if (bd.p > 0) return 1;
            if (bd.p == 0) return 0;
            if (xd.q == 1) {
                return is_odd(xd.p) ? -1 : 1;
            }
            return -1;  // non-real principal power
        }
        return 0;
    }
    if (e->is_Mul()) {
        if (definitely_nonreal(e)) return -1;
        int sign = 1;
        const std::vector<ExprPtr>& a = e->args();
        for (std::size_t i = 0; i < a.size(); ++i) {
            int t = tri_nonnegative(a[i]);
            if (t == 0) return 0;
            if (t < 0) sign = -sign;
        }
        return sign;
    }
    return 0;
}

ExprPtr negate_expr(const ExprPtr& e) {
    return mul(std::vector<ExprPtr>{negative_one(), e});
}

// Trial division of |n|.  Small factors are exact for the literal integers
// used by this slice; any remaining cofactor is kept as one factor, matching
// the "factors up to a limit" spirit of Integer._eval_power.
std::map<cpp_int, unsigned long> factor_positive(const cpp_int& n_in) {
    std::map<cpp_int, unsigned long> res;
    cpp_int n = n_in;
    if (n < 0) n = -n;
    if (n <= 1) return res;
    cpp_int count = 0;
    while (n % 2 == 0) {
        n /= 2;
        ++count;
    }
    if (count != 0) res[cpp_int(2)] = count.convert_to<unsigned long>();
    unsigned long d = 3;
    const unsigned long kLimit = 32768;
    while (d <= kLimit && cpp_int(d) * cpp_int(d) <= n) {
        if (n % d == 0) {
            unsigned long c = 0;
            while (n % d == 0) {
                n /= d;
                ++c;
            }
            res[cpp_int(d)] = c;
        }
        d += 2;
    }
    if (n > 1) {
        res[n] += 1;
    }
    return res;
}

bool rat_is_half(const ExprPtr& e) {
    if (!e->is_Rational() || e->is_Integer()) return false;
    const detail::RatData& d = detail::rat_data(e);
    return d.p == 1 && d.q == 2;
}

// ---- _eval_power implementations ------------------------------------------

ExprPtr eval_power_zero(const ExprPtr& expt) {
    if (expt->is_Rational()) {
        const detail::RatData& d = detail::rat_data(expt);
        if (d.p > 0) return zero();
        if (d.p < 0) return zoo();
        return one();
    }
    if (expt->is_Float()) {
        // Zero._eval_power: is_extended_positive -> self, negative -> zoo,
        // is_zero -> One (a Float is always extended_real).
        const int s = detail::numval_sign_expr(expt);
        if (s > 0) return zero();
        if (s < 0) return zoo();
        return one();
    }
    return ExprPtr();
}

ExprPtr eval_power_one(const ExprPtr&) {
    return one();
}

ExprPtr eval_power_neg_one(const ExprPtr& expt) {
    if (expt->is_Integer()) {
        const detail::RatData& d = detail::rat_data(expt);
        return is_odd(d.p) ? negative_one() : one();
    }
    if (expt->is_Rational()) {
        const detail::RatData& d = detail::rat_data(expt);
        if (d.q == 2) {
            return Pow::make(imaginary_unit(), detail::make_int(d.p));
        }
        cpp_int i;
        cpp_int r;
        floor_divmod(d.p, d.q, i, r);
        if (i != 0) {
            ExprPtr a = Pow::make(negative_one(), detail::make_int(i));
            ExprPtr b = Pow::make(negative_one(), detail::make_rat(r, d.q));
            return mul(std::vector<ExprPtr>{a, b});
        }
        return ExprPtr();
    }
    if (expt->is_Float()) {
        // NegativeOne._eval_power(Float): return Float(-1.0)**expt
        const detail::Mpf m1 = detail::from_str("-1.0", 53, detail::RoundNearest);
        ExprPtr m1f = detail::float_from_mpf(m1, 53, false);
        return Pow::make(m1f, expt);
    }
    return ExprPtr();
}

ExprPtr eval_power_imaginary(const ExprPtr& expt) {
    if (expt->is_Integer()) {
        cpp_int v = detail::rat_data(expt).p;
        cpp_int m = v % 4;
        if (m < 0) m += 4;
        if (m == 0) return one();
        if (m == 1) return imaginary_unit();
        if (m == 2) return negative_one();
        return mul(std::vector<ExprPtr>{negative_one(), imaginary_unit()});
    }
    if (expt->is_Rational()) {
        const detail::RatData& d = detail::rat_data(expt);
        cpp_int i;
        cpp_int ignored;
        floor_divmod(d.p, d.q * 2, i, ignored);
        cpp_int rem_p = d.p - i * d.q * 2;
        ExprPtr r_exp = detail::make_rat(rem_p, d.q);
        ExprPtr rv = Pow::from_canonical_args(imaginary_unit(), r_exp);
        if (is_odd(i)) {
            return mul(std::vector<ExprPtr>{negative_one(), rv});
        }
        return rv;
    }
    return ExprPtr();
}

// Float._eval_power (numbers.py).  Mirrors the mpf/mpc dispatch and the
// `round_nearest` rounding sympy passes (numbers.py binds rnd=round_nearest).
ExprPtr eval_power_float(const ExprPtr& base, const ExprPtr& expt) {
    const detail::FloatData& fd = detail::float_data(base);
    const detail::Mpf& m = fd.mpf;
    const long long prec0 = fd.prec;

    if (detail::mpf_sign(m) == 0) {
        // equal_valued(self, 0): SymPy Float(0)**positive -> Float(0),
        // Float(0)**negative -> zoo, Float(0)**0 -> 1, Float(0)**Float(0) -> Float(1).
        if (expt->is_Rational()) {
            const int s = detail::numval_sign_expr(expt);
            if (s > 0) return base;
            if (s < 0) return zoo();
            return one();
        }
        if (expt->is_Float()) {
            const int s = detail::numval_sign_expr(expt);
            if (s > 0) return base;
            if (s < 0) return zoo();
            return detail::float_from_mpf(detail::fone(), prec0, true);
        }
        const detail::FactIds& F = detail::fact_ids();
        if (detail::ask_fact(*expt, F.extended_positive) == Tri_True) return base;
        if (detail::ask_fact(*expt, F.extended_negative) == Tri_True) return zoo();
        if (detail::ask_fact(*expt, F.zero) == Tri_True) return one();
    }
    if (!expt->is_Number()) return ExprPtr();

    if (expt->is_Integer()) {
        const detail::RatData& ed = detail::rat_data(expt);
        const detail::Mpf y = detail::mpf_pow_int(m, ed.p, prec0, detail::RoundNearest);
        return detail::float_from_mpf(y, prec0, true);
    }

    long long prec = prec0;
    detail::Mpf rhs;
    if (expt->is_Float()) {
        rhs = detail::float_data(expt).mpf;
        if (detail::float_data(expt).prec > prec) prec = detail::float_data(expt).prec;
    } else {
        const detail::RatData& ed = detail::rat_data(expt);
        if (ed.p == 1 && is_odd(ed.q) && detail::mpf_sign(m) < 0) {
            // Pow(S.NegativeOne, expt, evaluate=False) * (-self)._eval_power(expt)
            ExprPtr negpow = Pow::from_canonical_args(negative_one(), expt);
            ExprPtr neg_self = detail::numval_neg_expr(base);
            ExprPtr rest = eval_power_float(neg_self, expt);
            return mul(std::vector<ExprPtr>{negpow, rest});
        }
        rhs = detail::from_rational(ed.p, ed.q, prec, detail::RoundNearest);
    }

    try {
        const detail::Mpf y = detail::mpf_pow(m, rhs, prec, detail::RoundNearest);
        return detail::float_from_mpf(y, prec, true);
    } catch (const detail::ComplexResult&) {
        const detail::Mpc z = detail::mpc_pow(detail::Mpc{m, detail::fzero()},
                                              detail::Mpc{rhs, detail::fzero()}, prec,
                                              detail::RoundNearest);
        // Float._new(re, prec) + Float._new(im, prec)*I
        ExprPtr re_part = detail::float_from_mpf(z.re, prec, true);
        ExprPtr im_part =
            mul(std::vector<ExprPtr>{detail::float_from_mpf(z.im, prec, true), imaginary_unit()});
        return add(std::vector<ExprPtr>{re_part, im_part});
    }
}

ExprPtr eval_power_integer(const ExprPtr& base, const ExprPtr& expt) {
    if (expt->is_Float()) {
        // Integer._eval_power(Float): super()._eval_power -> Rational._eval_power
        // -> self._eval_evalf(expt._prec)**expt
        const long long prec = detail::float_data(expt).prec;
        const detail::RatData& bd = detail::rat_data(base);
        const detail::Mpf m = detail::from_int(bd.p, prec, detail::RoundNearest);
        ExprPtr basef = detail::float_from_mpf(m, prec, true);
        return Pow::make(basef, expt);
    }
    if (!expt->is_Rational()) return ExprPtr();
    const detail::RatData& bd = detail::rat_data(base);
    const detail::RatData& ed = detail::rat_data(expt);

    if (rat_is_half(expt) && bd.p < 0) {
        ExprPtr pos_base = detail::make_rat(-bd.p, bd.q);
        return mul(std::vector<ExprPtr>{imaginary_unit(), Pow::make(pos_base, expt)});
    }

    if (ed.p < 0) {
        cpp_int ne_p = -ed.p;
        ExprPtr ne = detail::make_rat(ne_p, ed.q);
        if (bd.p < 0) {
            ExprPtr negpow = Pow::make(negative_one(), expt);
            ExprPtr inv = detail::make_rat(1, -bd.p);
            ExprPtr ratpow = Pow::make(inv, ne);
            return mul(std::vector<ExprPtr>{negpow, ratpow});
        }
        ExprPtr inv = detail::make_rat(1, bd.p);
        return Pow::make(inv, ne);
    }

    // expt is non-negative (positive after Pow.__new__ rejects zero).
    cpp_int abs_p = abs_cpp(bd.p);
    // Never narrow an arbitrary-precision denominator q to unsigned long
    // before checking it against bit_length(|base|): for |base| >= 2 any n-th
    // root with n >= bit_length(|base|) cannot exist (SymPy iroot guard), and
    // narrowing q (e.g. q = 10**23) used to wrap n into a bogus huge value.
    bool have_exact_root = false;
    cpp_int root;
    if (abs_p >= 2) {
        const unsigned long bitlen = boost::multiprecision::msb(abs_p) + 1;
        if (ed.q < cpp_int(bitlen)) {
            const unsigned long n = ed.q.convert_to<unsigned long>();
            have_exact_root = detail::exact_nth_root(abs_p, n, root);
        }
    }
    if (have_exact_root) {
        cpp_int rp = detail::pow_int(root, abs_cpp(ed.p));
        ExprPtr result = detail::make_int(rp);
        if (bd.p < 0) {
            result = mul(std::vector<ExprPtr>{result, Pow::make(negative_one(), expt)});
        }
        return result;
    }

    const cpp_int b_pos = abs_p;
    std::map<cpp_int, unsigned long> factors = factor_positive(b_pos);
    cpp_int out_int = 1;
    ExprPtr out_rad = one();
    std::map<cpp_int, cpp_int> sqr_dict;

    for (std::map<cpp_int, unsigned long>::const_iterator it = factors.begin();
         it != factors.end(); ++it) {
        cpp_int prime = it->first;
        cpp_int exponent = it->second;
        exponent *= ed.p;
        cpp_int div_e;
        cpp_int div_m;
        floor_divmod(exponent, ed.q, div_e, div_m);
        if (div_e > 0) {
            out_int *= detail::pow_int(prime, div_e);
        }
        if (div_m > 0) {
            cpp_int g = detail::gcd_int(div_m, ed.q);
            if (g != 1) {
                ExprPtr term = Pow::make(detail::make_int(prime),
                                         detail::make_rat(div_m / g, ed.q / g));
                out_rad = mul(std::vector<ExprPtr>{out_rad, term});
            } else {
                sqr_dict[prime] = div_m;
            }
        }
    }

    cpp_int sqr_gcd = 0;
    for (std::map<cpp_int, cpp_int>::const_iterator it = sqr_dict.begin();
         it != sqr_dict.end(); ++it) {
        if (sqr_gcd == 0) {
            sqr_gcd = it->second;
        } else {
            sqr_gcd = detail::gcd_int(sqr_gcd, it->second);
            if (sqr_gcd == 1) break;
        }
    }

    cpp_int sqr_int = 1;
    for (std::map<cpp_int, cpp_int>::const_iterator it = sqr_dict.begin();
         it != sqr_dict.end(); ++it) {
        sqr_int *= detail::pow_int(it->first, it->second / sqr_gcd);
    }

    if (sqr_int == b_pos && out_int == 1 && eq(out_rad, one())) {
        return ExprPtr();
    }

    ExprPtr rad = Pow::make(detail::make_int(sqr_int),
                            detail::make_rat(sqr_gcd, ed.q));
    ExprPtr result = mul(std::vector<ExprPtr>{detail::make_int(out_int), out_rad, rad});
    if (bd.p < 0) {
        result = mul(std::vector<ExprPtr>{result, Pow::make(negative_one(), expt)});
    }
    return result;
}

ExprPtr eval_power_rational_general(const ExprPtr& base, const ExprPtr& expt) {
    if (expt->is_Float()) {
        // Rational._eval_power(Float): self._eval_evalf(expt._prec)**expt
        const long long prec = detail::float_data(expt).prec;
        const detail::RatData& bd = detail::rat_data(base);
        const detail::Mpf m = detail::from_rational(bd.p, bd.q, prec, detail::RoundNearest);
        ExprPtr basef = detail::float_from_mpf(m, prec, true);
        return Pow::make(basef, expt);
    }
    if (!expt->is_Rational()) return ExprPtr();
    const detail::RatData& bd = detail::rat_data(base);
    const detail::RatData& ed = detail::rat_data(expt);

    if (ed.p < 0) {
        cpp_int ne_p = -ed.p;
        if (ne_p == ed.q) {
            return detail::make_rat(bd.q, bd.p);
        }
        ExprPtr ne = detail::make_rat(ne_p, ed.q);
        if (bd.p < 0) {
            ExprPtr negpow = Pow::make(negative_one(), expt);
            ExprPtr ratpow = Pow::make(detail::make_rat(bd.q, -bd.p), ne);
            return mul(std::vector<ExprPtr>{negpow, ratpow});
        }
        return Pow::make(detail::make_rat(bd.q, bd.p), ne);
    }

    if (expt->is_Integer()) {
        cpp_int e = ed.p;
        return detail::make_rat(detail::pow_int(bd.p, e), detail::pow_int(bd.q, e));
    }

    // Positive non-integer Rational exponent.
    cpp_int intpart = ed.p / ed.q;
    if (intpart != 0) {
        cpp_int ip = intpart + 1;
        cpp_int remfrac = ip * ed.q - ed.p;
        ExprPtr ratfrac = detail::make_rat(remfrac, ed.q);
        ExprPtr inv_q = detail::make_rat(1, detail::pow_int(bd.q, ip));
        if (bd.p != 1) {
            ExprPtr pint = Pow::make(detail::make_int(bd.p), expt);
            ExprPtr qpart = Pow::make(detail::make_int(bd.q), ratfrac);
            return mul(std::vector<ExprPtr>{pint, qpart, inv_q});
        }
        ExprPtr qpart = Pow::make(detail::make_int(bd.q), ratfrac);
        return mul(std::vector<ExprPtr>{qpart, inv_q});
    }

    cpp_int remfrac = ed.q - ed.p;
    ExprPtr ratfrac = detail::make_rat(remfrac, ed.q);
    if (bd.p != 1) {
        ExprPtr pint = Pow::make(detail::make_int(bd.p), expt);
        ExprPtr qpart = Pow::make(detail::make_int(bd.q), ratfrac);
        return mul(std::vector<ExprPtr>{pint, qpart, detail::make_rat(1, bd.q)});
    }
    ExprPtr qpart = Pow::make(detail::make_int(bd.q), ratfrac);
    return mul(std::vector<ExprPtr>{qpart, detail::make_rat(1, bd.q)});
}

ExprPtr eval_power_mul(const ExprPtr& base, const ExprPtr& expt);

ExprPtr eval_power_pow(const Pow& self, const ExprPtr& expt) {
    const ExprPtr& b = self.base();
    const ExprPtr& e = self.exp();

    if (expt->is_Integer()) {
        ExprPtr new_exp = mul(std::vector<ExprPtr>{e, expt});
        return Pow::make(b, new_exp);
    }

    if (e->is_Rational()) {
        const detail::RatData& ed = detail::rat_data(e);
        bool _half_expt = expt->is_Rational() && detail::rat_data(expt).q == 2;
        bool e_is_neg_one = (ed.p == -ed.q);
        if (e_is_neg_one) {
            if (_half_expt) {
                if (b->is_Rational()) {
                    const detail::RatData& bd = detail::rat_data(b);
                    if (bd.p < 0) {
                        ExprPtr negpow = Pow::make(negative_one(), expt);
                        ExprPtr posb = detail::make_rat(-bd.p, bd.q);
                        ExprPtr rest = Pow::make(posb, mul(std::vector<ExprPtr>{e, expt}));
                        return mul(std::vector<ExprPtr>{negpow, rest});
                    }
                    if (bd.p > 0) {
                        return Pow::make(b, negate_expr(expt));
                    }
                }
            }
        }

        bool abs_lt_one = (abs_cpp(ed.p) < ed.q);
        bool e_is_one = (ed.p == ed.q);
        if (abs_lt_one || e_is_one) {
            ExprPtr new_exp = mul(std::vector<ExprPtr>{e, expt});
            return Pow::make(b, new_exp);
        }
        if (tri_nonnegative(b) == 1) {
            ExprPtr new_exp = mul(std::vector<ExprPtr>{e, expt});
            return Pow::make(b, new_exp);
        }
    }
    return ExprPtr();
}

// Subset of Pow._eval_expand_power_base used by Mul._eval_power when the
// exponent is Rational.
ExprPtr expand_power_base_mul(const ExprPtr& base_mul, const ExprPtr& expt) {
    if (!base_mul->is_Mul()) {
        return Pow::from_canonical_args(base_mul, expt);
    }
    const std::vector<ExprPtr>& cargs_in = base_mul->args();

    std::vector<ExprPtr> other;
    std::vector<ExprPtr> maybe_real;
    for (std::size_t i = 0; i < cargs_in.size(); ++i) {
        if (definitely_nonreal(cargs_in[i])) {
            other.push_back(cargs_in[i]);
        } else {
            maybe_real.push_back(cargs_in[i]);
        }
    }

    std::vector<ExprPtr> nonneg;
    std::vector<ExprPtr> unknown;
    std::vector<ExprPtr> neg;
    std::vector<ExprPtr> imag;
    for (std::size_t i = 0; i < maybe_real.size(); ++i) {
        const ExprPtr& x = maybe_real[i];
        if (x->is_ImaginaryUnit()) {
            imag.push_back(x);
        } else {
            int t = tri_nonnegative(x);
            if (t == 1) nonneg.push_back(x);
            else if (t == -1) neg.push_back(x);
            else unknown.push_back(x);
        }
    }
    other.insert(other.end(), unknown.begin(), unknown.end());

    if (!imag.empty()) {
        std::size_t i = imag.size() % 4;
        if (i == 0) {
            // nothing
        } else if (i == 1) {
            other.push_back(imaginary_unit());
        } else if (i == 2) {
            if (!neg.empty()) {
                ExprPtr last = neg.back();
                neg.pop_back();
                ExprPtr nonn = negate_expr(last);
                if (!eq(nonn, one())) nonneg.push_back(nonn);
            } else {
                neg.push_back(negative_one());
            }
        } else {
            if (!neg.empty()) {
                ExprPtr last = neg.back();
                neg.pop_back();
                ExprPtr nonn = negate_expr(last);
                if (!eq(nonn, one())) nonneg.push_back(nonn);
            } else {
                neg.push_back(negative_one());
            }
            other.push_back(imaginary_unit());
        }
    }

    bool exp_is_integer = expt->is_Integer();
    std::vector<ExprPtr> cargs;
    if (exp_is_integer) {
        cargs.insert(cargs.end(), nonneg.begin(), nonneg.end());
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
            if ((neg.size() % 2) != 0) {
                o = negate_expr(o);
            }
            for (std::size_t i = 0; i < neg.size(); ++i) {
                nonneg.push_back(negate_expr(neg[i]));
            }
            if (!eq(o, one())) {
                other.push_back(o);
            }
        } else if (neg.size() == 1 && !other.empty()) {
            if (neg[0]->is_Number() && !eq(neg[0], negative_one())) {
                other.push_back(negative_one());
                nonneg.push_back(negate_expr(neg[0]));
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
        if (expt->is_Rational()) {
            std::vector<ExprPtr> npow;
            std::vector<ExprPtr> rest;
            for (std::size_t i = 0; i < cargs.size(); ++i) {
                const ExprPtr& b = cargs[i];
                if (b->is_Pow() && b->args()[1]->is_Rational() &&
                    b->args()[0]->is_Number()) {
                    npow.push_back(b);
                } else {
                    rest.push_back(b);
                }
            }
            std::vector<ExprPtr> eval_terms;
            for (std::size_t i = 0; i < npow.size(); ++i) {
                ExprPtr inner = Pow::make(npow[i]->args()[0], npow[i]->args()[1]);
                eval_terms.push_back(Pow::make(inner, expt));
            }
            for (std::size_t i = 0; i < rest.size(); ++i) {
                eval_terms.push_back(Pow::make(rest[i], expt));
            }
            if (!eval_terms.empty()) {
                rv = mul(eval_terms);
            }
        } else {
            std::vector<ExprPtr> terms;
            for (std::size_t i = 0; i < cargs.size(); ++i) {
                terms.push_back(Pow::make(cargs[i], expt));
            }
            rv = mul(terms);
        }
    }

    if (!other.empty()) {
        ExprPtr other_prod = mul(other);
        ExprPtr other_pow = Pow::from_canonical_args(other_prod, expt);
        if (eq(rv, one())) {
            rv = other_pow;
        } else {
            rv = mul(std::vector<ExprPtr>{rv, other_pow});
        }
    }
    return rv;
}

ExprPtr eval_power_mul(const ExprPtr& base, const ExprPtr& expt) {
    if (expt->is_Integer()) {
        const std::vector<ExprPtr>& factors = base->args();
        std::vector<ExprPtr> powered;
        powered.reserve(factors.size());
        for (std::size_t i = 0; i < factors.size(); ++i) {
            powered.push_back(Pow::make(factors[i], expt));
        }
        return mul(powered);
    }
    if (expt->is_Rational()) {
        return expand_power_base_mul(base, expt);
    }
    return ExprPtr();
}

// evalf.py pure_complex(v, or_real=False), the subset used by
// Add._eval_power: a + I*b with both coefficients present.
bool pure_complex_numeric(const ExprPtr& v, ExprPtr& a_out, ExprPtr& b_out) {
    ExprPtr h;
    ExprPtr t;
    if (v->is_Add()) {
        const std::vector<ExprPtr>& args = v->args();
        if (!args.empty() && args[0]->is_Number()) {
            h = args[0];
            if (args.size() == 2) {
                t = args[1];
            } else {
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
    const std::pair<ExprPtr, ExprPtr> ci = detail::as_coeff_mul(t);
    if (ci.second->is_ImaginaryUnit()) {
        a_out = h;
        b_out = ci.first;
        return true;
    }
    return false;
}

// Add._eval_power (sympy/core/add.py lines 501-537): numeric pure complex
// base with expt == -1 returns _unevaluated_Mul(r - i*I, 1/(r**2 + i**2)).
// The q == 2 Pythagorean branch is not part of this slice.
ExprPtr eval_power_add(const ExprPtr& base, const ExprPtr& expt) {
    if (!expt->is_Rational() || !expr_is_number(*base)) {
        return ExprPtr();
    }
    ExprPtr r;
    ExprPtr i;
    if (!pure_complex_numeric(base, r, i)) {
        return ExprPtr();
    }
    if (eq(expt, negative_one())) {
        ExprPtr conj = add(std::vector<ExprPtr>{
            r, mul(std::vector<ExprPtr>{negative_one(), i, imaginary_unit()})});
        ExprPtr denom = add(std::vector<ExprPtr>{
            Pow::make(r, detail::make_int(2)),
            Pow::make(i, detail::make_int(2))});
        ExprPtr inv = div(one(), denom);
        if (eq(inv, one())) {
            return conj;
        }
        return mul(std::vector<ExprPtr>{inv, conj});
    }
    return ExprPtr();
}

ExprPtr eval_power_dispatch(const ExprPtr& base, const ExprPtr& exp) {
    if (base->is_Exp1()) {
        return symcpp::exp::make(exp);
    }
    if (base->is_Exp()) {
        const ExprPtr& inner = static_cast<const symcpp::exp&>(*base).arg();
        if (exp->is_Integer() ||
            detail::ask_fact(*inner, detail::fact_ids().extended_real) == Tri_True) {
            return symcpp::exp::make(mul(std::vector<ExprPtr>{inner, exp}));
        }
        return ExprPtr();
    }
    if (base->is_Float()) {
        return eval_power_float(base, exp);
    }
    if (base->is_Rational()) {
        const detail::RatData& bd = detail::rat_data(base);
        if (bd.q == 1) {
            if (bd.p == 0) return eval_power_zero(exp);
            if (bd.p == 1) return eval_power_one(exp);
            if (bd.p == -1) return eval_power_neg_one(exp);
            if (base->is_Integer()) return eval_power_integer(base, exp);
            return eval_power_rational_general(base, exp);
        }
        return eval_power_rational_general(base, exp);
    }
    if (base->is_ImaginaryUnit()) {
        return eval_power_imaginary(exp);
    }
    if (base->is_ComplexInfinity()) {
        // ComplexInfinity._eval_power: for a Number exponent, positive -> zoo,
        // negative -> 0 (zero exponent was already handled by Pow::make).
        if (exp->is_Rational()) {
            const detail::RatData& d = detail::rat_data(exp);
            if (d.p > 0) return zoo();
            if (d.p < 0) return zero();
            return ExprPtr();
        }
        if (exp->is_Float()) {
            const int s = detail::numval_sign_expr(exp);
            if (s > 0) return zoo();
            if (s < 0) return zero();
            return ExprPtr();
        }
        return ExprPtr();
    }
    if (base->is_Mul()) {
        return eval_power_mul(base, exp);
    }
    if (base->is_Pow()) {
        const Pow& p = static_cast<const Pow&>(*base);
        return eval_power_pow(p, exp);
    }
    if (base->is_Add()) {
        return eval_power_add(base, exp);
    }
    return ExprPtr();
}

}  // namespace

namespace {

detail::Expr2Cache& pow_cache() {
    static detail::Expr2Cache* cache = new detail::Expr2Cache("Pow");
    return *cache;
}

ExprPtr pow_make_impl(const ExprPtr& base, const ExprPtr& exp) {
    // exp is S.Zero -> 1 (including 0**0 == 1, matching sympy).  Only the
    // Integer zero singleton: x**Float(0.0) stays a Pow in sympy.
    if (exp->is_Integer() && detail::rat_is_zero(exp)) {
        return one();
    }
    // exp is S.One -> base.
    if (exp->is_Integer() && detail::rat_is_one(exp)) {
        return base;
    }
    // base is S.One -> 1 (Float(1.0)**x stays a Pow in sympy).
    if (base->is_Integer() && detail::rat_is_one(base)) {
        return one();
    }

    ExprPtr obj = eval_power_dispatch(base, exp);
    if (obj) {
        return obj;
    }
    return Pow::from_canonical_args(base, exp);
}

}  // namespace

ExprPtr Pow::make(const ExprPtr& base, const ExprPtr& exp) {
    if (!base || !exp) throw BaseCoreError("Pow::make: null argument");
    detail::Expr2Key key{base, exp};
    return detail::cached_expr(pow_cache(), key,
                               [&base, &exp]() { return pow_make_impl(base, exp); });
}

ExprPtr pow(const ExprPtr& base, const ExprPtr& exp) {
    return Pow::make(base, exp);
}

ExprPtr sqrt(const ExprPtr& base) {
    return Pow::make(base, Rational::make(1, 2));
}

}  // namespace symcpp