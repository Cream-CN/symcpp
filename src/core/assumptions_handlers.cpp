// SymC++ core/assumptions_handlers.cpp
// The `_eval_is_<fact>` handlers of sympy.core.numbers / add / mul / power.
//
// Every handler keeps the upstream control flow so that the three-valued
// answers match; branches that upstream implements in terms of modules this
// fork does not have yet (exp/log/arg, `_monotonic_sign`, noncommutative
// objects) return None, which the rule engine then treats as "unknown".
#include <cstddef>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/numeric_sign_internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/tri_internal.hpp"

namespace symcpp {
namespace detail {
namespace {

Tri B(bool value) { return tri_from_bool(value); }

const FactIds& F() { return fact_ids(); }

Tri ask_e(const ExprPtr& expr, int fact) { return ask_fact(*expr, fact); }
Tri ask_e(const Basic& expr, int fact) { return ask_fact(expr, fact); }

bool abs_is_one(const ExprPtr& expr) {
    if (!expr->is_Rational()) return false;
    const RatData& d = rat_data(expr);
    return d.q == 1 && (d.p == 1 || d.p == -1);
}

bool is_int_value(const ExprPtr& expr, long long value) {
    if (!expr->is_Integer()) return false;
    return rat_data(expr).p == value;
}

bool is_half(const ExprPtr& expr) {
    if (!expr->is_Rational()) return false;
    const RatData& d = rat_data(expr);
    return d.p == 1 && d.q == 2;
}

bool is_two(const ExprPtr& expr) {
    if (!expr->is_Integer()) return false;
    return rat_data(expr).p == 2;
}

// Principal argument expressed in units of pi, restricted to the shapes this
// port can name exactly: real numbers, +-I, and powers of them with a rational
// exponent (--- the branch cut along the negative real axis turns the argument
// into `r*arg(b)` wrapped into (-pi, pi]).  Anything else stays unknown, which
// is the same as leaving SymPy's `arg()` unevaluated.
bool arg_over_pi(const ExprPtr& base, cpp_int& num, cpp_int& den);

bool normalize_arg_over_pi(cpp_int p, cpp_int q, cpp_int& num, cpp_int& den) {
    // Fold the value into (-pi, pi] the way `arg` does.
    if (q < 0) {
        p = -p;
        q = -q;
    }
    cpp_int whole = p / q;
    cpp_int rem = p % q;
    if (rem < 0) {
        whole -= 1;
        rem += q;
    }
    if (whole % 2 == 0) {
        p = rem;
    } else if (rem == 0) {
        p = 1;
        q = 1;
    } else {
        p = rem - q;
    }
    const cpp_int g = gcd_int(abs_int(p), q);
    if (g > 1) {
        p /= g;
        q /= g;
    }
    if (p == 0) q = 1;
    num = p;
    den = q;
    return true;
}

bool arg_over_pi(const ExprPtr& base, cpp_int& num, cpp_int& den) {
    if (base->is_ImaginaryUnit()) {
        num = 1;
        den = 2;
        return true;
    }
    if (base->is_Number()) {
        const int sign = numval_sign_expr(base);
        if (sign == 0) return false;  // arg(0) is undefined
        num = sign > 0 ? cpp_int(0) : cpp_int(1);
        den = 1;
        return true;
    }
    if (base->is_Mul()) {
        // The argument of a product is the sum of the arguments, folded at the
        // end: each factor is named in (-pi, pi], so the sum is exact modulo
        // 2*pi and the fold picks the principal value.
        const std::vector<ExprPtr>& args = base->args();
        if (args.empty()) return false;
        cpp_int acc_p = 0;
        cpp_int acc_q = 1;
        for (std::size_t i = 0; i < args.size(); ++i) {
            cpp_int fp = 0;
            cpp_int fq = 1;
            if (!arg_over_pi(args[i], fp, fq)) return false;
            acc_p = acc_p * fq + fp * acc_q;
            acc_q = acc_q * fq;
            const cpp_int g = gcd_int(abs_int(acc_p), acc_q);
            if (g > 1) {
                acc_p /= g;
                acc_q /= g;
            }
        }
        return normalize_arg_over_pi(acc_p, acc_q, num, den);
    }
    if (base->is_Pow() && base->args().size() == 2) {
        const ExprPtr& b = base->args()[0];
        const ExprPtr& r = base->args()[1];
        if (!r->is_Rational()) return false;
        cpp_int inner_num = 0;
        cpp_int inner_den = 1;
        if (!arg_over_pi(b, inner_num, inner_den)) return false;
        const RatData& rd = rat_data(r);
        return normalize_arg_over_pi(rd.p * inner_num, rd.q * inner_den, num, den);
    }
    return false;
}

bool has_arg(const ExprPtr& expr, const ExprPtr& needle) {
    const std::vector<ExprPtr>& args = expr->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (eq(args[i], needle)) return true;
    }
    return false;
}

bool all_true(const std::vector<ExprPtr>& args, int fact) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (ask_e(args[i], fact) != Tri_True) return false;
    }
    return true;
}

Tri fuzzy_of_fact(const std::vector<ExprPtr>& args, int fact, bool quick_exit) {
    std::vector<Tri> values;
    values.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        values.push_back(ask_e(args[i], fact));
    }
    return fuzzy_group(values, quick_exit);
}

// sympy relational.is_gt(expr, 1): comparisons with an Integer argument are
// decided, anything else stays unknown.
bool is_gt_one(const ExprPtr& expr) {
    if (!expr->is_Rational()) return false;
    const RatData& d = rat_data(expr);
    if (d.q != 1) return false;
    return d.p > 1;
}

