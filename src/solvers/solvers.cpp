// SymC++ solvers/solvers.cpp
// First single-equation slice of sympy/solvers/solvers.py.
#include "symcpp/solvers/solvers.hpp"

#include <algorithm>
#include <cstdint>
#include <cctype>
#include <climits>
#include <exception>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/internal.hpp"
#include "core/cache_internal.hpp"
#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/polytools.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/sets/sets.hpp"
#include "symcpp/simplify/radsimp.hpp"
#include "symcpp/simplify/simplify.hpp"

namespace symcpp {

namespace {

using polys::PythonRational;

long long gcd_ll(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        long long t = a % b;
        a = b;
        b = t;
    }
    return a;
}

bool contains_symbol(const ExprPtr& e, const std::string& name) {
    if (!e) return false;
    if (e->is_Symbol() &&
        static_cast<const Symbol*>(e.get())->name() == name) {
        return true;
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (contains_symbol(args[i], name)) return true;
    }
    return false;
}

void collect_symbols(const ExprPtr& e, std::vector<std::string>* names) {
    if (!e) return;
    if (e->is_Symbol()) {
        names->push_back(static_cast<const Symbol*>(e.get())->name());
        return;
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        collect_symbols(args[i], names);
    }
}

ExprPtr substitute_symbol(const ExprPtr& e, const std::string& name,
                          const ExprPtr& value) {
    if (!e) return e;
    if (e->is_Symbol()) {
        if (static_cast<const Symbol*>(e.get())->name() == name) return value;
        return e;
    }
    if (e->is_Atom()) return e;
    if (e->is_Add()) {
        std::vector<ExprPtr> args;
        args.reserve(e->args().size());
        for (std::size_t i = 0; i < e->args().size(); ++i) {
            args.push_back(substitute_symbol(e->args()[i], name, value));
        }
        return add(args);
    }
    if (e->is_Mul()) {
        std::vector<ExprPtr> args;
        args.reserve(e->args().size());
        for (std::size_t i = 0; i < e->args().size(); ++i) {
            args.push_back(substitute_symbol(e->args()[i], name, value));
        }
        return mul(args);
    }
    if (e->is_Pow()) {
        return pow(substitute_symbol(e->args()[0], name, value),
                   substitute_symbol(e->args()[1], name, value));
    }
    if (e->is_Exp()) {
        return exp::make(substitute_symbol(e->args()[0], name, value));
    }
    if (e->is_Log()) {
        return log::make(substitute_symbol(e->args()[0], name, value));
    }
    if (!contains_symbol(e, name)) return e;
    throw SolverNotImplementedError(
        "substitution is not implemented for this node kind in the solvers "
        "slice");
}

bool is_provably_zero(const ExprPtr& e) {
    if (!e) return false;
    if (eq(e, zero())) return true;
    if (ask(e, "zero") == Tri_True) return true;
    try {
        ExprPtr s = simplify(e);
        if (eq(s, zero())) return true;
        if (ask(s, "zero") == Tri_True) return true;
        ExprPtr expanded = expand_mul(expand_multinomial(s, true), true);
        if (eq(expanded, zero())) return true;
    } catch (const std::exception&) {
    }
    return false;
}

bool is_provably_nonzero(const ExprPtr& e) {
    if (!e) return false;
    if (ask(e, "zero") == Tri_False) return true;
    try {
        ExprPtr s = simplify(e);
        if (eq(s, zero())) return false;
        if (ask(s, "zero") == Tri_False) return true;
        if (s->is_Number() && !is_provably_zero(s)) return true;
    } catch (const std::exception&) {
    }
    return false;
}

void collect_denominator_bases(const ExprPtr& e, const std::string& name,
                               std::vector<ExprPtr>* out) {
    if (!e) return;
    if (e->is_Pow()) {
        const ExprPtr& exponent = e->args()[1];
        if (exponent->is_Integer()) {
            const Rational& r = static_cast<const Rational&>(*exponent);
            if (r.is_negative() && contains_symbol(e->args()[0], name)) {
                out->push_back(e->args()[0]);
            }
        }
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        collect_denominator_bases(args[i], name, out);
    }
}

PythonRational expr_to_rat(const ExprPtr& e) {
    if (!e || !e->is_Rational()) {
        throw SolverNotImplementedError(
            "solve: coefficient is not a rational number");
    }
    const Rational& r = static_cast<const Rational&>(*e);
    try {
        return PythonRational(std::stoll(r.p_str()), std::stoll(r.q_str()));
    } catch (const std::exception&) {
        throw SolverNotImplementedError(
            "solve: rational coefficient out of range for this slice");
    }
}

ExprPtr rat_to_expr(const PythonRational& v) {
    return Rational::make(v.numerator(), v.denominator());
}

std::vector<long long> positive_divisors(long long n) {
    // Unsigned modular negation avoids UB when n == LLONG_MIN.
    const uint64_t mag = n < 0 ? (uint64_t(0) - static_cast<uint64_t>(n))
                               : static_cast<uint64_t>(n);
    if (mag == 0) return std::vector<long long>();
    if (mag > 1000000000000ULL) {
        throw SolverNotImplementedError(
            "solve: polynomial coefficient too large for rational root "
            "search in this slice");
    }
    std::vector<long long> out;
    for (uint64_t d = 1; d <= mag / d; ++d) {
        if (mag % d == 0) {
            out.push_back(static_cast<long long>(d));
            if (d != mag / d) out.push_back(static_cast<long long>(mag / d));
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool clear_denominators(const std::vector<PythonRational>& poly,
                        std::vector<long long>* ints) {
    long long lcm = 1;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        long long q = poly[i].denominator();
        long long g = gcd_ll(lcm, q);
        if (lcm / g > LLONG_MAX / q) return false;
        lcm = (lcm / g) * q;
    }
    ints->assign(poly.size(), 0);
    for (std::size_t i = 0; i < poly.size(); ++i) {
        long long factor = lcm / poly[i].denominator();
        long long p = poly[i].numerator();
        if (p > 0 && factor != 0 && p > LLONG_MAX / factor) return false;
        if (p < 0 && factor != 0 && p < LLONG_MIN / factor) return false;
        (*ints)[i] = p * factor;
    }
    return true;
}

bool divide_by_root(const std::vector<PythonRational>& poly,
                    const PythonRational& root,
                    std::vector<PythonRational>* quotient) {
    std::size_t deg = poly.size() - 1;
    if (deg == 0) return false;
    quotient->assign(deg, PythonRational(0));
    (*quotient)[0] = poly[0];
    for (std::size_t i = 1; i < deg; ++i) {
        (*quotient)[i] = poly[i] + root * (*quotient)[i - 1];
    }
    PythonRational remainder = poly[deg] + root * (*quotient)[deg - 1];
    return remainder == 0;
}

void append_unique(std::vector<ExprPtr>* roots, const ExprPtr& root) {
    for (std::size_t i = 0; i < roots->size(); ++i) {
        if (eq((*roots)[i], root)) return;
    }
    roots->push_back(root);
}

std::vector<PythonRational> poly_coefficients(const polys::Poly& P) {
    std::vector<ExprPtr> coeffs = P.all_coeffs();
    std::vector<PythonRational> out;
    out.reserve(coeffs.size());
    for (std::size_t i = 0; i < coeffs.size(); ++i) {
        out.push_back(expr_to_rat(coeffs[i]));
    }
    return out;
}

// Solve a univariate polynomial over Q whose degree is 1, or which factors
// into rational linear factors plus at most one irreducible quadratic factor.
std::vector<ExprPtr> solve_poly_rational(
    const std::vector<PythonRational>& input, const ExprPtr& equation) {
    std::vector<PythonRational> poly = input;
    std::vector<ExprPtr> roots;

    int zero_count = 0;
    while (poly.size() > 1 && poly.back() == 0) {
        poly.pop_back();
        ++zero_count;
    }
    if (zero_count > 0) append_unique(&roots, zero());

    while (poly.size() > 2) {
        std::vector<long long> ints;
        if (!clear_denominators(poly, &ints)) {
            throw SolverNotImplementedError(
                "solve: rational coefficient out of range for this slice");
        }
        long long constant = ints.back();
        long long leading = ints.front();
        std::vector<long long> pdiv = positive_divisors(constant);
        std::vector<long long> qdiv = positive_divisors(leading);
        bool found = false;
        PythonRational root(0);
        for (std::size_t pi = 0; pi < pdiv.size() && !found; ++pi) {
            for (std::size_t qi = 0; qi < qdiv.size() && !found; ++qi) {
                long long p = pdiv[pi];
                long long q = qdiv[qi];
                long long g = gcd_ll(p, q);
                PythonRational cp(p / g, q / g);
                PythonRational cn(-(p / g), q / g);
                std::vector<PythonRational> quotient;
                if (divide_by_root(poly, cp, &quotient)) {
                    root = cp;
                    poly.swap(quotient);
                    found = true;
                } else if (divide_by_root(poly, cn, &quotient)) {
                    root = cn;
                    poly.swap(quotient);
                    found = true;
                }
            }
        }
        if (!found) break;
        append_unique(&roots, rat_to_expr(root));
    }

    if (poly.size() == 2) {
        PythonRational root = -(poly[1] / poly[0]);
        append_unique(&roots, rat_to_expr(root));
    } else if (poly.size() == 3) {
        PythonRational a = poly[0];
        PythonRational b = poly[1] / a;
        PythonRational c = poly[2] / a;
        PythonRational disc = b * b - PythonRational(4) * c;
        if (disc == 0) {
            append_unique(&roots,
                          rat_to_expr(-(b / PythonRational(2))));
        } else {
            ExprPtr B = rat_to_expr(b);
            ExprPtr D = rat_to_expr(disc);
            ExprPtr sqrtD = pow(D, Rational::make(1, 2));
            ExprPtr p = div(mul(negative_one(), B), Integer::make(2));
            ExprPtr qpos = mul(div(one(), Integer::make(2)), sqrtD);
            ExprPtr qneg = mul(negative_one(), qpos);
            append_unique(&roots, add(p, qneg));
            append_unique(&roots, add(p, qpos));
        }
    } else if (poly.size() > 3) {
        throw SolverNotImplementedError(
            "No algorithms are implemented to solve equation " +
            printing::sstr(equation));
    }

    std::stable_sort(roots.begin(), roots.end(),
                     [](const ExprPtr& a, const ExprPtr& b) {
                         return detail::sort_key_cmp(a, b) < 0;
                     });
    return roots;
}

// Decompose an expanded expression into A*symbol + B when linear in symbol
// with coefficients independent of symbol.  Returns false otherwise.
bool split_symbolic_linear(const ExprPtr& expr, const std::string& name,
                           ExprPtr* A, ExprPtr* B) {
    ExprPtr expanded = expand_mul(expand_multinomial(expr, true), true);
    std::vector<ExprPtr> terms;
    if (expanded->is_Add()) {
        terms = expanded->args();
    } else {
        terms.push_back(expanded);
    }
    ExprPtr a = zero();
    ExprPtr b = zero();
    for (std::size_t i = 0; i < terms.size(); ++i) {
        const ExprPtr& term = terms[i];
        if (!contains_symbol(term, name)) {
            b = add(b, term);
            continue;
        }
        std::vector<ExprPtr> factors;
        if (term->is_Mul()) {
            factors = term->args();
        } else {
            factors.push_back(term);
        }
        int target_count = 0;
        std::vector<ExprPtr> rest;
        for (std::size_t j = 0; j < factors.size(); ++j) {
            const ExprPtr& f = factors[j];
            if (f->is_Symbol() &&
                static_cast<const Symbol*>(f.get())->name() == name) {
                ++target_count;
            } else if (contains_symbol(f, name)) {
                return false;
            } else {
                rest.push_back(f);
            }
        }
        if (target_count != 1) return false;
        a = add(a, rest.empty() ? one() : mul(rest));
    }
    *A = a;
    *B = b;
    return true;
}

bool check_substitution(const ExprPtr& equation, const std::string& name,
                        const ExprPtr& candidate) {
    ExprPtr sub = substitute_symbol(equation, name, candidate);
    if (is_provably_zero(sub)) return true;
    if (is_provably_nonzero(sub)) return false;
    // Unknown sign/simplification: do not reject a structurally valid
    // elementary-inversion candidate (mirrors checksol returning None).
    return true;
}

bool denominator_rejects(const std::vector<ExprPtr>& denominators,
                         const std::string& name, const ExprPtr& candidate) {
    for (std::size_t i = 0; i < denominators.size(); ++i) {
        if (!contains_symbol(denominators[i], name)) continue;
        try {
            ExprPtr val = substitute_symbol(denominators[i], name, candidate);
            if (is_provably_zero(val)) return true;
        } catch (const std::exception&) {
        }
    }
    return false;
}

std::pair<ExprPtr, ExprPtr> as_rational_fraction(const ExprPtr& e) {
    if (e->is_Add()) {
        ExprPtr num = zero();
        ExprPtr den = one();
        for (std::size_t i = 0; i < e->args().size(); ++i) {
            std::pair<ExprPtr, ExprPtr> part =
                as_rational_fraction(e->args()[i]);
            num = add(mul(num, part.second), mul(part.first, den));
            den = mul(den, part.second);
        }
        return std::make_pair(num, den);
    }
    if (e->is_Mul()) {
        ExprPtr num = one();
        ExprPtr den = one();
        for (std::size_t i = 0; i < e->args().size(); ++i) {
            std::pair<ExprPtr, ExprPtr> part =
                as_rational_fraction(e->args()[i]);
            num = mul(num, part.first);
            den = mul(den, part.second);
        }
        return std::make_pair(num, den);
    }
    if (e->is_Pow() && e->args()[1]->is_Rational()) {
        const Rational& r = static_cast<const Rational&>(*e->args()[1]);
        if (r.is_negative()) {
            return std::make_pair(
                one(), pow(e->args()[0],
                           mul(negative_one(), e->args()[1])));
        }
    }
    return std::make_pair(e, one());
}

bool is_target_symbol(const ExprPtr& e, const std::string& name) {
    return e->is_Symbol() &&
           static_cast<const Symbol*>(e.get())->name() == name;
}

std::vector<ExprPtr> solve_expression(const ExprPtr& equation,
                                      const ExprPtr& symbol, int depth);

bool invert_relation(const ExprPtr& lhs, const ExprPtr& rhs,
                     const ExprPtr& original, const ExprPtr& symbol,
                     int depth, std::vector<ExprPtr>* candidates) {
    const std::string name =
        static_cast<const Symbol*>(symbol.get())->name();
    if (depth > 16) return false;

    // Pull out multiplicative factors independent of the unknown.
    if (lhs->is_Mul()) {
        std::vector<ExprPtr> dependent;
        std::vector<ExprPtr> independent;
        for (std::size_t i = 0; i < lhs->args().size(); ++i) {
            if (contains_symbol(lhs->args()[i], name)) {
                dependent.push_back(lhs->args()[i]);
            } else {
                independent.push_back(lhs->args()[i]);
            }
        }
        if (dependent.size() == 0) return false;
        if (dependent.size() > 1) return false;
        ExprPtr coeff = independent.empty() ? one() : mul(independent);
        return invert_relation(dependent[0], div(rhs, coeff), original,
                               symbol, depth + 1, candidates);
    }

    if (is_target_symbol(lhs, name)) {
        candidates->push_back(rhs);
        return true;
    }

    if (lhs->is_Exp()) {
        // Only exp(x) is handled here: periodic branches of exp(k*x) are a
        // documented boundary of this slice.
        if (!is_target_symbol(lhs->args()[0], name)) {
            throw SolverNotImplementedError(
                "solve: exp argument other than the unknown symbol is not "
                "supported in this slice");
        }
        if (is_provably_zero(rhs)) return true;  // exp(x) = 0 has no solution
        candidates->push_back(log::make(rhs));
        return true;
    }

    if (lhs->is_Log()) {
        ExprPtr inner = lhs->args()[0];
        ExprPtr exp_rhs = exp::make(rhs);
        ExprPtr new_equation = sub(inner, exp_rhs);
        std::vector<ExprPtr> inner_solutions =
            solve_expression(new_equation, symbol, depth + 1);
        for (std::size_t i = 0; i < inner_solutions.size(); ++i) {
            candidates->push_back(inner_solutions[i]);
        }
        return !inner_solutions.empty();
    }

    if (lhs->is_Pow()) {
        const ExprPtr& base = lhs->args()[0];
        const ExprPtr& exponent = lhs->args()[1];
        if (!exponent->is_Rational()) {
            throw SolverNotImplementedError(
                "solve: non-rational power exponent is not supported in this "
                "slice");
        }
        const Rational& r = static_cast<const Rational&>(*exponent);
        if (r.p_str() == "1" && r.q_str() == "2") {
            ExprPtr squared = pow(rhs, Integer::make(2));
            if (is_target_symbol(base, name)) {
                candidates->push_back(squared);
                return true;
            }
            if (contains_symbol(base, name)) {
                std::vector<ExprPtr> inner_solutions =
                    solve_expression(sub(base, squared), symbol, depth + 1);
                for (std::size_t i = 0; i < inner_solutions.size(); ++i) {
                    candidates->push_back(inner_solutions[i]);
                }
                return !inner_solutions.empty();
            }
            return false;
        }
        if (r.p_str() == "-1" && r.q_str() == "2") {
            if (is_provably_zero(rhs)) return true;
            ExprPtr square = pow(rhs, negative_one());
            if (is_target_symbol(base, name)) {
                candidates->push_back(square);
                return true;
            }
            return false;
        }
        return false;
    }

    return false;
}

std::vector<ExprPtr> solve_elementary(const ExprPtr& equation,
                                      const ExprPtr& symbol, int depth,
                                      bool* handled) {
    const std::string name =
        static_cast<const Symbol*>(symbol.get())->name();
    std::vector<ExprPtr> candidates;
    *handled = false;

    ExprPtr lhs;
    ExprPtr rhs;
    if (equation->is_Add()) {
        std::vector<ExprPtr> dep;
        std::vector<ExprPtr> indep;
        for (std::size_t i = 0; i < equation->args().size(); ++i) {
            if (contains_symbol(equation->args()[i], name)) {
                dep.push_back(equation->args()[i]);
            } else {
                indep.push_back(equation->args()[i]);
            }
        }
        if (dep.size() != 1) return std::vector<ExprPtr>();
        lhs = dep[0];
        ExprPtr constant_part = indep.empty() ? zero() : add(indep);
        rhs = mul(negative_one(), constant_part);
    } else {
        lhs = equation;
        rhs = zero();
    }

    bool solved = false;
    try {
        solved = invert_relation(lhs, rhs, equation, symbol, depth,
                                 &candidates);
    } catch (const SolverNotImplementedError&) {
        throw;
    }
    if (!solved && candidates.empty()) return std::vector<ExprPtr>();
    *handled = true;

    std::vector<ExprPtr> accepted;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (!check_substitution(equation, name, candidates[i])) continue;
        append_unique(&accepted, candidates[i]);
    }
    std::stable_sort(accepted.begin(), accepted.end(),
                     [](const ExprPtr& a, const ExprPtr& b) {
                         return detail::sort_key_cmp(a, b) < 0;
                     });
    return accepted;
}

std::vector<ExprPtr> solve_expression(const ExprPtr& equation,
                                      const ExprPtr& symbol, int depth) {
    const std::string name =
        static_cast<const Symbol*>(symbol.get())->name();
    if (!contains_symbol(equation, name)) {
        return std::vector<ExprPtr>();
    }

    std::vector<ExprPtr> denominators;
    collect_denominator_bases(equation, name, &denominators);

    std::pair<ExprPtr, ExprPtr> frac = as_rational_fraction(equation);
    ExprPtr numerator = frac.first;
    ExprPtr denominator = frac.second;
    if (!eq(denominator, one()) && contains_symbol(denominator, name)) {
        denominators.push_back(denominator);
    }

    ExprPtr expanded_num = expand_mul(expand_multinomial(numerator, true), true);

    // 1. Univariate polynomial over Q.
    try {
        polys::Poly P = polys::Poly::from_expr(expanded_num, {name});
        if (P.degree() >= 1) {
            std::vector<PythonRational> coeffs = poly_coefficients(P);
            std::vector<ExprPtr> roots =
                solve_poly_rational(coeffs, equation);
            std::vector<ExprPtr> accepted;
            for (std::size_t i = 0; i < roots.size(); ++i) {
                if (!denominator_rejects(denominators, name, roots[i])) {
                    append_unique(&accepted, roots[i]);
                }
            }
            std::stable_sort(accepted.begin(), accepted.end(),
                             [](const ExprPtr& a, const ExprPtr& b) {
                                 return detail::sort_key_cmp(a, b) < 0;
                             });
            return accepted;
        }
        if (P.degree() == 0 && !is_provably_zero(P.as_expr())) {
            // Non-zero constant numerator: no solutions, unless the
            // original expression still has functions of the symbol that
            // simplify() unexpectedly collapsed (not in this slice).
            return std::vector<ExprPtr>();
        }
    } catch (const SolverNotImplementedError&) {
        throw;
    } catch (const std::exception&) {
        // Not a polynomial over Q; try symbolic linear / elementary paths.
    }

    // 2. Linear equation with symbolic coefficients independent of symbol.
    try {
        ExprPtr A;
        ExprPtr B;
        if (split_symbolic_linear(expanded_num, name, &A, &B)) {
            if (is_provably_zero(A)) return std::vector<ExprPtr>();
            ExprPtr solution =
                simplify(div(mul(negative_one(), B), A));
            if (denominator_rejects(denominators, name, solution)) {
                return std::vector<ExprPtr>();
            }
            return std::vector<ExprPtr>(1, solution);
        }
    } catch (const SolverNotImplementedError&) {
        throw;
    } catch (const std::exception&) {
    }

    // 3. Elementary inversion (pow/sqrt, exp, log).
    bool handled = false;
    std::vector<ExprPtr> elementary =
        solve_elementary(equation, symbol, depth, &handled);
    if (!handled) {
        throw SolverNotImplementedError(
            "No algorithms are implemented to solve equation " +
            printing::sstr(equation));
    }
    return elementary;
}


// ---------------------------------------------------------------------------
// Linear systems.
// ---------------------------------------------------------------------------

int find_symbol_index(const std::vector<std::string>& names,
                      const std::string& sym_name) {
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i] == sym_name) return static_cast<int>(i);
    }
    return -1;
}

