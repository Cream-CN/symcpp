// SymC++ core/expand.cpp
// Port of sympy/core/expr.py::Expr.expand and _expand_hint,
// sympy/core/mul.py::Mul._eval_expand_mul,
// sympy/core/power.py (Pow._eval_expand_power_exp / power_base / multinomial),
// sympy/functions/elementary/exponential.py (exp/log expand hooks), and
// sympy/functions/combinatorial/factorials.py (binomial expand_func).
// Frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86.
#include "symcpp/core/expand.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expr.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/ntheory/factor.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

using detail::cpp_int;

ExpandOptions::ExpandOptions()
    : deep(true),
      power_base(true),
      power_exp(true),
      mul(true),
      log(true),
      multinomial(true),
      basic(true),
      func(false),
      force(false),
      factor(false),
      exact(false),
      frac(false),
      numer(false),
      denom(false),
      has_modulus(false),
      modulus(0) {}

namespace {

using detail::FactIds;
using detail::RatData;
using detail::ask_fact;
using detail::fact_ids;

bool tri_true(const ExprPtr& e, const char* fact) {
    return ask(e, fact) == Tri_True;
}

bool is_zero_expr(const ExprPtr& e) {
    if (e->is_Number()) {
        const ExprPtr z = zero();
        return eq(e, z);
    }
    return ask(e, "zero") == Tri_True;
}

bool is_one_expr(const ExprPtr& e) {
    if (e->is_Number()) {
        return eq(e, one());
    }
    return ask(e, "one") == Tri_True;
}

ExprPtr negate_expr(const ExprPtr& e) {
    if (e->is_Add()) {
        // Expr.__neg__ distributes over Add through Add.__neg__.
        std::vector<ExprPtr> terms;
        terms.reserve(e->args().size());
        for (const ExprPtr& term : e->args()) {
            terms.push_back(negate_expr(term));
        }
        return Add::make(terms);
    }
    return mul(std::vector<ExprPtr>{negative_one(), e});
}

// Number.could_extract_minus_sign / Mul.could_extract_minus_sign /
// Add.could_extract_minus_sign (add.py::_could_extract_minus_sign).
bool could_extract_minus_sign(const ExprPtr& e);

bool add_could_extract_minus_sign(const ExprPtr& e) {
    std::size_t negative_args = 0;
    for (const ExprPtr& term : e->args()) {
        if (could_extract_minus_sign(term)) ++negative_args;
    }
    const std::size_t positive_args = e->args().size() - negative_args;
    if (positive_args > negative_args) return false;
    if (positive_args < negative_args) return true;
    if (e->args().size() == 2) {
        const ExprPtr& a = e->args()[0];
        const ExprPtr& b = e->args()[1];
        const bool an = a->is_Number();
        const bool bn = b->is_Number();
        if (an != bn) {
            return could_extract_minus_sign(an ? b : a);
        }
    }
    return detail::sort_key_cmp(e, negate_expr(e)) < 0;
}

bool could_extract_minus_sign(const ExprPtr& e) {
    if (e->is_Number()) {
        return ask(e, "extended_negative") == Tri_True;
    }
    if (e->is_Mul()) {
        if (eq(e, negate_expr(e))) return false;
        if (e->args().empty()) return false;
        const ExprPtr& c = e->args()[0];
        return c->is_Number() &&
               ask(c, "extended_negative") == Tri_True;
    }
    if (e->is_Add()) {
        return add_could_extract_minus_sign(e);
    }
    return false;
}

std::pair<ExprPtr, ExprPtr> as_numer_denom(const ExprPtr& e);

std::pair<ExprPtr, ExprPtr> add_as_numer_denom(const ExprPtr& e) {
    // Add.as_numer_denom grouping terms by denominator (upstream calls
    // self.primitive() first; for the rational/symbolic Add forms here the
    // denominator grouping below is equivalent, and a purely numeric
    // denominator common factor is cancelled by Add/Mul evaluation).
    const FactIds& ids = fact_ids();
    (void)ids;
    std::vector<ExprPtr> denoms;
    std::vector<std::vector<ExprPtr> > numers;
    for (const ExprPtr& term : e->args()) {
        const std::pair<ExprPtr, ExprPtr> nd = as_numer_denom(term);
        std::size_t pos = denoms.size();
        for (std::size_t i = 0; i < denoms.size(); ++i) {
            if (eq(denoms[i], nd.second)) {
                pos = i;
                break;
            }
        }
        if (pos == denoms.size()) {
            denoms.push_back(nd.second);
            numers.push_back(std::vector<ExprPtr>());
        }
        numers[pos].push_back(nd.first);
    }
    if (denoms.size() == 1) {
        return std::make_pair(Add::make(numers[0]), denoms[0]);
    }
    std::vector<ExprPtr> nterms;
    for (std::size_t i = 0; i < denoms.size(); ++i) {
        std::vector<ExprPtr> factors = numers[i];
        if (factors.size() > 1) {
            factors.clear();
            factors.push_back(Add::make(numers[i]));
        }
        for (std::size_t j = 0; j < denoms.size(); ++j) {
            if (j != i) factors.push_back(denoms[j]);
        }
        nterms.push_back(mul(factors));
    }
    return std::make_pair(Add::make(nterms), mul(denoms));
}

std::pair<ExprPtr, ExprPtr> pow_as_numer_denom(const ExprPtr& e) {
    if (!tri_true(e, "commutative")) {
        return std::make_pair(e, one());
    }
    const ExprPtr& base = e->args()[0];
    ExprPtr exp = e->args()[1];
    std::pair<ExprPtr, ExprPtr> nd = as_numer_denom(base);
    ExprPtr n = nd.first;
    ExprPtr d = nd.second;

    bool neg_exp = tri_true(exp, "negative");
    if (exp->is_Mul() && !neg_exp && !tri_true(exp, "positive")) {
        neg_exp = could_extract_minus_sign(exp);
    }
    const bool int_exp = tri_true(exp, "integer");
    if (!(tri_true(d, "extended_real") || int_exp)) {
        n = base;
        d = one();
    }
    const Tri dnonpos = ask(d, "nonpositive");
    if (dnonpos == Tri_True) {
        n = negate_expr(n);
        d = negate_expr(d);
    } else if (dnonpos == Tri_Unknown && !int_exp) {
        n = base;
        d = one();
    }
    if (neg_exp) {
        std::swap(n, d);
        exp = negate_expr(exp);
    }
    // Infinity exponents are not modelled in this slice.
    return std::make_pair(symcpp::pow(n, exp), symcpp::pow(d, exp));
}

std::pair<ExprPtr, ExprPtr> exp_as_numer_denom(const ExprPtr& e) {
    if (!tri_true(e, "commutative")) {
        return std::make_pair(e, one());
    }
    const ExprPtr& arg = e->args()[0];
    bool neg_exp = tri_true(arg, "negative");
    if (!neg_exp && ask(negate_expr(arg), "negative") != Tri_True) {
        neg_exp = could_extract_minus_sign(arg);
    }
    if (neg_exp) {
        return std::make_pair(one(), exp::make(negate_expr(arg)));
    }
    return std::make_pair(e, one());
}

std::pair<ExprPtr, ExprPtr> as_numer_denom(const ExprPtr& e) {
    if (e->is_Integer()) {
        return std::make_pair(e, one());
    }
    if (e->is_Rational()) {
        const RatData& rd = detail::rat_data(e);
        return std::make_pair(detail::make_int(rd.p),
                              detail::make_int(rd.q));
    }
    if (e->is_Mul()) {
        std::vector<ExprPtr> numers;
        std::vector<ExprPtr> denoms;
        for (const ExprPtr& f : e->args()) {
            const std::pair<ExprPtr, ExprPtr> nd = as_numer_denom(f);
            numers.push_back(nd.first);
            denoms.push_back(nd.second);
        }
        return std::make_pair(mul(numers), mul(denoms));
    }
    if (e->is_Pow()) {
        return pow_as_numer_denom(e);
    }
    if (e->is_Exp()) {
        return exp_as_numer_denom(e);
    }
    if (e->is_Add()) {
        return add_as_numer_denom(e);
    }
    return std::make_pair(e, one());
}

// sympy.simplify.radsimp.fraction(expr, exact=False).
std::pair<ExprPtr, ExprPtr> fraction(const ExprPtr& expr, bool exact) {
    std::vector<ExprPtr> numer;
    std::vector<ExprPtr> denom;
    std::vector<ExprPtr> terms;
    if (expr->is_Mul()) {
        terms = expr->args();
    } else {
        terms.push_back(expr);
    }
    for (const ExprPtr& term : terms) {
        const bool commutative = tri_true(term, "commutative");
        if (commutative && (term->is_Pow() || term->is_Exp())) {
            ExprPtr b;
            ExprPtr ex;
            if (term->is_Pow()) {
                b = term->args()[0];
                ex = term->args()[1];
            } else {
                b = exp1();
                ex = term->args()[0];
            }
            if (exact) {
                if (expr_is_number(*ex) && could_extract_minus_sign(ex)) {
                    if (eq(ex, negative_one())) {
                        denom.push_back(b);
                    } else {
                        denom.push_back(
                            Pow::from_canonical_args(b, negate_expr(ex)));
                    }
                } else {
                    numer.push_back(term);
                }
            } else if (tri_true(ex, "negative")) {
                if (eq(ex, negative_one())) {
                    denom.push_back(b);
                } else {
                    denom.push_back(symcpp::pow(b, negate_expr(ex)));
                }
            } else if (tri_true(ex, "positive")) {
                numer.push_back(term);
            } else if (ex->is_Mul()) {
                const std::pair<ExprPtr, ExprPtr> nd = as_numer_denom(term);
                if (!is_one_expr(nd.first)) numer.push_back(nd.first);
                denom.push_back(nd.second);
            } else {
                numer.push_back(term);
            }
        } else if (term->is_Rational() && !term->is_Integer()) {
            const RatData& rd = detail::rat_data(term);
            if (rd.p != 1) numer.push_back(detail::make_int(rd.p));
            denom.push_back(detail::make_int(rd.q));
        } else {
            numer.push_back(term);
        }
    }
    if (exact) {
        ExprPtr n = numer.empty()
                        ? one()
                        : (numer.size() == 1
                               ? numer[0]
                               : Mul::from_canonical_args(numer));
        ExprPtr d = denom.empty()
                        ? one()
                        : (denom.size() == 1
                               ? denom[0]
                               : Mul::from_canonical_args(denom));
        return std::make_pair(n, d);
    }
    return std::make_pair(mul(numer), mul(denom));
}

// ---------------------------------------------------------------------------
// Multinomial expansion helpers
// ---------------------------------------------------------------------------

bool pure_complex(const ExprPtr& v, ExprPtr& a_out, ExprPtr& b_out,
                  bool or_real = false) {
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
    const bool truthy = !is_zero_expr(t);
    if (truthy) {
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

bool is_rat_like(const ExprPtr& e) {
    return e->is_Integer() || e->is_Rational();
}

ExprPtr multinomial_expand_generic(const ExprPtr& base, long long n) {
    const std::vector<ExprPtr>& p = base->args();
    const std::size_t m = p.size();
    std::vector<std::pair<std::vector<long long>, cpp_int> > entries;
    std::map<std::vector<long long>, std::size_t> index;
    auto insert_entry = [&](const std::vector<long long>& key,
                            const cpp_int& value) {
        std::map<std::vector<long long>, std::size_t>::iterator it =
            index.find(key);
        if (it != index.end()) {
            entries[it->second].second = value;
        } else {
            index[key] = entries.size();
            entries.push_back(std::make_pair(key, value));
        }
    };
    if (m == 2) {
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
    std::vector<ExprPtr> result;
    result.reserve(entries.size());
    for (std::size_t e = 0; e < entries.size(); ++e) {
        std::vector<ExprPtr> term;
        term.push_back(detail::make_int(entries[e].second));
        for (std::size_t i = 0; i < m; ++i) {
            if (entries[e].first[i] != 0) {
                term.push_back(symcpp::pow(
                    p[i],
                    detail::make_int(cpp_int(entries[e].first[i]))));
            }
        }
        result.push_back(mul(term));
    }
    return Add::make(result);
}

ExprPtr multinomial_expand_pure_rational(const ExprPtr& a,
                                         const ExprPtr& b, long long n) {
    const RatData& ad = detail::rat_data(a);
    const RatData& bd = detail::rat_data(b);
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

bool all_nonneg_or_nonppos(const ExprPtr& exp) {
    if (!exp->is_Add()) return false;
    bool nn = false;
    bool np = false;
    for (const ExprPtr& a : exp->args()) {
        const Tri nonneg = ask(a, "nonnegative");
        const Tri nonpos = ask(a, "nonpositive");
        if (nonneg == Tri_True) {
            if (np) return false;
            nn = true;
        } else if (nonpos == Tri_True) {
            if (nn) return false;
            np = true;
        } else {
            return false;
        }
    }
    return true;
}

ExprPtr expand_multinomial_node(const ExprPtr& e, const ExpandOptions& opts,
                                bool& changed);

// ---------------------------------------------------------------------------
// Log expansion: perfect_power / factor helpers
// ---------------------------------------------------------------------------

// log2 of a positive cpp_int: the top 64 bits are converted to double and the
// binary exponent is added, giving roughly one ulp of the double result.
double log2_cpp_int(const cpp_int& v, unsigned top) {
    if (top < 64) return std::log2(v.convert_to<double>());
    const cpp_int hi = v >> (top - 63);
    return std::log2(hi.convert_to<double>()) + static_cast<double>(top - 63);
}

bool perfect_power_integer(const cpp_int& n, cpp_int& base, cpp_int& exp) {
    if (n == 0 || n == 1 || n == -1) return false;
    if (n < 0) {
        cpp_int b;
        cpp_int e;
        if (!perfect_power_integer(-n, b, e)) return false;
        const cpp_int e2 = e & (-e);
        b = detail::pow_int(b, e2);
        e /= e2;
        if (e <= 1) return false;
        base = -b;
        exp = e;
        return true;
    }
    if (n <= 3) return false;
    // Factorization (upstream _perfect_power fast path) for 64-bit values.
    if (n <= cpp_int(LLONG_MAX)) {
        const long long value = n.convert_to<long long>();
        const Factorization factors = factorint(value);
        if (factors.empty()) return false;
        long long g = 0;
        for (Factorization::const_iterator it = factors.begin();
             it != factors.end(); ++it) {
            if (it->first <= 1) continue;
            g = g == 0 ? it->second : std::__gcd(g, it->second);
        }
        if (g <= 1) return false;
        cpp_int b = 1;
        for (Factorization::const_iterator it = factors.begin();
             it != factors.end(); ++it) {
            if (it->first <= 1) continue;
            b *= detail::pow_int(cpp_int(it->first), cpp_int(it->second / g));
        }
        base = b;
        exp = g;
        return true;
    }
    // Large integers: port of upstream ntheory.factor_._perfect_power.
    //   1. Trial division by primes up to tf_max = bitlen/27 + 24.  The
    //      exponent of a perfect power divides the multiplicity of every
    //      prime factor, so any multiplicity gcd of 1 rules it out at once;
    //      this rejects the vast majority of inputs with a few divisions.
    //   2. If none of those primes divides n, the base is >= tf_max, so the
    //      exponent is bounded by log_{tf_max}(n) = bitlen / log2(tf_max).
    //      For p <= bitlen/40 the Newton root exact_nth_root is used; larger
    //      p leave a base < 2^40, so the rounded double estimate
    //      2^(log2(n)/p) is the only possible base and is verified exactly
    //      (upstream's `threshold = logn/40` branch, with a wider margin).
    // Trying every prime exponent with a fresh Newton root instead costs a
    // big-integer exponentiation per candidate: minutes at 65536 bits and
    // effectively a hang for million-bit inputs such as 2**1000000 + 1.
    using boost::multiprecision::msb;
    const unsigned long bitlen = static_cast<unsigned long>(msb(n)) + 1;
    const unsigned long tf_max = bitlen / 27 + 24;
    std::vector<bool> composite(static_cast<std::size_t>(tf_max) + 1, false);
    std::vector<std::pair<unsigned long, unsigned long> > small_factors;
    cpp_int rem = n;
    cpp_int g = 0;  // gcd of the multiplicities of the small factors found
    for (unsigned long q = 2; q <= tf_max; ++q) {
        if (composite[static_cast<std::size_t>(q)]) continue;
        for (unsigned long long m = static_cast<unsigned long long>(q) * q;
             m <= tf_max; m += q) {
            composite[static_cast<std::size_t>(m)] = true;
        }
        if (rem % q != 0) continue;
        unsigned long t = 0;
        do {
            rem /= q;
            ++t;
        } while (rem % q == 0);
        small_factors.push_back(std::make_pair(q, t));
        g = g == 0 ? cpp_int(t) : detail::gcd_int(g, cpp_int(t));
        if (g == 1) return false;
        if (rem == 1) break;
    }

    auto rebuild_base = [&](const cpp_int& root_rem, const cpp_int& e,
                            cpp_int& out_base) {
        cpp_int b = root_rem;
        for (std::size_t i = 0; i < small_factors.size(); ++i) {
            const cpp_int t = small_factors[i].second;
            if (t % e != 0) return false;
            b *= detail::pow_int(cpp_int(small_factors[i].first), t / e);
        }
        out_base = b;
        return true;
    };

    if (rem == 1) {
        // n has only small prime factors; the exponent is their gcd.
        if (g <= 1) return false;
        cpp_int b;
        if (!rebuild_base(cpp_int(1), g, b)) return false;
        base = b;
        exp = g;
        return true;
    }

    cpp_int total = 1;
    if (g > 1) {
        // An exponent > 1 must divide g, so only its prime divisors matter.
        std::vector<unsigned long> primes;
        cpp_int tmp = g;
        for (unsigned long p = 2; cpp_int(p) * p <= tmp; ++p) {
            if (tmp % p != 0) continue;
            primes.push_back(p);
            while (tmp % p == 0) tmp /= p;
        }
        if (tmp > 1) primes.push_back(tmp.convert_to<unsigned long>());
        for (std::size_t i = 0; i < primes.size(); ++i) {
            const unsigned long p = primes[i];
            while (g % p == 0) {
                cpp_int r;
                if (!detail::exact_nth_root(rem, p, r) || r < 2) break;
                rem = r;
                g /= p;
                total *= p;
            }
        }
    } else {
        // g == 0: no prime factor below tf_max.  Every prime factor of a
        // candidate base is >= tf_max, bounding the exponent from above.
        const double log2_tf = std::log2(static_cast<double>(tf_max));
        double log2n = log2_cpp_int(rem, msb(rem));
        const unsigned long max_exp =
            static_cast<unsigned long>(log2n / log2_tf) + 1;
        if (max_exp >= 2) {
            std::vector<bool> comp(static_cast<std::size_t>(max_exp) + 1,
                                   false);
            for (unsigned long p = 2; p <= max_exp; ++p) {
                if (comp[static_cast<std::size_t>(p)]) continue;
                for (unsigned long long m =
                         static_cast<unsigned long long>(p) * p;
                     m <= max_exp; m += p) {
                    comp[static_cast<std::size_t>(m)] = true;
                }
                if (p * 40 <= bitlen) {
                    for (;;) {
                        cpp_int r;
                        if (!detail::exact_nth_root(rem, p, r) || r < 2) {
                            break;
                        }
                        rem = r;
                        total *= p;
                    }
                } else {
                    // p > bitlen/40 leaves a base < 2^40: estimate it in
                    // double and verify exactly before extracting.
                    for (;;) {
                        log2n = log2_cpp_int(rem, msb(rem));
                        const double bd = std::exp2(log2n /
                                                    static_cast<double>(p));
                        const long long rb = std::llround(bd);
                        if (rb < 2) break;
                        if (std::fabs(bd - static_cast<double>(rb)) >= 0.05) {
                            break;
                        }
                        const cpp_int cand = rb;
                        const unsigned long long est_bits =
                            static_cast<unsigned long long>(msb(cand) + 1) * p;
                        if (est_bits > 20000000ULL) break;  // pow_int budget
                        if (detail::pow_int(cand, cpp_int(p)) != rem) break;
                        rem = cand;
                        total *= p;
                    }
                }
                // Same early exit as upstream: once the remaining value is
                // below tf_max^(p+2), no larger prime exponent can fit (the
                // next prime after p >= 3 is at least p+2).
                if (p >= 3 && static_cast<double>(msb(rem) + 1) <
                                  static_cast<double>(p + 2) * log2_tf) {
                    break;
                }
            }
        }
    }
    if (total == 1) return false;
    cpp_int b;
    if (!rebuild_base(rem, total, b)) return false;
    base = b;
    exp = total;
    return true;
}

bool factorint_to_cpp(const cpp_int& value, std::vector<
                      std::pair<cpp_int, cpp_int> >& out) {
    if (value <= 0 || value > cpp_int(LLONG_MAX)) return false;
    const long long v = value.convert_to<long long>();
    const Factorization f = factorint(v);
    if (f.empty()) return false;
    for (Factorization::const_iterator it = f.begin(); it != f.end(); ++it) {
        if (it->first <= 1) continue;
        out.push_back(std::make_pair(cpp_int(it->first),
                                     cpp_int(it->second)));
    }
    return !out.empty();
}

ExprPtr sum_log_factor_terms(
    const std::vector<std::pair<cpp_int, cpp_int> >& factors) {
    std::vector<ExprPtr> terms;
    for (std::size_t i = 0; i < factors.size(); ++i) {
        const ExprPtr lv = log::make(detail::make_int(factors[i].first));
        terms.push_back(mul(std::vector<ExprPtr>{
            detail::make_int(factors[i].second), lv}));
    }
    return Add::make(terms);
}

ExprPtr expand_log_node(const ExprPtr& e, const ExpandOptions& opts,
                        bool& changed) {
    changed = false;
    const ExprPtr& arg = e->args()[0];

    if (arg->is_Integer()) {
        const cpp_int value = detail::rat_data(arg).p;
        cpp_int pbase = value;
        cpp_int coeff = 1;
        bool have_logarg = false;
        ExprPtr logarg;
        cpp_int b;
        cpp_int ex;
        if (perfect_power_integer(value, b, ex)) {
            pbase = b;
            coeff = ex;
            logarg = log::make(detail::make_int(pbase));
            have_logarg = true;
        }
        if (opts.factor) {
            std::vector<std::pair<cpp_int, cpp_int> > factors;
            if (factorint_to_cpp(pbase, factors)) {
                bool all_prime_single = factors.size() == 1 &&
                                        factors[0].second == 1 &&
                                        factors[0].first == pbase;
                if (!all_prime_single) {
                    logarg = sum_log_factor_terms(factors);
                    have_logarg = true;
                }
            }
        }
        if (have_logarg) {
            const ExprPtr result =
                mul(std::vector<ExprPtr>{detail::make_int(coeff), logarg});
            if (!eq(result, e)) changed = true;
            return result;
        }
    } else if (arg->is_Rational()) {
        const RatData& rd = detail::rat_data(arg);
        const ExprPtr lp = log::make(detail::make_int(rd.p));
        const ExprPtr lq = log::make(detail::make_int(rd.q));
        const ExprPtr result = add(lp, negate_expr(lq));
        if (!eq(result, e)) changed = true;
        return result;
    } else if (arg->is_Mul()) {
        std::vector<ExprPtr> expr_terms;
        std::vector<ExprPtr> nonpos;
        for (const ExprPtr& x : arg->args()) {
            if (opts.force || ask(x, "positive") == Tri_True ||
                ask(x, "polar") == Tri_True) {
                ExprPtr a = log::make(x);
                if (a->is_Log()) {
                    bool sub_changed = false;
                    a = expand_log_node(a, opts, sub_changed);
                }
                expr_terms.push_back(a);
            } else if (ask(x, "negative") == Tri_True) {
                expr_terms.push_back(log::make(negate_expr(x)));
                nonpos.push_back(negative_one());
            } else {
                nonpos.push_back(x);
            }
        }
        const ExprPtr rest = log::make(mul(nonpos));
        expr_terms.push_back(rest);
        const ExprPtr result = Add::make(expr_terms);
        if (!eq(result, e)) changed = true;
        return result;
    } else if (arg->is_Pow() || arg->is_Exp()) {
        ExprPtr b;
        ExprPtr ex;
        if (arg->is_Pow()) {
            b = arg->args()[0];
            ex = arg->args()[1];
        } else {
            b = exp1();
            ex = arg->args()[0];
        }
        const bool exp_real = ask(ex, "extended_real") == Tri_True;
        const bool base_pos = ask(b, "positive") == Tri_True;
        const bool exp_pm1 = ask(add(ex, one()), "positive") == Tri_True &&
                             ask(sub(ex, one()), "nonpositive") == Tri_True;
        if (opts.force ||
            (exp_real && (base_pos || exp_pm1)) ||
            ask(b, "polar") == Tri_True) {
            ExprPtr a = log::make(b);
            if (a->is_Log()) {
                bool sub_changed = false;
                a = expand_log_node(a, opts, sub_changed);
            }
            const ExprPtr result = mul(ex, a);
            if (!eq(result, e)) changed = true;
            return result;
        }
    }

    ExprPtr result = log::make(arg);
    if (!eq(result, e)) changed = true;
    return result;
}

// ---------------------------------------------------------------------------
// Pow / Exp handlers
// ---------------------------------------------------------------------------

ExprPtr expand_multinomial_node(const ExprPtr& e, const ExpandOptions& opts,
                                bool& changed) {
    changed = false;
    if (!e->is_Pow()) return e;
    const ExprPtr& base = e->args()[0];
    const ExprPtr& exp = e->args()[1];
    ExprPtr result = e;

    if (is_rat_like(exp) && base->is_Add()) {
        const RatData& ed = detail::rat_data(exp);
        if (ed.p > 0) {
            if (!exp->is_Integer()) {
                const cpp_int nbig = ed.p / ed.q;
                if (nbig == 0) return result;
                const ExprPtr radical = symcpp::pow(
                    base, add(exp, detail::make_int(-nbig)));
                ExprPtr expanded_base_n =
                    symcpp::pow(base, detail::make_int(nbig));
                if (expanded_base_n->is_Pow()) {
                    bool sub_changed = false;
                    expanded_base_n = expand_multinomial_node(
                        expanded_base_n, opts, sub_changed);
                }
                std::vector<ExprPtr> terms;
                if (expanded_base_n->is_Add()) {
                    terms = expanded_base_n->args();
                } else {
                    terms.push_back(expanded_base_n);
                }
                std::vector<ExprPtr> out;
                out.reserve(terms.size());
                for (const ExprPtr& term : terms) {
                    out.push_back(mul(term, radical));
                }
                result = Add::make(out);
                if (!eq(result, e)) changed = true;
                return result;
            }
            const cpp_int nbig = ed.p;
            if (nbig > cpp_int(10000)) {
                throw BaseCoreError(
                    "expand: exponent is too large in this slice");
            }
            const long long n = nbig.convert_to<long long>();
            if (tri_true(base, "commutative")) {
                ExprPtr pa;
                ExprPtr pb;
                if (pure_complex(base, pa, pb, true) &&
                    is_rat_like(pa) && is_rat_like(pb)) {
                    result = multinomial_expand_pure_rational(pa, pb, n);
                } else {
                    result = multinomial_expand_generic(base, n);
                }
                if (!eq(result, e)) changed = true;
                return result;
            }
            std::vector<ExprPtr> out;
            if (n == 2) {
                for (const ExprPtr& f : base->args()) {
                    for (const ExprPtr& g : base->args()) {
                        out.push_back(mul(f, g));
                    }
                }
            } else {
                bool sub_changed = false;
                ExprPtr multi = expand_multinomial_node(
                    symcpp::pow(base, detail::make_int(n - 1)), opts,
                    sub_changed);
                if (multi->is_Add()) {
                    for (const ExprPtr& f : base->args()) {
                        for (const ExprPtr& g : multi->args()) {
                            out.push_back(mul(f, g));
                        }
                    }
                } else {
                    for (const ExprPtr& f : base->args()) {
                        out.push_back(mul(f, multi));
                    }
                }
            }
            result = Add::make(out);
            if (!eq(result, e)) changed = true;
            return result;
        }
        if (ed.p < 0 && detail::abs_int(ed.p) > ed.q) {
            bool sub_changed = false;
            const ExprPtr positive =
                expand_multinomial_node(symcpp::pow(base, negate_expr(exp)),
                                        opts, sub_changed);
            result = div(one(), positive);
            if (!eq(result, e)) changed = true;
            return result;
        }
    } else if (exp->is_Add() && base->is_Number() &&
               (opts.force || ask(base, "zero") == Tri_False ||
                all_nonneg_or_nonppos(exp))) {
        std::vector<ExprPtr> coeff;
        std::vector<ExprPtr> tail;
        for (const ExprPtr& term : exp->args()) {
            if (term->is_Number()) {
                coeff.push_back(symcpp::pow(base, term));
            } else {
                tail.push_back(term);
            }
        }
        if (!tail.empty()) {
            coeff.push_back(symcpp::pow(base, Add::make(tail)));
            result = mul(coeff);
            if (!eq(result, e)) changed = true;
            return result;
        }
    }
    return result;
}

ExprPtr expand_pow_power_exp(const ExprPtr& e, const ExpandOptions& opts,
                             bool& changed) {
    changed = false;
    if (!e->is_Pow()) return e;
    const ExprPtr& base = e->args()[0];
    const ExprPtr& exp = e->args()[1];
    if (eq(base, exp1())) {
        // Sum/Product nodes are outside this slice.
        return e;
    }
    if (exp->is_Add() &&
        (opts.force || ask(base, "zero") == Tri_False ||
         all_nonneg_or_nonppos(exp))) {
        if (tri_true(exp, "commutative")) {
            std::vector<ExprPtr> factors;
            factors.reserve(exp->args().size());
            for (const ExprPtr& x : exp->args()) {
                factors.push_back(symcpp::pow(base, x));
            }
            const ExprPtr result = mul(factors);
            if (!eq(result, e)) changed = true;
            return result;
        }
        if (tri_true(base, "commutative")) {
            std::vector<ExprPtr> c;
            std::vector<ExprPtr> nc;
            for (const ExprPtr& x : exp->args()) {
                if (tri_true(x, "commutative")) {
                    c.push_back(x);
                } else {
                    nc.push_back(x);
                }
            }
            if (!c.empty()) {
                std::vector<ExprPtr> factors;
                for (const ExprPtr& x : c) {
                    factors.push_back(symcpp::pow(base, x));
                }
                factors.push_back(
                    symcpp::pow(base, Add::make(nc)));
                const ExprPtr result = mul(factors);
                if (!eq(result, e)) changed = true;
                return result;
            }
        }
    }
    return e;
}

ExprPtr expand_exp_power_exp(const ExprPtr& e, bool& changed) {
    changed = false;
    if (!e->is_Exp()) return e;
    const ExprPtr& arg = e->args()[0];
    if (arg->is_Add() && tri_true(arg, "commutative")) {
        std::vector<ExprPtr> factors;
        factors.reserve(arg->args().size());
        for (const ExprPtr& x : arg->args()) {
            factors.push_back(exp::make(x));
        }
        const ExprPtr result = mul(factors);
        if (!eq(result, e)) changed = true;
        return result;
    }
    const ExprPtr result = exp::make(arg);
    if (!eq(result, e)) changed = true;
    return result;
}

ExprPtr expand_power_base_node(const ExprPtr& e, const ExpandOptions& opts,
                               bool& changed) {
    changed = false;
    if (!e->is_Pow()) return e;
    const ExprPtr& b = e->args()[0];
    const ExprPtr& ex = e->args()[1];
    if (!b->is_Mul()) return e;

    std::vector<ExprPtr> cargs;
    std::vector<ExprPtr> nc;
    for (const ExprPtr& a : b->args()) {
        if (tri_true(a, "commutative")) {
            cargs.push_back(a);
        } else {
            nc.push_back(a);
        }
    }

    // Non-commutative base path from Pow._eval_expand_power_base.
    if (!nc.empty()) {
        std::vector<ExprPtr> nc2;
        nc2.reserve(nc.size());
        for (const ExprPtr& i : nc) {
            ExprPtr ni = i;
            if (i->is_Pow()) {
                bool sub = false;
                ni = expand_power_base_node(i, opts, sub);
            }
            nc2.push_back(ni);
        }
        if (ex->is_Integer()) {
            const cpp_int en = detail::rat_data(ex).p;
            std::vector<ExprPtr> factors;
            if (en > 0) {
                if (en > cpp_int(10000)) {
                    throw BaseCoreError(
                        "expand: exponent is too large in this slice");
                }
                for (cpp_int rep = 0; rep < en; ++rep) {
                    factors.insert(factors.end(), nc2.begin(), nc2.end());
                }
            } else {
                if (-en > cpp_int(10000)) {
                    throw BaseCoreError(
                        "expand: exponent is too large in this slice");
                }
                for (cpp_int rep = 0; rep < -en; ++rep) {
                    for (std::vector<ExprPtr>::reverse_iterator it =
                             nc2.rbegin();
                         it != nc2.rend(); ++it) {
                        factors.push_back(symcpp::pow(*it, negative_one()));
                    }
                }
            }
            ExprPtr rv = mul(factors);
            if (!cargs.empty()) {
                rv = mul(rv, symcpp::pow(mul(cargs), ex));
            }
            if (!eq(rv, e)) changed = true;
            return rv;
        }
        if (cargs.empty()) {
            const ExprPtr result =
                Pow::from_canonical_args(mul(nc2), ex);
            if (!eq(result, e)) changed = true;
            return result;
        }
        nc2.clear();
        nc2.push_back(mul(nc2));
    }

    std::vector<ExprPtr> other;
    std::vector<ExprPtr> maybe_real;
    for (const ExprPtr& x : cargs) {
        if (ask(x, "extended_real") == Tri_False &&
            ask(x, "polar") != Tri_True) {
            other.push_back(x);
        } else {
            maybe_real.push_back(x);
        }
    }

    std::vector<ExprPtr> nonneg;
    std::vector<ExprPtr> neg;
    std::vector<ExprPtr> imag;
    for (const ExprPtr& x : maybe_real) {
        if (x->is_ImaginaryUnit()) {
            imag.push_back(x);
            continue;
        }
        const Tri polar = ask(x, "polar");
        Tri bucket = Tri_Unknown;
        if (polar == Tri_True) {
            bucket = Tri_True;
        } else if (polar == Tri_Unknown) {
            bucket = ask(x, "extended_nonnegative");
        }
        if (bucket == Tri_True) {
            nonneg.push_back(x);
        } else if (bucket == Tri_False) {
            neg.push_back(x);
        } else {
            other.push_back(x);
        }
    }
    const std::size_t ni = imag.size() % 4;
    if (ni == 1) {
        other.push_back(imaginary_unit());
    } else if (ni == 2) {
        if (!neg.empty()) {
            const ExprPtr nonn = negate_expr(neg.back());
            neg.pop_back();
            if (!is_one_expr(nonn)) nonneg.push_back(nonn);
        } else {
            neg.push_back(negative_one());
        }
    } else if (ni == 3) {
        if (!neg.empty()) {
            const ExprPtr nonn = negate_expr(neg.back());
            neg.pop_back();
            if (!is_one_expr(nonn)) nonneg.push_back(nonn);
        } else {
            neg.push_back(negative_one());
        }
        other.push_back(imaginary_unit());
    }

    const bool eval_form = opts.force || tri_true(ex, "integer");
    if (eval_form) {
        cargs = nonneg;
        cargs.insert(cargs.end(), neg.begin(), neg.end());
        cargs.insert(cargs.end(), other.begin(), other.end());
        other = nc;
    } else {
        if (neg.size() > 1) {
            ExprPtr o = one();
            if (other.empty() && neg[0]->is_Number()) {
                o = mul(o, neg[0]);
                neg.erase(neg.begin());
            }
            if ((neg.size() % 2) != 0) o = negate_expr(o);
            for (const ExprPtr& n : neg) {
                nonneg.push_back(negate_expr(n));
            }
            if (!is_one_expr(o)) other.push_back(o);
        } else if (!neg.empty() && !other.empty()) {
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
        cargs.insert(cargs.end(), nc.begin(), nc.end());
    }

    ExprPtr rv = one();
    if (!cargs.empty()) {
        if (ex->is_Rational()) {
            std::vector<ExprPtr> npow;
            std::vector<ExprPtr> rest;
            for (const ExprPtr& x : cargs) {
                if (x->is_Pow() && is_rat_like(x->args()[1]) &&
                    expr_is_number(*x->args()[0])) {
                    npow.push_back(x);
                } else {
                    rest.push_back(x);
                }
            }
            if (!npow.empty()) {
                std::vector<ExprPtr> raised;
                for (const ExprPtr& b0 : npow) {
                    raised.push_back(symcpp::pow(b0, ex));
                }
                rv = mul(rv, mul(raised));
            }
            if (!rest.empty()) {
                std::vector<ExprPtr> raw;
                for (const ExprPtr& b0 : rest) {
                    raw.push_back(Pow::from_canonical_args(b0, ex));
                }
                rv = mul(rv, mul(raw));
            }
        } else {
            std::vector<ExprPtr> raw;
            for (const ExprPtr& b0 : cargs) {
                raw.push_back(Pow::from_canonical_args(b0, ex));
            }
            rv = mul(rv, mul(raw));
        }
    }
    if (!other.empty()) {
        rv = mul(rv, Pow::from_canonical_args(mul(other), ex));
    }
    if (!eq(rv, e)) changed = true;
    return rv;
}

// ---------------------------------------------------------------------------
// Mul handler and hint walking
// ---------------------------------------------------------------------------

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

ExprPtr expand_mul_node(const ExprPtr& self, const ExpandOptions& opts,
                        bool& changed) {
    changed = false;
    // Mul._eval_expand_mul: `deep = hints.get("deep", False)` is always false
    // when called through Expr.expand, which keeps "deep" out of hints.
    const std::pair<ExprPtr, ExprPtr> frac = fraction(self, opts.exact);
    ExprPtr n = frac.first;
    ExprPtr d = frac.second;
    if (d->is_Mul()) {
        if (n->is_Mul()) {
            bool sub = false;
            n = expand_mul_node(n, opts, sub);
        }
        bool sub = false;
        d = expand_mul_node(d, opts, sub);
    }
    const ExprPtr expr = div(n, d);
    if (!expr->is_Mul()) {
        if (!eq(expr, self)) changed = true;
        return expr;
    }
    std::vector<ExprPtr> plain;
    std::vector<ExprPtr> sums;
    bool rewrite = false;
    for (const ExprPtr& factor : expr->args()) {
        if (factor->is_Add()) {
            sums.push_back(factor);
            rewrite = true;
        } else if (tri_true(factor, "commutative")) {
            plain.push_back(factor);
        } else {
            // Non-commutative factors are wrapped as Basic(factor) upstream;
            // no non-commutative nodes exist in this slice.
            sums.push_back(factor);
        }
    }
    if (!rewrite) {
        if (!eq(expr, self)) changed = true;
        return expr;
    }
    const ExprPtr plain_e = mul(plain);
    if (!sums.empty()) {
        const std::vector<ExprPtr> terms = expand_sums(sums);
        std::vector<ExprPtr> args;
        args.reserve(terms.size());
        for (const ExprPtr& term : terms) {
            args.push_back(mul(plain_e, term));
        }
        const ExprPtr result = Add::make(args);
        if (!eq(result, self)) changed = true;
        return result;
    }
    if (!eq(plain_e, self)) changed = true;
    return plain_e;
}

ExprPtr expand_binomial_func(const ExprPtr& e, bool& changed) {
    changed = false;
    if (!e->is_Binomial()) return e;
    const ExprPtr& n = e->args()[0];
    const ExprPtr& k0 = e->args()[1];
    ExprPtr result;
    if (n->is_Number()) {
        result = binomial::make(n, k0);
        if (!result) return e;
    } else {
        ExprPtr k = k0;
        if (sub(n, k)->is_Integer()) {
            k = sub(n, k);
        }
        if (k->is_Integer()) {
            const cpp_int kv = detail::rat_data(k).p;
            if (kv == 0) {
                result = one();
            } else if (kv < 0) {
                result = zero();
            } else {
                if (kv > cpp_int(10000)) {
                    throw BaseCoreError(
                        "expand_func: binomial order is too large in this slice");
                }
                ExprPtr prod = one();
                for (cpp_int i = 1; i <= kv; ++i) {
                    prod = mul(prod, add(sub(n, k), detail::make_int(i)));
                }
                result = div(prod, factorial::make(k));
            }
        } else {
            result = binomial::make(n, k0);
            if (!result) return e;
        }
    }
    if (!eq(result, e)) changed = true;
    return result;
}

ExprPtr rebuild_with_args(const ExprPtr& expr,
                          const std::vector<ExprPtr>& args) {
    switch (expr->kind()) {
        case NodeKind_Add:
            return Add::make(args);
        case NodeKind_Mul:
            return Mul::make(args);
        case NodeKind_Pow:
            return symcpp::pow(args[0], args[1]);
        case NodeKind_Exp:
            return exp::make(args[0]);
        case NodeKind_Log:
            return log::make(args[0]);
        case NodeKind_Factorial:
            return factorial::make(args[0]);
        case NodeKind_Subfactorial:
            return subfactorial::make(args[0]);
        case NodeKind_Factorial2:
            return factorial2::make(args[0]);
        case NodeKind_RisingFactorial:
            return RisingFactorial::make(args[0], args[1]);
        case NodeKind_FallingFactorial:
            return FallingFactorial::make(args[0], args[1]);
        case NodeKind_Binomial: {
            ExprPtr r = binomial::make(args[0], args[1]);
            return r ? r : expr;
        }
        case NodeKind_And:
            return And::make(args);
        case NodeKind_Or:
            return Or::make(args);
        case NodeKind_Not:
            return Not::make(args[0]);
        case NodeKind_Xor:
            return Xor::make(args);
        case NodeKind_Implies:
            return Implies::make(args[0], args[1]);
        case NodeKind_Equivalent:
            return Equivalent::make(args);
        case NodeKind_ITE:
            return ITE::make(args[0], args[1], args[2]);
        default:
            return expr;
    }
}

enum ExpandHint {
    kHintFunc,
    kHintLog,
    kHintMultinomial,
    kHintPowerBase,
    kHintPowerExp,
    kHintMul
};

ExprPtr apply_hint(const ExprPtr& e, ExpandHint hint,
                   const ExpandOptions& opts, bool& changed) {
    changed = false;
    switch (hint) {
        case kHintFunc:
            if (!e->is_Binomial()) return e;
            return expand_binomial_func(e, changed);
        case kHintLog:
            if (!e->is_Log()) return e;
            return expand_log_node(e, opts, changed);
        case kHintMultinomial:
            if (!e->is_Pow()) return e;
            return expand_multinomial_node(e, opts, changed);
        case kHintPowerBase:
            if (!e->is_Pow()) return e;
            return expand_power_base_node(e, opts, changed);
        case kHintPowerExp:
            if (e->is_Exp()) return expand_exp_power_exp(e, changed);
            if (!e->is_Pow()) return e;
            return expand_pow_power_exp(e, opts, changed);
        case kHintMul:
            if (!e->is_Mul()) return e;
            return expand_mul_node(e, opts, changed);
    }
    return e;
}

std::pair<ExprPtr, bool> expand_hint_walk(const ExprPtr& e,
                                          ExpandHint hint,
                                          const ExpandOptions& opts,
                                          bool recurse) {
    bool hit = false;
    ExprPtr expr = e;
    if (recurse && !expr->is_Atom() && !expr->args().empty()) {
        std::vector<ExprPtr> sargs;
        sargs.reserve(expr->args().size());
        for (const ExprPtr& arg : expr->args()) {
            // Upstream's recursive call omits deep=deep, so nested calls use
            // the default deep=True.
            const std::pair<ExprPtr, bool> r =
                expand_hint_walk(arg, hint, opts, true);
            hit = hit || r.second;
            sargs.push_back(r.first);
        }
        if (hit) {
            expr = rebuild_with_args(expr, sargs);
        }
    }
    bool changed = false;
    const ExprPtr newexpr = apply_hint(expr, hint, opts, changed);
    if (changed || !eq(newexpr, expr)) {
        return std::make_pair(newexpr, true);
    }
    return std::make_pair(expr, hit);
}

cpp_int floor_div(const cpp_int& a, const cpp_int& b) {
    cpp_int q = a / b;
    cpp_int r = a % b;
    if (r != 0 && r < 0) q -= 1;
    return q;
}

ExprPtr apply_modulus(const ExprPtr& expr, long long modulus) {
    if (modulus <= 0) {
        throw BaseCoreError("modulus must be a positive integer, got " +
                            std::to_string(modulus));
    }
    const cpp_int m = modulus;
    std::vector<ExprPtr> input_terms;
    if (expr->is_Add()) {
        input_terms = expr->args();
    } else {
        input_terms.push_back(expr);
    }
    std::vector<ExprPtr> out;
    for (const ExprPtr& term : input_terms) {
        ExprPtr coeff;
        ExprPtr tail;
        if (term->is_Number()) {
            // term.as_coeff_Mul(rational=True) returns (term, 1) for a
            // standalone number, so the constant term is reduced as well.
            coeff = term;
            tail = one();
        } else if (term->is_Mul() && !term->args().empty() &&
                   term->args()[0]->is_Rational()) {
            coeff = term->args()[0];
            if (term->args().size() == 2) {
                tail = term->args()[1];
            } else {
                std::vector<ExprPtr> rest(term->args().begin() + 1,
                                          term->args().end());
                tail = Mul::from_canonical_args(rest);
            }
        } else {
            coeff = one();
            tail = term;
        }
        ExprPtr newcoeff = coeff;
        if (coeff->is_Rational()) {
            const RatData& rd = detail::rat_data(coeff);
            const cpp_int n = floor_div(rd.p, m * rd.q);
            const cpp_int newp = rd.p - n * m * rd.q;
            newcoeff = detail::make_rat(newp, rd.q);
        } else if (coeff->is_Float()) {
            throw BaseCoreError(
                "expand: modulus with Float coefficients is not supported "
                "in this slice");
        }
        if (!is_zero_expr(newcoeff)) {
            out.push_back(mul(newcoeff, tail));
        }
    }
    return Add::make(out);
}

ExprPtr expand_impl(const ExprPtr& expr, const ExpandOptions& opts) {
    if (opts.has_modulus && opts.modulus <= 0) {
        throw BaseCoreError("modulus must be a positive integer, got " +
                            std::to_string(opts.modulus));
    }
    if (opts.frac) {
        const std::pair<ExprPtr, ExprPtr> nd = fraction(expr, opts.exact);
        ExpandOptions child = opts;
        child.frac = false;
        child.numer = false;
        child.denom = false;
        return div(expand_impl(nd.first, child), expand_impl(nd.second, child));
    }
    if (opts.denom) {
        const std::pair<ExprPtr, ExprPtr> nd = fraction(expr, opts.exact);
        ExpandOptions child = opts;
        child.frac = false;
        child.numer = false;
        child.denom = false;
        return div(nd.first, expand_impl(nd.second, child));
    }
    if (opts.numer) {
        const std::pair<ExprPtr, ExprPtr> nd = fraction(expr, opts.exact);
        ExpandOptions child = opts;
        child.frac = false;
        child.numer = false;
        child.denom = false;
        return div(expand_impl(nd.first, child), nd.second);
    }

    ExprPtr out = expr;
    // Hints order follows sorted(hints.keys(), key=...): basic (no ported
    // handlers), func, log, multinomial, power_base, power_exp, then mul.
    if (opts.func) {
        out = expand_hint_walk(out, kHintFunc, opts, opts.deep).first;
    }
    if (opts.log) {
        out = expand_hint_walk(out, kHintLog, opts, opts.deep).first;
    }
    if (opts.multinomial) {
        out = expand_hint_walk(out, kHintMultinomial, opts, opts.deep).first;
    }
    if (opts.power_base) {
        out = expand_hint_walk(out, kHintPowerBase, opts, opts.deep).first;
    }
    if (opts.power_exp) {
        out = expand_hint_walk(out, kHintPowerExp, opts, opts.deep).first;
    }
    if (opts.mul) {
        out = expand_hint_walk(out, kHintMul, opts, opts.deep).first;
    }
    while (true) {
        const ExprPtr was = out;
        if (opts.multinomial) {
            out = expand_hint_walk(out, kHintMultinomial, opts, opts.deep).first;
        }
        if (opts.mul) {
            out = expand_hint_walk(out, kHintMul, opts, opts.deep).first;
        }
        if (opts.log) {
            out = expand_hint_walk(out, kHintLog, opts, opts.deep).first;
        }
        if (eq(out, was)) break;
    }
    if (opts.has_modulus) {
        out = apply_modulus(out, opts.modulus);
    }
    return out;
}

ExpandOptions only_option(bool deep) {
    ExpandOptions o;
    o.deep = deep;
    o.power_base = false;
    o.power_exp = false;
    o.mul = false;
    o.log = false;
    o.multinomial = false;
    o.basic = false;
    return o;
}

struct ExpandKey {
    ExprPtr expr;
    ExpandOptions options;
};

bool same_expand_options(const ExpandOptions& a, const ExpandOptions& b) {
    return a.deep == b.deep && a.power_base == b.power_base &&
           a.power_exp == b.power_exp && a.mul == b.mul && a.log == b.log &&
           a.multinomial == b.multinomial && a.basic == b.basic &&
           a.func == b.func && a.force == b.force && a.factor == b.factor &&
           a.exact == b.exact && a.frac == b.frac && a.numer == b.numer &&
           a.denom == b.denom && a.has_modulus == b.has_modulus &&
           a.modulus == b.modulus;
}

struct ExpandKeyHash {
    std::size_t operator()(const ExpandKey& key) const {
        std::size_t seed =
            std::hash<const void*>()(key.expr.get());
        const ExpandOptions& o = key.options;
        unsigned long long bits = 0;
        bits |= static_cast<unsigned long long>(o.deep ? 1 : 0) << 0;
        bits |= static_cast<unsigned long long>(o.power_base ? 1 : 0) << 1;
        bits |= static_cast<unsigned long long>(o.power_exp ? 1 : 0) << 2;
        bits |= static_cast<unsigned long long>(o.mul ? 1 : 0) << 3;
        bits |= static_cast<unsigned long long>(o.log ? 1 : 0) << 4;
        bits |= static_cast<unsigned long long>(o.multinomial ? 1 : 0) << 5;
        bits |= static_cast<unsigned long long>(o.basic ? 1 : 0) << 6;
        bits |= static_cast<unsigned long long>(o.func ? 1 : 0) << 7;
        bits |= static_cast<unsigned long long>(o.force ? 1 : 0) << 8;
        bits |= static_cast<unsigned long long>(o.factor ? 1 : 0) << 9;
        bits |= static_cast<unsigned long long>(o.exact ? 1 : 0) << 10;
        bits |= static_cast<unsigned long long>(o.frac ? 1 : 0) << 11;
        bits |= static_cast<unsigned long long>(o.numer ? 1 : 0) << 12;
        bits |= static_cast<unsigned long long>(o.denom ? 1 : 0) << 13;
        bits |= static_cast<unsigned long long>(o.has_modulus ? 1 : 0) << 14;
        seed = hash_combine(seed, static_cast<std::size_t>(bits));
        seed = hash_combine(seed, static_cast<std::size_t>(o.modulus));
        return seed;
    }
};

struct ExpandKeyEq {
    bool operator()(const ExpandKey& a, const ExpandKey& b) const {
        return a.expr.get() == b.expr.get() &&
               same_expand_options(a.options, b.options);
    }
};

typedef detail::MemoCache<ExpandKey, ExprPtr, ExpandKeyHash, ExpandKeyEq> ExpandCache;

ExpandCache& expand_cache() {
    static ExpandCache* cache = new ExpandCache("expand");
    return *cache;
}

}  // namespace

ExprPtr expand(const ExprPtr& expr, const ExpandOptions& options) {
    if (!expr) {
        throw BaseCoreError("expand: null expression");
    }
    ExpandKey key{expr, options};
    return detail::cached_expr(expand_cache(), key,
                               [&expr, &options]() {
                                   return expand_impl(expr, options);
                               });
}

ExprPtr expand(const ExprPtr& expr) {
    return expand(expr, ExpandOptions());
}

ExprPtr expand_mul(const ExprPtr& expr, bool deep) {
    ExpandOptions o = only_option(deep);
    o.mul = true;
    return expand(expr, o);
}

ExprPtr expand_multinomial(const ExprPtr& expr, bool deep) {
    ExpandOptions o = only_option(deep);
    o.multinomial = true;
    return expand(expr, o);
}

ExprPtr expand_log(const ExprPtr& expr, bool deep, bool force, bool factor) {
    ExpandOptions o = only_option(deep);
    o.log = true;
    o.force = force;
    o.factor = factor;
    return expand(expr, o);
}

ExprPtr expand_power_base(const ExprPtr& expr, bool deep, bool force) {
    ExpandOptions o = only_option(deep);
    o.power_base = true;
    o.force = force;
    return expand(expr, o);
}

ExprPtr expand_power_exp(const ExprPtr& expr, bool deep) {
    ExpandOptions o = only_option(deep);
    o.power_exp = true;
    return expand(expr, o);
}

ExprPtr expand_func(const ExprPtr& expr, bool deep) {
    ExpandOptions o = only_option(deep);
    o.func = true;
    return expand(expr, o);
}

}  // namespace symcpp