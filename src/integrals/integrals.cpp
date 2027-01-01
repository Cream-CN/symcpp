// SymC++ integrals/integrals.cpp
#include "symcpp/integrals/integrals.hpp"

#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/simplify.hpp"

namespace symcpp {
namespace {

bool has_symbol(const ExprPtr& e, const std::string& name) {
    if (!e) return false;
    if (e->is_Symbol()) return static_cast<const Symbol*>(e.get())->name() == name;
    for (auto& a : e->args()) if (has_symbol(a, name)) return true;
    return false;
}

std::string symbol_name(const ExprPtr& s) {
    if (!s || !s->is_Symbol()) throw IntegralError("integrate: variable must be a Symbol");
    return static_cast<const Symbol*>(s.get())->name();
}

// For linear expression a*x + b return (a, b) if linear in x; else false.
bool linear_coeffs(const ExprPtr& e, const std::string& name, ExprPtr* a, ExprPtr* b) {
    ExprPtr expanded;
    try { expanded = expand_mul(expand_multinomial(e, true), true); } catch (const std::exception&) { expanded = e; }
    if (!has_symbol(expanded, name)) { *a = zero(); *b = expanded; return true; }
    if (expanded->is_Symbol() && static_cast<const Symbol*>(expanded.get())->name() == name) {
        *a = one(); *b = zero(); return true;
    }
    if (expanded->is_Add()) {
        ExprPtr aa = zero(), bb = zero();
        for (auto& t : expanded->args()) {
            ExprPtr ta, tb;
            if (!linear_coeffs(t, name, &ta, &tb)) return false;
            aa = add(aa, ta); bb = add(bb, tb);
        }
        *a = aa; *b = bb; return true;
    }
    if (expanded->is_Mul()) {
        ExprPtr coeff = one(), varpart = nullptr;
        for (auto& f : expanded->args()) {
            if (has_symbol(f, name)) {
                if (varpart) return false;
                varpart = f;
            } else coeff = mul(coeff, f);
        }
        if (!varpart) { *a = zero(); *b = expanded; return true; }
        ExprPtr va, vb;
        if (!linear_coeffs(varpart, name, &va, &vb)) return false;
        *a = mul(coeff, va); *b = mul(coeff, vb); return true;
    }
    if (expanded->is_Pow()) {
        const ExprPtr& base = expanded->args()[0];
        const ExprPtr& ex = expanded->args()[1];
        if (base->is_Symbol() && static_cast<const Symbol*>(base.get())->name() == name) {
            if (ex->is_Rational()) {
                const Rational& r = static_cast<const Rational&>(*ex);
                if (r.q_str() == "1") {
                    *a = nullptr; *b = nullptr;
                    return false;  // nonlinear integer powers except x**1 handled by outer
                }
            }
        }
    }
    return false;
}

ExprPtr integrate_term_pow_x(const ExprPtr& coeff, long long n) {
    ExprPtr x = Symbol::make("x");
    (void)x;
    return nullptr;
}

ExprPtr integrate_monomial(const ExprPtr& coeff, int n, const ExprPtr& x) {
    ExprPtr newc = div(coeff, Integer::make(n + 1));
    if (n + 1 == 0) return mul(coeff, log::make(x));
    return mul(newc, pow(x, Integer::make(n + 1)));
}

// Decompose coeff * x**n for term relative to x.  Returns n>=0 if so.
bool monomial_degree(const ExprPtr& term, const std::string& name,
                     ExprPtr* coeff, int* degree) {
    if (!has_symbol(term, name)) { *coeff = term; *degree = 0; return true; }
    if (term->is_Symbol() && static_cast<const Symbol*>(term.get())->name() == name) {
        *coeff = one(); *degree = 1; return true;
    }
    if (term->is_Pow()) {
        const ExprPtr& b = term->args()[0];
        const ExprPtr& ex = term->args()[1];
        if (b->is_Symbol() && static_cast<const Symbol*>(b.get())->name() == name &&
            ex->is_Integer()) {
            long long n = std::stoll(static_cast<const Rational&>(*ex).p_str());
            if (n < 0) return false;
            *coeff = one(); *degree = static_cast<int>(n); return true;
        }
        return false;
    }
    if (term->is_Mul()) {
        ExprPtr c = one(); int deg = 0; bool found = false;
        for (auto& f : term->args()) {
            if (!has_symbol(f, name)) { c = mul(c, f); continue; }
            ExprPtr fc; int fd;
            if (!monomial_degree(f, name, &fc, &fd)) return false;
            c = mul(c, fc); deg += fd; found = true;
        }
        if (!found) { *coeff = term; *degree = 0; return true; }
        *coeff = c; *degree = deg; return true;
    }
    return false;
}

ExprPtr integrate_inner(const ExprPtr& e, const ExprPtr& x, const std::string& name);

ExprPtr integrate_mul(const ExprPtr& e, const ExprPtr& x, const std::string& name) {
    // Pull constant factors out.
    std::vector<ExprPtr> var_factors;
    ExprPtr coeff = one();
    for (auto& f : e->args()) {
        if (has_symbol(f, name)) var_factors.push_back(f);
        else coeff = mul(coeff, f);
    }
    if (var_factors.empty()) return mul(coeff, x);
    // Polynomial monomial.
    ExprPtr mc; int deg;
    if (monomial_degree(e, name, &mc, &deg)) {
        if (deg == 0) return mul(mc, x);
        return mul(mc, div(pow(x, Integer::make(deg + 1)), Integer::make(deg + 1)));
    }
    // c * (a*x+b)**n for integer n != -1, c * 1/(a*x+b), etc.
    ExprPtr rest = var_factors.size() == 1 ? var_factors[0] : Mul::make(var_factors);
    if (rest->is_Pow()) {
        const ExprPtr& base = rest->args()[0];
        const ExprPtr& ex = rest->args()[1];
        ExprPtr a, b;
        if (linear_coeffs(base, name, &a, &b) && !eq(a, zero()) && ex->is_Integer()) {
            const Rational& r = static_cast<const Rational&>(*ex);
            long long n = std::stoll(r.p_str());
            if (n == -1) return mul(coeff, div(log::make(base), a));
            ExprPtr p = pow(base, Integer::make(n + 1));
            return mul(mul(coeff, div(one(), mul(Integer::make(n + 1), a))), p);
        }
    }
    // exp(linear)
    if (rest->kind() == NodeKind_Exp) {
        ExprPtr a, b;
        if (linear_coeffs(rest->args()[0], name, &a, &b) && !eq(a, zero())) {
            return mul(coeff, div(rest, a));
        }
    }
    // log(linear)
    if (rest->kind() == NodeKind_Log) {
        ExprPtr a, b;
        if (linear_coeffs(rest->args()[0], name, &a, &b) && !eq(a, zero())) {
            ExprPtr u = rest->args()[0];
            ExprPtr anti = sub(div(mul(u, rest), a), x);
            return mul(coeff, anti);
        }
    }
    // x * exp(linear): integration by parts for linear exponent.
    if (var_factors.size() == 2) {
        ExprPtr poly = nullptr, efac = nullptr;
        for (auto& f : var_factors) {
            if (f->kind() == NodeKind_Exp) efac = f;
            else poly = f;
        }
        if (poly && efac) {
            ExprPtr a, b;
            if (monomial_degree(poly, name, &mc, &deg) && deg == 1 &&
                linear_coeffs(efac->args()[0], name, &a, &b) && !eq(a, zero())) {
                // integral x*exp(a x+b) dx = (a x - 1)*exp(a x+b)/a^2
                ExprPtr inner = mul(efac, sub(mul(a, x), one()));
                return mul(mul(mc, coeff), div(inner, pow(a, Integer::make(2))));
            }
        }
    }
    throw IntegralError("integrate: unsupported product " + printing::sstr(e));
}

ExprPtr integrate_inner(const ExprPtr& e, const ExprPtr& x, const std::string& name) {
    if (!e) throw IntegralError("integrate: null expression");
    if (!has_symbol(e, name)) return mul(e, x);
    if (e->is_Symbol()) {
        if (static_cast<const Symbol*>(e.get())->name() != name)
            return mul(e, x);
        return div(pow(x, Integer::make(2)), Integer::make(2));
    }
    if (e->is_Add()) {
        ExprPtr r = zero();
        for (auto& t : e->args()) r = add(r, integrate_inner(t, x, name));
        return r;
    }
    if (e->is_Mul()) return integrate_mul(e, x, name);
    if (e->is_Pow()) {
        ExprPtr a, b;
        const ExprPtr& base = e->args()[0];
        const ExprPtr& ex = e->args()[1];
        if (linear_coeffs(base, name, &a, &b) && !eq(a, zero()) && ex->is_Integer()) {
            long long n = std::stoll(static_cast<const Rational&>(*ex).p_str());
            if (n == -1) return div(log::make(base), a);
            return div(pow(base, Integer::make(n + 1)), mul(Integer::make(n + 1), a));
        }
        throw IntegralError("integrate: unsupported power " + printing::sstr(e));
    }
    if (e->kind() == NodeKind_Exp) {
        ExprPtr a, b;
        if (linear_coeffs(e->args()[0], name, &a, &b) && !eq(a, zero()))
            return div(e, a);
        throw IntegralError("integrate: unsupported exponential argument");
    }
    if (e->kind() == NodeKind_Log) {
        ExprPtr a, b;
        if (linear_coeffs(e->args()[0], name, &a, &b) && !eq(a, zero())) {
            ExprPtr u = e->args()[0];
            return sub(div(mul(u, e), a), x);
        }
        throw IntegralError("integrate: unsupported logarithm argument");
    }
    throw IntegralError("integrate: unsupported expression " + printing::sstr(e));
}

ExprPtr subst_eval(const ExprPtr& e, const std::string& name, const ExprPtr& v) {
    if (!e) return e;
    if (e->is_Symbol()) {
        if (static_cast<const Symbol*>(e.get())->name() == name) return v;
        return e;
    }
    switch (e->kind()) {
        case NodeKind_Add: {
            ExprPtr r = zero(); for (auto& a : e->args()) r = add(r, subst_eval(a, name, v)); return r;
        }
        case NodeKind_Mul: {
            ExprPtr r = one(); for (auto& a : e->args()) r = mul(r, subst_eval(a, name, v)); return r;
        }
        case NodeKind_Pow:
            return pow(subst_eval(e->args()[0], name, v), subst_eval(e->args()[1], name, v));
        case NodeKind_Exp:
            return exp::make(subst_eval(e->args()[0], name, v));
        case NodeKind_Log:
            return log::make(subst_eval(e->args()[0], name, v));
        default:
            return e;
    }
}

}  // namespace

ExprPtr integrate(const ExprPtr& expr, const ExprPtr& symbol) {
    const std::string name = symbol_name(symbol);
    try { return simplify(integrate_inner(expr, symbol, name)); }
    catch (const IntegralError&) { throw; }
    catch (const std::exception& e) {
        throw IntegralError(std::string("integrate: simplification failed: ") + e.what());
    }
}

ExprPtr integrate_rational(const ExprPtr& expr, const ExprPtr& symbol) {
    const std::string name = symbol_name(symbol);
    // Accept polynomial and linear-denominator rational slices only.
    if (!has_symbol(expr, name)) return mul(expr, symbol);
    if (expr->is_Add()) {
        ExprPtr r = zero();
        for (auto& t : expr->args()) r = add(r, integrate_rational(t, symbol));
        return simplify(r);
    }
    if (expr->is_Pow()) {
        const ExprPtr& base = expr->args()[0];
        const ExprPtr& ex = expr->args()[1];
        ExprPtr a, b;
        if (ex->is_Integer() &&
            std::stoll(static_cast<const Rational&>(*ex).p_str()) == -1) {
            if (base->is_Symbol() && static_cast<const Symbol*>(base.get())->name() == name)
                return log::make(symbol);
            if (linear_coeffs(base, name, &a, &b) && !eq(a, zero()))
                return div(log::make(base), a);
        }
        throw IntegralError("integrate_rational: only polynomial and linear-denominator terms are supported in this slice");
    }
    return integrate(expr, symbol);
}

ExprPtr integrate_definite(const ExprPtr& expr, const ExprPtr& symbol,
                           const ExprPtr& lower, const ExprPtr& upper) {
    const std::string name = symbol_name(symbol);
    if (!lower || !upper || !lower->is_Rational() || !upper->is_Rational())
        throw IntegralError("integrate_definite: only finite rational endpoints are supported");
    ExprPtr anti = integrate(expr, symbol);
    ExprPtr hi = subst_eval(anti, name, upper);
    ExprPtr lo = subst_eval(anti, name, lower);
    return simplify(sub(hi, lo));
}

}  // namespace symcpp
