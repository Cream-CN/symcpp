// SymC++ simplify/radsimp.cpp
// Port of fraction(), numer() and denom() from sympy/simplify/radsimp.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/simplify/radsimp.hpp"

#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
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

}  // namespace symcpp
