// SymC++ simplify/powsimp.cpp
// Port of sympy/simplify/powsimp.py::powsimp and powdenest
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice boundaries (recorded in docs/symcpp-mapping.md):
//  * powsimp implements the combine='exp'/'base'/'all' passes for the
//    commutative core nodes Add, Mul, Pow, exp, log and exact Rationals.
//    The upstream Mul-base radical reassembly loop (powsimp.py lines
//    222-373) and _denest_pow() call inside the exp pass are not ported yet.
//  * powdenest implements powsimp(eq) followed by the _denest_pow transform
//    for exp-log products and nested powers; force=True implements the
//    force/posify path for the currently representable assumption-free core.
#include "symcpp/simplify/powsimp.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/expr.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

namespace {

using detail::cpp_int;

struct ExprLess {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        return a->compare(*b) < 0;
    }
};

bool fact_is(const ExprPtr& e, const char* fact) {
    return ask(e, fact) == Tri_True;
}

bool is_zero_expr(const ExprPtr& e) {
    if (e->is_Number()) return eq(e, zero());
    return eq(e, zero()) || fact_is(e, "zero");
}

bool is_one_expr(const ExprPtr& e) {
    if (e->is_Number()) return eq(e, one());
    return eq(e, one()) || fact_is(e, "one");
}

bool is_rational_expr(const ExprPtr& e) {
    return e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational;
}

bool is_integer_expr(const ExprPtr& e) {
    return e->kind() == NodeKind_Integer;
}

bool base_is_positive(const ExprPtr& e) {
    if (eq(e, exp1()) || eq(e, pi())) return true;
    return fact_is(e, "positive");
}

bool base_is_negative(const ExprPtr& e) {
    return fact_is(e, "negative");
}

bool base_is_nonnegative(const ExprPtr& e) {
    if (base_is_positive(e)) return true;
    return fact_is(e, "nonnegative");
}

bool base_is_polar(const ExprPtr& e) {
    return fact_is(e, "polar");
}

// -expr with Add distribution, matching Expr.__neg__.
ExprPtr negate_expr(const ExprPtr& e) {
    if (e->is_Add()) {
        std::vector<ExprPtr> terms;
        terms.reserve(e->args().size());
        for (const ExprPtr& term : e->args()) {
            terms.push_back(negate_expr(term));
        }
        return Add::make(terms);
    }
    return mul(negative_one(), e);
}

std::pair<ExprPtr, ExprPtr> as_base_exp(const ExprPtr& e) {
    if (e->is_Pow()) {
        return std::make_pair(e->args()[0], e->args()[1]);
    }
    if (e->kind() == NodeKind_Exp) {
        return std::make_pair(exp1(), e->args()[0]);
    }
    return std::make_pair(e, one());
}

// Expr.as_coeff_Mul(rational=True): split a Rational leading coefficient
// from a Mul exponent.  Non-rational exponents return (1, e).
std::pair<ExprPtr, ExprPtr> as_coeff_mul_rational(const ExprPtr& e) {
    if (is_rational_expr(e)) {
        return std::make_pair(e, one());
    }
    if (e->is_Mul()) {
        const std::vector<ExprPtr>& args = e->args();
        if (!args.empty() && is_rational_expr(args[0])) {
            ExprPtr coeff = args[0];
            if (args.size() == 1) {
                return std::make_pair(coeff, one());
            }
            std::vector<ExprPtr> rest(args.begin() + 1, args.end());
            return std::make_pair(coeff, Mul::make(rest));
        }
    }
    return std::make_pair(one(), e);
}

std::vector<ExprPtr> mul_args(const ExprPtr& e) {
    if (e->is_Mul()) return e->args();
    return std::vector<ExprPtr>{e};
}

// multiplicity(abs(b), abs(coeff)) for a positive integer base b and an
// exact rational coeff: how many whole factors of b divide coeff.
int multiplicity_int_base(const ExprPtr& base, const ExprPtr& coeff) {
    cpp_int bp, bq, cp, cq;
    detail::rat_parts(base, bp, bq);
    detail::rat_parts(coeff, cp, cq);
    if (bp < 0) bp = -bp;
    if (cp < 0) cp = -cp;
    if (bp <= 1) return 0;
    int m = 0;
    while (cp != 0 && cp % bp == 0) {
        cp /= bp;
        ++m;
    }
    while (cq % bp == 0) {
        cq /= bp;
        --m;
    }
    return m;
}