bool split_linear_multi(const ExprPtr& expr,
                        const std::vector<std::string>& names,
                        std::vector<ExprPtr>* coeffs, ExprPtr* constant) {
    ExprPtr expanded = expand_mul(expand_multinomial(expr, true), true);
    std::vector<ExprPtr> terms;
    if (expanded->is_Add()) {
        terms = expanded->args();
    } else {
        terms.push_back(expanded);
    }
    ExprPtr c = zero();
    for (std::size_t i = 0; i < names.size(); ++i) (*coeffs)[i] = zero();
    for (std::size_t ti = 0; ti < terms.size(); ++ti) {
        const ExprPtr& term = terms[ti];
        bool has_any = false;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (contains_symbol(term, names[i])) has_any = true;
        }
        if (!has_any) {
            c = add(c, term);
            continue;
        }
        std::vector<ExprPtr> factors;
        if (term->is_Mul()) {
            factors = term->args();
        } else {
            factors.push_back(term);
        }
        int target_index = -1;
        int target_count = 0;
        std::vector<ExprPtr> rest;
        for (std::size_t fi = 0; fi < factors.size(); ++fi) {
            const ExprPtr& f = factors[fi];
            int idx = -1;
            if (f->is_Symbol()) {
                idx = find_symbol_index(
                    names, static_cast<const Symbol*>(f.get())->name());
            } else {
                for (std::size_t ni = 0; ni < names.size(); ++ni) {
                    if (contains_symbol(f, names[ni])) {
                        return false;
                    }
                }
            }
            if (idx >= 0) {
                if (target_index != -1 && target_index != idx) return false;
                target_index = idx;
                ++target_count;
            } else if (idx == -1 &&
                       f->is_Symbol() &&
                       find_symbol_index(
                           names,
                           static_cast<const Symbol*>(f.get())->name()) < 0) {
                rest.push_back(f);
            } else if (!f->is_Symbol()) {
                rest.push_back(f);
            }
        }
        if (target_count != 1) return false;
        ExprPtr coef = rest.empty() ? one() : mul(rest);
        (*coeffs)[target_index] = add((*coeffs)[target_index], coef);
    }
    *constant = c;
    return true;
}

