// Port of gcd_terms() and its Term/decompose_power helpers from
// sympy/core/exprtools.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/core/exprtools.hpp"

#include <algorithm>
#include <map>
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
#include "core/rat_internal.hpp"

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

long long cpp_int_to_ll(const cpp_int& v) {
    try {
        return v.convert_to<long long>();
    } catch (const std::exception&) {
        throw BaseCoreError("decompose_power: exponent out of range");
    }
}

// decompose_power(expr) -> (base, integer exponent).
std::pair<ExprPtr, long long> decompose_power(const ExprPtr& expr) {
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
            return std::make_pair(base, cpp_int_to_ll(p));
        }
        return std::make_pair(expr, 1);
    }
    std::pair<ExprPtr, ExprPtr> cm = as_coeff_mul_rational(exp);
    ExprPtr coeff = cm.first;
    ExprPtr tail = cm.second;
    if (eq(coeff, negative_one())) {
        return std::make_pair(pow(base, tail), -1);
    }
    if (!eq(coeff, one())) {
        if (!coeff->is_Rational()) return std::make_pair(expr, 1);
        cpp_int p, q;
        detail::rat_parts(coeff, p, q);
        ExprPtr frac = detail::make_rat(cpp_int(1), q);
        ExprPtr new_tail = detail::factors_keep_coeff(frac, tail, true, false);
        return std::make_pair(pow(base, new_tail), cpp_int_to_ll(p));
    }
    return std::make_pair(expr, 1);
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
                          Add::make(prim_terms));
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
            std::pair<ExprPtr, long long> de = decompose_power(factor);
            ExprPtr base = de.first;
            long long exp = de.second;
            if (base->is_Add()) {
                std::pair<ExprPtr, ExprPtr> prim = add_primitive(base);
                coeff = mul(coeff, pow(prim.first, Integer::make(exp)));
                base = prim.second;
            }
            if (exp > 0) {
                ExprPtr ie = Integer::make(exp);
                auto it = num_map.find(base);
                if (it == num_map.end()) {
                    num_map[base] = ie;
                } else {
                    it->second = Add::make({it->second, ie});
                }
            } else if (exp < 0) {
                ExprPtr ie = Integer::make(-exp);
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

    Term pow_term(long long other) const {
        if (other < 0) return inv().pow_term(-other);
        ExprPtr c = pow(coeff, Integer::make(other));
        return Term(c, numer.pow(other), denom.pow(other));
    }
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
                         const std::vector<ExprPtr>& new_args) {
    switch (expr->kind()) {
        case NodeKind_Add:
            return Add::make(new_args);
        case NodeKind_Mul:
            return Mul::make(new_args);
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

ExprPtr gcd_terms(const ExprPtr& terms_in, bool isprimitive, bool clear,
                  bool fraction) {
    if (!terms_in) return terms_in;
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
}

}  // namespace symcpp