bool is_odd_number(const ExprPtr& expr) {
    return expr->is_Rational() && ask_e(expr, F().odd) == Tri_True;
}

bool is_even_number(const ExprPtr& expr) {
    return expr->is_Rational() && ask_e(expr, F().even) == Tri_True;
}

}  // namespace

// ---------------------------------------------------------------------------
// sympy.core.numbers.Rational
// ---------------------------------------------------------------------------
Tri handler_number(const Basic& expr, int fact) {
    const RatData& d = static_cast<const Rational&>(expr).data();
    const FactIds& f = F();
    if (fact == f.positive || fact == f.extended_positive) return B(d.p > 0);
    if (fact == f.negative || fact == f.extended_negative) return B(d.p < 0);
    if (fact == f.zero) return B(d.p == 0);
    return Tri_Unknown;
}

// ---------------------------------------------------------------------------
// sympy.core.numbers.Float
// ---------------------------------------------------------------------------
Tri handler_float(const Basic& expr, int fact) {
    const FloatData& d = float_data(expr);
    const FactIds& f = F();
    if (fact == f.positive || fact == f.extended_positive) return B(mpf_sign(d.mpf) > 0);
    if (fact == f.negative || fact == f.extended_negative) return B(mpf_sign(d.mpf) < 0);
    if (fact == f.zero) return B(mpf_sign(d.mpf) == 0);
    if (fact == f.finite) return Tri_True;
    if (fact == f.infinite) return Tri_False;
    if (fact == f.integer) {
        // Float._eval_is_integer: zero -> True; not int_valued -> False;
        // otherwise None.  int_valued(x) is x._mpf_[2] >= 0 for a Float.
        if (mpf_sign(d.mpf) == 0) return Tri_True;
        if (d.mpf.exp < 0) return Tri_False;
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

// ---------------------------------------------------------------------------
// sympy.core.numbers.Integer
// ---------------------------------------------------------------------------
namespace {

cpp_int powmod(const cpp_int& base, const cpp_int& exponent, const cpp_int& modulus) {
    cpp_int result = 1;
    cpp_int b = base % modulus;
    cpp_int e = exponent;
    while (e > 0) {
        if ((e & 1) != 0) result = (result * b) % modulus;
        b = (b * b) % modulus;
        e >>= 1;
    }
    return result;
}

bool miller_rabin(const cpp_int& n, const cpp_int& a) {
    // n odd and > a, caller guarantees a < n.
    cpp_int d = n - 1;
    unsigned long s = 0;
    while ((d & 1) == 0) {
        d >>= 1;
        ++s;
    }
    cpp_int x = powmod(a, d, n);
    if (x == 1 || x == n - 1) return true;
    for (unsigned long r = 1; r < s; ++r) {
        x = (x * x) % n;
        if (x == n - 1) return true;
    }
    return false;
}

}  // namespace

Tri is_prime_integer(const Basic& integer) {
    const cpp_int& p = static_cast<const Rational&>(integer).data().p;
    if (p < 2) return Tri_False;

    static const int small_primes[] = {2,  3,  5,  7,  11, 13, 17, 19, 23,
                                       29, 31, 37, 41, 43, 47, 53, 59, 61,
                                       67, 71, 73, 79, 83, 89, 97};
    for (std::size_t i = 0; i < sizeof(small_primes) / sizeof(small_primes[0]); ++i) {
        const cpp_int prime(small_primes[i]);
        if (p == prime) return Tri_True;
        if ((p % prime) == 0) return Tri_False;
    }

    // Deterministic Miller-Rabin bound: the bases below decide every n below
    // 3,317,044,064,679,887,385,961,981.  Above that upstream uses BPSW, which
    // this port does not implement yet, so the answer stays unknown.
    static const cpp_int kBound("3317044064679887385961981");
    if (p >= kBound) return Tri_Unknown;

    static const int bases[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    for (std::size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); ++i) {
        if (!miller_rabin(p, cpp_int(bases[i]))) return Tri_False;
    }
    return Tri_True;
}

Tri handler_integer(const Basic& expr, int fact) {
    const cpp_int& p = static_cast<const Rational&>(expr).data().p;
    const FactIds& f = F();
    if (fact == f.odd) return B((p % 2) != 0);
    if (fact == f.prime) return is_prime_integer(expr);
    if (fact == f.composite) {
        if (p > 1) return tri_not(is_prime_integer(expr));
        return Tri_False;
    }
    return Tri_Unknown;
}

// ---------------------------------------------------------------------------
// sympy.core.add.Add
// ---------------------------------------------------------------------------
namespace {

Tri add_sign(const Basic& expr, bool positive) {
    const std::vector<ExprPtr>& args = expr.args();
    const FactIds& f = F();

    bool pos = false;          // a term has the wanted sign
    bool along = false;        // a term is weakly on the wanted side
    bool opposite = false;     // a term is weakly on the opposite side
    bool unknown_sign = false;
    bool saw_true = false;
    bool saw_false = false;

    std::vector<ExprPtr> live;
    live.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (ask_e(args[i], f.zero) != Tri_True) live.push_back(args[i]);
    }
    if (live.empty()) return Tri_False;

    for (std::size_t i = 0; i < live.size(); ++i) {
        const ExprPtr& a = live[i];
        const Tri same = ask_e(a, positive ? f.extended_positive : f.extended_negative);
        const Tri infinite = ask_e(a, f.infinite);
        if (infinite == Tri_True) {
            std::vector<Tri> pair;
            pair.push_back(same);
            pair.push_back(ask_e(a, positive ? f.extended_nonnegative
                                             : f.extended_nonpositive));
            const Tri outcome = fuzzy_or(pair);
            if (outcome == Tri_True) saw_true = true;
            if (outcome == Tri_False) saw_false = true;
            if (saw_true && saw_false) return Tri_Unknown;
        }
        if (same == Tri_True) {
            pos = true;
            continue;
        }
        // Upstream checks the weak fact of the wanted side first, then the
        // weak fact of the opposite side.
        if (ask_e(a, positive ? f.extended_nonnegative : f.extended_nonpositive) ==
            Tri_True) {
            along = true;
            continue;
        }
        if (ask_e(a, positive ? f.extended_nonpositive : f.extended_nonnegative) ==
            Tri_True) {
            opposite = true;
            continue;
        }
        if (infinite == Tri_Unknown) return Tri_Unknown;
        unknown_sign = true;
    }

    if (saw_true || saw_false) {
        if (saw_true && saw_false) return Tri_Unknown;
        return saw_true ? Tri_True : Tri_False;
    }
    if (unknown_sign) return Tri_Unknown;
    if (pos && !opposite) return Tri_True;
    if (!pos && !along) return Tri_False;
    return Tri_Unknown;
}

}  // namespace

Tri handler_add(const Basic& expr, int fact) {
    const std::vector<ExprPtr>& args = expr.args();
    const FactIds& f = F();

    if (fact == f.real || fact == f.extended_real || fact == f.complex ||
        fact == f.finite || fact == f.integer || fact == f.rational ||
        fact == f.algebraic) {
        return fuzzy_of_fact(args, fact, true);
    }
    if (fact == f.commutative) {
        return fuzzy_of_fact(args, fact, false);
    }
    if (fact == f.infinite) {
        bool saw_inf = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const Tri ainf = ask_e(args[i], f.infinite);
            if (ainf == Tri_Unknown) return Tri_Unknown;
            if (ainf == Tri_True) {
                if (saw_inf) return Tri_Unknown;
                saw_inf = true;
            }
        }
        return B(saw_inf);
    }
    if (fact == f.imaginary) {
        std::vector<ExprPtr> real_terms;
        std::vector<ExprPtr> imag_terms;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const ExprPtr& a = args[i];
            if (ask_e(a, f.extended_real) == Tri_True) {
                const Tri z = ask_e(a, f.zero);
                if (z == Tri_True) continue;
                if (z == Tri_False) {
                    real_terms.push_back(a);
                } else {
                    return Tri_Unknown;
                }
            } else if (ask_e(a, f.imaginary) == Tri_True) {
                imag_terms.push_back(mul(a, imaginary_unit()));
            } else if (a->is_Mul() && has_arg(a, imaginary_unit())) {
                const std::pair<ExprPtr, ExprPtr> split = as_coeff_mul(a);
                if (eq(split.second, imaginary_unit()) &&
                    ask_e(split.first, f.extended_real) == Tri_True) {
                    imag_terms.push_back(mul(split.first, negative_one()));
                } else {
                    return Tri_Unknown;
                }
            } else {
                return Tri_Unknown;
            }
        }
        const ExprPtr rest = add(real_terms);
        if (!eq(*rest, expr)) {
            const Tri rest_zero = ask_e(rest, f.zero);
            if (rest_zero == Tri_True) return tri_not(ask_e(add(imag_terms), f.zero));
            if (rest_zero == Tri_False) return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.zero) {
        std::vector<ExprPtr> real_terms;
        std::size_t zero_terms = 0;
        std::size_t imag_terms = 0;
        bool imag_or_zero = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const ExprPtr& a = args[i];
            if (ask_e(a, f.extended_real) == Tri_True) {
                const Tri z = ask_e(a, f.zero);
                if (z == Tri_True) {
                    ++zero_terms;
                } else if (z == Tri_False) {
                    real_terms.push_back(a);
                } else {
                    return Tri_Unknown;
                }
            } else if (ask_e(a, f.imaginary) == Tri_True) {
                ++imag_terms;
            } else if (a->is_Mul() && has_arg(a, imaginary_unit())) {
                const std::pair<ExprPtr, ExprPtr> split = as_coeff_mul(a);
                if (eq(split.second, imaginary_unit()) &&
                    ask_e(split.first, f.extended_real) == Tri_True) {
                    imag_or_zero = true;
                } else {
                    return Tri_Unknown;
                }
            } else {
                return Tri_Unknown;
            }
        }
        if (zero_terms == args.size()) return Tri_True;
        if (real_terms.empty() || real_terms.size() == args.size()) return Tri_Unknown;
        const Tri rest_zero = ask_e(add(real_terms), f.zero);
        if (rest_zero == Tri_True && !imag_or_zero) {
            if (imag_terms == 0) return Tri_True;
            if (imag_terms == 1) return Tri_False;
        }
        if (rest_zero == Tri_False) return Tri_False;
        return Tri_Unknown;
    }
    if (fact == f.irrational) {
        for (std::size_t i = 0; i < args.size(); ++i) {
            const Tri value = ask_e(args[i], f.irrational);
            if (value == Tri_True) {
                bool others_rational = true;
                for (std::size_t j = 0; j < args.size(); ++j) {
                    if (j == i) continue;
                    if (ask_e(args[j], f.rational) != Tri_True) {
                        others_rational = false;
                        break;
                    }
                }
                if (others_rational) return Tri_True;
                return Tri_Unknown;
            }
            if (value == Tri_Unknown) return Tri_Unknown;
        }
        return Tri_False;
    }
    if (fact == f.extended_positive || fact == f.extended_negative) {
        const bool positive = (fact == f.extended_positive);
        // sympy: `Add._eval_is_extended_positive` hands numbers to Expr's evalf
        // based handler before it ever looks at the terms.
        if (expr_is_number(expr)) {
            const NumericSign sign = numeric_sign(expr);
            if (sign == NumericSign_Positive) return B(positive);
            if (sign == NumericSign_Negative) return B(!positive);
            if (sign == NumericSign_Zero) return Tri_False;
            // Complex numeric sums have no significant evalf(2) Float, so
            // Expr._eval_is_extended_positive_negative returns None (facts
            // may still infer False when extended_real is False).
            if (sign == NumericSign_NonReal) return Tri_Unknown;
        }
        return add_sign(expr, positive);
    }
    return Tri_Unknown;
}

