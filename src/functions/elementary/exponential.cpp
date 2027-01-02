// SymC++ functions/elementary/exponential.cpp
// Direct port of sympy/functions/elementary/exponential.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), slice exp/log.
#include "symcpp/functions/elementary/exponential.hpp"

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
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

namespace {

typedef detail::cpp_int cpp_int;

ExprPtr negate_expr(const ExprPtr& e) {
    return mul(std::vector<ExprPtr>{negative_one(), e});
}

bool is_rational_expr(const ExprPtr& e) {
    return e && e->is_Rational();
}

bool rational_is_even(const cpp_int& p, const cpp_int& q) {
    if (q != 1) return false;
    return (p % 2) == 0;
}

bool rational_is_odd(const cpp_int& p, const cpp_int& q) {
    if (q != 1) return false;
    return (p % 2) != 0;
}

// True when p/q + 1/2 is an integer; parity is stored in `odd`.
bool half_shift_int_part(const cpp_int& p, const cpp_int& q, bool& odd) {
    const cpp_int num = 2 * p + q;
    const cpp_int den = 2 * q;
    if (num % den != 0) return false;
    const cpp_int value = num / den;
    odd = (value % 2) != 0;
    return true;
}

// sympy Expr.as_coefficient(I) for the Mul/atom shapes in this slice.
ExprPtr as_coefficient_i(const ExprPtr& e) {
    if (e->is_ImaginaryUnit()) {
        return one();
    }
    if (!e->is_Mul()) {
        return ExprPtr();
    }
    std::vector<ExprPtr> rest;
    bool found_i = false;
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_ImaginaryUnit() && !found_i) {
            found_i = true;
        } else {
            rest.push_back(args[i]);
        }
    }
    if (!found_i) return ExprPtr();
    if (rest.empty()) return one();
    if (rest.size() == 1) return rest[0];
    return mul(rest);
}

// sympy Expr.as_coefficient(pi*I) reduced to numeric coefficients.
// `ok` is set when the Mul contains one pi and one I and all remaining
// factors multiply to an exact Rational/Integer.
ExprPtr pi_i_coefficient(const ExprPtr& e, bool& ok) {
    ok = false;
    if (!e->is_Mul()) return ExprPtr();
    std::vector<ExprPtr> rest;
    int n_pi = 0;
    int n_i = 0;
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_Pi()) {
            ++n_pi;
        } else if (args[i]->is_ImaginaryUnit()) {
            ++n_i;
        } else {
            rest.push_back(args[i]);
        }
    }
    if (n_pi != 1 || n_i != 1) return ExprPtr();
    ExprPtr coeff;
    if (rest.empty()) {
        coeff = one();
    } else if (rest.size() == 1) {
        coeff = rest[0];
    } else {
        coeff = mul(rest);
    }
    if (!is_rational_expr(coeff)) return ExprPtr();
    ok = true;
    return coeff;
}

struct Rat {
    cpp_int p;
    cpp_int q;
};

Rat rat_make(cpp_int p, cpp_int q) {
    if (q < 0) {
        p = -p;
        q = -q;
    }
    if (p == 0) {
        return Rat{cpp_int(0), cpp_int(1)};
    }
    const cpp_int g = detail::gcd_int(p, q);
    return Rat{p / g, q / g};
}

Rat rat_add(const Rat& a, const Rat& b) {
    return rat_make(a.p * b.q + b.p * a.q, a.q * b.q);
}

Rat rat_mul(const Rat& a, const Rat& b) {
    return rat_make(a.p * b.p, a.q * b.q);
}

bool expr_as_rat(const ExprPtr& e, Rat& out) {
    if (!is_rational_expr(e)) return false;
    const detail::RatData& d = detail::rat_data(e);
    out = rat_make(d.p, d.q);
    return true;
}

// Match a real rational + rational*I Add (used by log's algebraic branch).
bool split_complex_rational(const ExprPtr& e, Rat& re, Rat& im) {
    if (!e->is_Add()) return false;
    re = rat_make(0, 1);
    im = rat_make(0, 1);
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t k = 0; k < args.size(); ++k) {
        Rat r;
        if (expr_as_rat(args[k], r)) {
            re = rat_add(re, r);
            continue;
        }
        ExprPtr coeff;
        if (args[k]->is_ImaginaryUnit()) {
            coeff = one();
        } else if (args[k]->is_Mul()) {
            std::vector<ExprPtr> rest;
            int n_i = 0;
            const std::vector<ExprPtr>& fa = args[k]->args();
            for (std::size_t j = 0; j < fa.size(); ++j) {
                if (fa[j]->is_ImaginaryUnit() && n_i == 0) {
                    ++n_i;
                } else {
                    rest.push_back(fa[j]);
                }
            }
            if (n_i != 1) return false;
            if (rest.empty()) {
                coeff = one();
            } else if (rest.size() == 1) {
                coeff = rest[0];
            } else {
                coeff = mul(rest);
            }
        } else {
            return false;
        }
        if (!expr_as_rat(coeff, r)) return false;
        im = rat_add(im, r);
    }
    return true;
}