std::vector<SolutionMap> solve_linear_system_impl(
    const std::vector<ExprPtr>& equations,
    const std::vector<ExprPtr>& symbols) {
    std::size_t n = equations.size();
    std::size_t m = symbols.size();
    std::vector<std::string> names;
    for (std::size_t i = 0; i < m; ++i) {
        if (!symbols[i] || !symbols[i]->is_Symbol()) {
            throw std::invalid_argument("solve: system symbols must be Symbols");
        }
        names.push_back(static_cast<const Symbol*>(symbols[i].get())->name());
    }
    std::vector<std::vector<ExprPtr> > M(
        n, std::vector<ExprPtr>(m + 1, zero()));
    for (std::size_t row = 0; row < n; ++row) {
        std::vector<ExprPtr> coeffs(m, zero());
        ExprPtr constant;
        // Reject denominators depending on system symbols before expansion.
        std::pair<ExprPtr, ExprPtr> frac = as_rational_fraction(equations[row]);
        for (std::size_t i = 0; i < m; ++i) {
            if (contains_symbol(frac.second, names[i])) {
                throw SolverNotImplementedError(
                    "solve: rational systems with variables in denominators "
                    "are not supported in this slice");
            }
        }
        if (!split_linear_multi(equations[row], names, &coeffs, &constant)) {
            throw SolverNotImplementedError(
                "solve: nonlinear systems are not supported in this slice");
        }
        for (std::size_t j = 0; j < m; ++j) M[row][j] = coeffs[j];
        M[row][m] = mul(negative_one(), constant);
    }
    std::size_t rank = 0;
    std::vector<std::size_t> pivot_cols;
    for (std::size_t col = 0; col < m && rank < n; ++col) {
        std::size_t sel = rank;
        while (sel < n && is_provably_zero(M[sel][col])) ++sel;
        if (sel == n) continue;
        if (sel != rank) std::swap(M[sel], M[rank]);
        ExprPtr pivot = M[rank][col];
        for (std::size_t j = col; j <= m; ++j) {
            M[rank][j] = simplify(div(M[rank][j], pivot));
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (i == rank || is_provably_zero(M[i][col])) continue;
            ExprPtr factor = M[i][col];
            for (std::size_t j = col; j <= m; ++j) {
                M[i][j] = simplify(
                    sub(M[i][j], mul(factor, M[rank][j])));
            }
        }
        pivot_cols.push_back(col);
        ++rank;
    }
    for (std::size_t i = 0; i < n; ++i) {
        bool all_zero = true;
        for (std::size_t j = 0; j < m; ++j) {
            if (!is_provably_zero(M[i][j])) {
                all_zero = false;
                break;
            }
        }
        if (all_zero && !is_provably_zero(M[i][m])) {
            return std::vector<SolutionMap>();
        }
    }
    if (rank < m) {
        throw SolverNotImplementedError(
            "solve: underdetermined linear systems are not supported in "
            "this slice");
    }
    SolutionMap solution;
    for (std::size_t i = 0; i < pivot_cols.size(); ++i) {
        solution[names[pivot_cols[i]]] = simplify(M[i][m]);
    }
    return std::vector<SolutionMap>(1, solution);
}

