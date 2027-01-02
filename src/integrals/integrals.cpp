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
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {
namespace {

int& integrals_recursion_depth() {
    static thread_local int d = 0;
    return d;
}

struct IntegralsDepthGuard {
    IntegralsDepthGuard() {
        int& d = integrals_recursion_depth();
        ++d;
        if (d > 250) {
            --d;
            throw IntegralError("integrate: expression nesting exceeds slice depth limit");
        }
    }
    ~IntegralsDepthGuard() { --integrals_recursion_depth(); }
};

bool has_symbol(const ExprPtr& e, const std::string& name) {
    IntegralsDepthGuard guard;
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

// Decompose coeff * x**n for term relative to x.  Degrees are kept in
// long long with an explicit conservative cap (1e9) so sums of degrees and
// subsequent deg+1 arithmetic can never overflow signed integers.
const long long kMaxMonomialDegree = 1000000000LL;

bool monomial_degree(const ExprPtr& term, const std::string& name,
                     ExprPtr* coeff, long long* degree) {
    IntegralsDepthGuard guard;
    if (!has_symbol(term, name)) { *coeff = term; *degree = 0; return true; }
    if (term->is_Symbol() && static_cast<const Symbol*>(term.get())->name() == name) {
        *coeff = one(); *degree = 1; return true;
    }
    if (term->is_Pow()) {
        const ExprPtr& b = term->args()[0];
        const ExprPtr& ex = term->args()[1];
        if (b->is_Symbol() && static_cast<const Symbol*>(b.get())->name() == name &&
            ex->is_Integer()) {
            // Out-of-range degrees are simply not small monomials (return
            // false) so callers can fall through to exact power-law branches
            // that handle arbitrary-precision exponents without stoll limits.
            const detail::cpp_int& p = detail::rat_data(ex).p;
            if (p < 0 || p > detail::cpp_int(kMaxMonomialDegree)) return false;
            const long long n = p.convert_to<long long>();
            *coeff = one(); *degree = n; return true;
        }
        return false;
    }
    if (term->is_Mul()) {
        ExprPtr c = one(); long long deg = 0; bool found = false;
        for (auto& f : term->args()) {
            if (!has_symbol(f, name)) { c = mul(c, f); continue; }
            ExprPtr fc; long long fd;
            if (!monomial_degree(f, name, &fc, &fd)) return false;
            if (fd > kMaxMonomialDegree - deg) return false;
            c = mul(c, fc); deg += fd; found = true;
        }
        if (!found) { *coeff = term; *degree = 0; return true; }
        *coeff = c; *degree = deg; return true;
    }
    return false;
}

bool is_expanded_polynomial_in(const ExprPtr& e, const std::string& name) {
    IntegralsDepthGuard guard;
    if (!e) return false;
    if (!has_symbol(e, name)) return true;
    if (e->is_Add()) {
        for (auto& t : e->args()) {
            if (!is_expanded_polynomial_in(t, name)) return false;
        }
        return true;
    }
    ExprPtr c;
    long long d = 0;
    return monomial_degree(e, name, &c, &d);
}

ExprPtr integrate_inner(const ExprPtr& e, const ExprPtr& x, const std::string& name);

ExprPtr integrate_mul(const ExprPtr& e, const ExprPtr& x, const std::string& name) {
    IntegralsDepthGuard guard;
    // Pull constant factors out.
    std::vector<ExprPtr> var_factors;
    ExprPtr coeff = one();
    for (auto& f : e->args()) {
        if (has_symbol(f, name)) var_factors.push_back(f);
        else coeff = mul(coeff, f);
    }
    if (var_factors.empty()) return mul(coeff, x);
    // Polynomial monomial.
    ExprPtr mc; long long deg;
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
            if (eq(ex, negative_one())) return mul(coeff, div(log::make(base), a));
            ExprPtr np1 = add(ex, one());
            ExprPtr p = pow(base, np1);
            return mul(mul(coeff, div(one(), mul(np1, a))), p);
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
    IntegralsDepthGuard guard;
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
    if (e->is_Mul()) {
        try {
            return integrate_mul(e, x, name);
        } catch (const IntegralError&) {
            // Polynomial products such as (x+1)*(x+2) expand into monomials;
            // integrate the expanded sum instead of rejecting the product.
            ExprPtr expanded = expand_mul(expand_multinomial(e, true), true);
            if (expanded && expanded->is_Add() && !eq(expanded, e)) {
                return integrate_inner(expanded, x, name);
            }
            throw;
        }
    }
    if (e->is_Pow()) {
        ExprPtr a, b;
        const ExprPtr& base = e->args()[0];
        const ExprPtr& ex = e->args()[1];
        if (linear_coeffs(base, name, &a, &b) && !eq(a, zero()) && ex->is_Integer()) {
            if (eq(ex, negative_one())) return div(log::make(base), a);
            ExprPtr np1 = add(ex, one());
            return div(pow(base, np1), mul(np1, a));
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

// -1 negative, 0 zero, +1 positive, -2 not a rational constant.
int rational_sign_of(const ExprPtr& e) {
    if (!e) return -2;
    ExprPtr s = e;
    try { s = simplify(s); } catch (const std::exception&) { return -2; }
    if (!s || !s->is_Rational()) return -2;
    const Rational& r = static_cast<const Rational&>(*s);
    const auto& p = r.data().p;
    if (p == 0) return 0;
    return p < 0 ? -1 : 1;
}

void check_safe_base(const ExprPtr& base, bool is_log, const std::string& name,
                     const ExprPtr& lower, const ExprPtr& upper, const ExprPtr& root) {
    ExprPtr lv, uv;
    try {
        lv = subst_eval(base, name, lower);
        uv = subst_eval(base, name, upper);
    } catch (const std::exception& ex) {
        throw IntegralError(std::string("integrate_definite: singular endpoint evaluation: ") + ex.what());
    }
    int sl = rational_sign_of(lv);
    int su = rational_sign_of(uv);
    if (sl == -2 || su == -2) {
        throw IntegralError(
            "integrate_definite: cannot prove log/denominator argument is "
            "nonsingular on the interval (symbolic or non-rational value)");
    }
    if (is_log) {
        if (sl <= 0 || su <= 0) {
            throw IntegralError(
                "integrate_definite: log argument is non-positive at an "
                "endpoint or crosses zero inside the interval");
        }
    } else {
        if (sl == 0 || su == 0 || sl != su) {
            throw IntegralError(
                "integrate_definite: denominator vanishes inside the interval "
                "(divergent or improper definite integral outside this slice)");
        }
    }
    (void)root;
}

void check_antiderivative_singular(const ExprPtr& e, const std::string& name,
                                   const ExprPtr& lower, const ExprPtr& upper) {
    if (!e) return;
    if (e->kind() == NodeKind_Log) {
        check_safe_base(e->args()[0], true, name, lower, upper, e);
    } else if (e->is_Pow() && e->args()[1]->is_Rational()) {
        const Rational& r = static_cast<const Rational&>(*e->args()[1]);
        if (r.data().p < 0) {
            check_safe_base(e->args()[0], false, name, lower, upper, e);
        }
    }
    for (std::size_t i = 0; i < e->args().size(); ++i)
        check_antiderivative_singular(e->args()[i], name, lower, upper);
}

detail::Expr2Cache& integrate_cache() {
    static detail::Expr2Cache* cache = new detail::Expr2Cache("integrate");
    return *cache;
}

detail::Expr2Cache& integrate_rational_cache() {
    static detail::Expr2Cache* cache = new detail::Expr2Cache("integrate_rational");
    return *cache;
}

detail::Expr4Cache& integrate_definite_cache() {
    static detail::Expr4Cache* cache = new detail::Expr4Cache("integrate_definite");
    return *cache;
}

}  // namespace

ExprPtr integrate(const ExprPtr& expr, const ExprPtr& symbol) {
    detail::Expr2Key key{expr, symbol};
    return detail::cached_expr(integrate_cache(), key,
                               [&expr, &symbol]() -> ExprPtr {
        const std::string name = symbol_name(symbol);
        // Compute the exact antiderivative first; unsupported integrands throw
        // IntegralError from here and still propagate unchanged.
        ExprPtr raw = integrate_inner(expr, symbol, name);
        // Polynomial antiderivatives are already canonical expanded polynomials.
        // Running the full simplify() pipeline here only factor_terms() out a
        // common power (x**3/3 + x**2 + x -> x*(x**2/3 + x + 1)), diverging from
        // SymPy's integrate result and dominating runtime on polynomial inputs.
        if (is_expanded_polynomial_in(raw, name)) return raw;
        try { return simplify(raw); }
        catch (const std::exception&) {
            // simplify()'s expansion pass conservatively rejects enormous
            // exponents ("expand: exponent is too large in this slice"), which
            // previously discarded an already-exact antiderivative such as
            // x**(10**20+1)/(10**20+1).  integrate_inner's result is already in
            // canonical core form, so fall back to it.
            return raw;
        }
    });
}

ExprPtr integrate_rational(const ExprPtr& expr, const ExprPtr& symbol) {
    if (!expr) throw IntegralError("integrate_rational: null expression");
    detail::Expr2Key key{expr, symbol};
    return detail::cached_expr(integrate_rational_cache(), key,
                               [&expr, &symbol]() -> ExprPtr {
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
            if (ex->is_Integer() && eq(ex, negative_one())) {
                if (base->is_Symbol() && static_cast<const Symbol*>(base.get())->name() == name)
                    return log::make(symbol);
                if (linear_coeffs(base, name, &a, &b) && !eq(a, zero()))
                    return div(log::make(base), a);
            }
            throw IntegralError("integrate_rational: only polynomial and linear-denominator terms are supported in this slice");
        }
        return integrate(expr, symbol);
    });
}

ExprPtr integrate_definite(const ExprPtr& expr, const ExprPtr& symbol,
                           const ExprPtr& lower, const ExprPtr& upper) {
    detail::Expr4Key key{expr, symbol, lower, upper};
    return detail::cached_expr(integrate_definite_cache(), key,
                               [&expr, &symbol, &lower, &upper]() -> ExprPtr {
        const std::string name = symbol_name(symbol);
        if (!lower || !upper || !lower->is_Rational() || !upper->is_Rational())
            throw IntegralError("integrate_definite: only finite rational endpoints are supported");
        ExprPtr anti = integrate(expr, symbol);
        check_antiderivative_singular(anti, name, lower, upper);
        try {
            ExprPtr hi = subst_eval(anti, name, upper);
            ExprPtr lo = subst_eval(anti, name, lower);
            return simplify(sub(hi, lo));
        } catch (const IntegralError&) {
            throw;
        } catch (const std::exception& ex) {
            throw IntegralError(std::string("integrate_definite: endpoint evaluation failed: ") + ex.what());
        }
    });
}

}  // namespace symcpp