ExprPtr log_complex_algebraic(const ExprPtr& arg) {
    Rat r;
    Rat i;
    if (!split_complex_rational(arg, r, i)) return ExprPtr();
    if (i.p == 0) return ExprPtr();
    if (r.p == 0) return ExprPtr();
    if (r.q != i.q) return ExprPtr();
    const bool same = (r.p == i.p);
    const bool opposite = (r.p == -i.p);
    if (!same && !opposite) return ExprPtr();
    const bool r_pos = r.p > 0;
    // angle / (pi/4)
    int k;
    if (same) {
        k = r_pos ? 1 : -3;
    } else {
        k = r_pos ? -1 : 3;
    }
    const Rat sq = rat_add(rat_mul(r, r), rat_mul(i, i));
    const ExprPtr modulus = sqrt(detail::make_rat(sq.p, sq.q));
    const ExprPtr angle = mul(std::vector<ExprPtr>{
        detail::make_rat(k, 4), pi(), imaginary_unit()});
    return add(std::vector<ExprPtr>{log::make(modulus), angle});
}

ExprPtr exp_pi_i_coeff(const ExprPtr& arg) {
    bool ok = false;
    const ExprPtr coeff = pi_i_coefficient(arg, ok);
    if (!ok) return ExprPtr();
    const detail::RatData& d = detail::rat_data(coeff);
    const cpp_int p = d.p;
    const cpp_int q = d.q;

    // if (2*coeff).is_integer:
    //   even -> 1, odd -> -1, coeff+1/2 even -> -I, odd -> I
    if (q == 1 || q == 2) {
        if (rational_is_even(p, q)) return one();
        if (rational_is_odd(p, q)) return negative_one();
        bool shifted_odd = false;
        if (half_shift_int_part(p, q, shifted_odd)) {
            if (!shifted_odd) return negate_expr(imaginary_unit());
            return imaginary_unit();
        }
    }
    // elif coeff.is_Rational: ncoeff = coeff % 2; if ncoeff > 1: ncoeff -= 2
    const cpp_int twice_q = 2 * q;
    cpp_int r = p % twice_q;
    if (r < 0) r += twice_q;  // 0 <= r < 2q
    if (r > q) r -= twice_q;  // (-q, q] corresponds to ncoeff in (-1, 1]
    if (r != p) {
        const ExprPtr ncoeff = detail::make_rat(r, q);
        return exp::make(mul(std::vector<ExprPtr>{ncoeff, pi(), imaginary_unit()}));
    }
    return ExprPtr();
}

// exp.eval Mul branch: a single log factor combines with the numeric coeff.
ExprPtr exp_mul_log(const ExprPtr& arg) {
    const std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(arg);
    const ExprPtr coeff = cm.first;
    const ExprPtr terms = cm.second;

    std::vector<ExprPtr> factors;
    if (terms->is_Mul()) {
        factors = terms->args();
    } else {
        factors.push_back(terms);
    }

    bool has_log = false;
    for (std::size_t i = 0; i < factors.size(); ++i) {
        if (factors[i]->is_Log()) has_log = true;
    }
    if (!has_log) return ExprPtr();

    std::vector<ExprPtr> coeffs;
    coeffs.push_back(coeff);
    ExprPtr log_term;
    bool log_seen = false;
    for (std::size_t i = 0; i < factors.size(); ++i) {
        const ExprPtr& term = factors[i];
        if (term->is_Log()) {
            if (log_seen) return ExprPtr();
            log_seen = true;
            log_term = static_cast<const log&>(*term).arg();
        } else if (expr_is_number(*term)) {
            coeffs.push_back(term);
        } else {
            return ExprPtr();
        }
    }
    if (!log_seen) return ExprPtr();
    return Pow::make(log_term, mul(coeffs));
}

}  // namespace

namespace {

detail::ExprCache& exp_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("exp");
    return *cache;
}

detail::ExprCache& log_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("log");
    return *cache;
}

}  // namespace

exp::exp(const ExprPtr& arg) : Expr(std::vector<ExprPtr>{arg}) {}