// Integer-base denesting from _denest_pow:
//   b.is_Integer, log(b) = c*log(base) => b**e -> base**(c*e).
// For positive integers this is the maximal perfect-power decomposition.
// The decomposition is found by repeatedly extracting exact roots of prime
// order (detail::exact_nth_root, Newton iteration); a trial-division
// factorization up to sqrt(value) is quadratic in the bit length and stalls
// on large prime bases such as 9223372036854775783.
bool perfect_power_decomposition(const cpp_int& value, cpp_int& root,
                                 cpp_int& power) {
    if (value <= 1) return false;
    const cpp_int limit = std::numeric_limits<long long>::max();
    if (value > limit) return false;
    static const int kPrimeExponents[] = {2,  3,  5,  7,  11, 13, 17, 19, 23,
                                          29, 31, 37, 41, 43, 47, 53, 59, 61};
    cpp_int n = value;
    cpp_int total = 1;
    for (std::size_t i = 0;
         i < sizeof(kPrimeExponents) / sizeof(kPrimeExponents[0]); ++i) {
        const unsigned long p = static_cast<unsigned long>(kPrimeExponents[i]);
        if (p > boost::multiprecision::msb(n)) break;
        for (;;) {
            cpp_int r;
            if (!detail::exact_nth_root(n, p, r) || r < 2) break;
            n = r;
            total *= p;
        }
    }
    if (total == 1) return false;
    root = n;
    power = total;
    return true;
}

ExprPtr denest_integer_base_pow(const ExprPtr& term) {
    if (!term->is_Pow()) return term;
    const ExprPtr& b = term->args()[0];
    if (b->kind() != NodeKind_Integer) return term;
    cpp_int p, q;
    detail::rat_parts(b, p, q);
    if (p <= 1) return term;
    cpp_int root;
    cpp_int power;
    if (!perfect_power_decomposition(p, root, power)) return term;
    return pow(detail::make_int(root),
               mul(detail::make_int(power), term->args()[1]));
}

bool all_exponents_numbers(const std::vector<ExprPtr>& exps) {
    for (const ExprPtr& e : exps) {
        if (!e->is_Number()) return false;
    }
    return true;
}

// True when b.as_numer_denom()[0] is One (a pure denominator).
bool is_pure_denominator(const ExprPtr& b) {
    if (is_rational_expr(b)) {
        cpp_int p, q;
        detail::rat_parts(b, p, q);
        return p == 1;
    }
    if (b->is_Pow()) {
        const ExprPtr& ex = b->args()[1];
        if (is_rational_expr(ex)) {
            cpp_int p, q;
            detail::rat_parts(ex, p, q);
            return p < 0;
        }
        return base_is_negative(ex);
    }
    if (b->is_Mul()) {
        for (const ExprPtr& factor : b->args()) {
            if (!is_pure_denominator(factor)) return false;
        }
        return true;
    }
    return false;
}

// --- Rational-power Mul-base reassembly (powsimp.py lines 222-373) -------
struct BKey {
    ExprPtr base;
    cpp_int q;
};

struct BKeyLess {
    bool operator()(const BKey& a, const BKey& b) const {
        const int c = a.base->compare(*b.base);
        if (c != 0) return c < 0;
        return a.q < b.q;
    }
};

std::pair<BKey, cpp_int> bkey_of(const ExprPtr& b, const ExprPtr& e) {
    BKey key;
    if (is_integer_expr(e)) {
        cpp_int p, q;
        detail::rat_parts(e, p, q);
        key.base = b;
        key.q = cpp_int(1);
        return std::make_pair(key, p);
    }
    if (is_rational_expr(e)) {
        cpp_int p, q;
        detail::rat_parts(e, p, q);
        key.base = b;
        key.q = q;
        return std::make_pair(key, p);
    }
    std::pair<ExprPtr, ExprPtr> ct = as_coeff_mul_rational(e);
    const ExprPtr c = ct.first;
    const ExprPtr m = ct.second;
    if (!is_one_expr(c)) {
        cpp_int cp, cq;
        detail::rat_parts(c, cp, cq);
        if (is_integer_expr(m)) {
            cpp_int mv, mq;
            detail::rat_parts(m, mv, mq);
            key.base = b;
            key.q = cq;
            return std::make_pair(key, mv * cp);
        }
        if (eq(b, exp1()) && cq != 1 && m->is_Add() &&
            ask(m, "real") != Tri_True) {
            key.base = pow(b, e);
            key.q = cpp_int(1);
            return std::make_pair(key, cpp_int(1));
        }
        key.base = pow(b, m);
        key.q = cq;
        return std::make_pair(key, cp);
    }
    key.base = pow(b, e);
    key.q = cpp_int(1);
    return std::make_pair(key, cpp_int(1));
}

std::pair<BKey, cpp_int> bkey_of(const ExprPtr& b) {
    std::pair<ExprPtr, ExprPtr> be = as_base_exp(b);
    return bkey_of(be.first, be.second);
}

std::size_t expr_node_count(const ExprPtr& e) {
    std::size_t n = 1;
    for (const ExprPtr& a : e->args()) n += expr_node_count(a);
    return n;
}

void floor_divmod(const cpp_int& a, const cpp_int& b, cpp_int& q, cpp_int& r) {
    q = a / b;
    r = a % b;
    if (r != 0 && a < 0) {
        q -= 1;
        r += b;
    }
}

