// SymC++ simplify/radsimp.cpp
// Port of fraction(), numer(), denom(), fraction_expand(), numer_expand(),
// denom_expand(), collect(), rcollect(), collect_const(), collect_sqrt(),
// split_surds(), rad_rationalize() and the radsimp() main routine from
// sympy/simplify/radsimp.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/simplify/radsimp.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/exprtools.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/simplify/powsimp.hpp"
#include "symcpp/simplify/simplify.hpp"
#include "core/exprtools_factors.hpp"
#include "core/internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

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
    if (!expr) throw BaseCoreError("fraction: null expression");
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
    if (!expr) throw BaseCoreError("numer: null expression");
    return fraction(expr, exact).first;
}

ExprPtr denom(const ExprPtr& expr, bool exact) {
    if (!expr) throw BaseCoreError("denom: null expression");
    return fraction(expr, exact).second;
}

ExprPtr collect_sqrt(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("collect_sqrt: null expression");
    PreparedCollectSqrt r = prepare_collect_sqrt(expr);
    return mul(r.coeff, r.collected);
}

CollectSqrtResult collect_sqrt_unevaluated(const ExprPtr& expr) {
    if (!expr) {
        throw BaseCoreError("collect_sqrt_unevaluated: null expression");
    }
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
    if (!expr) throw BaseCoreError("split_surds: null expression");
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
    if (!num || !den) {
        throw BaseCoreError("rad_rationalize: null expression");
    }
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

CollectOptions::CollectOptions()
    : exact(CollectExactFalse), distribute_order_term(true) {}

namespace {

// ---------------------------------------------------------------------------
// collect() / rcollect() helpers (sympy/simplify/radsimp.py).
// ---------------------------------------------------------------------------

bool collect_eq_in_vec(const ExprPtr& e, const std::vector<ExprPtr>& v) {
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (eq(e, v[i])) return true;
    }
    return false;
}

// Structural Basic.has(pattern) over currently supported core nodes.
bool collect_contains_expr(const ExprPtr& e, const ExprPtr& pattern) {
    if (!e || !pattern) return false;
    if (eq(e, pattern)) return true;
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (collect_contains_expr(args[i], pattern)) return true;
    }
    return false;
}

bool collect_has_any(const ExprPtr& e, const std::vector<ExprPtr>& syms) {
    for (std::size_t i = 0; i < syms.size(); ++i) {
        if (collect_contains_expr(e, syms[i])) return true;
    }
    return false;
}

bool collect_is_zero(const ExprPtr& e) {
    return e->is_Number() && eq(e, zero());
}

// as_coeff_Mul(rational=...) for the core node kinds (numbers, Mul, other).
std::pair<ExprPtr, ExprPtr> collect_as_coeff_mul(const ExprPtr& e,
                                                 bool rational) {
    if (e->is_Number()) {
        if (!rational || e->is_Rational()) {
            return std::make_pair(e, one());
        }
        return std::make_pair(one(), e);
    }
    if (e->is_Mul()) {
        const std::vector<ExprPtr>& args = e->args();
        if (!args.empty() && args[0]->is_Number()) {
            const ExprPtr& coeff = args[0];
            if (!rational || coeff->is_Rational()) {
                if (args.size() == 2) {
                    return std::make_pair(coeff, args[1]);
                }
                std::vector<ExprPtr> rest(args.begin() + 1, args.end());
                return std::make_pair(coeff,
                                      Mul::from_canonical_args(rest));
            }
            if (ask(coeff, "extended_negative") == Tri_True) {
                std::vector<ExprPtr> rest;
                rest.push_back(negate_expr(coeff));
                rest.insert(rest.end(), args.begin() + 1, args.end());
                return std::make_pair(negative_one(), Mul::make(rest));
            }
        }
        return std::make_pair(one(), e);
    }
    return std::make_pair(one(), e);
}

// Return (coefficient, factor tuple) matching SymPy as_coeff_mul().
std::pair<ExprPtr, std::vector<ExprPtr> > collect_coeff_mul_factors(
    const ExprPtr& e, bool rational) {
    std::pair<ExprPtr, ExprPtr> cm = collect_as_coeff_mul(e, rational);
    std::vector<ExprPtr> factors;
    if (!eq(cm.second, one())) factors = mul_args(cm.second);
    return std::make_pair(cm.first, factors);
}

bool collect_factors_equal(const std::vector<ExprPtr>& a,
                           const std::vector<ExprPtr>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!eq(a[i], b[i])) return false;
    }
    return true;
}

// Rebuild a core node from replacement arguments, mirroring expr.func(*args).
ExprPtr collect_rebuild_node(const ExprPtr& expr,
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
        case NodeKind_Binomial:
            return binomial::make(new_args[0], new_args[1]);
        default:
            return expr;
    }
}

// Structural xreplace used to restore Dummy placeholders.
ExprPtr collect_replace_exact(
    const ExprPtr& e, const std::vector<ExprPtr>& olds,
    const std::vector<ExprPtr>& news) {
    for (std::size_t i = 0; i < olds.size(); ++i) {
        if (eq(e, olds[i])) return news[i];
    }
    if (e->is_Atom()) return e;
    std::vector<ExprPtr> args = e->args();
    bool changed = false;
    std::vector<ExprPtr> new_args;
    new_args.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        ExprPtr r = collect_replace_exact(args[i], olds, news);
        if (!changed && !eq(r, args[i])) changed = true;
        new_args.push_back(r);
    }
    if (!changed) return e;
    return collect_rebuild_node(e, new_args);
}

ExprPtr collect_subs(const ExprPtr& expr, const ExprPtr& old,
                     const ExprPtr& dummy);

