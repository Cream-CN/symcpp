// SymC++ printing/str.cpp
// Follows sympy/printing/str.py + precedence.py for the first slice.
#include "symcpp/printing/str.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/sets/sets.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace printing {

namespace {

const unsigned kMaxStrPrintDepth = 512;
thread_local unsigned t_str_print_depth = 0;

struct StrPrintDepthGuard {
    StrPrintDepthGuard() {
        if (t_str_print_depth >= kMaxStrPrintDepth) {
            throw BaseCoreError("printing: maximum recursion depth exceeded");
        }
        ++t_str_print_depth;
    }
    ~StrPrintDepthGuard() { --t_str_print_depth; }
    StrPrintDepthGuard(const StrPrintDepthGuard&) = delete;
    StrPrintDepthGuard& operator=(const StrPrintDepthGuard&) = delete;
};

const int kPrecAdd = 40;
const int kPrecMul = 50;
const int kPrecPow = 60;
const int kPrecBitwiseOr = 36;
const int kPrecBitwiseXor = 37;
const int kPrecBitwiseAnd = 38;
const int kPrecBooleanOp = 10;
const int kPrecNot = 100;
const int kPrecAtom = 1000;

// `level` is sympy's StrPrinter._print_level: 1 at the root expression and +1
// for every nested _print call.  It selects Float's full_prec="auto" mode,
// which strips trailing zeros only below the top level.
std::string sstr_impl(const ExprPtr& expr, int level);

ExprPtr leading_rational_coeff(const ExprPtr& e) {
    if (e->is_Number()) {
        return e;
    }
    if (e->is_Mul() && !e->args().empty() && e->args()[0]->is_Number()) {
        return e->args()[0];
    }
    return one();
}

bool print_contains_finite_set(const ExprPtr& e) {
    if (!e) return false;
    if (e->is_FiniteSet()) return true;
    if (e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational ||
        e->kind() == NodeKind_Float || e->kind() == NodeKind_Symbol) {
        return false;
    }
    const std::vector<ExprPtr>& a = e->args();
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (print_contains_finite_set(a[i])) return true;
    }
    return false;
}

int display_number_cmp(const ExprPtr& a, const ExprPtr& b) {
    ExprPtr d = sub(a, b);
    if (ask(d, "zero") == Tri_True) return 0;
    if (ask(d, "negative") == Tri_True) return -1;
    if (ask(d, "positive") == Tri_True) return 1;
    return 2;
}

bool display_set_arg_less(const ExprPtr& a, const ExprPtr& b) {
    const bool na = a->is_Number();
    const bool nb = b->is_Number();
    if (na && nb) {
        int c = display_number_cmp(a, b);
        if (c != 2 && c != 0) return c < 0;
        return compare(a, b) < 0;
    }
    if (na != nb) return na;
    if (a->is_Interval() && b->is_Interval()) {
        const Interval& ia = static_cast<const Interval&>(*a);
        const Interval& ib = static_cast<const Interval&>(*b);
        int cs = display_number_cmp(ia.start(), ib.start());
        if (cs != 2 && cs != 0) return cs < 0;
        int ce = display_number_cmp(ia.end(), ib.end());
        if (ce != 2 && ce != 0) return ce < 0;
    }
    return compare(a, b) < 0;
}

std::string print_set_tuple(const ExprPtr& expr, int level, bool sort_args) {
    std::vector<ExprPtr> a = expr->args();
    if (sort_args) {
        std::stable_sort(a.begin(), a.end(), display_set_arg_less);
    }
    std::string out = std::string(expr->type_name()) + "(";
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (i != 0) out += ", ";
        out += sstr_impl(a[i], level + 1);
    }
    out += ")";
    return out;
}

