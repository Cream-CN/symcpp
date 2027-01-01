// SymC++ simplify/radsimp.cpp
// Port of fraction(), numer(), denom(), collect_sqrt(), split_surds() and
// rad_rationalize() from sympy/simplify/radsimp.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/simplify/radsimp.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "core/internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {

namespace {

using detail::cpp_int;

bool is_rational_expr(const ExprPtr& e) {
    return e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational;
}

bool is_negative_leading_mul(const ExprPtr& e) {
    if (!e->is_Mul() || e->args().empty()) return false;
    const ExprPtr& first = e->args()[0];
    return is_rational_expr(first) && detail::rat_sign(first) < 0;
}

ExprPtr negate_expr(const ExprPtr& e) {
    if (e->is_Add()) {
        std::vector<ExprPtr> terms;
        terms.reserve(e->args().size());
        for (const ExprPtr& t : e->args()) terms.push_back(negate_expr(t));
        return Add::make(terms);
    }
    return mul(negative_one(), e);
}

std::vector<ExprPtr> mul_args(const ExprPtr& e) {
    if (e->is_Mul()) return e->args();
    return std::vector<ExprPtr>{e};
}

// term.as_numer_denom() for the Pow/exp terms whose exponent is a Mul with
// an extracted negative sign, e.g. x**(-y) -> (1, x**y) and
// exp(-x) -> (1, exp(x)).
std::pair<ExprPtr, ExprPtr> term_as_numer_denom(const ExprPtr& term) {
    if (term->is_Pow()) {
        const ExprPtr& b = term->args()[0];
        const ExprPtr& ex = term->args()[1];
        if (is_negative_leading_mul(ex)) {
            return std::make_pair(one(), pow(b, negate_expr(ex)));
        }
        return std::make_pair(term, one());
    }
    if (term->kind() == NodeKind_Exp) {
        const ExprPtr& arg = term->args()[0];
        if (is_negative_leading_mul(arg)) {
            return std::make_pair(one(), exp::make(negate_expr(arg)));
        }
        return std::make_pair(term, one());
    }
    return std::make_pair(term, one());
}

bool exponent_could_extract_minus_sign(const ExprPtr& e) {
    if (!e->is_Number()) return false;
    if (is_rational_expr(e)) return detail::rat_sign(e) < 0;
    return ask(e, "extended_negative") == Tri_True;
}

bool is_imaginary_unit(const ExprPtr& e) {
    return e->is_ImaginaryUnit();
}

// sympy Expr.as_coeff_Mul(): note that a numeric atom extracts itself as
// coefficient (unlike detail::as_coeff_mul, which returns (1, atom)).
std::pair<ExprPtr, ExprPtr> sympy_coeff_mul(const ExprPtr& e) {
    if (is_rational_expr(e)) return std::make_pair(e, one());
    return detail::as_coeff_mul(e);
}

bool exponent_has_denom_two(const ExprPtr& e) {
    if (!is_rational_expr(e)) return false;
    cpp_int p, q;
    detail::rat_parts(e, p, q);
    return q == 2;
}

std::vector<ExprPtr> commutative_factors(const ExprPtr& e) {
    if (e->is_Mul()) return e->args();
    return std::vector<ExprPtr>{e};
}

// A numerical square-root factor (or I) selected by collect_sqrt().
bool is_collect_sqrt_var(const ExprPtr& f) {
    if (!expr_is_number(*f)) return false;
    if (is_imaginary_unit(f)) return true;
    return f->is_Pow() && exponent_has_denom_two(f->args()[1]);
}

// The condition used when counting radicals in the evaluate=False branch:
// unlike the var filter above, it does not require the factor to be numeric.
bool is_counted_radical_factor(const ExprPtr& f) {
    if (is_imaginary_unit(f)) return true;
    return f->is_Pow() && exponent_has_denom_two(f->args()[1]);
}

// Expr.as_content_primitive() for the supported exact-rational core.
// Content is a positive rational; the primitive part keeps the sign.
std::pair<ExprPtr, ExprPtr> as_content_primitive(const ExprPtr& e) {
    if (e->is_Add()) {
        cpp_int gnum = 0;
        cpp_int lden = 1;
        for (const ExprPtr& t : e->args()) {
            std::pair<ExprPtr, ExprPtr> cm = sympy_coeff_mul(t);
            cpp_int p = 1, q = 1;
            if (is_rational_expr(cm.first)) {
                detail::rat_parts(cm.first, p, q);
            }
            if (p < 0) p = -p;
            gnum = detail::gcd_int(gnum, p);
            cpp_int g = detail::gcd_int(lden, q);
            lden = (lden / g) * q;
        }
        if (gnum == 0) gnum = 1;
        ExprPtr content = detail::make_rat(gnum, lden);
        ExprPtr inv = detail::make_rat(lden, gnum);
        std::vector<ExprPtr> terms;
        terms.reserve(e->args().size());
        for (const ExprPtr& t : e->args()) terms.push_back(mul(t, inv));
        return std::make_pair(content, Add::make(terms));
    }
    std::pair<ExprPtr, ExprPtr> cm = sympy_coeff_mul(e);
    cpp_int p = 1, q = 1;
    if (is_rational_expr(cm.first)) {
        detail::rat_parts(cm.first, p, q);
    }
    if (p == 0) return std::make_pair(one(), zero());
    if (p < 0) p = -p;
    ExprPtr content = detail::make_rat(p, q);
    ExprPtr inv = detail::make_rat(q, p);
    return std::make_pair(content, mul(e, inv));
}

bool has_direct_factor(const ExprPtr& term, const ExprPtr& v) {
    if (eq(term, v)) return true;
    if (term->is_Mul()) {
        for (const ExprPtr& f : term->args()) {
            if (eq(f, v)) return true;
        }
    }
    return false;
}

ExprPtr remove_one_factor(const ExprPtr& term, const ExprPtr& v) {
    if (eq(term, v)) return one();
    if (term->is_Mul()) {
        std::vector<ExprPtr> rest;
        bool removed = false;
        for (const ExprPtr& f : term->args()) {
            if (!removed && eq(f, v)) {
                removed = true;
                continue;
            }
            rest.push_back(f);
        }
        if (removed) {
            if (rest.empty()) return one();
            return Mul::make(rest);
        }
    }
    return div(term, v);
}

// The specialized collect_const(expr, *vars, Numbers=False) pass used by
// collect_sqrt(): vars are ordered numeric radicals/I and Numbers=False means
// the unevaluated _keep_coeff branch is never taken.
ExprPtr collect_const_radicals(const ExprPtr& input,
                               const std::vector<ExprPtr>& vars) {
    ExprPtr current = input;
    for (std::size_t i = 0; i < vars.size(); ++i) {
        if (!current->is_Add()) break;
        const ExprPtr& v = vars[i];
        std::vector<ExprPtr> kept;
        std::vector<ExprPtr> quotients;
        for (const ExprPtr& term : current->args()) {
            if (has_direct_factor(term, v)) {
                quotients.push_back(remove_one_factor(term, v));
            } else {
                kept.push_back(term);
            }
        }
        if (quotients.size() > 1) {
            std::vector<ExprPtr> args = kept;
            args.push_back(mul(v, Add::make(quotients)));
            current = Add::make(args);
        }
    }
    return current;
}

void append_unique_radical_var(const ExprPtr& f, std::vector<ExprPtr>* vars) {
    if (!is_collect_sqrt_var(f)) return;
    for (std::size_t i = 0; i < vars->size(); ++i) {
        if (eq((*vars)[i], f)) return;
    }
    vars->push_back(f);
}

struct PreparedCollectSqrt {
    ExprPtr coeff;
    ExprPtr primitive;
    ExprPtr collected;
    bool hit;
};

// sympy.core.sorting._node_count / _nodes.
double node_count(const ExprPtr& e) {
    if (e->kind() == NodeKind_Float) return 0.5;
    double n = 1.0;
    for (const ExprPtr& a : e->args()) n += node_count(a);
    return n;
}

// sympy.core.sorting.ordered: node count first, then default_sort_key.
struct OrderedLess {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        double na = node_count(a);
        double nb = node_count(b);
        if (na != nb) return na < nb;
        return detail::sort_key_cmp(a, b) < 0;
    }
};