bool collect_subs_pow_like(const ExprPtr& target_base,
                           const ExprPtr& target_exp, const ExprPtr& old,
                           const ExprPtr& dummy, ExprPtr* result) {
    ExprPtr old_base;
    ExprPtr old_exp;
    if (old->is_Pow()) {
        old_base = old->args()[0];
        old_exp = old->args()[1];
    } else if (old->is_Exp()) {
        old_base = exp1();
        old_exp = old->args()[0];
    } else {
        return false;
    }

    // Pow._eval_subs: old == self.base.
    if (eq(old, target_base)) {
        *result = Pow::make(dummy, collect_subs(target_exp, old, dummy));
        return true;
    }

    if (!eq(target_base, old_base)) return false;

    if (!target_exp->is_Add()) {
        // Only integer power ratios are combined for unknown bases (the
        // upstream fractional branch requires positivity assumptions).
        std::pair<ExprPtr, std::vector<ExprPtr> > ct1 =
            collect_coeff_mul_factors(target_exp, false);
        std::pair<ExprPtr, std::vector<ExprPtr> > ct2 =
            collect_coeff_mul_factors(old_exp, false);
        if (!collect_factors_equal(ct1.second, ct2.second)) return false;
        ExprPtr ratio = div(ct1.first, ct2.first);
        if (!ratio->is_Integer()) return false;
        *result = Pow::make(dummy, ratio);
        return true;
    }

    // Exponent is an Add: replace matching addends by dummy**ratio.
    std::pair<ExprPtr, std::vector<ExprPtr> > ct2 =
        collect_coeff_mul_factors(old_exp, true);
    std::vector<ExprPtr> matched;
    std::vector<ExprPtr> kept;
    const std::vector<ExprPtr>& terms = target_exp->args();
    for (std::size_t i = 0; i < terms.size(); ++i) {
        ExprPtr newa = collect_subs(terms[i], old, dummy);
        std::pair<ExprPtr, std::vector<ExprPtr> > ct1 =
            collect_coeff_mul_factors(newa, true);
        bool ok = collect_factors_equal(ct1.second, ct2.second);
        if (ok) {
            ExprPtr ratio = div(ct1.first, ct2.first);
            ok = ratio->is_Integer();
            if (ok) matched.push_back(Pow::make(dummy, ratio));
        }
        if (!ok) kept.push_back(newa);
    }
    if (matched.empty()) return false;
    ExprPtr expo = make_add_or_zero(kept);
    std::vector<ExprPtr> factors = matched;
    if (eq(expo, one())) {
        factors.push_back(target_base);
    } else {
        factors.push_back(Pow::make(target_base, expo));
    }
    *result = Mul::make(factors);
    return true;
}