// Takes the summed exponent map and returns rebuilt factors after the
// rational-power reassembly loop.
std::vector<ExprPtr> reassemble_rational_bases(
    const std::map<ExprPtr, ExprPtr, ExprLess>& sums) {
    typedef std::map<BKey, cpp_int, BKeyLess> CommonMap;
    CommonMap common_b;
    std::vector<BKey> bases;
    for (std::map<ExprPtr, ExprPtr, ExprLess>::const_iterator it = sums.begin();
         it != sums.end(); ++it) {
        if (is_zero_expr(it->second)) continue;
        std::pair<BKey, cpp_int> bk = bkey_of(it->first, it->second);
        CommonMap::iterator found = common_b.find(bk.first);
        if (found == common_b.end()) {
            common_b[bk.first] = bk.second;
        } else {
            found->second += bk.second;
        }
        if (bk.first.q != 1 && bk.first.base->is_Mul()) {
            bases.push_back(bk.first);
        }
    }

    std::sort(bases.begin(), bases.end(), BKeyLess());
    std::stable_sort(bases.begin(), bases.end(),
                     [](const BKey& a, const BKey& b) {
                         return expr_node_count(a.base) >
                                expr_node_count(b.base);
                     });

    struct DoneEntry {
        BKey key;
        cpp_int value;
    };
    std::vector<DoneEntry> done;

    for (std::size_t base_index = 0; base_index < bases.size();
         ++base_index) {
        const BKey base = bases[base_index];
        if (common_b.find(base) == common_b.end()) continue;
        ExprPtr b = base.base;
        cpp_int exponent = base.q;  // upstream: b, exponent = base
        bool last = false;
        cpp_int qlcm = 1;
        while (true) {
            const ExprPtr bstart = b;
            const cpp_int qstart = qlcm;
            std::vector<BKey> bb;
            std::vector<std::pair<cpp_int, cpp_int> > ee;
            bool failed = false;
            const std::vector<ExprPtr> factors = mul_args(b);
            for (std::size_t fi = 0; fi < factors.size(); ++fi) {
                std::pair<BKey, cpp_int> bib = bkey_of(factors[fi]);
                CommonMap::const_iterator ci = common_b.find(bib.first);
                if (ci == common_b.end() || ci->second < bib.second) {
                    failed = true;
                    break;
                }
                ee.push_back(std::make_pair(bib.second, ci->second));
                bb.push_back(bib.first);
            }
            if (!failed && !ee.empty()) {
                cpp_int min1 = ee[0].second / ee[0].first;
                bool can_update = true;
                for (std::size_t i = 1; i < ee.size(); ++i) {
                    const cpp_int rat = ee[i].second / ee[i].first;
                    if (rat < 1) {
                        can_update = false;
                        break;
                    }
                    if (rat < min1) min1 = rat;
                }
                if (can_update) {
                    for (std::size_t i = 0; i < bb.size(); ++i) {
                        const BKey& k = bb[i];
                        common_b[k] -= min1 * ee[i].first;
                        // update(k)
                        cpp_int newe;
                        cpp_int rem;
                        floor_divmod(common_b[k], k.q, newe, rem);
                        if (rem == 0) {
                            common_b.erase(k);
                            if (newe != 0) {
                                const ExprPtr expanded =
                                    pow(k.base, detail::make_int(newe));
                                const std::vector<ExprPtr> margs =
                                    mul_args(expanded);
                                for (std::size_t mi = 0; mi < margs.size();
                                     ++mi) {
                                    std::pair<BKey, cpp_int> mb =
                                        bkey_of(margs[mi]);
                                    CommonMap::iterator mit =
                                        common_b.find(mb.first);
                                    if (mit == common_b.end()) {
                                        common_b[mb.first] = mb.second;
                                    } else {
                                        mit->second += mb.second;
                                    }
                                    if (mb.first.q != 1) {
                                        bases.push_back(mb.first);
                                    }
                                }
                            }
                        }
                    }
                    common_b[base] += min1 * qstart * exponent;
                }
            }
            if (last || common_b.size() == 1) break;
            bool all_q_one = true;
            for (CommonMap::const_iterator it = common_b.begin();
                 it != common_b.end(); ++it) {
                if (it->first.q != 1) {
                    all_q_one = false;
                    break;
                }
            }
            if (all_q_one) break;
            // qlcm = lcm([ratq(bi) for bi in Mul.make_args(bstart)])
            cpp_int new_lcm = 1;
            const std::vector<ExprPtr> bstart_args = mul_args(bstart);
            for (std::size_t i = 0; i < bstart_args.size(); ++i) {
                std::pair<BKey, cpp_int> qk = bkey_of(bstart_args[i]);
                const cpp_int& qi = qk.first.q;
                const cpp_int g = detail::gcd_int(new_lcm, qi);
                new_lcm = (new_lcm / g) * qi;
            }
            qlcm = new_lcm;
            if (qlcm == 1) break;
            b = pow(bstart, detail::make_int(qlcm));
            qlcm *= qstart;
            bool all_one = true;
            const std::vector<ExprPtr> bargs = mul_args(b);
            for (std::size_t i = 0; i < bargs.size(); ++i) {
                std::pair<BKey, cpp_int> qk = bkey_of(bargs[i]);
                if (qk.first.q != 1) {
                    all_one = false;
                    break;
                }
            }
            if (all_one) last = true;
        }
        DoneEntry de;
        de.key = base;
        de.value = common_b[base];
        common_b.erase(base);
        done.push_back(de);
    }

    std::map<ExprPtr, ExprPtr, ExprLess> final_map;
    for (std::size_t i = 0; i < done.size(); ++i) {
        const ExprPtr e =
            detail::make_rat(done[i].value, done[i].key.q);
        final_map[done[i].key.base] = e;
    }
    for (CommonMap::const_iterator it = common_b.begin();
         it != common_b.end(); ++it) {
        const ExprPtr b = it->first.base;
        const cpp_int& q = it->first.q;
        ExprPtr new_b;
        if (q != 1 && (b->is_Pow() || b->kind() == NodeKind_Exp) &&
            !(b->is_Pow() && is_rational_expr(b->args()[1]))) {
            std::pair<ExprPtr, ExprPtr> be = as_base_exp(b);
            new_b = pow(be.first, div(be.second, detail::make_rat(q, 1)));
        } else {
            new_b = pow(b, detail::make_rat(1, q));
        }
        final_map[new_b] = detail::make_int(it->second);
    }
    std::vector<ExprPtr> factors;
    for (std::map<ExprPtr, ExprPtr, ExprLess>::const_iterator it =
             final_map.begin();
         it != final_map.end(); ++it) {
        if (!is_zero_expr(it->second)) {
            factors.push_back(pow(it->first, it->second));
        }
    }
    return factors;
}