// ---------------------------------------------------------------------------
// Inequalities.
// ---------------------------------------------------------------------------

std::vector<std::pair<PythonRational, int> > factor_rational_roots_multi(
    std::vector<PythonRational> poly, const ExprPtr& original) {
    std::map<PythonRational, int> mult;
    int zero_mult = 0;
    while (poly.size() > 1 && poly.back() == 0) {
        poly.pop_back();
        ++zero_mult;
    }
    if (zero_mult > 0) mult[PythonRational(0)] += zero_mult;

    while (poly.size() > 1) {
        if (poly.size() == 2) {
            PythonRational root = -(poly[1] / poly[0]);
            mult[root] += 1;
            break;
        }
        std::vector<long long> ints;
        if (!clear_denominators(poly, &ints)) {
            throw SolverNotImplementedError(
                "inequality: polynomial coefficient out of range");
        }
        long long constant = ints.back();
        long long leading = ints.front();
        std::vector<long long> pdiv = positive_divisors(constant);
        std::vector<long long> qdiv = positive_divisors(leading);
        bool found = false;
        PythonRational root(0);
        for (std::size_t pi = 0; pi < pdiv.size() && !found; ++pi) {
            for (std::size_t qi = 0; qi < qdiv.size() && !found; ++qi) {
                long long p = pdiv[pi];
                long long q = qdiv[qi];
                long long g = gcd_ll(p, q);
                PythonRational cp(p / g, q / g);
                PythonRational cn(-(p / g), q / g);
                std::vector<PythonRational> quotient;
                if (divide_by_root(poly, cp, &quotient)) {
                    root = cp;
                    poly.swap(quotient);
                    found = true;
                } else if (divide_by_root(poly, cn, &quotient)) {
                    root = cn;
                    poly.swap(quotient);
                    found = true;
                }
            }
        }
        if (found) {
            mult[root] += 1;
            continue;
        }
        if (poly.size() == 3) {
            PythonRational a = poly[0];
            PythonRational b = poly[1] / a;
            PythonRational c = poly[2] / a;
            PythonRational disc = b * b - PythonRational(4) * c;
            if (disc < 0) {
                break;  // irreducible quadratic with no real roots
            }
            if (disc == 0) {
                mult[-(b / PythonRational(2))] += 2;
                break;
            }
            // Positive discriminant but no rational root found: irrational
            // real roots cannot be represented by the finite-rational
            // Interval endpoints of this core slice.
            throw SolverNotImplementedError(
                "inequality: irrational real roots cannot be represented as "
                "Interval endpoints in this slice: " +
                printing::sstr(original));
        }
        throw SolverNotImplementedError(
            "inequality: polynomial does not split into rational linear "
            "factors in this slice: " + printing::sstr(original));
    }
    std::vector<std::pair<PythonRational, int> > out;
    for (std::map<PythonRational, int>::const_iterator it = mult.begin();
         it != mult.end(); ++it) {
        out.push_back(*it);
    }
    return out;
}