bool collect_subs_mul_pattern(const ExprPtr& expr, const ExprPtr& old,
                              const ExprPtr& dummy, ExprPtr* result) {
    if (!expr->is_Mul() || !old->is_Mul()) return false;
    const std::vector<ExprPtr>& target = expr->args();
    const std::vector<ExprPtr>& pat = old->args();
    if (pat.empty()) return false;
    std::vector<bool> used(target.size(), false);
    std::size_t oi = 0;
    ExprPtr ratio = one();
    if (pat[0]->is_Number()) {
        if (target.empty() || !target[0]->is_Number()) return false;
        ratio = div(target[0], pat[0]);
        used[0] = true;
        oi = 1;
    }
    for (; oi < pat.size(); ++oi) {
        bool found = false;
        for (std::size_t j = 0; j < target.size(); ++j) {
            if (used[j]) continue;
            if (eq(target[j], pat[oi])) {
                used[j] = true;
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    std::vector<ExprPtr> factors;
    if (!eq(ratio, one())) factors.push_back(ratio);
    factors.push_back(dummy);
    for (std::size_t j = 0; j < target.size(); ++j) {
        if (!used[j]) factors.push_back(target[j]);
    }
    *result = Mul::make(factors);
    return true;
}

ExprPtr collect_subs(const ExprPtr& expr, const ExprPtr& old,
                     const ExprPtr& dummy) {
    if (eq(expr, old)) return dummy;
    if (expr->is_Atom()) return expr;

    if (expr->is_Mul() && old->is_Mul()) {
        ExprPtr matched;
        if (collect_subs_mul_pattern(expr, old, dummy, &matched)) {
            return matched;
        }
    }

    if (expr->is_Pow()) {
        ExprPtr matched;
        if (collect_subs_pow_like(expr->args()[0], expr->args()[1], old,
                                  dummy, &matched)) {
            return matched;
        }
    } else if (expr->is_Exp()) {
        ExprPtr matched;
        if (collect_subs_pow_like(exp1(), expr->args()[0], old, dummy,
                                  &matched)) {
            return matched;
        }
    }

    std::vector<ExprPtr> args = expr->args();
    bool changed = false;
    std::vector<ExprPtr> new_args;
    new_args.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        ExprPtr r = collect_subs(args[i], old, dummy);
        if (!changed && !eq(r, args[i])) changed = true;
        new_args.push_back(r);
    }
    if (!changed) return expr;
    return collect_rebuild_node(expr, new_args);
}

ExprPtr collect_subs_multi(const ExprPtr& expr,
                           const std::vector<ExprPtr>& olds,
                           const std::vector<ExprPtr>& news) {
    for (std::size_t i = 0; i < olds.size(); ++i) {
        if (eq(expr, olds[i])) return news[i];
    }
    if (expr->is_Atom()) return expr;

    if (expr->is_Mul()) {
        for (std::size_t i = 0; i < olds.size(); ++i) {
            if (!olds[i]->is_Mul()) continue;
            ExprPtr matched;
            if (collect_subs_mul_pattern(expr, olds[i], news[i], &matched)) {
                return matched;
            }
        }
    }
    if (expr->is_Pow()) {
        for (std::size_t i = 0; i < olds.size(); ++i) {
            if (!olds[i]->is_Pow() && !olds[i]->is_Exp()) continue;
            ExprPtr matched;
            if (collect_subs_pow_like(expr->args()[0], expr->args()[1],
                                      olds[i], news[i], &matched)) {
                return matched;
            }
        }
    } else if (expr->is_Exp()) {
        for (std::size_t i = 0; i < olds.size(); ++i) {
            if (!olds[i]->is_Pow() && !olds[i]->is_Exp()) continue;
            ExprPtr matched;
            if (collect_subs_pow_like(exp1(), expr->args()[0], olds[i],
                                      news[i], &matched)) {
                return matched;
            }
        }
    }

    std::vector<ExprPtr> args = expr->args();
    bool changed = false;
    std::vector<ExprPtr> new_args;
    new_args.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        ExprPtr r = collect_subs_multi(args[i], olds, news);
        if (!changed && !eq(r, args[i])) changed = true;
        new_args.push_back(r);
    }
    if (!changed) return expr;
    return collect_rebuild_node(expr, new_args);
}

void collect_collect_symbol_names(const ExprPtr& e,
                                  std::set<std::string>* names) {
    if (e->is_Symbol()) {
        names->insert(static_cast<const Symbol&>(*e).name());
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        collect_collect_symbol_names(args[i], names);
    }
}

ExprPtr collect_fresh_dummy(const std::set<std::string>& used,
                            std::size_t* counter) {
    while (true) {
        std::string name = "__symcpp_collect_dummy_" +
                           std::to_string((*counter)++) + "__";
        if (used.find(name) == used.end()) {
            return Symbol::make(name);
        }
    }
}

// Parsed factor form used by collect()'s parse_term().
struct CollectParsedTerm {
    ExprPtr sexpr;
    ExprPtr rat_expo;
    ExprPtr sym_expo;  // null when absent
};

CollectParsedTerm collect_parse_term(const ExprPtr& expr) {
    CollectParsedTerm out;
    out.sexpr = expr;
    out.rat_expo = one();
    out.sym_expo.reset();
    if (expr->is_Pow()) {
        const ExprPtr& base = expr->args()[0];
        const ExprPtr& exp = expr->args()[1];
        out.sexpr = base;
        if (eq(base, exp1())) {
            if (exp->is_Rational()) {
                out.sexpr = exp1();
                out.rat_expo = exp;
            } else if (exp->is_Mul()) {
                std::pair<ExprPtr, ExprPtr> cm =
                    collect_as_coeff_mul(exp, true);
                out.sexpr = exp::make(cm.second);
                out.rat_expo = cm.first;
            }
        } else if (exp->is_Number()) {
            out.rat_expo = exp;
        } else {
            std::pair<ExprPtr, ExprPtr> cm = collect_as_coeff_mul(exp, false);
            if (cm.first->is_Number()) {
                out.rat_expo = cm.first;
                out.sym_expo = cm.second;
            } else {
                out.sym_expo = exp;
            }
        }
    } else if (expr->is_Exp()) {
        const ExprPtr& arg = expr->args()[0];
        if (arg->is_Rational()) {
            out.sexpr = exp1();
            out.rat_expo = arg;
        } else if (arg->is_Mul()) {
            std::pair<ExprPtr, ExprPtr> cm =
                collect_as_coeff_mul(arg, true);
            out.sexpr = exp::make(cm.second);
            out.rat_expo = cm.first;
        }
    }
    return out;
}

bool collect_sym_expo_eq(const ExprPtr& a, const ExprPtr& b) {
    if (!a && !b) return true;
    if (!a || !b) return false;
    return eq(a, b);
}

// Expr.match(elem) in the absence of Wild nodes is structural equality on
// the parsed base, with symbolic exponents compared structurally as well.
bool collect_parsed_match(const ExprPtr& term_base, const ExprPtr& pattern_base) {
    return eq(term_base, pattern_base);
}

// parse_expression() of radsimp.py.  `exact` follows upstream: only the
// False mode negotiates approximate exponents; True and None require exact
// rational exponents.
bool collect_parse_expression(const std::vector<CollectParsedTerm>& terms,
                              const ExprPtr& pattern, CollectExact exact,
                              std::vector<CollectParsedTerm>* remaining,
                              std::vector<CollectParsedTerm>* elems) {
    std::vector<ExprPtr> pattern_args = mul_args(pattern);
    if (terms.size() < pattern_args.size()) return false;
    std::vector<CollectParsedTerm> parsed_pattern;
    parsed_pattern.reserve(pattern_args.size());
    for (std::size_t i = 0; i < pattern_args.size(); ++i) {
        parsed_pattern.push_back(collect_parse_term(pattern_args[i]));
    }
    std::vector<bool> alive(terms.size(), true);
    elems->clear();
    for (std::size_t p = 0; p < parsed_pattern.size(); ++p) {
        const CollectParsedTerm& pe = parsed_pattern[p];
        if (pe.sexpr->is_Number() && eq(pe.rat_expo, one()) && !pe.sym_expo) {
            continue;
        }
        bool found = false;
        for (std::size_t j = 0; j < terms.size(); ++j) {
            if (!alive[j]) continue;
            const CollectParsedTerm& t = terms[j];
            if (!collect_parsed_match(t.sexpr, pe.sexpr)) continue;
            if (!collect_sym_expo_eq(t.sym_expo, pe.sym_expo)) continue;
            if (exact != CollectExactFalse &&
                !eq(pe.rat_expo, t.rat_expo)) {
                continue;
            }
            elems->push_back(t);
            alive[j] = false;
            found = true;
            break;
        }
        if (!found) return false;
    }
    remaining->clear();
    for (std::size_t j = 0; j < terms.size(); ++j) {
        if (alive[j]) remaining->push_back(terms[j]);
    }
    return true;
}

ExprPtr collect_parsed_expr(const std::vector<CollectParsedTerm>& terms) {
    std::vector<ExprPtr> args;
    args.reserve(terms.size());
    for (std::size_t i = 0; i < terms.size(); ++i) {
        const CollectParsedTerm& t = terms[i];
        ExprPtr exp = t.rat_expo;
        if (t.sym_expo) exp = mul(exp, t.sym_expo);
        if (eq(exp, one())) {
            args.push_back(t.sexpr);
        } else {
            args.push_back(Pow::make(t.sexpr, exp));
        }
    }
    if (args.empty()) return one();
    if (args.size() == 1) return args[0];
    return Mul::make(args);
}

struct CollectEntry {
    ExprPtr key;
    std::vector<ExprPtr> coeffs;
};

struct CollectRun {
    ExprPtr value;
    CollectDictionary dict;
};

bool collect_is_pattern_symbol_like(const ExprPtr& s) {
    if (s->is_Symbol()) return true;
    return negate_expr(s)->is_Symbol();
}

CollectRun collect_run(const ExprPtr& expr_in,
                       const std::vector<ExprPtr>& syms_in,
                       const CollectOptions& options, bool evaluate) {
    std::vector<ExprPtr> syms = syms_in;
    CollectOptions opts = options;

    // replace syms[i] by Dummy if it is not x or -x (no Wild in this core)
    std::vector<std::size_t> nonsym_idx;
    for (std::size_t i = 0; i < syms.size(); ++i) {
        if (!collect_is_pattern_symbol_like(syms[i])) nonsym_idx.push_back(i);
    }
    if (!nonsym_idx.empty()) {
        std::set<std::string> used_names;
        collect_collect_symbol_names(expr_in, &used_names);
        for (std::size_t i = 0; i < syms.size(); ++i) {
            collect_collect_symbol_names(syms[i], &used_names);
        }
        std::size_t counter = 0;
        std::vector<ExprPtr> dummies;
        std::vector<ExprPtr> originals;
        std::vector<ExprPtr> sub_syms = syms;
        for (std::size_t k = 0; k < nonsym_idx.size(); ++k) {
            std::size_t idx = nonsym_idx[k];
            ExprPtr d = collect_fresh_dummy(used_names, &counter);
            used_names.insert(static_cast<const Symbol&>(*d).name());
            dummies.push_back(d);
            originals.push_back(syms[idx]);
            sub_syms[idx] = d;
        }
        ExprPtr sub_expr = collect_subs_multi(expr_in, originals, dummies);
        CollectRun rv = collect_run(sub_expr, sub_syms, opts, evaluate);
        if (evaluate) {
            rv.value = collect_replace_exact(rv.value, dummies, originals);
        } else {
            for (std::size_t i = 0; i < rv.dict.size(); ++i) {
                rv.dict[i].first = collect_replace_exact(
                    rv.dict[i].first, dummies, originals);
                rv.dict[i].second = collect_replace_exact(
                    rv.dict[i].second, dummies, originals);
            }
            std::sort(rv.dict.begin(), rv.dict.end(),
                      [](const CollectTerm& a, const CollectTerm& b) {
                          return detail::sort_key_cmp(a.first, b.first) < 0;
                      });
        }
        return rv;
    }

    // exact=None discovery of compound generators (before evaluation).
    if (opts.exact == CollectExactNone) {
        std::vector<ExprPtr> extra;
        std::vector<ExprPtr> add_terms;
        if (expr_in->is_Add()) {
            add_terms = expr_in->args();
        } else {
            add_terms.push_back(expr_in);
        }
        for (std::size_t i = 0; i < add_terms.size(); ++i) {
            const ExprPtr& term = add_terms[i];
            if (!collect_has_any(term, syms) ||
                collect_eq_in_vec(term, syms)) {
                continue;
            }
            ExprPtr g;
            if (!term->is_Mul()) {
                g = term;
            } else {
                std::vector<ExprPtr> dep;
                const std::vector<ExprPtr>& factors = term->args();
                for (std::size_t k = 0; k < factors.size(); ++k) {
                    if (collect_has_any(factors[k], syms)) {
                        dep.push_back(factors[k]);
                    }
                }
                if (dep.empty()) {
                    g = term;
                } else if (dep.size() == 1) {
                    g = dep[0];
                } else {
                    g = Mul::from_canonical_args(dep);
                }
            }
            if (!collect_eq_in_vec(g, syms) &&
                !collect_eq_in_vec(g, extra)) {
                extra.push_back(g);
            }
        }
        bool simple = true;
        for (std::size_t i = 0; i < extra.size(); ++i) {
            if (!extra[i]->is_Pow() ||
                !collect_eq_in_vec(extra[i]->args()[0], syms)) {
                simple = false;
                break;
            }
        }
        std::sort(extra.begin(), extra.end(), OrderedLess());
        for (std::size_t i = 0; i < extra.size(); ++i) {
            if (!collect_eq_in_vec(extra[i], syms)) syms.push_back(extra[i]);
        }
        if (!simple) {
            CollectOptions recursive = opts;
            recursive.exact = CollectExactFalse;
            return collect_run(expr_in, syms, recursive, evaluate);
        }
    }

    ExprPtr expr = expr_in;
    if (evaluate) {
        if (expr->is_Add()) {
            std::vector<ExprPtr> terms;
            const std::vector<ExprPtr>& args = expr->args();
            terms.reserve(args.size());
            for (std::size_t i = 0; i < args.size(); ++i) {
                terms.push_back(collect_run(args[i], syms, opts, true).value);
            }
            expr = make_add_or_zero(terms);
        } else if (expr->is_Mul()) {
            std::vector<ExprPtr> factors;
            const std::vector<ExprPtr>& args = expr->args();
            factors.reserve(args.size());
            for (std::size_t i = 0; i < args.size(); ++i) {
                factors.push_back(collect_run(args[i], syms, opts, true).value);
            }
            CollectRun out;
            out.value = Mul::make(factors);
            return out;
        } else if (expr->is_Pow()) {
            ExprPtr base = collect_run(expr->args()[0], syms, opts, true).value;
            CollectRun out;
            out.value = Pow::make(base, expr->args()[1]);
            return out;
        }
    }

    // syms = [expand_power_base(i, deep=False) for i in syms]
    for (std::size_t i = 0; i < syms.size(); ++i) {
        syms[i] = expand_power_base(syms[i], false, false);
    }

    // Order terms are not represented in the current core; the
    // distribute_order_term switch is accepted for signature compatibility.
    std::vector<ExprPtr> summa;
    if (expr->is_Add()) {
        const std::vector<ExprPtr>& args = expr->args();
        summa.reserve(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            summa.push_back(expand_power_base(args[i], false, false));
        }
    } else {
        summa.push_back(expand_power_base(expr, false, false));
    }

    std::vector<CollectEntry> collected;
    ExprPtr disliked = zero();
    for (std::size_t pi = 0; pi < summa.size(); ++pi) {
        const ExprPtr& product = summa[pi];
        std::vector<ExprPtr> args = commutative_factors(product);
        std::sort(args.begin(), args.end(), OrderedLess());
        std::vector<CollectParsedTerm> terms;
        terms.reserve(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            terms.push_back(collect_parse_term(args[i]));
        }
        bool matched = false;
        for (std::size_t si = 0; si < syms.size(); ++si) {
            std::vector<CollectParsedTerm> remaining;
            std::vector<CollectParsedTerm> elems;
            if (!collect_parse_expression(terms, syms[si], opts.exact,
                                          &remaining, &elems)) {
                continue;
            }
            ExprPtr index = collect_parsed_expr(elems);
            ExprPtr rest = collect_parsed_expr(remaining);
            ExprPtr coeff = expand_power_base(rest, false, false);
            index = expand_power_base(index, false, false);
            bool inserted = false;
            for (std::size_t ci = 0; ci < collected.size(); ++ci) {
                if (eq(collected[ci].key, index)) {
                    collected[ci].coeffs.push_back(coeff);
                    inserted = true;
                    break;
                }
            }
            if (!inserted) {
                CollectEntry entry;
                entry.key = index;
                entry.coeffs.push_back(coeff);
                collected.push_back(entry);
            }
            matched = true;
            break;
        }
        if (!matched) {
            disliked = Add::make(std::vector<ExprPtr>{disliked, product});
        }
    }

    // collected = {k: Add(*v) for k, v in collected.items()}
    std::vector<ExprPtr> values;
    values.reserve(collected.size());
    for (std::size_t ci = 0; ci < collected.size(); ++ci) {
        values.push_back(make_add_or_zero(collected[ci].coeffs));
    }
    if (!collect_is_zero(disliked)) {
        bool found_one = false;
        for (std::size_t ci = 0; ci < collected.size(); ++ci) {
            if (eq(collected[ci].key, one())) {
                values[ci] = disliked;
                found_one = true;
                break;
            }
        }
        if (!found_one) {
            CollectEntry entry;
            entry.key = one();
            collected.push_back(entry);
            values.push_back(disliked);
        }
    }
    if (opts.func) {
        for (std::size_t ci = 0; ci < values.size(); ++ci) {
            values[ci] = opts.func(values[ci]);
        }
    }

    if (evaluate) {
        std::vector<ExprPtr> out_terms;
        out_terms.reserve(collected.size());
        for (std::size_t ci = 0; ci < collected.size(); ++ci) {
            out_terms.push_back(mul(collected[ci].key, values[ci]));
        }
        CollectRun out;
        out.value = make_add_or_zero(out_terms);
        return out;
    }

    CollectRun out;
    out.dict.reserve(collected.size());
    for (std::size_t ci = 0; ci < collected.size(); ++ci) {
        out.dict.push_back(std::make_pair(collected[ci].key, values[ci]));
    }
    std::sort(out.dict.begin(), out.dict.end(),
              [](const CollectTerm& a, const CollectTerm& b) {
                  return detail::sort_key_cmp(a.first, b.first) < 0;
              });
    return out;
}

std::vector<ExprPtr> collect_norm_syms(const ExprPtr& sym) {
    std::vector<ExprPtr> syms;
    syms.push_back(sym);
    return syms;
}

ExprPtr rcollect_impl(const ExprPtr& expr,
                      const std::vector<ExprPtr>& syms) {
    if (expr->is_Atom() || !collect_has_any(expr, syms)) {
        return expr;
    }
    std::vector<ExprPtr> args = expr->args();
    std::vector<ExprPtr> new_args;
    new_args.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        new_args.push_back(rcollect_impl(args[i], syms));
    }
    ExprPtr rebuilt = collect_rebuild_node(expr, new_args);
    if (rebuilt->is_Add()) {
        CollectOptions opts;
        return collect_run(rebuilt, syms, opts, true).value;
    }
    return rebuilt;
}