// ---------------------------------------------------------------------------
// sympy.core.mul.Mul
// ---------------------------------------------------------------------------
namespace {

// Mul._eval_real_imag(real).
Tri mul_real_imag(const Basic& expr, bool real) {
    const std::vector<ExprPtr>& args = expr.args();
    const FactIds& f = F();

    Tri zero = Tri_False;
    ExprPtr odd_term;  // t_not_re_im

    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& t = args[i];
        std::vector<Tri> pair;
        pair.push_back(ask_e(t, f.complex));
        pair.push_back(ask_e(t, f.infinite));
        if (fuzzy_or(pair) == Tri_False && ask_e(t, f.extended_real) == Tri_False) {
            return Tri_False;
        } else if (ask_e(t, f.imaginary) == Tri_True) {
            real = !real;
        } else if (ask_e(t, f.extended_real) == Tri_True) {
            const Tri z = ask_e(t, f.zero);
            if (z != Tri_True && zero == Tri_False) {
                zero = (z == Tri_Unknown) ? Tri_Unknown : Tri_False;
            } else if (z == Tri_True) {
                if (all_true(args, f.finite)) return Tri_True;
                return Tri_Unknown;
            }
        } else if (ask_e(t, f.extended_real) == Tri_False) {
            if (odd_term) return Tri_Unknown;
            odd_term = t;
        } else if (ask_e(t, f.imaginary) == Tri_False) {
            if (odd_term) return Tri_Unknown;
            odd_term = t;
        } else {
            return Tri_Unknown;
        }
    }