ExprPtr base_pass_expr(const ExprPtr& expr, const PowsimpOptions& options);

// combine='exp'/'all' first pass over a Mul.
ExprPtr exp_pass_mul(const ExprPtr& expr, const PowsimpOptions& options) {
    typedef std::map<ExprPtr, std::vector<ExprPtr>, ExprLess> BaseExps;
    BaseExps c_powers;
    ExprPtr coeff = one();

    for (const ExprPtr& raw_term : expr->args()) {
        if (is_rational_expr(raw_term)) {
            coeff = mul(coeff, raw_term);
            continue;
        }
        ExprPtr term = raw_term;
        if (term->is_Pow()) term = denest_integer_base_pow(term);
        if (is_rational_expr(term)) {
            coeff = mul(coeff, term);
            continue;
        }
        ExprPtr b;
        ExprPtr e;
        std::pair<ExprPtr, ExprPtr> be = as_base_exp(term);
        b = be.first;
        e = be.second;
        if (options.deep) {
            PowsimpOptions sub = options;
            sub.deep = true;
            b = powsimp(b, sub);
            e = powsimp(e, sub);
        }
        // Don't let sqrt(x**a) split into x**a, 1/2.
        if (b->is_Pow() || b->kind() == NodeKind_Exp) {
            b = pow(b, e);
            e = one();
        }
        c_powers[b].push_back(e);
    }

    // Allow 2**x/4 -> 2**(x - 2), matching upstream's rational-base
    // multiplicity adjustment.
    for (BaseExps::iterator it = c_powers.begin(); it != c_powers.end(); ++it) {
        const ExprPtr b = it->first;
        std::vector<ExprPtr>& exps = it->second;
        if (is_rational_expr(b) && !is_zero_expr(b) && !eq(b, one()) &&
            !eq(b, negative_one()) && !all_exponents_numbers(exps) &&
            !is_one_expr(coeff)) {
            const int m = multiplicity_int_base(b, coeff);
            if (m != 0) {
                exps.push_back(detail::make_int(cpp_int(m)));
                coeff = mul(coeff, pow(b, detail::make_int(cpp_int(-m))));
            }
        }
    }

    if (!is_one_expr(coeff)) {
        c_powers[coeff].push_back(one());
    }

    std::map<ExprPtr, ExprPtr, ExprLess> sums;
    for (BaseExps::const_iterator it = c_powers.begin(); it != c_powers.end();
         ++it) {
        sums[it->first] = Add::make(it->second);
    }

    // Check for base and inverted-base pairs whose positivity is decided.
    std::vector<std::pair<ExprPtr, ExprPtr> > snapshot;
    for (std::map<ExprPtr, ExprPtr, ExprLess>::const_iterator it = sums.begin();
         it != sums.end(); ++it) {
        snapshot.push_back(*it);
    }
    std::set<ExprPtr, ExprLess> skip;
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        const ExprPtr b = snapshot[i].first;
        const ExprPtr e = snapshot[i].second;
        if (skip.count(b)) continue;
        if (b->is_Float() && eq(b, one())) {
            sums[b] = one();
            continue;
        }
        const ExprPtr binv = pow(b, negative_one());
        std::map<ExprPtr, ExprPtr, ExprLess>::iterator other = sums.find(binv);
        if (!eq(b, binv) && other != sums.end() &&
            (base_is_positive(b) || base_is_polar(b))) {
            if (is_pure_denominator(b)) {
                const ExprPtr other_exp = other->second;
                sums.erase(b);
                sums[binv] = sub(other_exp, e);
            } else {
                skip.insert(binv);
                const ExprPtr other_exp = sums[binv];
                sums.erase(binv);
                sums[b] = sub(e, other_exp);
            }
        }
    }

    std::vector<ExprPtr> factors = reassemble_rational_bases(sums);
    ExprPtr rebuilt = Mul::make(factors);
    if (options.combine == PowsimpCombine::Exp) {
        return rebuilt;
    }
    return base_pass_expr(rebuilt, options);
}