PreparedCollectSqrt prepare_collect_sqrt(const ExprPtr& expr) {
    PreparedCollectSqrt r;
    std::pair<ExprPtr, ExprPtr> cp = as_content_primitive(expr);
    r.coeff = cp.first;
    r.primitive = cp.second;
    std::vector<ExprPtr> vars;
    if (r.primitive->is_Add()) {
        for (const ExprPtr& term : r.primitive->args()) {
            std::vector<ExprPtr> factors = commutative_factors(term);
            for (const ExprPtr& f : factors) append_unique_radical_var(f, &vars);
        }
    } else {
        std::vector<ExprPtr> factors = commutative_factors(r.primitive);
        for (const ExprPtr& f : factors) append_unique_radical_var(f, &vars);
    }
    std::sort(vars.begin(), vars.end(), OrderedLess());
    r.collected = collect_const_radicals(r.primitive, vars);
    r.hit = !eq(r.primitive, r.collected);
    return r;
}

std::size_t count_radical_factors_in_term(const ExprPtr& term) {
    std::vector<ExprPtr> factors = commutative_factors(term);
    for (const ExprPtr& f : factors) {
        if (is_counted_radical_factor(f)) return 1;
    }
    return 0;
}

cpp_int int_value_checked(const ExprPtr& e) {
    if (!is_rational_expr(e)) {
        throw BaseCoreError("split_surds: radical radicand must be an integer");
    }
    cpp_int p, q;
    detail::rat_parts(e, p, q);
    if (q != 1 || p <= 0) {
        throw BaseCoreError("split_surds: radical radicand must be a positive integer");
    }
    return p;
}