    if (odd_term) {
        if (ask_e(odd_term, f.extended_real) == Tri_False) {
            if (real) return zero;
        }
        if (ask_e(odd_term, f.imaginary) == Tri_False) {
            if (!real) return zero;
        }
        return Tri_Unknown;
    }
    if (zero == Tri_False) return B(real);
    if (real) return Tri_True;
    return Tri_Unknown;
}

Tri mul_pos_neg(const Basic& expr, int sign) {
    const std::vector<ExprPtr>& args = expr.args();
    const FactIds& f = F();

    bool saw_non = false;
    bool saw_not = false;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& t = args[i];
        if (ask_e(t, f.extended_positive) == Tri_True) {
            continue;
        } else if (ask_e(t, f.extended_negative) == Tri_True) {
            sign = -sign;
        } else if (ask_e(t, f.zero) == Tri_True) {
            if (all_true(args, f.finite)) return Tri_False;
            return Tri_Unknown;
        } else if (ask_e(t, f.extended_nonpositive) == Tri_True) {
            sign = -sign;
            saw_non = true;
        } else if (ask_e(t, f.extended_nonnegative) == Tri_True) {
            saw_non = true;
        } else if (ask_e(t, f.positive) == Tri_False) {
            sign = -sign;
            if (saw_not) return Tri_Unknown;
            saw_not = true;
        } else if (ask_e(t, f.negative) == Tri_False) {
            if (saw_not) return Tri_Unknown;
            saw_not = true;
        } else {
            return Tri_Unknown;
        }
    }
    if (sign == 1 && !saw_non && !saw_not) return Tri_True;
    if (sign < 0) return Tri_False;
    return Tri_Unknown;
}

Tri mul_integer(const Basic& expr) {
    const std::vector<ExprPtr>& args = expr.args();
    const FactIds& f = F();

    const Tri is_rational = handler_mul(expr, f.rational);
    if (is_rational == Tri_False) return Tri_False;

    std::vector<ExprPtr> numerators;
    std::vector<ExprPtr> denominators;
    bool unknown = false;

    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& a = args[i];
        bool hit = false;
        if (ask_e(a, f.integer) == Tri_True) {
            if (!abs_is_one(a)) numerators.push_back(a);
        } else if (a->is_Rational()) {
            const RatData& d = rat_data(a);
            const ExprPtr n = make_int(d.p);
            const ExprPtr den = make_int(d.q);
            if (!abs_is_one(n)) numerators.push_back(n);
            if (!abs_is_one(den)) denominators.push_back(den);
        } else if (a->is_Pow()) {
            const ExprPtr& b = a->args()[0];
            const ExprPtr& e = a->args()[1];
            if (ask_e(b, f.integer) != Tri_True || ask_e(e, f.integer) != Tri_True) {
                hit = true;
                unknown = true;
            }
            if (ask_e(e, f.negative) == Tri_True) {
                denominators.push_back(is_half(a) ? make_int(2) : pow(a, negative_one()));
            } else if (!hit) {
                // int base and positive int exponent: a = b**e is an integer,
                // but `hit` is False only when both are integers, so upstream
                // asserts here and returns None for an unknown exponent sign.
                return Tri_Unknown;
            } else {
                return Tri_Unknown;
            }
        } else {
            return Tri_Unknown;
        }
    }

    if (denominators.empty() && !unknown) return Tri_True;

    const bool any_den_gt_one = [&]() {
        for (std::size_t i = 0; i < denominators.size(); ++i) {
            if (!is_gt_one(denominators[i])) return false;
        }
        return !denominators.empty();
    }();
    if (numerators.empty() && !denominators.empty() && any_den_gt_one) return Tri_False;
    if (unknown) return Tri_Unknown;

    bool all_odd = !numerators.empty();
    bool any_even = false;
    bool all_even = !numerators.empty();
    for (std::size_t i = 0; i < numerators.size(); ++i) {
        if (!is_odd_number(numerators[i])) all_odd = false;
        if (is_even_number(numerators[i])) any_even = true;
        if (!is_even_number(numerators[i])) all_even = false;
    }
    bool any_den_even = false;
    bool all_den_odd = !denominators.empty();
    for (std::size_t i = 0; i < denominators.size(); ++i) {
        if (is_even_number(denominators[i])) any_den_even = true;
        if (!is_odd_number(denominators[i])) all_den_odd = false;
    }
    if (all_odd && any_den_even) return Tri_False;
    if (any_even && denominators.size() == 1 && is_two(denominators[0])) return Tri_True;
    if (all_even && all_den_odd) {
        const Tri positive = ask_e(sub(mul(denominators), one()), f.positive);
        if (positive == Tri_True) return Tri_False;
    }
    // The remaining refinements (power-of-two exponents, `trailing`) need the
    // polynomial machinery; upstream answers them only for known-integer
    // symbols, which this fork cannot express yet.
    return Tri_Unknown;
}

}  // namespace