// combine='base' pass over a Mul or a single Pow.
ExprPtr base_pass_expr(const ExprPtr& expr, const PowsimpOptions& options) {
    std::vector<ExprPtr> terms = mul_args(expr);
    std::vector<ExprPtr> bases;
    std::vector<ExprPtr> exponents;
    bases.reserve(terms.size());
    exponents.reserve(terms.size());

    for (std::size_t i = 0; i < terms.size(); ++i) {
        std::pair<ExprPtr, ExprPtr> be = as_base_exp(terms[i]);
        ExprPtr b = be.first;
        ExprPtr e = be.second;
        std::pair<ExprPtr, ExprPtr> ct = as_coeff_mul_rational(e);
        const ExprPtr c = ct.first;
        const ExprPtr t = ct.second;
        if (!is_one_expr(c) && !is_one_expr(t)) {
            if (options.force || is_integer_expr(e) || base_is_polar(b) ||
                base_is_nonnegative(b)) {
                b = pow(b, c);
                e = t;
            }
        }
        bases.push_back(b);
        exponents.push_back(e);
    }

    // Group bases by a common exponent, preserving upstream's dict insert
    // order for the first appearance of each key.
    std::vector<ExprPtr> exp_order;
    std::map<ExprPtr, std::vector<ExprPtr>, ExprLess> c_exp;
    for (std::size_t i = 0; i < bases.size(); ++i) {
        if (c_exp.find(exponents[i]) == c_exp.end()) {
            exp_order.push_back(exponents[i]);
        }
        c_exp[exponents[i]].push_back(bases[i]);
    }

    std::map<ExprPtr, std::vector<ExprPtr>, ExprLess> c_powers;
    for (std::size_t oi = 0; oi < exp_order.size(); ++oi) {
        const ExprPtr e = exp_order[oi];
        std::vector<ExprPtr> group = c_exp[e];
        ExprPtr new_base;
        if (group.size() == 1) {
            new_base = group[0];
        } else if (is_integer_expr(e) || options.force) {
            new_base = Mul::make(group);
        } else {
            std::vector<ExprPtr> unk;
            std::vector<ExprPtr> nonneg;
            std::vector<ExprPtr> neg;
            for (std::size_t i = 0; i < group.size(); ++i) {
                const ExprPtr& bi = group[i];
                if (base_is_negative(bi)) {
                    neg.push_back(bi);
                } else if (base_is_nonnegative(bi) || base_is_polar(bi)) {
                    nonneg.push_back(bi);
                } else {
                    unk.push_back(bi);
                }
            }
            if ((unk.size() == 1 && neg.empty()) ||
                (neg.size() == 1 && unk.empty())) {
                nonneg.insert(nonneg.end(), unk.begin(), unk.end());
                nonneg.insert(nonneg.end(), neg.begin(), neg.end());
                unk.clear();
                neg.clear();
            } else if (!neg.empty()) {
                bool israt = is_rational_expr(e);
                if (israt) {
                    for (std::size_t i = 0; i < neg.size(); ++i) {
                        neg[i] = negate_expr(neg[i]);
                    }
                    unk.insert(unk.end(), neg.size(), negative_one());
                    neg.clear();
                } else {
                    unk.insert(unk.end(), neg.begin(), neg.end());
                    neg.clear();
                }
            }
            for (std::size_t i = 0; i < unk.size(); ++i) {
                c_powers[unk[i]].push_back(e);
            }
            std::vector<ExprPtr> joined;
            joined.insert(joined.end(), nonneg.begin(), nonneg.end());
            joined.insert(joined.end(), neg.begin(), neg.end());
            new_base = joined.empty() ? one() : Mul::make(joined);
        }
        c_powers[new_base].push_back(e);
    }

    std::vector<ExprPtr> factors;
    for (std::map<ExprPtr, std::vector<ExprPtr>, ExprLess>::const_iterator it =
             c_powers.begin();
         it != c_powers.end(); ++it) {
        for (std::size_t j = 0; j < it->second.size(); ++j) {
            factors.push_back(pow(it->first, it->second[j]));
        }
    }
    return Mul::make(factors);
}

