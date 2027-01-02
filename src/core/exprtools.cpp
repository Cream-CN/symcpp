// Port of gcd_terms() and its Term/decompose_power helpers from
// sympy/core/exprtools.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/core/exprtools.hpp"

#include <algorithm>
#include <climits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "core/exprtools_factors.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {
namespace {

using detail::cpp_int;

bool is_negative_float_number(const ExprPtr& e) {
    if (!e->is_Number() || !e->is_Float()) return false;
    return ask(e, "extended_negative") == Tri_True;
}

// Expr.as_coeff_mul() (lowercase): only Rational coefficients are extracted;
// a negative Float yields coefficient -1 plus the positive Float factor.
std::pair<ExprPtr, std::vector<ExprPtr> > term_as_coeff_mul(
    const ExprPtr& expr) {
    std::vector<ExprPtr> factors;
    if (expr->is_Number()) {
        if (expr->is_Rational()) return std::make_pair(expr, factors);
        if (is_negative_float_number(expr)) {
            factors.push_back(mul(negative_one(), expr));
            return std::make_pair(negative_one(), factors);
        }
        factors.push_back(expr);
        return std::make_pair(one(), factors);
    }
    if (expr->is_Mul()) {
        const std::vector<ExprPtr>& args = expr->args();
        if (!args.empty() && args[0]->is_Number()) {
            if (args[0]->is_Rational()) {
                factors.assign(args.begin() + 1, args.end());
                return std::make_pair(args[0], factors);
            }
            if (is_negative_float_number(args[0])) {
                factors.push_back(mul(negative_one(), args[0]));
                factors.insert(factors.end(), args.begin() + 1, args.end());
                return std::make_pair(negative_one(), factors);
            }
        }
        factors = args;
        return std::make_pair(one(), factors);
    }
    factors.push_back(expr);
    return std::make_pair(one(), factors);
}

// Expr.as_coeff_Mul() (uppercase): extracts any Number coefficient.
std::pair<ExprPtr, ExprPtr> term_as_coeff_Mul(const ExprPtr& expr) {
    if (expr->is_Number()) return std::make_pair(expr, one());
    if (expr->is_Mul() && !expr->args().empty() &&
        expr->args()[0]->is_Number()) {
        const std::vector<ExprPtr>& args = expr->args();
        if (args.size() == 2) return std::make_pair(args[0], args[1]);
        std::vector<ExprPtr> rest(args.begin() + 1, args.end());
        return std::make_pair(args[0], Mul::from_canonical_args(rest));
    }
    return std::make_pair(one(), expr);
}

// sympy Expr.as_coeff_Mul(rational=True) for non-Number exponent expressions.
std::pair<ExprPtr, ExprPtr> as_coeff_mul_rational(const ExprPtr& expr) {
    if (expr->is_Mul() && !expr->args().empty() &&
        expr->args()[0]->is_Rational()) {
        const std::vector<ExprPtr>& args = expr->args();
        ExprPtr rest;
        if (args.size() == 2) {
            rest = args[1];
        } else {
            std::vector<ExprPtr> tail(args.begin() + 1, args.end());
            rest = Mul::from_canonical_args(tail);
        }
        return std::make_pair(args[0], rest);
    }
    return std::make_pair(one(), expr);
}

// decompose_power(expr) -> (base, integer exponent). Keep exponents as exact
// cpp_int values like upstream's unbounded Python ints: Term's num_map/den_map
// already store ExprPtr integer exponents, so narrowing to long long silently
// truncated large exponents via convert_to or overflowed on |LLONG_MIN|=2**63.
std::pair<ExprPtr, cpp_int> decompose_power(const ExprPtr& expr) {
    std::pair<ExprPtr, ExprPtr> be = detail::factors_as_base_exp(expr);
    ExprPtr base = be.first;
    ExprPtr exp = be.second;
    if (exp->is_Number()) {
        if (exp->is_Rational()) {
            cpp_int p, q;
            detail::rat_parts(exp, p, q);
            if (!exp->is_Integer()) {
                base = pow(base, detail::make_rat(cpp_int(1), q));
            }
            return std::make_pair(base, p);
        }
        return std::make_pair(expr, cpp_int(1));
    }
    std::pair<ExprPtr, ExprPtr> cm = as_coeff_mul_rational(exp);
    ExprPtr coeff = cm.first;
    ExprPtr tail = cm.second;
    if (eq(coeff, negative_one())) {
        return std::make_pair(pow(base, tail), cpp_int(-1));
    }
    if (!eq(coeff, one())) {
        if (!coeff->is_Rational()) return std::make_pair(expr, 1);
        cpp_int p, q;
        detail::rat_parts(coeff, p, q);
        ExprPtr frac = detail::make_rat(cpp_int(1), q);
        ExprPtr new_tail = detail::factors_keep_coeff(frac, tail, true, false);
        return std::make_pair(pow(base, new_tail), p);
    }
    return std::make_pair(expr, cpp_int(1));
}

ExprPtr raw_add_terms(std::vector<ExprPtr> args) {
    if (args.empty()) return zero();
    if (args.size() == 1) return args[0];
    std::sort(args.begin(), args.end(), detail::BasicCompareLess());
    return Add::from_canonical_args(args);
}

// Add.primitive() over exact rational coefficients.
std::pair<ExprPtr, ExprPtr> add_primitive(const ExprPtr& e) {
    if (!e->is_Add()) return std::make_pair(one(), e);
    struct TermData {
        cpp_int p;
        cpp_int q;
        ExprPtr m;
    };
    std::vector<TermData> terms;
    for (const ExprPtr& a : e->args()) {
        ExprPtr coeff;
        ExprPtr m;
        if (a->is_Number()) {
            if (a->is_Rational()) {
                coeff = a;
                m = one();
            } else {
                coeff = one();
                m = a;
            }
        } else if (a->is_Mul() && !a->args().empty() &&
                   a->args()[0]->is_Number() &&
                   a->args()[0]->is_Rational()) {
            const std::vector<ExprPtr>& fa = a->args();
            coeff = fa[0];
            if (fa.size() == 2) {
                m = fa[1];
            } else {
                std::vector<ExprPtr> rest(fa.begin() + 1, fa.end());
                m = Mul::from_canonical_args(rest);
            }
        } else {
            coeff = one();
            m = a;
        }
        cpp_int p = 0, q = 1;
        detail::rat_parts(coeff, p, q);
        TermData td;
        td.p = p;
        td.q = q;
        td.m = m;
        terms.push_back(td);
    }
    cpp_int ngcd = 0;
    cpp_int dlcm = 1;
    for (const TermData& td : terms) {
        cpp_int pabs = td.p < 0 ? -td.p : td.p;
        ngcd = detail::gcd_int(ngcd, pabs);
        cpp_int g = detail::gcd_int(dlcm, td.q);
        dlcm = (dlcm / g) * td.q;
    }
    if (ngcd == 0) ngcd = 1;
    if (ngcd == 1 && dlcm == 1) return std::make_pair(one(), e);
    std::vector<ExprPtr> prim_terms;
    for (const TermData& td : terms) {
        cpp_int scale = (td.p / ngcd) * (dlcm / td.q);
        prim_terms.push_back(
            detail::factors_keep_coeff(detail::make_int(scale), td.m, true, false));
    }
    return std::make_pair(detail::make_rat(ngcd, dlcm),
                          raw_add_terms(prim_terms));
}

// Term: coeff * numer / denom, with Factors numerator/denominator.
struct Term {
    ExprPtr coeff;
    detail::Factors numer;
    detail::Factors denom;