void split_gcd_exprs(const std::vector<ExprPtr>& a, ExprPtr* g_out,
                     std::vector<ExprPtr>* b1_out,
                     std::vector<ExprPtr>* b2_out) {
    if (a.empty()) {
        throw BaseCoreError("split_surds: expression has no radical terms");
    }
    cpp_int g = int_value_checked(a[0]);
    b1_out->clear();
    b2_out->clear();
    b1_out->push_back(a[0]);
    for (std::size_t i = 1; i < a.size(); ++i) {
        cpp_int x = int_value_checked(a[i]);
        cpp_int g1 = detail::gcd_int(g, x);
        if (g1 == 1) {
            b2_out->push_back(a[i]);
        } else {
            g = g1;
            b1_out->push_back(a[i]);
        }
    }
    *g_out = detail::make_int(g);
}

bool expr_in_vector(const ExprPtr& e, const std::vector<ExprPtr>& v) {
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (eq(e, v[i])) return true;
    }
    return false;
}

ExprPtr make_add_or_zero(const std::vector<ExprPtr>& terms) {
    if (terms.empty()) return zero();
    return Add::make(terms);
}

ExprPtr mexpand(const ExprPtr& e) {
    return expand_mul(expand_multinomial(e, true), true);
}

}  // namespace

std::pair<ExprPtr, ExprPtr> fraction(const ExprPtr& expr, bool exact) {
    std::vector<ExprPtr> numer_terms;
    std::vector<ExprPtr> denom_terms;

    const std::vector<ExprPtr> terms = mul_args(expr);
    for (std::size_t i = 0; i < terms.size(); ++i) {
        const ExprPtr& term = terms[i];
        if (term->is_Pow() || term->kind() == NodeKind_Exp) {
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
                if (exponent_could_extract_minus_sign(ex)) {
                    if (eq(ex, negative_one())) {
                        denom_terms.push_back(b);
                    } else {
                        denom_terms.push_back(pow(b, negate_expr(ex)));
                    }
                } else {
                    numer_terms.push_back(term);
                }
            } else if (ask(ex, "negative") == Tri_True) {
                if (eq(ex, negative_one())) {
                    denom_terms.push_back(b);
                } else {
                    denom_terms.push_back(pow(b, negate_expr(ex)));
                }
            } else if (ask(ex, "positive") == Tri_True) {
                numer_terms.push_back(term);
            } else if (ex->is_Mul()) {
                std::pair<ExprPtr, ExprPtr> nd = term_as_numer_denom(term);
                if (!eq(nd.first, one())) numer_terms.push_back(nd.first);
                denom_terms.push_back(nd.second);
            } else {
                numer_terms.push_back(term);
            }
        } else if (term->kind() == NodeKind_Rational) {
            cpp_int p, q;
            detail::rat_parts(term, p, q);
            if (p != 1) {
                numer_terms.push_back(detail::make_int(p));
            }
            denom_terms.push_back(detail::make_int(q));
        } else {
            numer_terms.push_back(term);
        }
    }
    return std::make_pair(Mul::make(numer_terms), Mul::make(denom_terms));
}

ExprPtr numer(const ExprPtr& expr, bool exact) {
    return fraction(expr, exact).first;
}

ExprPtr denom(const ExprPtr& expr, bool exact) {
    return fraction(expr, exact).second;
}

ExprPtr collect_sqrt(const ExprPtr& expr) {
    PreparedCollectSqrt r = prepare_collect_sqrt(expr);
    return mul(r.coeff, r.collected);
}

CollectSqrtResult collect_sqrt_unevaluated(const ExprPtr& expr) {
    PreparedCollectSqrt r = prepare_collect_sqrt(expr);
    CollectSqrtResult out;
    out.nrad = 0;
    if (r.collected->is_Add()) {
        out.args = r.collected->args();
        std::sort(out.args.begin(), out.args.end(), OrderedLess());
    } else {
        out.args.push_back(r.collected);
    }
    for (std::size_t i = 0; i < out.args.size(); ++i) {
        out.nrad += count_radical_factors_in_term(out.args[i]);
        out.args[i] = mul(out.args[i], r.coeff);
    }
    if (!(r.hit || out.nrad != 0)) {
        std::vector<ExprPtr> wrapped;
        wrapped.push_back(Add::make(out.args));
        out.args = wrapped;
    }
    return out;
}