// logcombine on the restricted Mul-of-log-linear forms that powdenest's
// _denest_pow feeds in: a single log or a sum of c_i*log(a_i).
bool extract_log_linear(const ExprPtr& term, ExprPtr& coeff, ExprPtr& arg) {
    if (term->kind() == NodeKind_Log) {
        coeff = one();
        arg = term->args()[0];
        return true;
    }
    if (term->is_Mul()) {
        int logs = 0;
        std::vector<ExprPtr> rest;
        ExprPtr log_arg;
        for (const ExprPtr& factor : term->args()) {
            if (factor->kind() == NodeKind_Log) {
                ++logs;
                log_arg = factor->args()[0];
            } else {
                rest.push_back(factor);
            }
        }
        if (logs == 1) {
            coeff = rest.empty() ? one() : Mul::make(rest);
            arg = log_arg;
            return true;
        }
    }
    return false;
}

ExprPtr logcombine_basic(const ExprPtr& expr) {
    if (expr->kind() == NodeKind_Log) return expr;
    std::vector<ExprPtr> terms;
    if (expr->is_Add()) {
        terms = expr->args();
    } else {
        terms.push_back(expr);
    }
    ExprPtr product = one();
    for (std::size_t i = 0; i < terms.size(); ++i) {
        ExprPtr coeff;
        ExprPtr arg;
        if (!extract_log_linear(terms[i], coeff, arg)) {
            return expr;
        }
        product = mul(product, pow(arg, coeff));
    }
    return log::make(product);
}

// Apply _denest_pow's exp-log Mul branch to an already canonical exp node.
ExprPtr denest_exp_rule(const ExprPtr& eqv) {
    if (eqv->kind() != NodeKind_Exp) return eqv;
    const ExprPtr arg = eqv->args()[0];
    if (!arg->is_Mul()) return eqv;
    std::vector<ExprPtr> logs;
    std::vector<ExprPtr> other;
    for (const ExprPtr& factor : arg->args()) {
        bool has_log = false;
        if (factor->is_Add()) {
            for (const ExprPtr& t : factor->args()) {
                if (t->kind() == NodeKind_Log) {
                    has_log = true;
                    break;
                }
            }
        } else if (factor->kind() == NodeKind_Log) {
            has_log = true;
        }
        if (has_log) {
            logs.push_back(factor);
        } else {
            other.push_back(factor);
        }
    }
    if (logs.empty()) return eqv;
    const ExprPtr logs_mul = Mul::make(logs);
    const ExprPtr combined = logcombine_basic(logs_mul);
    if (combined->kind() == NodeKind_Log) {
        const ExprPtr inner = exp::make(combined);
        const ExprPtr other_mul = Mul::make(other);
        return pow(inner, other_mul);
    }
    return eqv;
}

// Recursively rebuild Add/Mul/Pow/exp/log children and apply _denest_pow to
// Pow and exp nodes (post-order, like xreplace(Transform(...))).
ExprPtr denest_walk(const ExprPtr& expr) {
    if (expr->is_Atom()) return expr;
    if (expr->is_Add()) {
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) args.push_back(denest_walk(a));
        return Add::make(args);
    }
    if (expr->is_Mul()) {
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) args.push_back(denest_walk(a));
        return Mul::make(args);
    }
    if (expr->is_Pow()) {
        ExprPtr b = denest_walk(expr->args()[0]);
        ExprPtr e = denest_walk(expr->args()[1]);
        ExprPtr eqv = pow(b, e);
        // b._eval_power(e): core Pow construction already performs every
        // nested-power combination derivable without extra assumptions.
        if (b->is_Pow() || b->kind() == NodeKind_Exp) {
            eqv = Pow::make(b, e);
        }
        eqv = denest_integer_base_pow(eqv);
        if (eqv->kind() == NodeKind_Exp) return denest_exp_rule(eqv);
        return eqv;
    }
    if (expr->kind() == NodeKind_Exp) {
        const ExprPtr arg = denest_walk(expr->args()[0]);
        return denest_exp_rule(exp::make(arg));
    }
    if (expr->kind() == NodeKind_Log) {
        return log::make(denest_walk(expr->args()[0]));
    }
    return expr;
}

bool is_negative_literal(const ExprPtr& e) {
    return is_rational_expr(e) && detail::rat_sign(e) < 0;
}

ExprPtr force_rewrite(const ExprPtr& expr);