Tri handler_mul(const Basic& expr, int fact) {
    const std::vector<ExprPtr>& args = expr.args();
    const FactIds& f = F();

    if (fact == f.commutative) return fuzzy_of_fact(args, fact, false);
    if (fact == f.polar) {
        // Mul._eval_is_polar: `any(arg.is_polar ...) and all(arg.is_polar or
        // arg.is_positive ...)`.  Python's any()/all() coerce every operand to
        // bool, so an unknown argument counts as False and the result is always
        // True or False, never None.
        bool has_polar = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (ask_e(args[i], f.polar) == Tri_True) {
                has_polar = true;
                break;
            }
        }
        if (!has_polar) return Tri_False;
        bool all_polar = true;
        for (std::size_t i = 0; i < args.size(); ++i) {
            Tri v = ask_e(args[i], f.polar);
            if (v != Tri_True) v = ask_e(args[i], f.positive);
            if (v != Tri_True) {
                all_polar = false;
                break;
            }
        }
        return tri_from_bool(all_polar);
    }
    if (fact == f.complex) {
        const Tri comp = fuzzy_of_fact(args, fact, false);
        if (comp == Tri_False) {
            bool any_infinite = false;
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (ask_e(args[i], f.infinite) == Tri_True) any_infinite = true;
            }
            if (any_infinite) {
                bool any_not_nonzero = false;
                for (std::size_t i = 0; i < args.size(); ++i) {
                    if (ask_e(args[i], f.zero) != Tri_False) any_not_nonzero = true;
                }
                if (any_not_nonzero) return Tri_Unknown;
                return Tri_False;
            }
        }
        return comp;
    }
    if (fact == f.zero || fact == f.infinite) {
        Tri seen_zero = Tri_False;
        Tri seen_infinite = Tri_False;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const Tri az = ask_e(args[i], f.zero);
            const Tri ai = (az == Tri_True) ? Tri_False : ask_e(args[i], f.infinite);
            if (az == Tri_True) {
                if (seen_infinite != Tri_False) return Tri_Unknown;
                seen_zero = Tri_True;
            } else if (ai == Tri_True) {
                if (seen_zero != Tri_False) return Tri_Unknown;
                seen_infinite = Tri_True;
            } else {
                if (seen_zero == Tri_False && az == Tri_Unknown) {
                    if (seen_infinite != Tri_False) return Tri_Unknown;
                    seen_zero = Tri_Unknown;
                }
                if (seen_infinite == Tri_False && ai == Tri_Unknown) {
                    if (seen_zero != Tri_False) return Tri_Unknown;
                    seen_infinite = Tri_Unknown;
                }
            }
        }
        if (fact == f.zero) {
            if (seen_zero == Tri_False) return Tri_False;
            if (seen_zero == Tri_True && seen_infinite == Tri_False) return Tri_True;
            return Tri_Unknown;
        }
        if (seen_infinite == Tri_True && seen_zero == Tri_False) return Tri_True;
        if (seen_infinite == Tri_False) return Tri_False;
        return Tri_Unknown;
    }
    if (fact == f.rational || fact == f.algebraic) {
        const Tri grouped = fuzzy_of_fact(args, fact, true);
        if (grouped == Tri_True) return Tri_True;
        if (grouped == Tri_False) {
            bool all_nonzero = true;
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (ask_e(args[i], f.zero) != Tri_False) all_nonzero = false;
            }
            if (all_nonzero) return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.integer) return mul_integer(expr);
    if (fact == f.extended_real) return mul_real_imag(expr, true);
    if (fact == f.imaginary) {
        bool ok = true;
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (ask_e(args[i], f.zero) != Tri_False) ok = false;
            if (ask_e(args[i], f.finite) != Tri_True) ok = false;
        }
        if (ok) return mul_real_imag(expr, false);
        return Tri_Unknown;
    }
    if (fact == f.irrational) {
        for (std::size_t i = 0; i < args.size(); ++i) {
            const Tri value = ask_e(args[i], f.irrational);
            if (value == Tri_True) {
                bool others = true;
                for (std::size_t j = 0; j < args.size(); ++j) {
                    if (j == i) continue;
                    const bool rational_and_nonzero =
                        ask_e(args[j], f.rational) == Tri_True &&
                        ask_e(args[j], f.zero) == Tri_False;
                    if (!rational_and_nonzero) others = false;
                }
                if (others) return Tri_True;
                return Tri_Unknown;
            }
            if (value == Tri_Unknown) return Tri_Unknown;
        }
        if (all_true(args, f.real)) return Tri_False;
        return Tri_Unknown;
    }
    if (fact == f.extended_positive) return mul_pos_neg(expr, 1);
    if (fact == f.extended_negative) return mul_pos_neg(expr, -1);
    if (fact == f.composite) {
        std::size_t big = 0;
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (ask_e(args[i], f.integer) != Tri_True) return Tri_Unknown;
            if (ask_e(args[i], f.positive) != Tri_True) return Tri_Unknown;
            if (ask_e(sub(args[i], one()), f.positive) == Tri_True) ++big;
        }
        if (big > 1) return Tri_True;
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