    Term() : coeff(one()), numer(), denom() {}
    Term(const ExprPtr& c, const detail::Factors& n, const detail::Factors& d)
        : coeff(c), numer(n), denom(d) {}

    explicit Term(const ExprPtr& term) : coeff(one()), numer(), denom() {
        std::pair<ExprPtr, std::vector<ExprPtr> > cm = term_as_coeff_mul(term);
        coeff = cm.first;
        std::map<ExprPtr, ExprPtr, detail::BasicCompareLess> num_map;
        std::map<ExprPtr, ExprPtr, detail::BasicCompareLess> den_map;
        for (const ExprPtr& factor : cm.second) {
            std::pair<ExprPtr, cpp_int> de = decompose_power(factor);
            ExprPtr base = de.first;
            const cpp_int exp = de.second;
            if (base->is_Add()) {
                std::pair<ExprPtr, ExprPtr> prim = add_primitive(base);
                coeff = mul(coeff, pow(prim.first, detail::make_int(exp)));
                base = prim.second;
            }
            if (exp > 0) {
                ExprPtr ie = detail::make_int(exp);
                auto it = num_map.find(base);
                if (it == num_map.end()) {
                    num_map[base] = ie;
                } else {
                    it->second = Add::make({it->second, ie});
                }
            } else if (exp < 0) {
                ExprPtr ie = detail::make_int(-exp);
                auto it = den_map.find(base);
                if (it == den_map.end()) {
                    den_map[base] = ie;
                } else {
                    it->second = Add::make({it->second, ie});
                }
            }
        }
        numer = detail::Factors::from_map(num_map);
        denom = detail::Factors::from_map(den_map);
    }