std::vector<ExprPtr> cc_mul_args(const ExprPtr& e) {
    if (e->is_Mul()) return e->args();
    return std::vector<ExprPtr>{e};
}

std::vector<ExprPtr> cc_add_args(const ExprPtr& e) {
    if (e->is_Add()) return e->args();
    return std::vector<ExprPtr>{e};
}

ExprPtr cc_unevaluated_add(const std::vector<ExprPtr>& args) {
    std::vector<ExprPtr> work(args.begin(), args.end());
    std::vector<ExprPtr> nonnums;
    ExprPtr co = zero();
    for (std::size_t i = 0; i < work.size(); ++i) {
        const ExprPtr& a = work[i];
        if (a->is_Add()) {
            work.insert(work.end(), a->args().begin(), a->args().end());
        } else if (a->is_Number()) {
            co = add(co, a);
        } else {
            nonnums.push_back(a);
        }
    }
    std::sort(nonnums.begin(), nonnums.end(), detail::BasicCompareLess());
    std::vector<ExprPtr> out;
    if (!eq(co, zero())) out.push_back(co);
    out.insert(out.end(), nonnums.begin(), nonnums.end());
    if (out.empty()) return zero();
    if (out.size() == 1) return out[0];
    return Add::from_canonical_args(out);
}

