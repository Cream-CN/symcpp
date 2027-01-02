// SymC++ series/limits.cpp
#include "symcpp/series/limits.hpp"

#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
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

int& limit_recursion_depth() {
    static thread_local int d = 0;
    return d;
}

struct LimitDepthGuard {
    LimitDepthGuard() {
        int& d = limit_recursion_depth();
        ++d;
        if (d > 200) {
            --d;
            throw LimitError("limit: expression nesting exceeds slice depth limit");
        }
    }
    ~LimitDepthGuard() { --limit_recursion_depth(); }
};

std::size_t count_nodes(const ExprPtr& e, std::size_t cap) {
    std::vector<ExprPtr> stack(1, e);
    std::size_t total = 0;
    while (!stack.empty()) {
        ExprPtr cur = stack.back();
        stack.pop_back();
        if (!cur) continue;
        if (++total > cap) return total;
        const std::vector<ExprPtr>& a = cur->args();
        for (std::size_t i = 0; i < a.size(); ++i) stack.push_back(a[i]);
    }
    return total;
}

bool contains_symbol_named(const ExprPtr& e, const std::string& name) {
    if (!e) return false;
    std::vector<ExprPtr> stack(1, e);
    std::size_t seen = 0;
    while (!stack.empty()) {
        ExprPtr cur = stack.back();
        stack.pop_back();
        if (!cur) continue;
        if (cur->is_Symbol()) {
            if (static_cast<const Symbol*>(cur.get())->name() == name) return true;
            continue;
        }
        if (++seen > 100000) return true;  // conservative fallback to full path
        const std::vector<ExprPtr>& a = cur->args();
        for (std::size_t i = 0; i < a.size(); ++i) stack.push_back(a[i]);
    }
    return false;
}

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
    LimitDepthGuard guard;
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
    LimitDepthGuard guard;
    if (e->is_Pow()) {
        const ExprPtr& ex = e->args()[1];
        if (ex->is_Integer() && detail::rat_is_negative(ex)) {
            return std::make_pair(one(), pow(e->args()[0], mul(negative_one(), ex)));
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
    LimitDepthGuard guard;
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
            if (!ex->is_Rational()) {
                throw LimitError("limit: non-rational exponent derivative out of slice");
            }
            // d/dx (b**r) = r * b**(r-1) * b' for every rational r (integer or
            // not).  Compute r-1 and negations with arbitrary-precision core
            // arithmetic so LLONG_MIN / 100-digit exponents never overflow.
            ExprPtr rm1 = sub(ex, one());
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
    LimitDepthGuard guard;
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

namespace {

struct LimitKey {
    ExprPtr expr;
    ExprPtr symbol;
    ExprPtr point;
    int direction;
};

struct LimitKeyHash {
    std::size_t operator()(const LimitKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        seed = hash_combine(seed, std::hash<const void*>()(key.symbol.get()));
        seed = hash_combine(seed, std::hash<const void*>()(key.point.get()));
        return hash_combine(seed, static_cast<std::size_t>(key.direction));
    }
};

struct LimitKeyEq {
    bool operator()(const LimitKey& a, const LimitKey& b) const {
        return a.expr.get() == b.expr.get() &&
               a.symbol.get() == b.symbol.get() &&
               a.point.get() == b.point.get() &&
               a.direction == b.direction;
    }
};

typedef detail::MemoCache<LimitKey, ExprPtr, LimitKeyHash, LimitKeyEq> LimitCache;

LimitCache& limit_cache() {
    static LimitCache* cache = new LimitCache("limit");
    return *cache;
}

}  // namespace

ExprPtr limit(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point,
              LimitDirection direction) {
    LimitKey key{expr, symbol, point, static_cast<int>(direction)};
    return detail::cached_expr(limit_cache(), key,
                               [&expr, &symbol, &point, direction]() -> ExprPtr {
        try {
        const std::string name = sym_name(symbol);
        if (!expr) throw LimitError("limit: null expression");
        if (!point || !point->is_Rational()) {
            throw LimitError(
                "limit: only finite rational limit points are supported in this slice");
        }
        (void)direction;  // finite rational functions / exp/log are two-sided here.
        if (count_nodes(expr, 50000) > 50000) {
            throw LimitError("limit: input expression exceeds node budget");
        }
        // Upstream sympy/series/limits.py: if e == z return z0; if not e.has(z) return e.
        // Avoid running full simplify on constant expressions (which can hit
        // expensive algebraic identities needlessly).
        if (eq(expr, symbol)) return point;
        if (!contains_symbol_named(expr, name)) return expr;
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
                if (count_nodes(num, 20000) > 20000 || count_nodes(den, 20000) > 20000) {
                    throw LimitError("limit: derivative expression grew beyond slice budget");
                }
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
    });
}

ExprPtr limit_left(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point) {
    return limit(expr, symbol, point, LimitDirection::Left);
}
ExprPtr limit_right(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point) {
    return limit(expr, symbol, point, LimitDirection::Right);
}

}  // namespace symcpp