SplitSurdsResult split_surds(const ExprPtr& expr) {
    if (!expr->is_Add()) {
        throw BaseCoreError("split_surds expects an Add expression");
    }
    std::vector<ExprPtr> args = expr->args();
    std::sort(args.begin(), args.end(), detail::SortKeyLess());

    std::vector<std::pair<ExprPtr, ExprPtr> > coeff_muls;
    std::vector<ExprPtr> surds;
    for (std::size_t i = 0; i < args.size(); ++i) {
        std::pair<ExprPtr, ExprPtr> cm = sympy_coeff_mul(args[i]);
        coeff_muls.push_back(cm);
        if (cm.second->is_Pow()) {
            surds.push_back(pow(cm.second, detail::make_int(2)));
        }
    }
    std::sort(surds.begin(), surds.end(), detail::SortKeyLess());

    ExprPtr g;
    std::vector<ExprPtr> b1;
    std::vector<ExprPtr> b2;
    split_gcd_exprs(surds, &g, &b1, &b2);
    ExprPtr g2 = g;
    if (b2.empty() && b1.size() >= 2) {
        cpp_int gv = int_value_checked(g);
        std::vector<ExprPtr> b1n;
        for (std::size_t i = 0; i < b1.size(); ++i) {
            cpp_int x = int_value_checked(b1[i]);
            cpp_int q = x / gv;
            if (q != 1) b1n.push_back(detail::make_int(q));
        }
        if (!b1n.empty()) {
            ExprPtr g1;
            std::vector<ExprPtr> tmp1;
            std::vector<ExprPtr> tmp2;
            split_gcd_exprs(b1n, &g1, &tmp1, &tmp2);
            g2 = mul(g, g1);
        }
    }

    ExprPtr half = detail::make_rat(1, 2);
    std::vector<ExprPtr> a1v;
    std::vector<ExprPtr> a2v;
    for (std::size_t i = 0; i < coeff_muls.size(); ++i) {
        const ExprPtr& c = coeff_muls[i].first;
        const ExprPtr& s = coeff_muls[i].second;
        if (s->is_Pow() && eq(s->args()[1], half)) {
            const ExprPtr& s1 = s->args()[0];
            if (expr_in_vector(s1, b1)) {
                a1v.push_back(mul(c, sqrt(div(s1, g2))));
            } else {
                a2v.push_back(mul(c, s));
            }
        } else {
            a2v.push_back(mul(c, s));
        }
    }
    SplitSurdsResult out;
    out.g = g2;
    out.a = make_add_or_zero(a1v);
    out.b = make_add_or_zero(a2v);
    return out;
}

std::pair<ExprPtr, ExprPtr> rad_rationalize(const ExprPtr& num,
                                            const ExprPtr& den) {
    ExprPtr cur_num = num;
    ExprPtr cur_den = den;
    for (int iter = 0; iter < 64; ++iter) {
        if (!cur_den->is_Add()) {
            return std::make_pair(cur_num, cur_den);
        }
        SplitSurdsResult sr = split_surds(cur_den);
        ExprPtr a = mul(sr.a, sqrt(sr.g));
        ExprPtr diff = sub(a, sr.b);
        ExprPtr next_num = mexpand(mul(diff, cur_num));
        ExprPtr next_den = mexpand(
            sub(pow(a, detail::make_int(2)), pow(sr.b, detail::make_int(2))));
        cur_num = next_num;
        cur_den = next_den;
    }
    throw BaseCoreError("rad_rationalize: denominator did not rationalize");
}

ExprPtr fraction_expand(const ExprPtr& expr, const ExpandOptions& hints) {
    ExpandOptions opts = hints;
    opts.frac = true;
    return expand(expr, opts);
}

ExprPtr numer_expand(const ExprPtr& expr, const ExpandOptions& hints) {
    ExpandOptions opts = hints;
    std::pair<ExprPtr, ExprPtr> nd = fraction(expr, opts.exact);
    opts.numer = true;
    return div(expand(nd.first, opts), nd.second);
}

ExprPtr denom_expand(const ExprPtr& expr, const ExpandOptions& hints) {
    ExpandOptions opts = hints;
    std::pair<ExprPtr, ExprPtr> nd = fraction(expr, opts.exact);
    opts.denom = true;
    return div(nd.first, expand(nd.second, opts));
}

ExprPtr expand_fraction(const ExprPtr& expr, const ExpandOptions& hints) {
    return fraction_expand(expr, hints);
}

ExprPtr expand_numer(const ExprPtr& expr, const ExpandOptions& hints) {
    return numer_expand(expr, hints);
}

ExprPtr expand_denom(const ExprPtr& expr, const ExpandOptions& hints) {
    return denom_expand(expr, hints);
}

}  // namespace symcpp