int precedence_of(const ExprPtr& e) {
    switch (e->kind()) {
        case NodeKind_Integer:
            return detail::rat_is_negative(e) ? kPrecAdd : kPrecAtom;
        case NodeKind_Rational:
            return detail::rat_is_negative(e) ? kPrecAdd : kPrecMul;
        case NodeKind_Float:
            return detail::numval_is_negative_expr(e) ? kPrecAdd : kPrecAtom;
        case NodeKind_Mul: {
            const std::vector<ExprPtr>& a = e->args();
            bool neg = !a.empty() && a[0]->is_Number() &&
                       detail::numval_is_negative_expr(a[0]);
            return neg ? kPrecAdd : kPrecMul;
        }
        case NodeKind_Add:
            return kPrecAdd;
        case NodeKind_Pow:
            return kPrecPow;
        case NodeKind_Symbol:
            return kPrecAtom;
        case NodeKind_ImaginaryUnit:
            return kPrecAtom;
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_ComplexInfinity:
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial:
            return kPrecAtom;
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            return kPrecAtom;
        case NodeKind_Not:
            return kPrecNot;
        case NodeKind_And:
            return 30;
        case NodeKind_Or:
            return 20;
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
            return kPrecBooleanOp;
    }
    return kPrecAtom;
}

std::string parenthesize(const ExprPtr& e, int precedence_bound, int level) {
    std::string s = sstr_impl(e, level + 1);
    if (precedence_of(e) <= precedence_bound) {
        return "(" + s + ")";
    }
    return s;
}

bool negative_coeff(const ExprPtr& term) {
    ExprPtr c = term;
    if (term->is_Mul()) {
        c = term->args()[0];
    }
    if (c->is_Number()) {
        return detail::numval_is_negative_expr(c);
    }
    return false;
}

bool explicit_imaginary(const ExprPtr& term) {
    if (term->is_ImaginaryUnit()) {
        return true;
    }
    if (term->is_Mul()) {
        const std::vector<ExprPtr>& a = term->args();
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (a[i]->is_ImaginaryUnit()) {
                return true;
            }
        }
    }
    return false;
}

std::string join_strings(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i != 0) out += sep;
        out += parts[i];
    }
    return out;
}

std::string print_add(const ExprPtr& expr, int level) {
    std::vector<ExprPtr> terms = as_ordered_terms(expr);
    // StrPrinter._as_ordered_terms(): for two terms, prefer a non-imaginary term
    // and a positive-coefficient term first.
    if (terms.size() == 2) {
        bool ia = explicit_imaginary(terms[0]);
        bool ib = explicit_imaginary(terms[1]);
        bool na = negative_coeff(terms[0]);
        bool nb = negative_coeff(terms[1]);
        bool reverse = (ia && !ib) ||
                       (ia == ib &&
                        ((na && !nb) ||
                         (na && nb && terms[0]->is_Number() && !terms[1]->is_Number())));
        if (reverse) {
            std::swap(terms[0], terms[1]);
        }
    }

    std::vector<std::string> parts;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        const ExprPtr& term = terms[i];
        std::string t = sstr_impl(term, level + 1);
        std::string sign;
        if (!t.empty() && t[0] == '-' && !term->is_Add()) {
            sign = "-";
            t = t.substr(1);
        } else {
            sign = "+";
        }
        if (precedence_of(term) < kPrecAdd || term->is_Add()) {
            t = "(" + t + ")";
        }
        parts.push_back(sign);
        parts.push_back(t);
    }

    if (parts.empty()) {
        return "0";
    }
    std::string first_sign = parts[0];
    if (first_sign == "+") {
        first_sign.clear();
    }
    std::string rest;
    for (std::size_t i = 1; i < parts.size(); ++i) {
        if (i != 1) rest += " ";
        rest += parts[i];
    }
    return first_sign + rest;
}