// ---------------------------------------------------------------------------
// sympy.core.power.Pow
// ---------------------------------------------------------------------------
namespace {

Tri pow_finite(const Basic& expr) {
    const ExprPtr& base = expr.args()[0];
    const ExprPtr& exp = expr.args()[1];
    const FactIds& f = F();

    if (ask_e(exp, f.negative) == Tri_True) {
        if (ask_e(base, f.zero) == Tri_True) return Tri_False;
        if (ask_e(base, f.infinite) == Tri_True || ask_e(base, f.nonzero) == Tri_True) {
            return Tri_True;
        }
    }
    const Tri base_finite = ask_e(base, f.finite);
    if (base_finite == Tri_Unknown) return Tri_Unknown;
    const Tri exp_finite = ask_e(exp, f.finite);
    if (exp_finite == Tri_Unknown) return Tri_Unknown;
    if (base_finite == Tri_True && exp_finite == Tri_True) {
        if (ask_e(exp, f.nonnegative) == Tri_True ||
            ask_e(base, f.zero) == Tri_False) {
            return Tri_True;
        }
    }
    return Tri_Unknown;
}

}  // namespace

Tri handler_pow(const Basic& expr, int fact) {
    const ExprPtr& base = expr.args()[0];
    const ExprPtr& exp = expr.args()[1];
    const FactIds& f = F();

    if (fact == f.even) {
        if (ask_e(exp, f.integer) == Tri_True && ask_e(exp, f.positive) == Tri_True &&
            ask_e(base, f.integer) == Tri_True) {
            return ask_e(base, f.even);
        }
        return Tri_Unknown;
    }
    if (fact == f.finite) return pow_finite(expr);
    if (fact == f.polar) {
        // Pow._eval_is_polar: `return self.base.is_polar` (None stays None).
        return ask_e(base, f.polar);
    }
    if (fact == f.negative) {
        const Tri ext_neg = handler_pow(expr, f.extended_negative);
        if (ext_neg == Tri_True) return ask_e(expr, f.finite);
        return ext_neg;
    }
    if (fact == f.extended_positive) {
        if (eq(base, exp)) {
            if (ask_e(base, f.extended_nonnegative) == Tri_True) return Tri_True;
        } else if (ask_e(base, f.positive) == Tri_True) {
            if (ask_e(exp, f.real) == Tri_True) return Tri_True;
        } else if (ask_e(base, f.extended_negative) == Tri_True) {
            if (ask_e(exp, f.even) == Tri_True) return Tri_True;
            if (ask_e(exp, f.odd) == Tri_True) return Tri_False;
        } else if (ask_e(base, f.zero) == Tri_True) {
            if (ask_e(exp, f.extended_real) == Tri_True) return ask_e(exp, f.zero);
        } else if (ask_e(base, f.extended_nonpositive) == Tri_True) {
            if (ask_e(exp, f.odd) == Tri_True) return Tri_False;
        } else if (ask_e(base, f.imaginary) == Tri_True) {
            if (ask_e(exp, f.integer) == Tri_True) {
                if (exp->is_Integer()) {
                    const cpp_int m = rat_data(exp).p % 4;
                    if (m == 0) return Tri_True;
                    return Tri_False;
                }
            }
            if (ask_e(exp, f.imaginary) == Tri_True) return Tri_Unknown;
        }
        return Tri_Unknown;
    }
    if (fact == f.extended_negative) {
        if (is_half(exp)) {
            if (ask_e(base, f.complex) == Tri_True ||
                ask_e(base, f.extended_real) == Tri_True) {
                return Tri_False;
            }
        }
        if (ask_e(base, f.extended_negative) == Tri_True) {
            if (ask_e(exp, f.odd) == Tri_True && ask_e(base, f.finite) == Tri_True) {
                return Tri_True;
            }
            if (ask_e(exp, f.even) == Tri_True) return Tri_False;
        } else if (ask_e(base, f.extended_positive) == Tri_True ||
                   ask_e(base, f.zero) == Tri_True) {
            if (ask_e(exp, f.extended_real) == Tri_True) return Tri_False;
        } else if (ask_e(base, f.extended_nonnegative) == Tri_True) {
            if (ask_e(exp, f.extended_nonnegative) == Tri_True) return Tri_False;
        } else if (ask_e(base, f.extended_nonpositive) == Tri_True ||
                   ask_e(base, f.extended_real) == Tri_True) {
            if (ask_e(exp, f.even) == Tri_True) return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.zero) {
        if (ask_e(base, f.zero) == Tri_True) {
            if (ask_e(exp, f.extended_positive) == Tri_True) return Tri_True;
            if (ask_e(exp, f.extended_nonpositive) == Tri_True) return Tri_False;
        } else if (ask_e(base, f.zero) == Tri_False) {
            if (ask_e(base, f.finite) == Tri_True && ask_e(exp, f.finite) == Tri_True) {
                return Tri_False;
            }
            if (ask_e(exp, f.negative) == Tri_True) return ask_e(base, f.infinite);
            if (ask_e(exp, f.nonnegative) == Tri_True) return Tri_False;
            // exp infinite needs `abs(base)`; no infinities exist in this slice.
        } else if (ask_e(base, f.finite) == Tri_True &&
                   ask_e(exp, f.negative) == Tri_True) {
            return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.integer) {
        if (ask_e(base, f.rational) == Tri_True) {
            if (ask_e(base, f.integer) == Tri_False && ask_e(exp, f.positive) == Tri_True) {
                return Tri_False;  // rational ** nonnegative
            }
        }
        if (ask_e(base, f.integer) == Tri_True && ask_e(exp, f.integer) == Tri_True) {
            if (is_int_value(base, -1)) return Tri_True;
            if (ask_e(exp, f.nonnegative) == Tri_True || ask_e(exp, f.positive) == Tri_True) {
                return Tri_True;
            }
        }
        if (ask_e(base, f.integer) == Tri_True && ask_e(exp, f.negative) == Tri_True &&
            (ask_e(exp, f.finite) == Tri_True || ask_e(exp, f.integer) == Tri_True)) {
            if (ask_e(sub(base, one()), f.zero) == Tri_False &&
                ask_e(add(base, one()), f.zero) == Tri_False) {
                return Tri_False;
            }
        }
        if (base->is_Number() && exp->is_Number()) {
            // The Pow survived evaluation, so re-evaluating cannot yield an
            // Integer: `check.is_Integer` is False.
            return Tri_False;
        }
        if (ask_e(exp, f.negative) == Tri_True && ask_e(base, f.positive) == Tri_True &&
            ask_e(sub(base, one()), f.positive) == Tri_True) {
            return Tri_False;
        }
        if (ask_e(exp, f.negative) == Tri_True && ask_e(base, f.negative) == Tri_True &&
            ask_e(add(base, one()), f.negative) == Tri_True) {
            return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.extended_real) {
        const Tri real_base = ask_e(base, f.extended_real);
        if (real_base == Tri_Unknown) return Tri_Unknown;
        const Tri real_exp = ask_e(exp, f.extended_real);
        if (real_exp == Tri_Unknown) return Tri_Unknown;
        if (real_base == Tri_True && real_exp == Tri_True) {
            if (ask_e(base, f.extended_positive) == Tri_True) return Tri_True;
            if (ask_e(base, f.extended_nonnegative) == Tri_True &&
                ask_e(exp, f.extended_nonnegative) == Tri_True) {
                return Tri_True;
            }
            if (ask_e(exp, f.integer) == Tri_True &&
                ask_e(base, f.extended_nonzero) == Tri_True) {
                return Tri_True;
            }
            if (ask_e(exp, f.integer) == Tri_True &&
                ask_e(exp, f.nonnegative) == Tri_True) {
                return Tri_True;
            }
            if (ask_e(base, f.extended_negative) == Tri_True && exp->is_Rational()) {
                return Tri_False;
            }
        }
        if (real_exp == Tri_True && ask_e(exp, f.extended_negative) == Tri_True &&
            ask_e(base, f.zero) == Tri_False) {
            return ask_e(pow(base, mul(negative_one(), exp)), f.extended_real);
        }
        if (ask_e(base, f.imaginary) == Tri_True) {
            if (ask_e(exp, f.integer) == Tri_True) {
                if (ask_e(exp, f.even) == Tri_True) return Tri_True;
                if (ask_e(exp, f.odd) == Tri_True) return Tri_False;
            }
            if (ask_e(exp, f.imaginary) == Tri_True) return Tri_Unknown;
            if (exp->is_Add()) {
                // Upstream evaluates `Mul(base**c, base**a, evaluate=False)`;
                // an unevaluated product is not expressible here.
                return Tri_Unknown;
            }
            if (eq(base, imaginary_unit()) ||
                eq(base, mul(negative_one(), imaginary_unit()))) {
                if (ask_e(mul(Rational::make(1, 2), exp), f.integer) == Tri_False) {
                    return Tri_False;
                }
            }
        }
        if (real_base == Tri_True && ask_e(exp, f.imaginary) == Tri_True) {
            if (is_int_value(base, -1)) return Tri_True;
            // `c = exp.coeff(I)` needs arg/log; leave it unknown.
            return Tri_Unknown;
        }
        if (real_base == Tri_False && real_exp == Tri_True) {
            // A principal-branch root of a non-real base is complex again as
            // soon as the exponent has numerator one.
            if (exp->is_Rational() && rat_data(exp).p == 1) return Tri_False;
            // Otherwise `i = arg(base)*exp/pi` decides: the power is real only
            // when `i` happens to be an integer.
            cpp_int p = 0;
            cpp_int q = 1;
            if (exp->is_Rational() && arg_over_pi(base, p, q)) {
                const RatData& ed = rat_data(exp);
                cpp_int in = p * ed.p;
                cpp_int iq = q * ed.q;
                return iq == 1 ? Tri_True : Tri_False;
            }
            return Tri_Unknown;
        }
        return Tri_Unknown;
    }
    if (fact == f.complex) {
        bool all_complex = true;
        for (std::size_t i = 0; i < expr.args().size(); ++i) {
            if (ask_e(expr.args()[i], f.complex) != Tri_True) all_complex = false;
        }
        if (all_complex && handler_pow(expr, f.finite) == Tri_True) return Tri_True;
        return Tri_Unknown;
    }
    if (fact == f.imaginary) {
        if (ask_e(base, f.commutative) == Tri_False) return Tri_False;
        if (ask_e(base, f.imaginary) == Tri_True) {
            if (ask_e(exp, f.integer) == Tri_True) {
                const Tri odd = ask_e(exp, f.odd);
                if (odd != Tri_Unknown) return odd;
                return Tri_Unknown;
            }
        }
        if (ask_e(exp, f.imaginary) == Tri_True) {
            // log(base).is_imaginary decides; unimplemented.
            return Tri_Unknown;
        }
        if (ask_e(base, f.extended_real) == Tri_True &&
            ask_e(exp, f.extended_real) == Tri_True) {
            if (ask_e(base, f.positive) == Tri_True) return Tri_False;
            if (ask_e(exp, f.rational) != Tri_True) return ask_e(exp, f.rational);
            if (ask_e(exp, f.integer) == Tri_True) return Tri_False;
            const Tri half = ask_e(mul(Rational::make(2, 1), exp), f.integer);
            if (half == Tri_True) return ask_e(base, f.negative);
            return half;
        }
        // base not extended real: upstream asks whether `2*arg(base)*exp/pi` is
        // odd.  Only exact arguments (rational multiples of pi) are resolved;
        // a numeric argument would make the test False just as well.
        {
            cpp_int p = 0;
            cpp_int q = 1;
            if (exp->is_Rational() && arg_over_pi(base, p, q)) {
                const RatData& ed = rat_data(exp);
                const cpp_int twice_p = 2 * p * ed.p;
                const cpp_int twice_q = q * ed.q;
                if (twice_q == 1) return twice_p % 2 == 0 ? Tri_False : Tri_True;
                return Tri_False;
            }
        }
        return Tri_Unknown;
    }
    if (fact == f.odd) {
        if (ask_e(exp, f.integer) == Tri_True) {
            if (ask_e(exp, f.positive) == Tri_True && ask_e(base, f.integer) == Tri_True) {
                return ask_e(base, f.odd);
            }
            if (ask_e(exp, f.nonnegative) == Tri_True && ask_e(base, f.odd) == Tri_True) {
                return Tri_True;
            }
            if (is_int_value(base, -1)) return Tri_True;
        }
        return Tri_Unknown;
    }
    if (fact == f.prime) {
        if (ask_e(base, f.integer) == Tri_True && ask_e(exp, f.integer) == Tri_True &&
            ask_e(sub(exp, one()), f.positive) == Tri_True) {
            return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.composite) {
        const bool base_big = ask_e(base, f.integer) == Tri_True &&
                              ask_e(exp, f.integer) == Tri_True;
        if (base_big) {
            const bool first = ask_e(sub(base, one()), f.positive) == Tri_True &&
                               ask_e(sub(exp, one()), f.positive) == Tri_True;
            const bool second = ask_e(add(base, one()), f.negative) == Tri_True &&
                                ask_e(exp, f.positive) == Tri_True &&
                                ask_e(exp, f.even) == Tri_True;
            if (first || second) return Tri_True;
        }
        return Tri_Unknown;
    }
    if (fact == f.rational) {
        if (ask_e(exp, f.integer) == Tri_True && ask_e(base, f.rational) == Tri_True) {
            std::vector<Tri> pair;
            pair.push_back(ask_e(exp, f.negative));
            pair.push_back(ask_e(base, f.zero));
            if (tri_not(fuzzy_and(pair)) == Tri_True) return Tri_True;
        }
        const ExprPtr check = pow(base, exp);  // in case it is unevaluated
        if (!check->is_Pow()) return ask_e(check, f.rational);
        const ExprPtr& b = check->args()[0];
        const ExprPtr& e = check->args()[1];
        if (e->is_Rational() && b->is_Rational()) return Tri_False;
        if (ask_e(e, f.integer) == Tri_True) {
            if (ask_e(b, f.rational) == Tri_True) {
                if (ask_e(b, f.zero) == Tri_False || ask_e(e, f.nonnegative) == Tri_True) {
                    return Tri_True;
                }
                if (eq(b, e)) return Tri_True;
            } else if (ask_e(b, f.irrational) == Tri_True) {
                if (ask_e(e, f.zero) == Tri_True) return Tri_True;
                if (is_int_value(e, -1)) return Tri_False;
            }
        }
        return Tri_Unknown;
    }
    if (fact == f.algebraic) {
        if (ask_e(base, f.zero) == Tri_True) {
            if (ask_e(exp, f.extended_negative) == Tri_True) return Tri_False;
            if (ask_e(exp, f.extended_nonnegative) == Tri_True) return Tri_True;
            return Tri_Unknown;
        }
        if (ask_e(sub(base, one()), f.zero) == Tri_True) return Tri_True;
        if (ask_e(exp, f.rational) == Tri_True) {
            if (ask_e(base, f.infinite) == Tri_True) {
                if (ask_e(exp, f.positive) == Tri_True) return Tri_False;
                if (ask_e(exp, f.nonpositive) == Tri_True) return Tri_True;
                return Tri_Unknown;
            }
            if (ask_e(base, f.algebraic) == Tri_False) return ask_e(exp, f.zero);
            if (ask_e(base, f.zero) == Tri_False) {
                if (ask_e(exp, f.nonzero) == Tri_True) return ask_e(base, f.algebraic);
                if (ask_e(base, f.algebraic) == Tri_True) return Tri_True;
            }
            if (ask_e(exp, f.positive) == Tri_True) return ask_e(base, f.algebraic);
        } else if (ask_e(base, f.algebraic) == Tri_True &&
                   ask_e(exp, f.algebraic) == Tri_True) {
            const bool usable =
                (ask_e(base, f.zero) == Tri_False &&
                 ask_e(sub(base, one()), f.zero) == Tri_False) ||
                ask_e(base, f.integer) == Tri_False ||
                ask_e(base, f.irrational) == Tri_True;
            if (usable) return ask_e(exp, f.rational);
        }
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

}  // namespace detail
}  // namespace symcpp