PythonRational eval_rat_poly(const std::vector<PythonRational>& coeffs,
                             const PythonRational& x) {
    PythonRational value(0);
    for (std::size_t i = 0; i < coeffs.size(); ++i) {
        value = value * x + coeffs[i];
    }
    return value;
}

bool sign_satisfies(int sign, RelationalOp op) {
    switch (op) {
        case RelationalOp::Less: return sign < 0;
        case RelationalOp::LessEqual: return sign <= 0;
        case RelationalOp::Greater: return sign > 0;
        case RelationalOp::GreaterEqual: return sign >= 0;
        default: return false;
    }
}

bool op_allows_zero(RelationalOp op) {
    return op == RelationalOp::Equal || op == RelationalOp::LessEqual ||
           op == RelationalOp::GreaterEqual;
}

ExprPtr build_union_of_sets(const std::vector<ExprPtr>& pieces) {
    if (pieces.empty()) return empty_set();
    if (pieces.size() == 1) return pieces[0];
    return set_union(pieces);
}

struct InequalityTerm {
    std::vector<PythonRational> pcoeffs;
    std::vector<PythonRational> qcoeffs;
    RelationalOp op;
};

bool eval_term_at(const InequalityTerm& term, const PythonRational& pt,
                  bool is_sample) {
    PythonRational nv = eval_rat_poly(term.pcoeffs, pt);
    PythonRational dv = eval_rat_poly(term.qcoeffs, pt);
    if (dv == 0) return false;
    if (term.op == RelationalOp::Equal) {
        if (is_sample) return false;
        return nv == 0;
    }
    if (term.op == RelationalOp::NotEqual) {
        if (is_sample) return true;
        return nv != 0;
    }
    int sign = nv.sign() * dv.sign();
    return sign_satisfies(sign, term.op);
}

