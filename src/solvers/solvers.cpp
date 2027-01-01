// SymC++ solvers/solvers.cpp
// First single-equation slice of sympy/solvers/solvers.py.
#include "symcpp/solvers/solvers.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/internal.hpp"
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
    if (n < 0) n = -n;
    if (n == 0) return std::vector<long long>();
    if (n > 1000000000000LL) {
        throw SolverNotImplementedError(
            "solve: polynomial coefficient too large for rational root "
            "search in this slice");
    }
    std::vector<long long> out;
    for (long long d = 1; d <= n / d; ++d) {
        if (n % d == 0) {
            out.push_back(d);
            if (d != n / d) out.push_back(n / d);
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
        if (constant < 0) constant = -constant;
        if (leading < 0) leading = -leading;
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

}  // namespace

std::vector<ExprPtr> solve(const ExprPtr& equation, const ExprPtr& symbol) {
    if (!equation) throw std::invalid_argument("solve: null equation");
    if (!symbol || !symbol->is_Symbol()) {
        throw std::invalid_argument("solve: symbol must be a Symbol");
    }
    return solve_expression(equation, symbol, 0);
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
    return solve_expression(equation, sym, 0);
}

}  // namespace symcpp