ExprPtr cc_collect_const_impl(const ExprPtr& expr_in, std::vector<ExprPtr> vars,
                              bool recurse, bool numbers) {
    if (!expr_in) throw BaseCoreError("collect_const: null expression");
    for (std::size_t i = 0; i < vars.size(); ++i) {
        if (!vars[i]) {
            throw BaseCoreError("collect_const: variable must not be null");
        }
    }
    if (!expr_in->is_Add()) return expr_in;
    ExprPtr expr = expr_in;

    if (vars.empty()) {
        recurse = true;
        std::set<ExprPtr, detail::BasicCompareLess> seen;
        for (const ExprPtr& a : expr->args()) {
            std::vector<ExprPtr> factors = cc_mul_args(a);
            for (const ExprPtr& m : factors) {
                if (expr_is_number(*m)) seen.insert(m);
            }
        }
        vars.assign(seen.begin(), seen.end());
    } else if (recurse) {
        // Explicit vars never recurse in upstream.
        recurse = false;
    }
    if (!numbers) {
        std::vector<ExprPtr> filtered;
        for (const ExprPtr& v : vars) {
            if (!v->is_Number()) filtered.push_back(v);
        }
        vars.swap(filtered);
    }
    // ordered(vars): node count, then default_sort_key, deduplicated.
    std::sort(vars.begin(), vars.end(), OrderedLess());
    std::vector<ExprPtr> unique_vars;
    for (const ExprPtr& v : vars) {
        if (unique_vars.empty() || !eq(unique_vars.back(), v)) {
            unique_vars.push_back(v);
        }
    }
    vars.swap(unique_vars);

    for (std::size_t vi = 0; vi < vars.size(); ++vi) {
        const ExprPtr v = vars[vi];
        detail::Factors Fv(v);
        std::map<ExprPtr, std::vector<ExprPtr>, OrderedLess> terms;
        for (const ExprPtr& m : cc_add_args(expr)) {
            detail::Factors f(m);
            std::pair<detail::Factors, detail::Factors> qr = f.div(Fv);
            if (qr.second.is_one()) {
                bool bad = false;
                for (std::map<ExprPtr, ExprPtr, detail::BasicCompareLess>::
                         const_iterator it = qr.first.factors().begin();
                     it != qr.first.factors().end(); ++it) {
                    std::map<ExprPtr, ExprPtr, detail::BasicCompareLess>::
                        const_iterator was = f.factors().find(it->first);
                    if (was != f.factors().end() && was->second->is_Integer() &&
                        !it->second->is_Integer()) {
                        bad = true;
                        break;
                    }
                }
                if (!bad) {
                    terms[v].push_back(qr.first.as_expr());
                    continue;
                }
            }
            terms[one()].push_back(m);
        }

        std::vector<ExprPtr> args;
        bool hit = false;
        bool uneval = false;
        for (std::map<ExprPtr, std::vector<ExprPtr>, OrderedLess>::iterator it =
                 terms.begin();
             it != terms.end(); ++it) {
            const ExprPtr k = it->first;
            std::vector<ExprPtr> vv = it->second;
            if (eq(k, one())) {
                args.insert(args.end(), vv.begin(), vv.end());
                continue;
            }
            ExprPtr val;
            if (vv.size() > 1) {
                val = Add::make(vv);
                hit = true;
                if (recurse && !eq(val, expr)) vars.push_back(val);
            } else if (!vv.empty()) {
                val = vv[0];
            } else {
                continue;
            }
            if (numbers && k->is_Number() && val->is_Add()) {
                args.push_back(detail::factors_keep_coeff(k, val, true, true));
                uneval = true;
            } else {
                args.push_back(mul(k, val));
            }
        }
        if (hit) {
            expr = uneval ? cc_unevaluated_add(args) : Add::make(args);
            if (!expr->is_Add()) break;
        }
    }
    return expr;
}

}  // namespace

ExprPtr collect_const(const ExprPtr& expr) {
    return cc_collect_const_impl(expr, std::vector<ExprPtr>(), true, true);
}

ExprPtr collect_const(const ExprPtr& expr, const ExprPtr& var, bool numbers) {
    std::vector<ExprPtr> vars;
    vars.push_back(var);
    return cc_collect_const_impl(expr, vars, false, numbers);
}

ExprPtr collect_const(const ExprPtr& expr, const std::vector<ExprPtr>& vars,
                      bool numbers) {
    return cc_collect_const_impl(expr, vars, false, numbers);
}

ExprPtr collect(const ExprPtr& expr, const ExprPtr& sym,
                const CollectOptions& options) {
    if (!expr) throw BaseCoreError("collect: null expression");
    if (!sym) throw BaseCoreError("collect: symbol must not be null");
    return collect(expr, collect_norm_syms(sym), options);
}