ExprPtr build_bounded_pieces(const std::vector<PythonRational>& pts,
                             const std::vector<bool>& point_in,
                             const std::vector<bool>& seg) {
    std::size_t k = pts.size();
    std::vector<bool> covered(k, false);
    std::vector<ExprPtr> pieces;
    for (std::size_t i = 1; i <= k; ++i) {
        if (!seg[i]) continue;
        PythonRational a = pts[i - 1];
        PythonRational b = pts[i];
        bool lop = !point_in[i - 1];
        bool rop = !point_in[i];
        pieces.push_back(interval(rat_to_expr(a), rat_to_expr(b), lop, rop));
        if (point_in[i - 1]) covered[i - 1] = true;
        if (point_in[i]) covered[i] = true;
    }
    for (std::size_t i = 0; i < k; ++i) {
        if (point_in[i] && !covered[i]) {
            pieces.push_back(finite_set({rat_to_expr(pts[i])}));
        }
    }
    return build_union_of_sets(pieces);
}

ExprPtr build_set_from_conditions(const std::vector<InequalityTerm>& terms,
                                  const std::vector<PythonRational>& pts) {
    std::size_t k = pts.size();
    std::vector<bool> point_in(k, false);
    for (std::size_t i = 0; i < k; ++i) {
        bool ok = true;
        for (std::size_t t = 0; t < terms.size(); ++t) {
            if (!eval_term_at(terms[t], pts[i], false)) {
                ok = false;
                break;
            }
        }
        point_in[i] = ok;
    }
    std::vector<bool> seg(k + 1, false);
    for (std::size_t s = 0; s <= k; ++s) {
        PythonRational sample(0);
        if (k == 0) {
            sample = PythonRational(0);
        } else if (s == 0) {
            sample = pts[0] - PythonRational(1);
        } else if (s == k) {
            sample = pts[k - 1] + PythonRational(1);
        } else {
            sample = (pts[s - 1] + pts[s]) / PythonRational(2);
        }
        bool ok = true;
        for (std::size_t t = 0; t < terms.size(); ++t) {
            if (!eval_term_at(terms[t], sample, true)) {
                ok = false;
                break;
            }
        }
        seg[s] = ok;
    }
    if (k == 0) {
        return seg[0] ? universal_set() : empty_set();
    }
    bool left_ray = seg[0];
    bool right_ray = seg[k];
    if (left_ray != right_ray) {
        throw SolverNotImplementedError(
            "inequality: unbounded half-line solution sets are not "
            "representable by the finite-core sets slice");
    }
    if (left_ray && right_ray) {
        std::vector<bool> inv_point(k, false);
        std::vector<bool> inv_seg(k + 1, false);
        for (std::size_t i = 0; i < k; ++i) inv_point[i] = !point_in[i];
        for (std::size_t i = 0; i <= k; ++i) inv_seg[i] = !seg[i];
        ExprPtr excluded = build_bounded_pieces(pts, inv_point, inv_seg);
        if (set_is_empty(excluded) == Tri_True) return universal_set();
        return set_complement(universal_set(), excluded);
    }
    return build_bounded_pieces(pts, point_in, seg);
}