    ExprPtr as_expr() const {
        return mul(coeff, div(numer.as_expr(), denom.as_expr()));
    }

    Term mul_term(const Term& other) const {
        ExprPtr c = mul(coeff, other.coeff);
        std::pair<detail::Factors, detail::Factors> nd =
            numer.mul(other.numer).normal(denom.mul(other.denom));
        return Term(c, nd.first, nd.second);
    }

    Term inv() const {
        return Term(div(one(), coeff), denom, numer);
    }

    Term quo(const Term& other) const { return mul_term(other.inv()); }

};

ExprPtr rational_coeff_or_throw(const ExprPtr& c) {
    if (!c->is_Rational()) {
        throw BaseCoreError("gcd_terms: numeric gcd/lcm requires rational coefficients");
    }
    return c;
}

bool has_float_coeff(const ExprPtr& a, const ExprPtr& b) {
    return (a->is_Number() && a->is_Float()) ||
           (b->is_Number() && b->is_Float());
}

ExprPtr rational_gcd(const ExprPtr& a, const ExprPtr& b) {
    if (has_float_coeff(a, b)) {
        // Number.gcd falls back to polys.gcd over RR: the gcd of numeric
        // Float expressions is the unit 1.0 Float.
        return Float::make_double(1.0);
    }
    rational_coeff_or_throw(a);
    rational_coeff_or_throw(b);
    cpp_int p1, q1, p2, q2;
    detail::rat_parts(a, p1, q1);
    detail::rat_parts(b, p2, q2);
    cpp_int g = detail::gcd_int(detail::abs_int(p1) * q2,
                                detail::abs_int(p2) * q1);
    return detail::make_rat(g, q1 * q2);
}

ExprPtr rational_lcm(const ExprPtr& a, const ExprPtr& b) {
    if (has_float_coeff(a, b)) {
        ExprPtr unit = Float::make_double(1.0);
        return div(mul(a, b), unit);
    }
    rational_coeff_or_throw(a);
    rational_coeff_or_throw(b);
    cpp_int p1, q1, p2, q2;
    detail::rat_parts(a, p1, q1);
    detail::rat_parts(b, p2, q2);
    cpp_int g = detail::gcd_int(detail::abs_int(p1) * q2,
                                detail::abs_int(p2) * q1);
    return detail::make_rat(p1 * p2, g);
}

Term term_gcd(const Term& a, const Term& b) {
    return Term(rational_gcd(a.coeff, b.coeff), a.numer.gcd(b.numer),
                a.denom.gcd(b.denom));
}

Term term_lcm(const Term& a, const Term& b) {
    return Term(rational_lcm(a.coeff, b.coeff), a.numer.lcm(b.numer),
                a.denom.lcm(b.denom));
}

struct GcdTermsResult {
    ExprPtr cont;
    ExprPtr numer;
    ExprPtr denom;
};

GcdTermsResult gcd_terms_inner(const std::vector<ExprPtr>& raw_terms,
                               bool isprimitive, bool fraction) {
    std::vector<Term> terms;
    for (const ExprPtr& t : raw_terms) {
        if (!eq(t, zero())) terms.push_back(Term(t));
    }
    if (terms.empty()) {
        return GcdTermsResult{zero(), zero(), one()};
    }
    if (terms.size() == 1) {
        return GcdTermsResult{terms[0].coeff, terms[0].numer.as_expr(),
                              terms[0].denom.as_expr()};
    }
    Term cont = terms[0];
    for (std::size_t i = 1; i < terms.size(); ++i) {
        cont = term_gcd(cont, terms[i]);
    }
    for (std::size_t i = 0; i < terms.size(); ++i) {
        terms[i] = terms[i].quo(cont);
    }
    ExprPtr cont_expr = cont.as_expr();
    ExprPtr numer_expr;
    ExprPtr denom_expr;
    if (fraction) {
        detail::Factors denom = terms[0].denom;
        for (std::size_t i = 1; i < terms.size(); ++i) {
            denom = term_lcm(Term(one(), detail::Factors(), denom),
                             Term(one(), detail::Factors(), terms[i].denom))
                        .denom;
        }
        std::vector<ExprPtr> numers;
        for (const Term& t : terms) {
            ExprPtr n = t.numer.mul(denom.quo(t.denom)).as_expr();
            numers.push_back(mul(t.coeff, n));
        }
        numer_expr = Add::make(numers);
        denom_expr = denom.as_expr();
    } else {
        std::vector<ExprPtr> numers;
        for (const Term& t : terms) numers.push_back(t.as_expr());
        numer_expr = Add::make(numers);
        denom_expr = one();
    }
    if (!isprimitive && numer_expr->is_Add()) {
        std::pair<ExprPtr, ExprPtr> prim = add_primitive(numer_expr);
        cont_expr = mul(cont_expr, prim.first);
        numer_expr = prim.second;
    }
    return GcdTermsResult{cont_expr, numer_expr, denom_expr};
}

ExprPtr rebuild_gcd_node(const ExprPtr& expr,
                         const std::vector<ExprPtr>& new_args);

bool expr_is_positive_number(const ExprPtr& e) {
    if (e->is_Number()) return detail::numval_sign_expr(e) > 0;
    return ask(e, "is_positive") == Tri_True;
}

std::pair<ExprPtr, ExprPtr> as_content_primitive_impl(
    const ExprPtr& expr, bool radical, bool clear);

std::pair<ExprPtr, ExprPtr> acp_add(const ExprPtr& expr, bool radical,
                                    bool clear) {
    std::vector<ExprPtr> transformed;
    transformed.reserve(expr->args().size());
    for (const ExprPtr& a : expr->args()) {
        std::pair<ExprPtr, ExprPtr> cp =
            as_content_primitive_impl(a, radical, clear);
        transformed.push_back(
            detail::factors_keep_coeff(cp.first, cp.second, true, false));
    }
    std::pair<ExprPtr, ExprPtr> prim_pair =
        add_primitive(Add::make(transformed));
    ExprPtr con = prim_pair.first;
    ExprPtr prim = prim_pair.second;
    if (!clear && !con->is_Integer() && prim->is_Add()) {
        cpp_int p, q;
        detail::rat_parts(con, p, q);
        ExprPtr n = detail::make_int(p);
        ExprPtr d = detail::make_int(q);
        ExprPtr pdiv = div(prim, d);
        bool has_integer_coeff = false;
        if (pdiv->is_Add()) {
            for (const ExprPtr& a : pdiv->args()) {
                std::pair<ExprPtr, ExprPtr> cm = term_as_coeff_Mul(a);
                if (cm.first->is_Integer()) {
                    has_integer_coeff = true;
                    break;
                }
            }
        }
        if (has_integer_coeff) {
            prim = pdiv;
            con = n;
        } else {
            con = div(n, d);
        }
    }
    if (radical && prim->is_Add()) {
        const std::vector<ExprPtr>& args = prim->args();
        std::vector<std::map<cpp_int, std::vector<cpp_int> > > rads;
        std::set<cpp_int> common_q;
        bool have_common = false;
        bool all_processed = true;
        bool radical_budget_ok = true;
        for (const ExprPtr& m : args) {
            std::vector<ExprPtr> factors;
            if (m->is_Mul()) {
                factors = m->args();
            } else {
                factors.push_back(m);
            }
            std::map<cpp_int, std::vector<cpp_int> > term_rads;
            for (const ExprPtr& ai : factors) {
                if (!ai->is_Pow()) continue;
                ExprPtr b = ai->args()[0];
                ExprPtr e = ai->args()[1];
                if (!e->is_Rational() || !b->is_Integer()) continue;
                cpp_int ep, eq;
                detail::rat_parts(e, ep, eq);
                if (ep < 0) continue;
                cpp_int bp, bq;
                detail::rat_parts(b, bp, bq);
                cpp_int ab = bp < 0 ? -bp : bp;
                // Upstream computes abs(b)**e.p to extract gcd roots; linear
                // multiplication by ep loops forever and materializes exabyte
                // integers for exponents like (10**23-23)/10**23. Use binary
                // pow_int under an explicit bit budget; radical extraction is
                // an optional identity-preserving refactor, so skipping it on
                // over-budget powers is mathematically exact.
                const cpp_int ab_bits =
                    ab == 0 ? cpp_int(1)
                            : cpp_int(static_cast<unsigned long long>(
                                          boost::multiprecision::msb(ab))) + 1;
                if (ep * ab_bits > cpp_int(1000000)) {
                    radical_budget_ok = false;
                    break;
                }
                cpp_int val = detail::pow_int(ab, ep);
                term_rads[eq].push_back(val);
            }
            if (!radical_budget_ok) break;
            if (term_rads.empty()) {
                all_processed = false;
                break;
            }
            std::set<cpp_int> qs;
            for (std::map<cpp_int, std::vector<cpp_int> >::const_iterator it =
                     term_rads.begin();
                 it != term_rads.end(); ++it) {
                qs.insert(it->first);
            }
            if (!have_common) {
                common_q = qs;
                have_common = true;
            } else {
                std::set<cpp_int> inter;
                for (std::set<cpp_int>::const_iterator it = common_q.begin();
                     it != common_q.end(); ++it) {
                    if (qs.count(*it)) inter.insert(*it);
                }
                common_q.swap(inter);
                if (common_q.empty()) {
                    all_processed = false;
                    break;
                }
            }
            rads.push_back(term_rads);
        }
        if (all_processed && radical_budget_ok && !common_q.empty()) {
            std::vector<std::map<cpp_int, cpp_int> > reduced;
            for (std::size_t ri = 0; ri < rads.size(); ++ri) {
                std::map<cpp_int, cpp_int> one_map;
                for (std::set<cpp_int>::const_iterator it = common_q.begin();
                     it != common_q.end(); ++it) {
                    cpp_int prod = 1;
                    unsigned long long pbits = 0;
                    const std::vector<cpp_int>& vals = rads[ri][*it];
                    for (std::size_t vi = 0; vi < vals.size(); ++vi) {
                        const cpp_int& vv = vals[vi];
                        cpp_int av = vv < 0 ? -vv : vv;
                        unsigned long long vb =
                            av == 0 ? 1ULL
                                    : static_cast<unsigned long long>(
                                          boost::multiprecision::msb(av)) + 1ULL;
                        if (pbits + vb > 4000000ULL) {
                            radical_budget_ok = false;
                            break;
                        }
                        prod *= vv;
                        pbits += vb;
                    }
                    if (!radical_budget_ok) break;
                    one_map[*it] = prod;
                }
                if (!radical_budget_ok) break;
                reduced.push_back(one_map);
            }
            if (!radical_budget_ok) return std::make_pair(con, prim);
            std::vector<ExprPtr> G;
            for (std::set<cpp_int>::const_iterator it = common_q.begin();
                 it != common_q.end(); ++it) {
                cpp_int g = 0;
                for (std::size_t ri = 0; ri < reduced.size(); ++ri) {
                    g = detail::gcd_int(g, reduced[ri][*it]);
                }
                if (g != 1) {
                    G.push_back(pow(detail::make_int(g),
                                    detail::make_rat(cpp_int(1), *it)));
                }
            }
            if (!G.empty()) {
                ExprPtr Gexpr = Mul::make(G);
                std::vector<ExprPtr> new_args;
                new_args.reserve(args.size());
                for (const ExprPtr& ai : args) {
                    new_args.push_back(div(ai, Gexpr));
                }
                prim = mul(Gexpr, Add::make(new_args));
            }
        }
    }
    return std::make_pair(con, prim);
}

ExprPtr normalize_raw_pow_exponents(const ExprPtr& e) {
    if (!e) return e;
    if (e->is_Pow() && e->args()[1]->is_Mul()) {
        const ExprPtr& exp = e->args()[1];
        ExprPtr norm_exp = Mul::make(exp->args());
        if (!eq(norm_exp, exp)) return pow(e->args()[0], norm_exp);
        return e;
    }
    if (e->is_Mul()) {
        bool changed = false;
        std::vector<ExprPtr> new_args;
        new_args.reserve(e->args().size());
        for (const ExprPtr& a : e->args()) {
            ExprPtr r = normalize_raw_pow_exponents(a);
            if (!eq(r, a)) changed = true;
            new_args.push_back(r);
        }
        if (changed) return Mul::make(new_args);
    }
    return e;
}

std::pair<ExprPtr, ExprPtr> acp_mul(const ExprPtr& expr, bool radical,
                                    bool clear) {
    ExprPtr coef = one();
    std::vector<ExprPtr> args;
    for (const ExprPtr& a : expr->args()) {
        std::pair<ExprPtr, ExprPtr> cp =
            as_content_primitive_impl(a, radical, clear);
        coef = mul(coef, cp.first);
        if (!eq(cp.second, one())) {
            args.push_back(normalize_raw_pow_exponents(cp.second));
        }
    }
    return std::make_pair(coef, Mul::make(args));
}

std::pair<ExprPtr, ExprPtr> acp_pow(const ExprPtr& expr, bool radical,
                                    bool clear) {
    ExprPtr base = expr->args()[0];
    ExprPtr exp = expr->args()[1];
    std::pair<ExprPtr, ExprPtr> bcp =
        as_content_primitive_impl(base, radical, clear);
    ExprPtr b = detail::factors_keep_coeff(bcp.first, bcp.second, true, false);
    std::pair<ExprPtr, ExprPtr> ecp =
        as_content_primitive_impl(exp, radical, clear);
    ExprPtr ce = ecp.first;
    ExprPtr pe = ecp.second;
    if (b->is_Rational()) {
        ExprPtr h = zero();
        ExprPtr t = pe;
        if (pe->is_Add()) {
            const std::vector<ExprPtr>& pa = pe->args();
            if (!pa.empty() && pa[0]->is_Number()) {
                h = pa[0];
                if (pa.size() == 2) {
                    t = pa[1];
                } else {
                    std::vector<ExprPtr> rest(pa.begin() + 1, pa.end());
                    t = Add::from_canonical_args(rest);
                }
            }
        } else if (pe->is_Number()) {
            h = pe;
            t = zero();
        }
        if (h->is_Rational() && !eq(b, zero())) {
            ExprPtr ceh = mul(ce, h);
            ExprPtr c = pow(b, ceh);
            cpp_int r = 0;
            if (!c->is_Rational()) {
                cpp_int p = 0, q = 1;
                detail::rat_parts(ceh, p, q);
                cpp_int quotient = p / q;
                cpp_int rem = p % q;
                if (rem != 0 && ((rem < 0) != (q < 0))) {
                    rem += q;
                    quotient -= 1;
                }
                r = rem;
                c = pow(b, detail::make_int(quotient));
            }
            ExprPtr inner = t;
            if (r != 0) {
                cpp_int ce_p = 1, ce_q = 1;
                detail::rat_parts(ce, ce_p, ce_q);
                cpp_int ceh_p = 1, ceh_q = 1;
                detail::rat_parts(ceh, ceh_p, ceh_q);
                ExprPtr frac = detail::make_rat(r * ce_q, ce_p * ceh_q);
                inner = add(t, frac);
            }
            ExprPtr new_exp = detail::factors_keep_coeff(ce, inner, true, false);
            return std::make_pair(c, pow(b, new_exp));
        }
    }
    ExprPtr combined_e = detail::factors_keep_coeff(ce, pe, true, false);
    if (combined_e->is_Rational() && b->is_Mul()) {
        std::pair<ExprPtr, ExprPtr> bcp2 =
            as_content_primitive_impl(b, radical, clear);
        ExprPtr h = bcp2.first;
        ExprPtr t = bcp2.second;
        ExprPtr p = pow(h, combined_e);
        std::pair<ExprPtr, ExprPtr> cm = term_as_coeff_Mul(p);
        ExprPtr c = cm.first;
        ExprPtr m = cm.second;
        std::pair<ExprPtr, ExprPtr> be = detail::factors_as_base_exp(m);
        if (eq(m, one()) || eq(be.second, combined_e)) {
            ExprPtr bt = detail::factors_keep_coeff(be.first, t, true, false);
            return std::make_pair(c, pow(bt, combined_e));
        }
    }
    return std::make_pair(one(), pow(b, combined_e));
}

std::pair<ExprPtr, ExprPtr> as_content_primitive_impl(
    const ExprPtr& expr, bool radical, bool clear) {
    if (!expr) return std::make_pair(one(), expr);
    if (expr->is_Number()) {
        if (eq(expr, zero())) return std::make_pair(one(), expr);
        if (expr_is_positive_number(expr)) return std::make_pair(expr, one());
        return std::make_pair(mul(negative_one(), expr), negative_one());
    }
    if (expr->is_Atom()) return std::make_pair(one(), expr);
    if (expr->is_Add()) return acp_add(expr, radical, clear);
    if (expr->is_Mul()) return acp_mul(expr, radical, clear);
    if (expr->is_Pow()) return acp_pow(expr, radical, clear);
    return std::make_pair(one(), expr);
}

bool all_terms_negative_coeff(const std::vector<ExprPtr>& terms) {
    if (terms.empty()) return false;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        std::pair<ExprPtr, ExprPtr> cm = term_as_coeff_Mul(terms[i]);
        if (!cm.first->is_Number()) return false;
        if (expr_is_positive_number(cm.first) || eq(cm.first, zero())) {
            return false;
        }
    }
    return true;
}