// Distribute (rational outer exponent) or gcd-extract (symbolic outer
// exponent) a power over a Mul base whose factors are all non-atom powers,
// matching powdenest(force=True)'s posify + _denest_pow behaviour for
// rational/integer base exponents.
ExprPtr denest_mul_base_force(const ExprPtr& b, const ExprPtr& e,
                              const ExprPtr& original) {
    if (!b->is_Mul()) return original;
    for (const ExprPtr& f : b->args()) {
        if (f->is_Atom()) return original;
    }
    // Every factor must expose an exact rational exponent so the force
    // branch can reason about it without assumption-carrying symbols.
    std::vector<ExprPtr> f_bases;
    std::vector<ExprPtr> f_exps;
    for (const ExprPtr& f : b->args()) {
        if (!f->is_Pow() || !is_rational_expr(f->args()[1])) return original;
        f_bases.push_back(f->args()[0]);
        f_exps.push_back(f->args()[1]);
    }
    if (is_rational_expr(e)) {
        std::vector<ExprPtr> factors;
        for (std::size_t i = 0; i < f_bases.size(); ++i) {
            factors.push_back(pow(f_bases[i], mul(f_exps[i], e)));
        }
        return Mul::make(factors);
    }
    // Symbolic outer exponent: extract a common positive integer gcd > 1.
    for (std::size_t i = 0; i < f_exps.size(); ++i) {
        if (!is_integer_expr(f_exps[i])) return original;
    }
    cpp_int g = 0;
    for (std::size_t i = 0; i < f_exps.size(); ++i) {
        cpp_int p, q;
        detail::rat_parts(f_exps[i], p, q);
        if (p < 0) p = -p;
        if (g == 0) {
            g = p;
        } else {
            g = detail::gcd_int(g, p);
        }
    }
    if (g <= 1) return original;
    std::vector<ExprPtr> factors;
    for (std::size_t i = 0; i < f_bases.size(); ++i) {
        cpp_int p, q;
        detail::rat_parts(f_exps[i], p, q);
        factors.push_back(pow(f_bases[i], detail::make_rat(p / g, q)));
    }
    const ExprPtr new_base = Mul::make(factors);
    return pow(new_base, mul(detail::make_int(g), e));
}

ExprPtr force_rewrite(const ExprPtr& expr) {
    if (expr->is_Atom()) return expr;
    if (expr->is_Add()) {
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) args.push_back(force_rewrite(a));
        return Add::make(args);
    }
    if (expr->is_Mul()) {
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) args.push_back(force_rewrite(a));
        return Mul::make(args);
    }
    if (expr->is_Pow()) {
        ExprPtr b = force_rewrite(expr->args()[0]);
        ExprPtr e = force_rewrite(expr->args()[1]);
        if (b->is_Pow() || b->kind() == NodeKind_Exp) {
            while (b->is_Pow()) {
                e = mul(b->args()[1], e);
                b = b->args()[0];
            }
            while (b->kind() == NodeKind_Exp) {
                e = mul(b->args()[0], e);
                b = exp1();
            }
            if (is_negative_literal(b)) {
                return Pow::make(force_rewrite(expr->args()[0]),
                                 force_rewrite(expr->args()[1]));
            }
            return pow(b, e);
        }
        ExprPtr orig = Pow::make(b, e);
        if (b->is_Mul() && !is_rational_expr(e)) {
            return denest_mul_base_force(b, e, orig);
        }
        if (b->is_Mul() && is_rational_expr(e)) {
            return denest_mul_base_force(b, e, orig);
        }
        return orig;
    }
    if (expr->kind() == NodeKind_Exp) {
        return exp::make(force_rewrite(expr->args()[0]));
    }
    if (expr->kind() == NodeKind_Log) {
        return log::make(force_rewrite(expr->args()[0]));
    }
    return expr;
}

ExprPtr denest_nonforce(const ExprPtr& expr) {
    const ExprPtr p = powsimp(expr);
    return denest_walk(p);
}

// Emulate the automatic splitting SymPy performs when every factor of a Mul
// base is known positive and the outer exponent is a non-integer Rational
// (e.g. sqrt(x*y) -> sqrt(x)*sqrt(y) after posify).  The plain-symbol core
// cannot carry assumptions, so powdenest(force=True) applies this explicitly
// after its forced powsimp pass.
ExprPtr positive_split_powers(const ExprPtr& expr) {
    if (expr->is_Atom()) return expr;
    if (expr->is_Add()) {
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) {
            args.push_back(positive_split_powers(a));
        }
        return Add::make(args);
    }
    if (expr->is_Mul()) {
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) {
            args.push_back(positive_split_powers(a));
        }
        return Mul::make(args);
    }
    if (expr->kind() == NodeKind_Exp) {
        return exp::make(positive_split_powers(expr->args()[0]));
    }
    if (expr->kind() == NodeKind_Log) {
        return log::make(positive_split_powers(expr->args()[0]));
    }
    if (expr->is_Pow()) {
        ExprPtr b = positive_split_powers(expr->args()[0]);
        ExprPtr e = positive_split_powers(expr->args()[1]);
        if (b->is_Mul() && is_rational_expr(e) && !is_integer_expr(e)) {
            bool has_negative = false;
            for (const ExprPtr& f : b->args()) {
                if (is_negative_literal(f)) {
                    has_negative = true;
                    break;
                }
            }
            if (!has_negative) {
                std::vector<ExprPtr> factors;
                for (const ExprPtr& f : b->args()) {
                    factors.push_back(pow(f, e));
                }
                return Mul::make(factors);
            }
        }
        return pow(b, e);
    }
    return expr;
}

struct PowsimpKey {
    ExprPtr expr;
    int combine;
    bool deep;
    bool force;
};

struct PowsimpKeyHash {
    std::size_t operator()(const PowsimpKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        seed = hash_combine(seed, static_cast<std::size_t>(key.combine));
        seed = hash_combine(seed, static_cast<std::size_t>(key.deep ? 1 : 0));
        return hash_combine(seed, static_cast<std::size_t>(key.force ? 1 : 0));
    }
};