ExprPtr solve_inequality_impl(const ExprPtr& expr, const ExprPtr& symbol,
                              RelationalOp op) {
    const std::string name =
        static_cast<const Symbol*>(symbol.get())->name();
    std::pair<ExprPtr, ExprPtr> frac = as_rational_fraction(expr);
    ExprPtr num_exp = expand_mul(expand_multinomial(frac.first, true), true);
    ExprPtr den_exp = expand_mul(expand_multinomial(frac.second, true), true);
    polys::Poly P = polys::Poly::from_expr(num_exp, {name});
    polys::Poly Q = polys::Poly::from_expr(den_exp, {name});
    if (Q.is_zero()) {
        throw SolverNotImplementedError(
            "inequality: zero denominator expression");
    }
    InequalityTerm term;
    term.pcoeffs = poly_coefficients(P);
    term.qcoeffs = poly_coefficients(Q);
    term.op = op;
    std::vector<InequalityTerm> terms(1, term);
    std::set<PythonRational> allset;
    std::vector<std::pair<PythonRational, int> > nroots =
        factor_rational_roots_multi(term.pcoeffs, expr);
    std::vector<std::pair<PythonRational, int> > droots =
        factor_rational_roots_multi(term.qcoeffs, expr);
    for (std::size_t i = 0; i < nroots.size(); ++i) allset.insert(nroots[i].first);
    for (std::size_t i = 0; i < droots.size(); ++i) allset.insert(droots[i].first);
    // A zero numerator polynomial has no critical points; the generic
    // evaluator handles the constant zero function directly.
    std::vector<PythonRational> pts(allset.begin(), allset.end());
    return build_set_from_conditions(terms, pts);
}

ExprPtr reduce_inequalities_impl(
    const std::vector<std::pair<ExprPtr, RelationalOp> >& inequalities,
    const ExprPtr& symbol) {
    const std::string name =
        static_cast<const Symbol*>(symbol.get())->name();
    if (inequalities.empty()) return universal_set();
    std::vector<InequalityTerm> terms;
    std::set<PythonRational> allset;
    for (std::size_t i = 0; i < inequalities.size(); ++i) {
        const ExprPtr& expr = inequalities[i].first;
        std::pair<ExprPtr, ExprPtr> frac = as_rational_fraction(expr);
        ExprPtr num_exp =
            expand_mul(expand_multinomial(frac.first, true), true);
        ExprPtr den_exp =
            expand_mul(expand_multinomial(frac.second, true), true);
        polys::Poly P = polys::Poly::from_expr(num_exp, {name});
        polys::Poly Q = polys::Poly::from_expr(den_exp, {name});
        if (Q.is_zero()) {
            throw SolverNotImplementedError(
                "inequality: zero denominator expression");
        }
        InequalityTerm term;
        term.pcoeffs = poly_coefficients(P);
        term.qcoeffs = poly_coefficients(Q);
        term.op = inequalities[i].second;
        terms.push_back(term);
        std::vector<std::pair<PythonRational, int> > nroots =
            factor_rational_roots_multi(term.pcoeffs, expr);
        std::vector<std::pair<PythonRational, int> > droots =
            factor_rational_roots_multi(term.qcoeffs, expr);
        for (std::size_t j = 0; j < nroots.size(); ++j)
            allset.insert(nroots[j].first);
        for (std::size_t j = 0; j < droots.size(); ++j)
            allset.insert(droots[j].first);
    }
    std::vector<PythonRational> pts(allset.begin(), allset.end());
    return build_set_from_conditions(terms, pts);
}

// ---------------------------------------------------------------------------
// Basic integration and first-order ODEs.
// ---------------------------------------------------------------------------

bool integrate_basic(const ExprPtr& e, const ExprPtr& x, ExprPtr* out) {
    const std::string name =
        static_cast<const Symbol*>(x.get())->name();
    if (!contains_symbol(e, name)) {
        *out = mul(e, x);
        return true;
    }
    if (e->is_Add()) {
        ExprPtr sum = zero();
        for (std::size_t i = 0; i < e->args().size(); ++i) {
            ExprPtr part;
            if (!integrate_basic(e->args()[i], x, &part)) return false;
            sum = add(sum, part);
        }
        *out = sum;
        return true;
    }
    if (e->is_Mul()) {
        ExprPtr coeff = one();
        std::vector<ExprPtr> dep;
        for (std::size_t i = 0; i < e->args().size(); ++i) {
            if (contains_symbol(e->args()[i], name)) {
                dep.push_back(e->args()[i]);
            } else {
                coeff = mul(coeff, e->args()[i]);
            }
        }
        if (dep.size() != 1) return false;
        ExprPtr part;
        if (!integrate_basic(dep[0], x, &part)) return false;
        *out = mul(coeff, part);
        return true;
    }
    if (is_target_symbol(e, name)) {
        *out = div(pow(x, Integer::make(2)), Integer::make(2));
        return true;
    }
    if (e->kind() == NodeKind_Exp) {
        ExprPtr A;
        ExprPtr B;
        if (!split_symbolic_linear(e->args()[0], name, &A, &B)) return false;
        if (!is_provably_zero(B)) return false;
        if (is_provably_zero(A)) return false;
        *out = div(e, A);
        return true;
    }
    if (e->kind() == NodeKind_Log) {
        if (is_target_symbol(e->args()[0], name)) {
            *out = sub(mul(x, e), x);
            return true;
        }
        return false;
    }
    if (e->is_Pow() && is_target_symbol(e->args()[0], name) &&
        e->args()[1]->is_Rational()) {
        const Rational& r = static_cast<const Rational&>(*e->args()[1]);
        if (r.p_str() == "-1" && r.q_str() == "1") {
            *out = log::make(x);
            return true;
        }
        ExprPtr exponent = e->args()[1];
        if (ask(exponent, "negative") == Tri_True && false) {
            // unreachable; kept for clarity of boundary
        }
        ExprPtr new_exp = add(exponent, one());
        if (is_provably_zero(new_exp)) {
            *out = log::make(x);
            return true;
        }
        ExprPtr power = pow(x, new_exp);
        *out = div(power, new_exp);
        return true;
    }
    return false;
}