ExprPtr factor_terms_do(const ExprPtr& expr, bool radical, bool clear,
                        bool fraction, bool sign) {
    if (!expr || expr->is_Atom()) return expr;
    if (!expr->is_Add() && !expr->is_Mul()) {
        std::vector<ExprPtr> new_args;
        new_args.reserve(expr->args().size());
        bool changed = false;
        for (std::size_t i = 0; i < expr->args().size(); ++i) {
            const ExprPtr& a = expr->args()[i];
            ExprPtr ra = factor_terms_do(a, radical, clear, fraction, sign);
            if (!eq(ra, a)) changed = true;
            new_args.push_back(ra);
        }
        if (!changed) return expr;
        return rebuild_gcd_node(expr, new_args);
    }
    std::pair<ExprPtr, ExprPtr> cp =
        as_content_primitive_impl(expr, radical, clear);
    ExprPtr cont = cp.first;
    ExprPtr p = cp.second;
    if (p->is_Add()) {
        std::vector<ExprPtr> list_args;
        for (std::size_t i = 0; i < p->args().size(); ++i) {
            list_args.push_back(
                factor_terms_do(p->args()[i], radical, clear, fraction, sign));
        }
        if (all_terms_negative_coeff(list_args)) {
            cont = mul(negative_one(), cont);
            for (std::size_t i = 0; i < list_args.size(); ++i) {
                list_args[i] = mul(negative_one(), list_args[i]);
            }
        }
        ExprPtr p_raw = raw_add_terms(list_args);
        p = gcd_terms(p_raw, true, clear, fraction);
    } else if (!p->args().empty()) {
        std::vector<ExprPtr> new_args;
        new_args.reserve(p->args().size());
        bool changed = false;
        for (std::size_t i = 0; i < p->args().size(); ++i) {
            const ExprPtr& a = p->args()[i];
            ExprPtr ra = factor_terms_do(a, radical, clear, fraction, sign);
            if (!eq(ra, a)) changed = true;
            new_args.push_back(ra);
        }
        if (changed) p = rebuild_gcd_node(p, new_args);
    }
    return detail::factors_keep_coeff(cont, p, clear, sign);
}