ExprPtr collect(const ExprPtr& expr, const std::vector<ExprPtr>& syms,
                const CollectOptions& options) {
    if (!expr) throw BaseCoreError("collect: null expression");
    for (std::size_t i = 0; i < syms.size(); ++i) {
        if (!syms[i]) {
            throw BaseCoreError("collect: symbol must not be null");
        }
    }
    return collect_run(expr, syms, options, true).value;
}

CollectDictionary collect_dict(const ExprPtr& expr, const ExprPtr& sym,
                               const CollectOptions& options) {
    if (!expr) throw BaseCoreError("collect_dict: null expression");
    if (!sym) throw BaseCoreError("collect_dict: symbol must not be null");
    return collect_dict(expr, collect_norm_syms(sym), options);
}

CollectDictionary collect_dict(const ExprPtr& expr,
                               const std::vector<ExprPtr>& syms,
                               const CollectOptions& options) {
    if (!expr) throw BaseCoreError("collect_dict: null expression");
    for (std::size_t i = 0; i < syms.size(); ++i) {
        if (!syms[i]) {
            throw BaseCoreError("collect_dict: symbol must not be null");
        }
    }
    return collect_run(expr, syms, options, false).dict;
}

ExprPtr rcollect(const ExprPtr& expr, const ExprPtr& sym) {
    if (!expr) throw BaseCoreError("rcollect: null expression");
    if (!sym) throw BaseCoreError("rcollect: symbol must not be null");
    return rcollect(expr, collect_norm_syms(sym));
}

ExprPtr rcollect(const ExprPtr& expr, const std::vector<ExprPtr>& syms) {
    if (!expr) throw BaseCoreError("rcollect: null expression");
    for (std::size_t i = 0; i < syms.size(); ++i) {
        if (!syms[i]) {
            throw BaseCoreError("rcollect: symbol must not be null");
        }
    }
    return rcollect_impl(expr, syms);
}


namespace {

ExprPtr rad_rebuild_node(const ExprPtr& e, const std::vector<ExprPtr>& args) {
    if (e->is_Add()) return Add::make(args);
    if (e->is_Mul()) return Mul::make(args);
    if (e->is_Pow()) return pow(args[0], args[1]);
    if (e->is_Exp()) return exp::make(args[0]);
    if (e->is_Log()) return log::make(args[0]);
    switch (e->kind()) {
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
        case NodeKind_Binomial:
            return binomial::make(args[0], args[1]);
        default:
            return e;
    }
}

ExprPtr rad_negate(const ExprPtr& e) {
    if (e->is_Add()) {
        std::vector<ExprPtr> t;
        t.reserve(e->args().size());
        for (const ExprPtr& a : e->args()) t.push_back(rad_negate(a));
        return Add::make(t);
    }
    return mul(negative_one(), e);
}

ExprPtr rad_mul_all(const std::vector<ExprPtr>& v) {
    if (v.empty()) return one();
    if (v.size() == 1) return v[0];
    return Mul::make(v);
}

ExprPtr rad_raw_mul(std::vector<ExprPtr> v) {
    std::vector<ExprPtr> cargs;
    ExprPtr co = one();
    std::vector<ExprPtr> work(v.begin(), v.end());
    for (std::size_t i = 0; i < work.size(); ++i) {
        const ExprPtr& a = work[i];
        if (!a) continue;
        if (a->is_Mul()) {
            const std::vector<ExprPtr>& nested = a->args();
            work.insert(work.end(), nested.begin(), nested.end());
        } else if (a->is_Number()) {
            co = mul(co, a);
        } else {
            cargs.push_back(a);
        }
    }
    std::sort(cargs.begin(), cargs.end(), detail::BasicCompareLess());
    if (!eq(co, one())) {
        cargs.insert(cargs.begin(), co);
    }
    if (cargs.empty()) return one();
    if (cargs.size() == 1) return cargs[0];
    return Mul::from_canonical_args(cargs);
}

ExprPtr rad_add_all(const std::vector<ExprPtr>& v) {
    if (v.empty()) return zero();
    if (v.size() == 1) return v[0];
    return Add::make(v);
}

std::pair<ExprPtr, ExprPtr> rad_as_coeff_add(const ExprPtr& e) {
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        if (!args.empty() && args[0]->is_Number()) {
            if (args.size() == 1) return std::make_pair(args[0], zero());
            std::vector<ExprPtr> rest(args.begin() + 1, args.end());
            return std::make_pair(args[0], Add::make(rest));
        }
        return std::make_pair(zero(), e);
    }
    if (e->is_Number()) return std::make_pair(e, zero());
    return std::make_pair(zero(), e);
}

bool rad_has_symbol(const ExprPtr& e) {
    if (e->is_Symbol()) return true;
    for (const ExprPtr& a : e->args()) {
        if (rad_has_symbol(a)) return true;
    }
    return false;
}

bool rad_contains_zero_or_zoo(const ExprPtr& e) {
    if (e->is_ComplexInfinity()) return true;
    if (e->is_Rational() && detail::rat_is_zero(e)) return true;
    for (const ExprPtr& a : e->args()) {
        if (rad_contains_zero_or_zoo(a)) return true;
    }
    return false;
}

bool rad_q_equal(const ExprPtr& e, long long num) {
    if (!is_rational_expr(e)) return false;
    cpp_int p, q;
    detail::rat_parts(e, p, q);
    return p == num && q == 1;
}

bool rad_pow2_check(const ExprPtr& d, bool log2, bool symbolic) {
    if (!d->is_Pow()) return false;
    const ExprPtr& e = d->args()[1];
    if (e->is_Rational()) {
        cpp_int p, q;
        detail::rat_parts(e, p, q);
        if (q == 2) return true;
    }
    if (symbolic) {
        ExprPtr de = denom(e, false);
        if (rad_q_equal(de, 2)) return true;
    }
    if (!log2) return false;
    cpp_int q = 1;
    if (e->is_Rational()) {
        cpp_int p;
        detail::rat_parts(e, p, q);
    } else if (symbolic) {
        ExprPtr de = denom(e, false);
        if (de->is_Integer()) {
            cpp_int p;
            detail::rat_parts(de, p, q);
        }
    }
    if (q == 1) return false;
    // q is a positive integer; log2(q) integer iff q is a power of two.
    if (q <= 0) return false;
    cpp_int t = q;
    while (t > 1) {
        if ((t & 1) != 0) return false;
        t >>= 1;
    }
    return true;
}

ExprPtr rad_sqrt(const ExprPtr& e) { return pow(e, detail::make_rat(1, 2)); }