std::vector<ExprPtr> dsolve_impl(const ExprPtr& rhs, const ExprPtr& x,
                                 const ExprPtr& y,
                                 const ExprPtr& constant) {
    const std::string yname =
        static_cast<const Symbol*>(y.get())->name();
    if (!contains_symbol(rhs, yname)) {
        ExprPtr integral;
        if (!integrate_basic(rhs, x, &integral)) {
            throw SolverNotImplementedError(
                "dsolve: cannot integrate this right-hand side in this slice");
        }
        return std::vector<ExprPtr>(1, add(constant, integral));
    }
    ExprPtr A;
    ExprPtr B;
    if (!split_symbolic_linear(rhs, yname, &A, &B)) {
        throw SolverNotImplementedError(
            "dsolve: nonlinear right-hand side is not supported in this "
            "slice");
    }
    if (is_provably_zero(B)) {
        ExprPtr P;
        if (!integrate_basic(A, x, &P)) {
            throw SolverNotImplementedError(
                "dsolve: cannot integrate homogeneous coefficient in this "
                "slice");
        }
        return std::vector<ExprPtr>(
            1, mul(constant, exp::make(P)));
    }
    const std::string xname =
        static_cast<const Symbol*>(x.get())->name();
    if (contains_symbol(B, xname) || !contains_symbol(A, xname)) {
        if (contains_symbol(B, xname) || contains_symbol(A, xname)) {
            throw SolverNotImplementedError(
                "dsolve: non-constant linear coefficients are not supported "
                "in this slice");
        }
        // Constant-coefficient linear ODE y' = a*y + b.
        if (is_provably_zero(A)) {
            ExprPtr integral;
            if (!integrate_basic(B, x, &integral)) {
                throw SolverNotImplementedError(
                    "dsolve: cannot integrate this right-hand side in this "
                    "slice");
            }
            return std::vector<ExprPtr>(1, add(constant, integral));
        }
        ExprPtr homogeneous = mul(constant, exp::make(mul(A, x)));
        ExprPtr particular = mul(negative_one(), div(B, A));
        return std::vector<ExprPtr>(1, add(homogeneous, particular));
    }
    throw SolverNotImplementedError(
        "dsolve: non-constant forcing with variable coefficients is not "
        "supported in this slice");
}

}  // namespace

namespace {

typedef detail::MemoCache<detail::Expr2Key, std::vector<ExprPtr>,
                  detail::Expr2KeyHash, detail::Expr2KeyEq>
    SolveCache;

SolveCache& solve_cache() {
    static SolveCache* cache = new SolveCache("solve");
    return *cache;
}

}  // namespace

std::vector<ExprPtr> solve(const ExprPtr& equation, const ExprPtr& symbol) {
    if (!equation) throw std::invalid_argument("solve: null equation");
    if (!symbol || !symbol->is_Symbol()) {
        throw std::invalid_argument("solve: symbol must be a Symbol");
    }
    detail::Expr2Key key{equation, symbol};
    return detail::cached_expr_vec(solve_cache(), key,
                                   [&equation, &symbol]() {
                                       return solve_expression(equation, symbol, 0);
                                   });
}

std::vector<ExprPtr> solve(const ExprPtr& equation) {
    if (!equation) throw std::invalid_argument("solve: null equation");
    std::vector<std::string> names;
    collect_symbols(equation, &names);
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    if (names.size() != 1) {
        throw SolverNotImplementedError(
            "solve: automatic symbol selection requires exactly one free "
            "symbol in this slice");
    }
    ExprPtr sym = Symbol::make(names[0]);
    return solve(equation, sym);
}


std::vector<SolutionMap> solve(const std::vector<ExprPtr>& equations,
                               const std::vector<ExprPtr>& symbols) {
    if (equations.empty()) {
        throw std::invalid_argument("solve: empty equation list");
    }
    if (symbols.empty()) {
        throw std::invalid_argument("solve: empty symbol list");
    }
    for (std::size_t i = 0; i < equations.size(); ++i) {
        if (!equations[i]) {
            throw std::invalid_argument("solve: null equation");
        }
    }
    return solve_linear_system_impl(equations, symbols);
}

ExprPtr solve_univariate_inequality(const ExprPtr& expr,
                                    const ExprPtr& symbol,
                                    RelationalOp op) {
    if (!expr) throw std::invalid_argument("solve_univariate_inequality: null expression");
    if (!symbol || !symbol->is_Symbol()) {
        throw std::invalid_argument(
            "solve_univariate_inequality: symbol must be a Symbol");
    }
    return solve_inequality_impl(expr, symbol, op);
}

ExprPtr reduce_inequalities(
    const std::vector<std::pair<ExprPtr, RelationalOp> >& inequalities,
    const ExprPtr& symbol) {
    if (!symbol || !symbol->is_Symbol()) {
        throw std::invalid_argument(
            "reduce_inequalities: symbol must be a Symbol");
    }
    for (std::size_t i = 0; i < inequalities.size(); ++i) {
        if (!inequalities[i].first) {
            throw std::invalid_argument(
                "reduce_inequalities: null inequality expression");
        }
    }
    return reduce_inequalities_impl(inequalities, symbol);
}

std::vector<ExprPtr> dsolve(const ExprPtr& rhs, const ExprPtr& x,
                            const ExprPtr& y) {
    return dsolve(rhs, x, y, Symbol::make("C1"));
}

std::vector<ExprPtr> dsolve(const ExprPtr& rhs, const ExprPtr& x,
                            const ExprPtr& y, const ExprPtr& constant) {
    if (!rhs || !x || !y || !constant) {
        throw std::invalid_argument("dsolve: null argument");
    }
    if (!x->is_Symbol() || !y->is_Symbol() || !constant->is_Symbol()) {
        throw std::invalid_argument(
            "dsolve: x, y and constant must be Symbols");
    }
    if (static_cast<const Symbol*>(x.get())->name() ==
        static_cast<const Symbol*>(y.get())->name()) {
        throw std::invalid_argument(
            "dsolve: independent and dependent symbols must differ");
    }
    return dsolve_impl(rhs, x, y, constant);
}

}  // namespace symcpp