struct PowsimpKeyEq {
    bool operator()(const PowsimpKey& a, const PowsimpKey& b) const {
        return a.expr.get() == b.expr.get() && a.combine == b.combine &&
               a.deep == b.deep && a.force == b.force;
    }
};

typedef detail::MemoCache<PowsimpKey, ExprPtr, PowsimpKeyHash, PowsimpKeyEq>
    PowsimpCache;

PowsimpCache& powsimp_cache() {
    static PowsimpCache* cache = new PowsimpCache("powsimp");
    return *cache;
}

struct PowdenestKey {
    ExprPtr expr;
    bool force;
};

struct PowdenestKeyHash {
    std::size_t operator()(const PowdenestKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        return hash_combine(seed, static_cast<std::size_t>(key.force ? 1 : 0));
    }
};

struct PowdenestKeyEq {
    bool operator()(const PowdenestKey& a, const PowdenestKey& b) const {
        return a.expr.get() == b.expr.get() && a.force == b.force;
    }
};

typedef detail::MemoCache<PowdenestKey, ExprPtr, PowdenestKeyHash, PowdenestKeyEq>
    PowdenestCache;

PowdenestCache& powdenest_cache() {
    static PowdenestCache* cache = new PowdenestCache("powdenest");
    return *cache;
}

}  // namespace

ExprPtr powsimp(const ExprPtr& expr) {
    return powsimp(expr, PowsimpOptions());
}

ExprPtr powsimp(const ExprPtr& expr, const PowsimpOptions& options) {
    if (!expr) throw BaseCoreError("powsimp: null expression");
    if (expr->is_Atom()) return expr;
    PowsimpKey key{expr, static_cast<int>(options.combine), options.deep, options.force};
    return detail::cached_expr(powsimp_cache(), key,
                               [&expr, &options]() -> ExprPtr {
        if (expr->is_Atom()) return expr;

        ExprPtr current = expr;
        if (options.deep || current->is_Add() || current->is_Mul()) {
            std::vector<ExprPtr> args;
            args.reserve(current->args().size());
            bool changed = false;
            for (const ExprPtr& a : current->args()) {
                ExprPtr r = powsimp(a, options);
                if (!eq(r, a)) changed = true;
                args.push_back(r);
            }
            if (current->is_Add()) {
                current = Add::make(args);
            } else if (current->is_Mul()) {
                current = Mul::make(args);
            } else if (options.deep && current->kind() == NodeKind_Exp) {
                current = exp::make(args[0]);
            } else if (options.deep && current->kind() == NodeKind_Log) {
                current = log::make(args[0]);
            } else if (options.deep && current->is_Pow()) {
                current = pow(args[0], args[1]);
            } else if (changed) {
                // Other function-like nodes are not reconstructed in this slice;
                // keep the canonical original node.
                current = expr;
            }
        }

        if (current->is_Pow()) {
            if (options.combine == PowsimpCombine::Base) {
                return base_pass_expr(current, options);
            }
            current = denest_integer_base_pow(current);
            if (options.combine == PowsimpCombine::Exp) return current;
            return base_pass_expr(current, options);
        }
        if (!current->is_Mul()) return current;

        if (options.combine == PowsimpCombine::Base) {
            return base_pass_expr(current, options);
        }
        // combine='exp' or 'all': exp pass first, then (for all) base pass.
        return exp_pass_mul(current, options);
    });
}

ExprPtr powsimp(const ExprPtr& expr, const std::string& combine, bool deep,
                bool force) {
    PowsimpOptions options;
    options.deep = deep;
    options.force = force;
    if (combine == "all") {
        options.combine = PowsimpCombine::All;
    } else if (combine == "exp") {
        options.combine = PowsimpCombine::Exp;
    } else if (combine == "base") {
        options.combine = PowsimpCombine::Base;
    } else {
        throw BaseCoreError("combine must be one of ('all', 'exp', 'base').");
    }
    return powsimp(expr, options);
}

ExprPtr powdenest(const ExprPtr& expr, bool force) {
    if (!expr) throw BaseCoreError("powdenest: null expression");
    PowdenestKey key{expr, force};
    return detail::cached_expr(powdenest_cache(), key,
                               [&expr, force]() -> ExprPtr {
        if (!force) {
            return denest_nonforce(expr);
        }
        // Upstream force path: flatten nested powers whose outer base is a
        // Pow/exp, treat symbols as positive (posify), then run the regular
        // powsimp + _denest_pow transform.  The two force_rewrite calls mimic
        // the initial flatten and the final _denest_pow pass under the positive
        // assumptions; positive_split_powers restores SymPy's positive-base
        // automatic splitting of sqrt(x*y)-style powers.
        ExprPtr rewritten = force_rewrite(expr);
        PowsimpOptions options;
        options.force = true;
        ExprPtr simplified = powsimp(rewritten, options);
        simplified = positive_split_powers(simplified);
        simplified = force_rewrite(simplified);
        return denest_walk(simplified);
    });
}

}  // namespace symcpp