std::string print_mul(const ExprPtr& expr, int level) {
    int prec = precedence_of(expr);

    std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(expr);
    ExprPtr c = cm.first;
    ExprPtr rest = cm.second;

    std::string sign;
    ExprPtr e = expr;
    if (c->is_Number() && detail::numval_is_negative_expr(c)) {
        sign = "-";
        ExprPtr negc = detail::numval_neg_expr(c);
        // Rebuild the positive-factor view without re-evaluating Mul: a
        // numeric coefficient in front of a lone Add must stay unevaluated
        // so that -2*(y + z) prints as such instead of -(2*y + 2*z).
        std::vector<ExprPtr> raw;
        if (!eq(negc, one())) raw.push_back(negc);
        if (rest->is_Mul()) {
            const std::vector<ExprPtr>& rest_args = rest->args();
            raw.insert(raw.end(), rest_args.begin(), rest_args.end());
        } else if (!eq(rest, one())) {
            raw.push_back(rest);
        }
        if (raw.empty()) {
            e = one();
        } else if (raw.size() == 1) {
            e = raw[0];
        } else {
            std::sort(raw.begin(), raw.end(), detail::BasicCompareLess());
            e = Mul::from_canonical_args(raw);
        }
    }

    std::vector<ExprPtr> args = as_ordered_factors(e);
    std::vector<ExprPtr> a;
    std::vector<ExprPtr> b;
    std::vector<ExprPtr> pow_paren;

    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& item = args[i];
        if (item->is_Pow()) {
            const ExprPtr& ie = item->args()[1];
            bool exp_negative =
                detail::numval_sign_expr(leading_rational_coeff(ie)) < 0;
            if (exp_negative) {
                if (ie->is_Integer() && detail::rat_data(ie).p == -1) {
                    // exp is exactly S.NegativeOne
                    b.push_back(item->args()[0]);
                    if (item->args()[0]->is_Mul() || item->args()[0]->is_Pow()) {
                        pow_paren.push_back(item);
                    }
                } else {
                    ExprPtr e2;
                    if (ie->is_Number()) {
                        e2 = detail::numval_neg_expr(ie);
                    } else if (ie->is_Mul()) {
                        // Mirror sympy: strip -1 from the exponent's factors.
                        const std::vector<ExprPtr>& ea = ie->args();
                        std::vector<ExprPtr> eargs;
                        if (!ea.empty() && ea[0]->is_Integer() &&
                            detail::rat_data(ea[0]).p == -1) {
                            eargs.assign(ea.begin() + 1, ea.end());
                        } else if (!ea.empty() && ea[0]->is_Number()) {
                            eargs.push_back(detail::numval_neg_expr(ea[0]));
                            eargs.insert(eargs.end(), ea.begin() + 1, ea.end());
                        } else {
                            eargs = ea;
                        }
                        e2 = eargs.size() == 1 ? eargs[0] : mul(eargs);
                    } else {
                        e2 = ie;
                    }
                    if (e2->is_Integer() && detail::rat_is_one(e2)) {
                        b.push_back(item->args()[0]);
                    } else {
                        b.push_back(Pow::from_canonical_args(item->args()[0], e2));
                    }
                }
                continue;
            }
        }
        if (item->is_Rational()) {
            const detail::RatData& d = detail::rat_data(item);
            if (d.p != 1) {
                a.push_back(detail::make_int(d.p));
            }
            if (d.q != 1) {
                b.push_back(detail::make_int(d.q));
            }
            continue;
        }
        a.push_back(item);
    }

    if (a.empty()) {
        a.push_back(one());
    }

    std::vector<std::string> a_str;
    for (std::size_t i = 0; i < a.size(); ++i) {
        a_str.push_back(parenthesize(a[i], prec, level));
    }
    std::vector<std::string> b_str;
    for (std::size_t i = 0; i < b.size(); ++i) {
        b_str.push_back(parenthesize(b[i], kPrecMul, level));
    }

    // pow_paren handling from StrPrinter._print_Mul.
    for (std::size_t i = 0; i < pow_paren.size(); ++i) {
        const ExprPtr& base = pow_paren[i]->args()[0];
        if (!base->is_Pow()) {
            continue;
        }
        for (std::size_t j = 0; j < b.size(); ++j) {
            if (!eq(b[j], base)) {
                continue;
            }
            const ExprPtr& be = base->args()[1];
            bool be_neg_num = be->is_Number() &&
                              detail::numval_is_negative_expr(be);
            if (!be_neg_num) {
                b_str[j] = "(" + b_str[j] + ")";
            }
            break;
        }
    }

    // StrPrinter._parenthesize_mul_denominator: a Pow denominator that itself
    // prints a top-level '/' needs parentheses.
    for (std::size_t j = 0; j < b.size(); ++j) {
        if (!b[j]->is_Pow()) {
            continue;
        }
        const std::string& r = b_str[j];
        int depth = 0;
        bool has_top_slash = false;
        for (std::size_t k = 0; k < r.size(); ++k) {
            char ch = r[k];
            if (ch == '(' || ch == '[' || ch == '{') {
                ++depth;
            } else if (ch == ')' || ch == ']' || ch == '}') {
                --depth;
            } else if (ch == '/' && depth == 0) {
                has_top_slash = true;
                break;
            }
        }
        if (has_top_slash) {
            b_str[j] = "(" + r + ")";
        }
    }

    std::string numerator = join_strings(a_str, "*");
    if (b.empty()) {
        return sign + numerator;
    }
    if (b.size() == 1) {
        return sign + numerator + "/" + b_str[0];
    }
    return sign + numerator + "/(" + join_strings(b_str, "*") + ")";
}