ExprPtr rad_num(const std::vector<std::pair<ExprPtr, ExprPtr> >& rterms) {
    std::size_t n = rterms.size();
    if (n == 1) return rad_sqrt(rterms[0].first);
    if (n == 2) {
        return sub(mul(rad_sqrt(rterms[0].first), rterms[0].second),
                   mul(rad_sqrt(rterms[1].first), rterms[1].second));
    }
    if (n == 3) {
        const ExprPtr& A = rterms[0].first;
        const ExprPtr& a = rterms[0].second;
        const ExprPtr& B = rterms[1].first;
        const ExprPtr& b = rterms[1].second;
        const ExprPtr& C = rterms[2].first;
        const ExprPtr& c = rterms[2].second;
        ExprPtr p1 = add(add(mul(rad_sqrt(A), a), mul(rad_sqrt(B), b)),
                        rad_negate(mul(rad_sqrt(C), c)));
        ExprPtr p2 = add(add(sub(mul(mul(mul(detail::make_int(2), rad_sqrt(A)),
                                           rad_sqrt(B)),
                                     mul(a, b)),
                                mul(A, mul(a, a))),
                            rad_negate(mul(B, mul(b, b)))),
                        mul(C, mul(c, c)));
        return mul(p1, p2);
    }
    if (n == 4) {
        const ExprPtr& A = rterms[0].first;
        const ExprPtr& a = rterms[0].second;
        const ExprPtr& B = rterms[1].first;
        const ExprPtr& b = rterms[1].second;
        const ExprPtr& C = rterms[2].first;
        const ExprPtr& c = rterms[2].second;
        const ExprPtr& D = rterms[3].first;
        const ExprPtr& d = rterms[3].second;
        ExprPtr p1 = add(sub(add(mul(rad_sqrt(A), a), mul(rad_sqrt(B), b)),
                            mul(rad_sqrt(C), c)),
                        rad_negate(mul(rad_sqrt(D), d)));
        ExprPtr p2a = add(add(add(sub(mul(mul(mul(detail::make_int(2),
                                                    rad_sqrt(A)),
                                             rad_sqrt(B)),
                                       mul(a, b)),
                                  mul(A, mul(a, a))),
                              rad_negate(mul(B, mul(b, b)))),
                          rad_negate(mul(mul(mul(detail::make_int(2),
                                                 rad_sqrt(C)),
                                            rad_sqrt(D)),
                                    mul(c, d)))),
                      add(mul(C, mul(c, c)), mul(D, mul(d, d))));
        ExprPtr term8 = mul(mul(mul(mul(mul(detail::make_int(-8),
                                             rad_sqrt(A)),
                                        rad_sqrt(B)),
                                   rad_sqrt(C)),
                              rad_sqrt(D)),
                            mul(mul(a, b), mul(c, d)));
        ExprPtr p3 = add(add(add(add(term8, mul(pow(A, detail::make_int(2)),
                                                pow(a, detail::make_int(4)))),
                                  rad_negate(mul(mul(mul(detail::make_int(2), A), B),
                                                 mul(pow(a, detail::make_int(2)),
                                                     pow(b, detail::make_int(2)))))),
                              rad_negate(mul(mul(mul(detail::make_int(2), A), C),
                                             mul(pow(a, detail::make_int(2)),
                                                 pow(c, detail::make_int(2)))))),
                          add(add(add(rad_negate(mul(mul(mul(detail::make_int(2), A), D),
                                                    mul(pow(a, detail::make_int(2)),
                                                        pow(d, detail::make_int(2))))),
                                      mul(pow(B, detail::make_int(2)),
                                          pow(b, detail::make_int(4)))),
                                  rad_negate(mul(mul(mul(detail::make_int(2), B), C),
                                                 mul(pow(b, detail::make_int(2)),
                                                     pow(c, detail::make_int(2)))))),
                              add(add(rad_negate(mul(mul(mul(detail::make_int(2), B), D),
                                                     mul(pow(b, detail::make_int(2)),
                                                         pow(d, detail::make_int(2))))),
                                      mul(pow(C, detail::make_int(2)),
                                          pow(c, detail::make_int(4)))),
                                  add(rad_negate(mul(mul(mul(detail::make_int(2), C), D),
                                                     mul(pow(c, detail::make_int(2)),
                                                         pow(d, detail::make_int(2))))),
                                      mul(pow(D, detail::make_int(2)),
                                          pow(d, detail::make_int(4)))))));
        return mul(mul(p1, p2a), p3);
    }
    return one();
}

ExprPtr radsimp_handle(const ExprPtr& expr, bool symbolic, int max_terms);

}  // namespace

namespace {

struct RadsimpKey {
    ExprPtr expr;
    bool symbolic;
    int max_terms;
};

struct RadsimpKeyHash {
    std::size_t operator()(const RadsimpKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        seed = hash_combine(seed, static_cast<std::size_t>(key.symbolic ? 1 : 0));
        return hash_combine(seed, static_cast<std::size_t>(key.max_terms));
    }
};

struct RadsimpKeyEq {
    bool operator()(const RadsimpKey& a, const RadsimpKey& b) const {
        return a.expr.get() == b.expr.get() && a.symbolic == b.symbolic &&
               a.max_terms == b.max_terms;
    }
};

typedef detail::MemoCache<RadsimpKey, ExprPtr, RadsimpKeyHash, RadsimpKeyEq>
    RadsimpCache;

RadsimpCache& radsimp_cache() {
    static RadsimpCache* cache = new RadsimpCache("radsimp");
    return *cache;
}

}  // namespace

ExprPtr radsimp(const ExprPtr& expr_in, bool symbolic, int max_terms) {
    if (!expr_in) throw BaseCoreError("radsimp: null expression");
    RadsimpKey key{expr_in, symbolic, max_terms};
    return detail::cached_expr(radsimp_cache(), key,
                               [&expr_in, symbolic, max_terms]() -> ExprPtr {
        std::pair<ExprPtr, ExprPtr> ca = rad_as_coeff_add(expr_in);
        ExprPtr coeff = ca.first;
        ExprPtr expr = ca.second;
        if (eq(expr, zero())) {
            return coeff;
        }
        std::pair<ExprPtr, ExprPtr> old = fraction(expr);
        ExprPtr handled = radsimp_handle(expr, symbolic, max_terms);
        std::pair<ExprPtr, ExprPtr> nd = fraction(handled);
        ExprPtr n = nd.first;
        ExprPtr d = nd.second;
        if (!eq(old.first, n) || !eq(old.second, d)) {
            if (!d->is_Atom()) {
                ExprPtr old_n = n;
                ExprPtr old_d = d;
                n = signsimp(n);
                d = signsimp(d);
                detail::Factors u(mul(n, pow(d, negative_one())));
                ExprPtr uexpr = u.as_expr();
                std::pair<ExprPtr, ExprPtr> nd2 = fraction(uexpr);
                n = nd2.first;
                d = nd2.second;
                if (eq(old.first, n) && eq(old.second, d)) {
                    n = old_n;
                    d = old_d;
                }
            }
            n = expand_mul(n);
            if (d->is_Number() || d->is_Add()) {
                ExprPtr expr_g = gcd_terms(
                    rad_raw_mul(std::vector<ExprPtr>{n, pow(d, negative_one())}));
                std::pair<ExprPtr, ExprPtr> nd2 = fraction(expr_g);
                ExprPtr n2 = signsimp(nd2.first);
                ExprPtr d2 = signsimp(nd2.second);
                if (d2->is_Number() ||
                    count_ops(d2) <= count_ops(d)) {
                    n = n2;
                    d = d2;
                }
            }
        }
        ExprPtr body = rad_raw_mul(
            std::vector<ExprPtr>{n, pow(d, negative_one())});
        if (eq(coeff, zero())) return body;
        return Add::make(std::vector<ExprPtr>{coeff, body});
    });
}