ExprPtr rebuild_gcd_node(const ExprPtr& expr,
                         const std::vector<ExprPtr>& new_args) {
    switch (expr->kind()) {
        case NodeKind_Add:
            return Add::make(new_args);
        case NodeKind_Mul: {
            std::vector<ExprPtr> normed;
            normed.reserve(new_args.size());
            for (std::size_t i = 0; i < new_args.size(); ++i) {
                normed.push_back(normalize_raw_pow_exponents(new_args[i]));
            }
            return Mul::make(normed);
        }
        case NodeKind_Pow:
            return Pow::make(new_args[0], new_args[1]);
        case NodeKind_Exp:
            return exp::make(new_args[0]);
        case NodeKind_Log:
            return log::make(new_args[0]);
        case NodeKind_Factorial:
            return factorial::make(new_args[0]);
        case NodeKind_Subfactorial:
            return subfactorial::make(new_args[0]);
        case NodeKind_Factorial2:
            return factorial2::make(new_args[0]);
        case NodeKind_RisingFactorial:
            return RisingFactorial::make(new_args[0], new_args[1]);
        case NodeKind_FallingFactorial:
            return FallingFactorial::make(new_args[0], new_args[1]);
        case NodeKind_Binomial: {
            ExprPtr r = binomial::make(new_args[0], new_args[1]);
            return r ? r : expr;
        }
        default:
            return expr;
    }
}

}  // namespace