std::string print_pow(const ExprPtr& expr, int level) {
    const ExprPtr& base = expr->args()[0];
    const ExprPtr& exp = expr->args()[1];

    if (exp->is_Rational() && !exp->is_Integer()) {
        const detail::RatData& ed = detail::rat_data(exp);
        if (ed.q == 2 && ed.p == 1) {
            return "sqrt(" + sstr_impl(base, level + 1) + ")";
        }
        if (ed.q == 2 && ed.p == -1) {
            return "1/sqrt(" + sstr_impl(base, level + 1) + ")";
        }
    }
    if (exp->is_Integer() && detail::rat_data(exp).p == -1) {
        return "1/" + parenthesize(base, kPrecPow, level);
    }
    return parenthesize(base, kPrecPow, level) + "**" + parenthesize(exp, kPrecPow, level);
}

std::string sstr_impl(const ExprPtr& expr, int level) {
    StrPrintDepthGuard depth_guard;
    switch (expr->kind()) {
        case NodeKind_Symbol:
            return static_cast<const Symbol&>(*expr).name();
        case NodeKind_ImaginaryUnit:
            return "I";
        case NodeKind_Integer:
        case NodeKind_Rational: {
            const Rational& r = static_cast<const Rational&>(*expr);
            if (r.q_str() == "1") {
                return r.p_str();
            }
            return r.p_str() + "/" + r.q_str();
        }
        case NodeKind_Float: {
            // sympy StrPrinter._print_Float (full_prec="auto", dps=None):
            //   prec = expr._prec
            //   dps = 0 if prec < 5 else prec_to_dps(prec)
            //   strip = self._print_level > 1
            //   rv = mlib_to_str(expr._mpf_, dps, strip_zeros=strip)
            const detail::FloatData& fd = detail::float_data(*expr);
            const long long dps =
                fd.prec < 5 ? 0 : detail::prec_to_dps(fd.prec);
            const bool strip = level > 1;
            std::string rv = detail::to_str(fd.mpf, dps, strip);
            if (rv.compare(0, 3, "-.0") == 0) {
                rv = "-0." + rv.substr(3);
            } else if (rv.compare(0, 2, ".0") == 0) {
                rv = "0." + rv.substr(2);
            }
            if (!rv.empty() && rv[0] == '+') {
                rv = rv.substr(1);
            }
            return rv;
        }
        case NodeKind_Add:
            return print_add(expr, level);
        case NodeKind_Mul:
            return print_mul(expr, level);
        case NodeKind_Pow:
            return print_pow(expr, level);
        case NodeKind_Exp1:
            return "E";
        case NodeKind_Pi:
            return "pi";
        case NodeKind_ComplexInfinity:
            return "zoo";
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial: {
            const std::vector<ExprPtr>& a = expr->args();
            std::string out = std::string(expr->type_name()) + "(";
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i != 0) out += ", ";
                out += sstr_impl(a[i], level + 1);
            }
            out += ")";
            return out;
        }
        case NodeKind_BooleanTrue:
            return "True";
        case NodeKind_BooleanFalse:
            return "False";
        case NodeKind_FiniteSet: {
            std::vector<ExprPtr> a = expr->args();
            std::stable_sort(a.begin(), a.end(), display_set_arg_less);
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (print_contains_finite_set(a[i])) {
                    return print_set_tuple(expr, level, true);
                }
            }
            std::string out = "{";
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i != 0) out += ", ";
                out += sstr_impl(a[i], level + 1);
            }
            out += "}";
            return out;
        }
        case NodeKind_Interval: {
            const Interval& in = static_cast<const Interval&>(*expr);
            std::string name = "Interval";
            if (in.left_open() && in.right_open()) {
                name += ".open";
            } else if (in.left_open()) {
                name += ".Lopen";
            } else if (in.right_open()) {
                name += ".Ropen";
            }
            return name + "(" + sstr_impl(in.start(), level + 1) + ", " +
                   sstr_impl(in.end(), level + 1) + ")";
        }
        case NodeKind_Union:
        case NodeKind_Intersection:
            return print_set_tuple(expr, level, true);
        case NodeKind_Complement:
            return print_set_tuple(expr, level, false);
        case NodeKind_EmptySet:
            return "EmptySet";
        case NodeKind_UniversalSet:
            return "UniversalSet";
        case NodeKind_Not:
            return "~" + parenthesize(expr->args()[0], kPrecNot, level);
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Xor: {
            const int prec = expr->kind() == NodeKind_And
                                 ? kPrecBitwiseAnd
                                 : (expr->kind() == NodeKind_Or ? kPrecBitwiseOr
                                                                : kPrecBitwiseXor);
            const char* sep = expr->kind() == NodeKind_And
                                  ? " & "
                                  : (expr->kind() == NodeKind_Or ? " | " : " ^ ");
            const std::vector<ExprPtr>& a = expr->args();
            std::vector<std::string> parts;
            for (std::size_t i = 0; i < a.size(); ++i) {
                parts.push_back(parenthesize(a[i], prec, level));
            }
            return join_strings(parts, sep);
        }
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE: {
            const std::vector<ExprPtr>& a = expr->args();
            std::string out = std::string(expr->type_name()) + "(";
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i != 0) out += ", ";
                out += sstr_impl(a[i], level + 1);
            }
            out += ")";
            return out;
        }
    }
    return std::string();
}

}  // namespace