ExprPtr exp::make(const ExprPtr& arg) {
    if (!arg) {
        throw BaseCoreError("exp: null argument");
    }
    return detail::cached_expr(exp_cache(), arg, [&arg]() -> ExprPtr {
        // exp(zoo) == nan upstream; this slice models NaN results via BaseCoreError
        // (same convention as Add/Mul NaN cases) rather than returning exp(zoo).
        if (arg->is_ComplexInfinity()) {
            throw BaseCoreError("exp(zoo): NaN result is not supported in this slice");
        }
        if (arg->is_Number()) {
            if (arg->is_Rational() && detail::rat_data(arg).p == 0) return one();
            if (arg->is_Integer() && detail::rat_data(arg).p == 1) return exp1();
        }
        if (arg->is_Log()) {
            return static_cast<const log&>(*arg).arg();
        }
        if (arg->is_Mul()) {
            ExprPtr r = exp_pi_i_coeff(arg);
            if (r) return r;
            ExprPtr l = exp_mul_log(arg);
            if (l) return l;
        }
        if (arg->is_Add()) {
            std::vector<ExprPtr> out;
            std::vector<ExprPtr> add_terms;
            bool argchanged = false;
            const std::vector<ExprPtr>& args = arg->args();
            for (std::size_t i = 0; i < args.size(); ++i) {
                const ExprPtr& a = args[i];
                if (a->is_Integer() && detail::rat_data(a).p == 1 && detail::rat_data(a).q == 1) {
                    add_terms.push_back(a);
                    continue;
                }
                ExprPtr newa = exp::make(a);
                if (newa && newa->is_Exp()) {
                    const ExprPtr& newarg = static_cast<const exp&>(*newa).arg();
                    if (!eq(newarg, a)) {
                        add_terms.push_back(newarg);
                        argchanged = true;
                    } else {
                        add_terms.push_back(a);
                    }
                } else {
                    out.push_back(newa);
                }
            }
            if (!out.empty() || argchanged) {
                if (add_terms.empty()) {
                    return mul(out);
                }
                ExprPtr addpart = Add::make(add_terms);
                ExprPtr exp_part;
                if (addpart->is_Integer() && detail::rat_data(addpart).p == 0) {
                    exp_part = one();
                } else {
                    exp_part = exp::make(addpart);
                }
                if (!out.empty() && !eq(exp_part, one())) {
                    out.push_back(exp_part);
                } else if (out.empty()) {
                    out.push_back(exp_part);
                }
                return mul(out);
            }
        }
        const detail::FactIds& ids = detail::fact_ids();
        if (detail::ask_fact(*arg, ids.zero) == Tri_True) {
            return one();
        }
        return ExprPtr(new exp(arg));
    });
}

log::log(const ExprPtr& arg) : Expr(std::vector<ExprPtr>{arg}) {}

ExprPtr log::make(const ExprPtr& arg) {
    if (!arg) {
        throw BaseCoreError("log: null argument");
    }
    return detail::cached_expr(log_cache(), arg, [&arg]() -> ExprPtr {
        // SymPy log(0) == log(Float(0)) == log(zoo) == zoo (log(-zoo) == zoo too,
        // and -zoo normalizes to zoo in this slice).
        if (arg->is_ComplexInfinity()) {
            return zoo();
        }
        const detail::FactIds& ids = detail::fact_ids();
        if (arg->is_Number()) {
            if (arg->is_Rational() && detail::rat_data(arg).p == 0) {
                return zoo();
            }
            if (arg->is_Integer() && detail::rat_data(arg).p == 1) {
                return zero();
            }
            if (arg->is_Rational() && !arg->is_Integer() && detail::rat_data(arg).p == 1) {
                return negate_expr(log::make(detail::make_int(detail::rat_data(arg).q)));
            }
        }
        if (arg->is_Pow() && arg->args()[0]->is_Exp1() &&
            detail::ask_fact(*arg->args()[1], ids.extended_real) == Tri_True) {
            return arg->args()[1];
        }
        if (arg->is_Exp()) {
            const ExprPtr& inner = static_cast<const exp&>(*arg).arg();
            if (detail::ask_fact(*inner, ids.extended_real) == Tri_True) {
                return inner;
            }
        }
        if (expr_is_number(*arg)) {
            if (detail::ask_fact(*arg, ids.negative) == Tri_True) {
                return add(std::vector<ExprPtr>{
                    mul(std::vector<ExprPtr>{imaginary_unit(), pi()}),
                    log::make(negate_expr(arg))});
            }
            if (arg->is_Exp1()) {
                return one();
            }
        }
        if (detail::ask_fact(*arg, ids.zero) == Tri_True ||
            (arg->is_Float() && detail::numval_sign_expr(arg) == 0)) {
            return zoo();
        }
        if (!arg->is_Add()) {
            ExprPtr coeff = as_coefficient_i(arg);
            if (coeff && coeff->is_Rational()) {
                const detail::RatData& cd = detail::rat_data(coeff);
                if (cd.p >= 0) {
                    ExprPtr half_pi_i = mul(std::vector<ExprPtr>{
                        pi(), imaginary_unit(), detail::make_rat(1, 2)});
                    ExprPtr lg = log::make(coeff);
                    return add(std::vector<ExprPtr>{half_pi_i, lg});
                }
                ExprPtr neg_half_pi_i = mul(std::vector<ExprPtr>{
                    negative_one(), pi(), imaginary_unit(), detail::make_rat(1, 2)});
                ExprPtr lg = log::make(detail::make_rat(-cd.p, cd.q));
                return add(std::vector<ExprPtr>{neg_half_pi_i, lg});
            }
        }
        if (arg->is_Add() && expr_is_number(*arg)) {
            ExprPtr r = log_complex_algebraic(arg);
            if (r) return r;
        }
        return ExprPtr(new log(arg));
    });
}

}  // namespace symcpp