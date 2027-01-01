// SymC++ series/limits.cpp
#include "symcpp/series/limits.hpp"

#include <string>
#include <utility>

#include "symcpp/core/add.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/simplify.hpp"

namespace symcpp {
namespace {

std::string sym_name(const ExprPtr& s) {
    if (!s || !s->is_Symbol()) throw LimitError("limit: variable must be a Symbol");
    return static_cast<const Symbol*>(s.get())->name();
}

bool contains_complex_infinity(const ExprPtr& e) {
    if (!e) return false;
    if (e->kind() == NodeKind_ComplexInfinity) return true;
    for (std::size_t i = 0; i < e->args().size(); ++i)
        if (contains_complex_infinity(e->args()[i])) return true;
    return false;
}

bool contains_zero_base_pow(const ExprPtr& e) {
    if (!e) return false;
    if (e->is_Pow() && eq(e->args()[0], zero())) return true;
    for (std::size_t i = 0; i < e->args().size(); ++i)
        if (contains_zero_base_pow(e->args()[i])) return true;
    return false;
}

ExprPtr subst(const ExprPtr& e, const std::string& name, const ExprPtr& v) {
    if (!e) return e;
    if (e->is_Symbol()) {
        if (static_cast<const Symbol*>(e.get())->name() == name) return v;
        return e;
    }
    switch (e->kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
            return e;
        case NodeKind_Add: {
            ExprPtr r = zero();
            for (auto& a : e->args()) r = add(r, subst(a, name, v));
            return r;
        }
        case NodeKind_Mul: {
            ExprPtr r = one();
            for (auto& a : e->args()) r = mul(r, subst(a, name, v));
            return r;
        }
        case NodeKind_Pow: {
            ExprPtr b = subst(e->args()[0], name, v);
            ExprPtr ex = subst(e->args()[1], name, v);
            if (contains_complex_infinity(b) || contains_complex_infinity(ex)) {
                throw LimitError(
                    "limit: substitution produced ComplexInfinity in a power "
                    "(infinite/indeterminate boundary outside this slice)");
            }
            if (eq(b, zero()) && eq(ex, zero())) {
                throw LimitError(
                    "limit: 0**0 indeterminate form is outside this slice");
            }
            return pow(b, ex);
        }
        case NodeKind_Exp: {
            ExprPtr a = subst(e->args()[0], name, v);
            if (contains_complex_infinity(a)) {
                throw LimitError(
                    "limit: exp argument became infinite at the limit point "
                    "(outside finite slice)");
            }
            return exp::make(a);
        }
        case NodeKind_Log: {
            ExprPtr a = subst(e->args()[0], name, v);
            if (contains_complex_infinity(a) || eq(a, zero())) {
                throw LimitError(
                    "limit: log at zero/infinity is a divergent or branch "
                    "boundary outside this slice");
            }
            return log::make(a);
        }
        default:
            throw LimitError("limit: unsupported node " + printing::sstr(e));
    }
}

// Split an expression into numerator/denominator symbolic pair.
std::pair<ExprPtr, ExprPtr> split(const ExprPtr& e) {
    if (e->is_Pow()) {
        const ExprPtr& ex = e->args()[1];
        if (ex->is_Integer()) {
            long long n = std::stoll(static_cast<const Rational&>(*ex).p_str());
            if (n < 0) return std::make_pair(one(), pow(e->args()[0], Integer::make(-n)));
        }
        return std::make_pair(e, one());
    }
    if (e->is_Mul()) {
        ExprPtr num = one(), den = one();
        for (auto& f : e->args()) {
            auto p = split(f);
            num = mul(num, p.first);
            den = mul(den, p.second);
        }
        return std::make_pair(num, den);
    }
    if (e->is_Add()) {
        ExprPtr num = zero(), den = one();
        for (auto& t : e->args()) {
            auto p = split(t);
            num = add(mul(num, p.second), mul(p.first, den));
            den = mul(den, p.second);
        }
        return std::make_pair(num, den);
    }
    return std::make_pair(e, one());
}

ExprPtr diff(const ExprPtr& e, const std::string& name) {
    if (e->is_Symbol()) {
        return static_cast<const Symbol*>(e.get())->name() == name ? one() : zero();
    }
    switch (e->kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
            return zero();
        case NodeKind_Add: {
            ExprPtr r = zero();
            for (auto& a : e->args()) r = add(r, diff(a, name));
            return r;
        }
        case NodeKind_Mul: {
            ExprPtr r = zero();
            auto args = e->args();
            for (std::size_t i = 0; i < args.size(); ++i) {
                ExprPtr prod = diff(args[i], name);
                for (std::size_t j = 0; j < args.size(); ++j)
                    if (j != i) prod = mul(prod, args[j]);
                r = add(r, prod);
            }
            return r;
        }
        case NodeKind_Pow: {
            const ExprPtr& b = e->args()[0];
            const ExprPtr& ex = e->args()[1];
            if (ex->is_Integer()) {
                long long n = std::stoll(static_cast<const Rational&>(*ex).p_str());
                return mul(mul(Integer::make(n), pow(b, Integer::make(n - 1))), diff(b, name));
            }
            if (!ex->is_Rational()) {
                throw LimitError("limit: non-rational exponent derivative out of slice");
            }
            // rational constant exponent r: r * b**(r-1) * b'
            const Rational& ra = static_cast<const Rational&>(*ex);
            ExprPtr rm1 = Rational::make(std::stoll(ra.p_str()) - std::stoll(ra.q_str()),
                                         std::stoll(ra.q_str()));
            return mul(mul(ex, pow(b, rm1)), diff(b, name));
        }
        case NodeKind_Exp: {
            ExprPtr arg = e->args()[0];
            return mul(exp::make(arg), diff(arg, name));
        }
        case NodeKind_Log: {
            ExprPtr arg = e->args()[0];
            return div(diff(arg, name), arg);
        }
        default:
            throw LimitError("limit: unsupported node " + printing::sstr(e));
    }
}

bool is_zero_expr(const ExprPtr& e) {
    try {
        ExprPtr s = simplify(e);
        if (eq(s, zero())) return true;
        if (s->is_Rational()) return static_cast<const Rational&>(*s).p_str() == "0";
    } catch (const std::exception&) {
    }
    return eq(e, zero());
}

ExprPtr evaluate(const ExprPtr& e, const std::string& name, const ExprPtr& point) {
    try {
        ExprPtr r = subst(e, name, point);
        try { r = simplify(r); } catch (const std::exception&) {}
        if (contains_complex_infinity(r)) {
            throw LimitError("limit: infinite limit is outside this slice (no Infinity object)");
        }
        if (contains_zero_base_pow(r)) {
            throw LimitError(
                "limit: unevaluated zero-base power boundary outside this slice");
        }
        return r;
    } catch (const LimitError&) {
        throw;
    } catch (const std::exception& ex) {
        throw LimitError(std::string("limit: evaluation failed: ") + ex.what());
    }
}

}  // namespace

ExprPtr limit(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point,
              LimitDirection direction) {
    try {
    const std::string name = sym_name(symbol);
    if (!expr) throw LimitError("limit: null expression");
    if (!point || !point->is_Rational()) {
        throw LimitError(
            "limit: only finite rational limit points are supported in this slice");
    }
    (void)direction;  // finite rational functions / exp/log are two-sided here.
    std::pair<ExprPtr, ExprPtr> frac = split(expr);
    ExprPtr num = frac.first;
    ExprPtr den = frac.second;
    for (int iter = 0; iter < 12; ++iter) {
        ExprPtr nv = evaluate(num, name, point);
        ExprPtr dv = evaluate(den, name, point);
        if (!is_zero_expr(dv)) {
            ExprPtr res = evaluate(div(num, den), name, point);
            if (res && res->kind() == NodeKind_ComplexInfinity)
                throw LimitError("limit: infinite limit is outside this slice");
            return res;
        }
        if (is_zero_expr(nv)) {
            num = diff(num, name);
            den = diff(den, name);
            continue;
        }
        throw LimitError(
            "limit: divergent limit (+/-oo) is outside this slice (core has no Infinity)");
    }
    throw LimitError("limit: cancellation did not converge within 12 L'Hopital steps");
    } catch (const LimitError&) {
        throw;
    } catch (const std::exception& ex) {
        throw LimitError(std::string("limit: evaluation failed: ") + ex.what());
    }
}

ExprPtr limit_left(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point) {
    return limit(expr, symbol, point, LimitDirection::Left);
}
ExprPtr limit_right(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point) {
    return limit(expr, symbol, point, LimitDirection::Right);
}

}  // namespace symcpp