std::string sstr(const ExprPtr& expr) {
    if (!expr) {
        return std::string();
    }
    return sstr_impl(expr, 1);
}

std::string sstr(const Matrix& matrix) {
    // MatrixBase._format_str / table (right-aligned columns).
    if (matrix.rows() == 0 || matrix.cols() == 0) {
        return "Matrix(" + std::to_string(matrix.rows()) + ", " +
               std::to_string(matrix.cols()) + ", [])";
    }
    std::vector<std::vector<std::string>> cells(
        matrix.rows(), std::vector<std::string>(matrix.cols()));
    std::vector<std::size_t> widths(matrix.cols(), 0);
    for (std::size_t i = 0; i < matrix.rows(); ++i) {
        for (std::size_t j = 0; j < matrix.cols(); ++j) {
            // table() prints each element as a nested _print call, so
            // Float's full_prec="auto" strips trailing zeros in matrix cells.
            std::string cell = sstr_impl(
                matrix(static_cast<std::ptrdiff_t>(i),
                       static_cast<std::ptrdiff_t>(j)),
                2);
            cells[i][j] = cell;
            if (cell.size() > widths[j]) widths[j] = cell.size();
        }
    }
    std::vector<std::string> lines;
    lines.reserve(matrix.rows());
    for (std::size_t i = 0; i < matrix.rows(); ++i) {
        std::string line = "[";
        for (std::size_t j = 0; j < matrix.cols(); ++j) {
            if (j != 0) line += ", ";
            line.append(widths[j] - cells[i][j].size(), ' ');
            line += cells[i][j];
        }
        line += "]";
        lines.push_back(line);
    }
    if (matrix.rows() == 1) {
        return "Matrix([" + lines[0] + "])";
    }
    std::string out = "Matrix([\n";
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i != 0) out += ",\n";
        out += lines[i];
    }
    out += "])";
    return out;
}

}  // namespace printing
}  // namespace symcpp