namespace {

ExprPtr radsimp_handle(const ExprPtr& expr, bool symbolic, int max_terms) {
    if (expr->is_Atom()) return expr;
    std::pair<ExprPtr, ExprPtr> nd = fraction(expr);
    ExprPtr n = nd.first;
    ExprPtr d = nd.second;
    if (d->is_Atom() && n->is_Atom()) return expr;
    if (!n->is_Atom()) {
        std::vector<ExprPtr> nargs;
        nargs.reserve(n->args().size());
        for (const ExprPtr& a : n->args()) {
            nargs.push_back(radsimp_handle(a, symbolic, max_terms));
        }
        n = rad_rebuild_node(n, nargs);
        return mul(n, radsimp_handle(div(one(), d), symbolic, max_terms));
    }
    if (!eq(n, one())) {
        return mul(n, radsimp_handle(div(one(), d), symbolic, max_terms));
    }
    if (d->is_Mul()) {
        std::vector<ExprPtr> parts;
        for (const ExprPtr& f : d->args()) {
            parts.push_back(radsimp_handle(div(one(), f), symbolic, max_terms));
        }
        return rad_mul_all(parts);
    }
    if (!symbolic && rad_has_symbol(d)) return expr;
    if (rad_pow2_check(d, false, symbolic)) {
        // sqrtdenest() is not part of this core slice; the trivial case
        // sqrt(integer)**Rational keeps d2 == d and falls through.
    } else if (d->is_Pow() &&
               (ask(d->args()[1], "integer") == Tri_True ||
                ask(d->args()[0], "positive") == Tri_True)) {
        return pow(radsimp_handle(div(one(), d->args()[0]), symbolic, max_terms),
                   d->args()[1]);
    }
    if (!(d->is_Add() || rad_pow2_check(d, false, symbolic))) {
        std::vector<ExprPtr> dargs;
        dargs.reserve(d->args().size());
        for (const ExprPtr& a : d->args()) {
            dargs.push_back(radsimp_handle(a, symbolic, max_terms));
        }
        return div(one(), rad_rebuild_node(d, dargs));
    }

    bool keep = true;
    d = mexpand(d);
    if (d->is_Atom()) return div(one(), d);
    if (expr_is_number(*d)) {
        // nsimplify() is not part of this core slice.
    }
    while (true) {
        std::map<ExprPtr, std::vector<ExprPtr>, detail::BasicCompareLess>
            collected;
        std::vector<ExprPtr> dterms = d->is_Add()
                                          ? d->args()
                                          : std::vector<ExprPtr>{d};
        for (const ExprPtr& m : dterms) {
            std::vector<ExprPtr> p2;
            std::vector<ExprPtr> other;
            std::vector<ExprPtr> factors =
                m->is_Mul() ? m->args() : std::vector<ExprPtr>{m};
            for (const ExprPtr& i : factors) {
                if (rad_pow2_check(i, true, symbolic)) {
                    if (i->is_Pow() &&
                        rad_q_equal(i->args()[1], 1)) {
                        p2.push_back(i->args()[0]);
                    } else if (i->is_Pow() &&
                               i->args()[1]->is_Rational() &&
                               rad_q_equal(mul(detail::make_int(2), i->args()[1]), 1)) {
                        p2.push_back(i->args()[0]);
                    } else if (i->is_Pow()) {
                        p2.push_back(pow(i->args()[0],
                                         mul(detail::make_int(2), i->args()[1])));
                    }
                } else if (i->is_ImaginaryUnit()) {
                    p2.push_back(negative_one());
                } else {
                    other.push_back(i);
                }
            }
            ExprPtr key = rad_mul_all(p2);
            ExprPtr val = rad_mul_all(other);
            collected[key].push_back(val);
        }
        std::vector<std::pair<ExprPtr, ExprPtr> > rterms;
        std::vector<ExprPtr> keys;
        for (std::map<ExprPtr, std::vector<ExprPtr>,
                      detail::BasicCompareLess>::const_iterator it =
                 collected.begin();
             it != collected.end(); ++it) {
            keys.push_back(it->first);
        }
        std::sort(keys.begin(), keys.end(), OrderedLess());
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const std::vector<ExprPtr>& vals = collected[keys[i]];
            rterms.push_back(std::make_pair(keys[i], rad_add_all(vals)));
        }
        // Upstream ordered() uses node_count then default_sort_key; the key
        // One always sorts first, so nrad = len - 1 when it is present.
        std::size_t nrad = rterms.size();
        for (std::size_t i = 0; i < rterms.size(); ++i) {
            if (eq(rterms[i].first, one())) {
                --nrad;
                break;
            }
        }
        if (nrad < 1) break;
        if (static_cast<int>(nrad) > max_terms) {
            keep = false;
            break;
        }
        if (rterms.size() > 4) {
            bool numeric_surds = true;
            for (std::size_t i = 0; i < rterms.size(); ++i) {
                if (!rterms[i].first->is_Integer()) {
                    numeric_surds = false;
                    break;
                }
                ExprPtr y2 = pow(rterms[i].second, detail::make_int(2));
                if (!is_rational_expr(y2)) {
                    numeric_surds = false;
                    break;
                }
            }
            if (numeric_surds) {
                std::vector<ExprPtr> radical_terms;
                for (std::size_t i = 0; i < rterms.size(); ++i) {
                    radical_terms.push_back(
                        mul(rad_sqrt(rterms[i].first), rterms[i].second));
                }
                std::pair<ExprPtr, ExprPtr> rr =
                    rad_rationalize(one(), rad_add_all(radical_terms));
                n = mul(n, rr.first);
                d = rr.second;
            } else {
                keep = false;
            }
            break;
        }
        ExprPtr num = powsimp(rad_num(rterms));
        n = mul(n, num);
        d = mul(d, num);
        d = powdenest(mexpand(d), symbolic);
        if (rad_contains_zero_or_zoo(d)) return expr;
        if (d->is_Atom()) break;
    }
    if (!keep) return expr;
    return rad_raw_mul(std::vector<ExprPtr>{n, pow(d, negative_one())});
}

}  // namespace

}  // namespace symcpp