namespace {

struct FactorTermsKey {
    ExprPtr expr;
    bool radical;
    bool clear;
    bool fraction;
    bool sign;
};

struct FactorTermsKeyHash {
    std::size_t operator()(const FactorTermsKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        unsigned long long bits = 0;
        bits |= (key.radical ? 1ULL : 0ULL) << 0;
        bits |= (key.clear ? 1ULL : 0ULL) << 1;
        bits |= (key.fraction ? 1ULL : 0ULL) << 2;
        bits |= (key.sign ? 1ULL : 0ULL) << 3;
        return hash_combine(seed, static_cast<std::size_t>(bits));
    }
};

struct FactorTermsKeyEq {
    bool operator()(const FactorTermsKey& a, const FactorTermsKey& b) const {
        return a.expr.get() == b.expr.get() && a.radical == b.radical &&
               a.clear == b.clear && a.fraction == b.fraction &&
               a.sign == b.sign;
    }
};

typedef detail::MemoCache<FactorTermsKey, ExprPtr, FactorTermsKeyHash,
                  FactorTermsKeyEq>
    FactorTermsCache;

FactorTermsCache& factor_terms_cache() {
    static FactorTermsCache* cache = new FactorTermsCache("factor_terms");
    return *cache;
}

struct GcdTermsKey {
    ExprPtr terms;
    bool isprimitive;
    bool clear;
    bool fraction;
};

struct GcdTermsKeyHash {
    std::size_t operator()(const GcdTermsKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.terms.get());
        unsigned long long bits = 0;
        bits |= (key.isprimitive ? 1ULL : 0ULL) << 0;
        bits |= (key.clear ? 1ULL : 0ULL) << 1;
        bits |= (key.fraction ? 1ULL : 0ULL) << 2;
        return hash_combine(seed, static_cast<std::size_t>(bits));
    }
};

