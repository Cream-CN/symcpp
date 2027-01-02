// SymC++ functions/combinatorial/factorials.cpp
// Direct port of sympy/functions/combinatorial/factorials.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), slice factorial families and
// binomial.  Gamma rewrites and Mod evaluation are intentionally out of scope.
#include "symcpp/functions/combinatorial/factorials.hpp"

#include "core/cache_internal.hpp"

#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {

namespace {

detail::ExprCache& factorial_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("factorial");
    return *cache;
}

detail::ExprCache& subfactorial_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("subfactorial");
    return *cache;
}

detail::ExprCache& factorial2_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("factorial2");
    return *cache;
}

detail::Expr2Cache& rising_factorial_cache() {
    static detail::Expr2Cache* cache = new detail::Expr2Cache("RisingFactorial");
    return *cache;
}

detail::Expr2Cache& falling_factorial_cache() {
    static detail::Expr2Cache* cache = new detail::Expr2Cache("FallingFactorial");
    return *cache;
}

detail::Expr2Cache& binomial_cache() {
    static detail::Expr2Cache* cache = new detail::Expr2Cache("binomial");
    return *cache;
}

}  // namespace

namespace {

typedef detail::cpp_int cpp_int;

Tri ask_t(const Basic& expr, int fact) { return detail::ask_fact(expr, fact); }

bool is_zero_expr(const ExprPtr& e) {
    return ask_t(*e, detail::fact_ids().zero) == Tri_True;
}

cpp_int factorial_cpp(const cpp_int& n) {
    cpp_int result = 1;
    for (cpp_int i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

// sympy.functions.combinatorial.factorials.subfactorial._eval
cpp_int derangement_cpp(const cpp_int& n) {
    cpp_int d = 1;
    for (cpp_int k = 2; k <= n; k += 2) {
        d = k * (k - 1) * d - (k - 1);
    }
    if ((n % 2) != 0) {
        return n * d - 1;
    }
    return d;
}

// math.comb for nonnegative n and k (k <= n).
cpp_int binomial_nonneg_cpp(const cpp_int& n, cpp_int k) {
    if (k > n - k) {
        k = n - k;
    }
    cpp_int result = 1;
    for (cpp_int i = 1; i <= k; ++i) {
        result *= (n - k + i);
        result /= i;
    }
    return result;
}

const cpp_int kOrderLimit = 10000;

// binomial._eval(n, k): n is_number, k is a concrete Integer.
ExprPtr binomial_eval_number(const ExprPtr& n, const ExprPtr& k) {
    if (!k->is_Integer()) {
        return ExprPtr();
    }
    const cpp_int kv = detail::rat_data(k).p;
    if (n->is_Integer() && detail::rat_data(n).p >= 0) {
        const cpp_int nv = detail::rat_data(n).p;
        if (kv < 0 || kv > nv) {
            return zero();
        }
        return detail::make_int(binomial_nonneg_cpp(nv, kv));
    }
    if (kv < 0 || kv > kOrderLimit) {
        return ExprPtr();
    }
    // d, result = n - k, 1
    // for i in range(1, k + 1):
    //     d += 1
    //     result *= d
    // return result / factorial(k)
    ExprPtr d = sub(n, k);
    ExprPtr result = one();
    for (cpp_int i = 1; i <= kv; ++i) {
        d = add(d, one());
        result = mul(result, d);
    }
    return div(result, factorial::make(k));
}

}  // namespace

// ---- factorial -------------------------------------------------------------

factorial::factorial(const ExprPtr& n) : Expr(std::vector<ExprPtr>{n}) {}

ExprPtr factorial::make(const ExprPtr& n) {
    return detail::cached_expr(factorial_cache(), n, [&n]() -> ExprPtr {
        if (!n) {
            throw BaseCoreError("factorial: null argument");
        }
        if (n->is_Number()) {
            if (is_zero_expr(n)) {
                return one();
            }
            if (n->is_Integer()) {
                const cpp_int& p = detail::rat_data(n).p;
                if (p < 0) {
                    // Upstream returns S.ComplexInfinity (zoo).
                    return zoo();
                }
                return detail::make_int(factorial_cpp(p));
            }
            // Non-integer Rational and Float stay unevaluated in this slice; the
            // generic Function._new_ Float auto-eval needs gamma, see docs.
        }
        return ExprPtr(new factorial(n));
    });
}

// ---- subfactorial ----------------------------------------------------------

subfactorial::subfactorial(const ExprPtr& arg)
    : Expr(std::vector<ExprPtr>{arg}) {}

ExprPtr subfactorial::make(const ExprPtr& arg) {
    return detail::cached_expr(subfactorial_cache(), arg, [&arg]() -> ExprPtr {
        if (!arg) {
            throw BaseCoreError("subfactorial: null argument");
        }
        if (arg->is_Number()) {
            if (arg->is_Integer() && ask_t(*arg, detail::fact_ids().nonnegative) == Tri_True) {
                return detail::make_int(derangement_cpp(detail::rat_data(arg).p));
            }
        }
        return ExprPtr(new subfactorial(arg));
    });
}

// ---- factorial2 ------------------------------------------------------------

factorial2::factorial2(const ExprPtr& arg)
    : Expr(std::vector<ExprPtr>{arg}) {}

ExprPtr factorial2::make(const ExprPtr& arg) {
    return detail::cached_expr(factorial2_cache(), arg, [&arg]() -> ExprPtr {
        if (!arg) {
            throw BaseCoreError("factorial2: null argument");
        }
        if (arg->is_Number()) {
            if (!arg->is_Integer()) {
                throw BaseCoreError(
                    "argument must be nonnegative integer or negative odd integer");
            }
            const cpp_int p = detail::rat_data(arg).p;
            if (p >= 0) {
                if ((p % 2) == 0) {
                    // k = arg / 2; return 2**k * factorial(k)
                    const ExprPtr k = detail::make_int(p / 2);
                    return mul(symcpp::pow(detail::make_int(2), k),
                               factorial::make(k));
                }
                // factorial(arg) / factorial2(arg - 1)
                return div(factorial::make(arg),
                           factorial2::make(detail::make_int(p - 1)));
            }
            if ((p % 2) != 0) {
                // arg*(-1)**((1 - arg)/2) / factorial2(-arg)
                const cpp_int k = (cpp_int(1) - p) / 2;
                const cpp_int sign = ((k % 2) == 0) ? cpp_int(1) : cpp_int(-1);
                const ExprPtr numerator = mul(arg, detail::make_int(sign));
                return div(numerator, factorial2::make(detail::make_int(-p)));
            }
            throw BaseCoreError(
                "argument must be nonnegative integer or negative odd integer");
        }
        return ExprPtr(new factorial2(arg));
    });
}

// ---- RisingFactorial / FallingFactorial ------------------------------------

RisingFactorial::RisingFactorial(const ExprPtr& x, const ExprPtr& k)
    : Expr(std::vector<ExprPtr>{x, k}) {}

ExprPtr RisingFactorial::make(const ExprPtr& x, const ExprPtr& k) {
    return detail::cached_expr(rising_factorial_cache(), detail::Expr2Key{x, k}, [&x, &k]() -> ExprPtr {
        if (!x || !k) {
            throw BaseCoreError("RisingFactorial: null argument");
        }
        if (eq(x, one())) {
            return factorial::make(k);
        }
        if (k->is_Integer()) {
            const cpp_int kp = detail::rat_data(k).p;
            if (kp == 0) {
                return one();
            }
            if (kp > 0) {
                if (kp > kOrderLimit) {
                    throw BaseCoreError(
                        "RisingFactorial: integer order is too large in this slice");
                }
                if (x->is_Integer()) {
                    const cpp_int xv = detail::rat_data(x).p;
                    cpp_int acc = 1;
                    for (cpp_int i = 0; i < kp; ++i) {
                        acc *= (xv + i);
                    }
                    return detail::make_int(acc);
                }
                ExprPtr r = one();
                for (cpp_int i = 0; i < kp; ++i) {
                    r = mul(r, add(x, detail::make_int(i)));
                }
                return r;
            }
            const cpp_int m = -kp;
            if (m > kOrderLimit) {
                throw BaseCoreError(
                    "RisingFactorial: integer order is too large in this slice");
            }
            ExprPtr r = one();
            for (cpp_int i = 1; i <= m; ++i) {
                r = mul(r, add(x, detail::make_int(-i)));
            }
            return div(one(), r);
        }
        const detail::FactIds& f = detail::fact_ids();
        if (ask_t(*k, f.integer) == Tri_False &&
            ask_t(*x, f.integer) == Tri_True &&
            ask_t(*x, f.negative) == Tri_True) {
            return zero();
        }
        return ExprPtr(new RisingFactorial(x, k));
    });
}

FallingFactorial::FallingFactorial(const ExprPtr& x, const ExprPtr& k)
    : Expr(std::vector<ExprPtr>{x, k}) {}

ExprPtr FallingFactorial::make(const ExprPtr& x, const ExprPtr& k) {
    return detail::cached_expr(falling_factorial_cache(), detail::Expr2Key{x, k}, [&x, &k]() -> ExprPtr {
        if (!x || !k) {
            throw BaseCoreError("FallingFactorial: null argument");
        }
        const detail::FactIds& f = detail::fact_ids();
        if (eq(x, k) && ask_t(*k, f.integer) == Tri_True) {
            return factorial::make(x);
        }
        if (k->is_Integer()) {
            const cpp_int kp = detail::rat_data(k).p;
            if (kp == 0) {
                return one();
            }
            if (kp > 0) {
                if (kp > kOrderLimit) {
                    throw BaseCoreError(
                        "FallingFactorial: integer order is too large in this slice");
                }
                if (x->is_Integer()) {
                    const cpp_int xv = detail::rat_data(x).p;
                    cpp_int acc = 1;
                    for (cpp_int i = 0; i < kp; ++i) {
                        acc *= (xv - i);
                    }
                    return detail::make_int(acc);
                }
                ExprPtr r = one();
                for (cpp_int i = 0; i < kp; ++i) {
                    r = mul(r, add(x, detail::make_int(-i)));
                }
                return r;
            }
            const cpp_int m = -kp;
            if (m > kOrderLimit) {
                throw BaseCoreError(
                    "FallingFactorial: integer order is too large in this slice");
            }
            ExprPtr r = one();
            for (cpp_int i = 1; i <= m; ++i) {
                r = mul(r, add(x, detail::make_int(i)));
            }
            return div(one(), r);
        }
        return ExprPtr(new FallingFactorial(x, k));
    });
}

// ---- binomial --------------------------------------------------------------

binomial::binomial(const ExprPtr& n, const ExprPtr& k)
    : Expr(std::vector<ExprPtr>{n, k}) {}

ExprPtr binomial::make(const ExprPtr& n, const ExprPtr& k) {
    return detail::cached_expr(binomial_cache(), detail::Expr2Key{n, k}, [&n, &k]() -> ExprPtr {
        if (!n || !k) {
            throw BaseCoreError("binomial: null argument");
        }
        const detail::FactIds& f = detail::fact_ids();
        const ExprPtr d = sub(n, k);
        const Tri n_nonneg = ask_t(*n, f.nonnegative);
        const Tri n_isint = ask_t(*n, f.integer);
        const bool relaxed_zero = (n_nonneg == Tri_True || n_isint == Tri_False);

        if (ask_t(*k, f.zero) == Tri_True ||
            (relaxed_zero && ask_t(*d, f.zero) == Tri_True)) {
            return one();
        }
        if (ask_t(*sub(k, one()), f.zero) == Tri_True ||
            (relaxed_zero && ask_t(*sub(d, one()), f.zero) == Tri_True)) {
            return n;
        }
        if (ask_t(*k, f.integer) == Tri_True) {
            if (ask_t(*k, f.negative) == Tri_True ||
                (n_nonneg == Tri_True && n_isint == Tri_True &&
                 ask_t(*d, f.negative) == Tri_True)) {
                return zero();
            }
            if (expr_is_number(*n)) {
                const ExprPtr res = binomial_eval_number(n, k);
                if (res) {
                    // Upstream: return res.expand(basic=True) if res else res
                    return detail::expand_numeric_expr(res);
                }
                return ExprPtr();
            }
        } else if (n_nonneg == Tri_False && n_isint == Tri_True) {
            // special case when binomial evaluates to complex infinity
            return zoo();
        } else if (expr_is_number(*k)) {
            // Upstream returns gamma(n + 1)/(gamma(k + 1)*gamma(n - k + 1));
            // gamma is outside this slice, so keep binomial unevaluated.
        }
        return ExprPtr(new binomial(n, k));
    });
}

}  // namespace symcpp