struct GcdTermsKeyEq {
    bool operator()(const GcdTermsKey& a, const GcdTermsKey& b) const {
        return a.terms.get() == b.terms.get() &&
               a.isprimitive == b.isprimitive && a.clear == b.clear &&
               a.fraction == b.fraction;
    }
};

typedef detail::MemoCache<GcdTermsKey, ExprPtr, GcdTermsKeyHash, GcdTermsKeyEq>
    GcdTermsCache;

GcdTermsCache& gcd_terms_cache() {
    static GcdTermsCache* cache = new GcdTermsCache("gcd_terms");
    return *cache;
}

}  // namespace

ExprPtr gcd_terms(const ExprPtr& terms_in, bool isprimitive, bool clear,
                  bool fraction) {
    if (!terms_in) return terms_in;
    if (terms_in->is_Atom()) return terms_in;
    GcdTermsKey key{terms_in, isprimitive, clear, fraction};
    return detail::cached_expr(
        gcd_terms_cache(), key,
        [&terms_in, isprimitive, clear, fraction]() -> ExprPtr {
        if (terms_in->is_Add()) {
            GcdTermsResult r =
                gcd_terms_inner(terms_in->args(), isprimitive, fraction);
            ExprPtr cont = r.cont;
            ExprPtr numer = r.numer;
            ExprPtr denom = r.denom;
            std::pair<ExprPtr, ExprPtr> cm = term_as_coeff_Mul(cont);
            ExprPtr coeff = cm.first;
            ExprPtr factors = cm.second;
            if (!clear) {
                std::pair<ExprPtr, ExprPtr> csplit = term_as_coeff_Mul(coeff);
                ExprPtr c = csplit.first;
                ExprPtr extra_coeff = csplit.second;
                if (!c->is_Integer() && numer->is_Add()) {
                    // n, d = c.as_numer_denom()
                    ExprPtr n;
                    ExprPtr d;
                    if (c->is_Rational()) {
                        cpp_int p, q;
                        detail::rat_parts(c, p, q);
                        n = detail::make_int(p);
                        d = detail::make_int(q);
                    } else {
                        n = c;
                        d = one();
                    }
                    ExprPtr new_numer = div(numer, d);
                    bool any_integer = false;
                    if (new_numer->is_Add()) {
                        for (const ExprPtr& a : new_numer->args()) {
                            std::pair<ExprPtr, ExprPtr> acm =
                                term_as_coeff_Mul(a);
                            if (acm.first->is_Integer()) {
                                any_integer = true;
                                break;
                            }
                        }
                    }
                    if (any_integer) {
                        numer = new_numer;
                        coeff = mul(n, extra_coeff);
                    }
                }
            }
            ExprPtr inner = div(mul(factors, numer), denom);
            return detail::factors_keep_coeff(coeff, inner, clear, false);
        }
        if (terms_in->is_Atom()) return terms_in;
        if (terms_in->is_Mul()) {
            std::pair<ExprPtr, std::vector<ExprPtr> > cm =
                term_as_coeff_mul(terms_in);
            std::vector<ExprPtr> new_factors;
            for (const ExprPtr& f : cm.second) {
                new_factors.push_back(gcd_terms(f, isprimitive, clear, fraction));
            }
            ExprPtr inner = new_factors.empty()
                                ? one()
                                : (new_factors.size() == 1 ? new_factors[0]
                                                           : Mul::make(new_factors));
            return detail::factors_keep_coeff(cm.first, inner, clear, false);
        }
        std::vector<ExprPtr> new_args;
        new_args.reserve(terms_in->args().size());
        bool changed = false;
        for (const ExprPtr& a : terms_in->args()) {
            ExprPtr r = gcd_terms(a, isprimitive, clear, fraction);
            if (!eq(r, a)) changed = true;
            new_args.push_back(r);
        }
        if (!changed) return terms_in;
        return rebuild_gcd_node(terms_in, new_args);
    });
}


ExprPtr factor_terms(const ExprPtr& expr, bool radical, bool clear,
                     bool fraction, bool sign) {
    if (!expr) return factor_terms_do(expr, radical, clear, fraction, sign);
    FactorTermsKey key{expr, radical, clear, fraction, sign};
    return detail::cached_expr(
        factor_terms_cache(), key,
        [&expr, radical, clear, fraction, sign]() {
            return factor_terms_do(expr, radical, clear, fraction, sign);
        });
}

}  // namespace symcpp
