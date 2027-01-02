// SymC++ codegen/codegen.cpp
//
// Ports SymPy's C99 printer (`sympy/printing/c.py` C89CodePrinter with
// standard='C99') and PythonCodePrinter (`sympy/printing/pycode.py` with
// `rational=False`) for the implemented expression nodes:
// Symbol, Integer, Rational, Float, Add, Mul, Pow, exp, log, Pi, E, I.
//
// Structure mirrors `CodePrinter._print_Mul` (including `_mul_factors` and
// `_parenthesize_mul_denominator`), `StrPrinter.parenthesize` (`strict=False`),
// `C89CodePrinter._print_Pow` and `_hprint_Pow` from `pycode.py`.  Numeric
// values are never narrowed via std::stoll, so arbitrarily large or negative
// exponents print faithfully instead of throwing std::out_of_range.

#include "symcpp/codegen/codegen.hpp"

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/expr.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/printing/str.hpp"

#include "core/internal.hpp"
#include "core/mpf_internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace codegen {
namespace {

// PRECEDENCE from sympy/printing/precedence.py.
const double kPrecAdd = 40.0;
const double kPrecMul = 50.0;
const double kPrecPow = 60.0;
const double kPrecFunc = 70.0;
const double kPrecAtom = 1000.0;

bool is_c_reserved(const std::string& s) {
    static const std::set<std::string> words = {
        "auto", "break", "case", "char", "const", "continue", "default", "do",
        "double", "else", "enum", "extern", "float", "for", "goto", "if", "int",
        "long", "register", "return", "short", "signed", "sizeof", "static",
        "struct", "entry", "switch", "typedef", "union", "unsigned", "void",
        "volatile", "while", "inline", "restrict"
    };
    return words.count(s) != 0;
}

bool is_py_reserved(const std::string& s) {
    static const std::set<std::string> words = {
        "and", "as", "assert", "break", "class", "continue", "def", "del",
        "elif", "else", "except", "finally", "for", "from", "global", "if",
        "import", "in", "is", "lambda", "not", "or", "pass", "raise",
        "return", "try", "while", "with", "yield", "None", "False", "nonlocal",
        "True", "async", "await"
    };
    return words.count(s) != 0;
}

// precedence(item) from sympy/printing/precedence.py for slice nodes.
double precedence_of(const ExprPtr& e) {
    switch (e->kind()) {
        case NodeKind_Integer:
            return detail::rat_is_negative(e) ? kPrecAdd : kPrecAtom;
        case NodeKind_Rational:
            return detail::rat_is_negative(e) ? kPrecAdd : kPrecMul;
        case NodeKind_Float:
            return detail::numval_is_negative_expr(e) ? kPrecAdd : kPrecAtom;
        case NodeKind_Mul: {
            std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(e);
            return detail::numval_is_negative_expr(cm.first) ? kPrecAdd : kPrecMul;
        }
        case NodeKind_Add:
            return kPrecAdd;
        case NodeKind_Pow:
            return kPrecPow;
        case NodeKind_Exp:
        case NodeKind_Log:
            return kPrecFunc;
        default:
            return kPrecAtom;
    }
}

std::string gen(const ExprPtr& e, bool is_c, int depth);

// StrPrinter.parenthesize (default strict=False):
//   parentheses iff prec < level || (!strict && prec <= level).
std::string parenthesize(const ExprPtr& item, double level, bool is_c, int depth) {
    const double prec = precedence_of(item);
    if (prec < level || prec <= level) {
        return "(" + gen(item, is_c, depth + 1) + ")";
    }
    return gen(item, is_c, depth + 1);
}

std::string join(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += sep;
        out += parts[i];
    }
    return out;
}

// True when a rendered string contains '/' at bracket depth zero (mirrors
// _parenthesize_mul_denominator).
bool has_top_level_division(const std::string& s) {
    int depth = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '(') ++depth;
        else if (s[i] == ')') {
            --depth;
            if (depth < 0) return false;
        } else if (s[i] == '/' && depth == 0) {
            return true;
        }
    }
    return false;
}

bool is_rat(const ExprPtr& e, const char* p, const char* q) {
    const detail::RatData& r = detail::rat_data(e);
    return r.p == boost::multiprecision::cpp_int(p) && r.q == boost::multiprecision::cpp_int(q);
}

// C _print_Pow uses equal_valued(expr.exp, -1) and equal_valued(expr.exp, 0.5),
// which hold for both exact rational and binary Float values (-1.0, 0.5).
bool c_exp_equal_valued(const ExprPtr& exp, int which) {
    if (exp->is_Rational()) {
        return which == -1 ? is_rat(exp, "-1", "1") : is_rat(exp, "1", "2");
    }
    if (exp->is_Float()) {
        const detail::Mpf& m = detail::float_data(exp).mpf;
        return which == -1 ? detail::mpf_eq(m, detail::fnone())
                           : detail::mpf_eq(m, detail::fhalf());
    }
    return false;
}

std::string gen_atom(const ExprPtr& e, bool is_c) {
    if (e->is_Symbol()) {
        std::string name = static_cast<const Symbol*>(e.get())->name();
        // _print_Symbol also strips '{...}' subscript braces after suffixing
        // reserved keywords (CodePrinter._print_Symbol).
        bool braces = name.find('{') != std::string::npos || name.find('}') != std::string::npos;
        std::string clean;
        if (braces) {
            for (std::size_t i = 0; i < name.size(); ++i) {
                if (name[i] != '{' && name[i] != '}') clean += name[i];
            }
        } else {
            clean = name;
        }
        if (is_c) return is_c_reserved(name) ? name + "_" : clean;
        return is_py_reserved(name) ? name + "_" : clean;
    }
    if (e->is_Integer()) {
        return detail::rat_data(e).p.convert_to<std::string>();
    }
    if (e->is_Rational()) {
        const detail::RatData& r = detail::rat_data(e);
        const std::string ps = r.p.convert_to<std::string>();
        const std::string qs = r.q.convert_to<std::string>();
        if (is_c) return ps + ".0/" + qs + ".0";
        return ps + "/" + qs;
    }
    if (e->is_Float()) {
        if (!is_c) return printing::sstr(e);
        // C89CodePrinter._print_Float (c.py:514):
        //   num = str(flt.evalf(17)); append '.0' if no '.' and no 'e';
        //   strip trailing '0's from the mantissa ONLY (never the exponent),
        //   and ensure at least one digit after '.'.
        std::string num = printing::sstr(evalf(e, 17, 100, false, false));
        if (num.find('e') == std::string::npos && num.find('.') == std::string::npos) {
            num += ".0";
        }
        const std::size_t epos = num.find('e');
        std::string mant = (epos == std::string::npos) ? num : num.substr(0, epos);
        const std::string exp_part = (epos == std::string::npos) ? "" : num.substr(epos);
        while (!mant.empty() && mant.back() == '0') mant.pop_back();
        if (!mant.empty() && mant.back() == '.') mant += '0';
        return mant + exp_part;
    }
    const NodeKind k = e->kind();
    if (k == NodeKind_ImaginaryUnit) return is_c ? "I" : "1j";
    if (k == NodeKind_Exp1) return is_c ? "M_E" : "math.e";
    if (k == NodeKind_Pi) return is_c ? "M_PI" : "math.pi";
    throw CodegenError("codegen: unsupported atom");
}

std::string gen_add(const ExprPtr& e, bool is_c, int depth) {
    const std::vector<ExprPtr> terms = as_ordered_terms(e);
    if (terms.empty()) return "0";
    std::string out;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        std::string s = gen(terms[i], is_c, depth + 1);
        const bool neg = (!s.empty() && s[0] == '-');
        const std::string body = neg ? s.substr(1) : s;
        if (i == 0) {
            out = neg ? "-" + body : body;
        } else {
            out += neg ? " - " : " + ";
            out += body;
        }
    }
    return out;
}

std::string gen_mul(const ExprPtr& expr, bool is_c, int depth) {
    std::string sign;
    ExprPtr work = expr;
    // 1. c, e = expr.as_coeff_Mul(); if c < 0: e = _keep_coeff(-c, e), sign = '-'
    std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(work);
    if (detail::numval_is_negative_expr(cm.first)) {
        ExprPtr pos_c = detail::numval_neg_expr(cm.first);
        if (eq(pos_c, one())) {
            work = cm.second;
        } else {
            work = mul(pos_c, cm.second);
        }
        sign = "-";
    }

    // 2. args = expr.as_ordered_factors(); a, b, pow_paren = _mul_factors(args)
    //    (rational='none', symbolic=False -> only negative-power factors go to b).
    const std::vector<ExprPtr> args = as_ordered_factors(work);
    std::vector<ExprPtr> a;
    std::vector<ExprPtr> b;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& item = args[i];
        if (item->is_Pow()) {
            const ExprPtr& ie = item->args()[1];
            if (ie->is_Rational() && detail::numval_sign_expr(ie) < 0) {
                if (ie->is_Integer() && detail::rat_data(ie).p == -1) {
                    b.push_back(item->args()[0]);
                } else {
                    b.push_back(Pow::from_canonical_args(
                        item->args()[0], detail::numval_neg_expr(ie)));
                }
                continue;
            }
        }
        a.push_back(item);
    }
    if (a.empty()) a.push_back(one());

    // 3. a_str / b_str with CodePrinter.PREC = 50 (and 0.5*(Pow + Mul) = 55
    //    for a single factor under a leading minus sign, accounting for unary
    //    minus precedence in C and Python).
    std::vector<std::string> a_str;
    if (a.size() == 1 && sign == "-") {
        a_str.push_back(parenthesize(a[0], 0.5 * (kPrecPow + kPrecMul), is_c, depth));
    } else {
        for (std::size_t i = 0; i < a.size(); ++i) {
            a_str.push_back(parenthesize(a[i], kPrecMul, is_c, depth));
        }
    }
    std::vector<std::string> b_str;
    for (std::size_t i = 0; i < b.size(); ++i) {
        b_str.push_back(parenthesize(b[i], kPrecMul, is_c, depth));
    }

    // 4. Join numerator and denominator like CodePrinter._print_Mul.
    if (b.empty()) {
        return sign + join(a_str, "*");
    }
    if (b.size() == 1) {
        std::string den = b_str[0];
        if (b[0]->is_Pow() && has_top_level_division(den)) {
            den = "(" + den + ")";
        }
        return sign + join(a_str, "*") + "/" + den;
    }
    return sign + join(a_str, "*") + "/(" + join(b_str, "*") + ")";
}

std::string gen_pow(const ExprPtr& e, bool is_c, int depth) {
    const ExprPtr& base = e->args()[0];
    const ExprPtr& exp = e->args()[1];
    const double prec = precedence_of(e);  // 60 for Pow
    if (is_c) {
        // C99 C89CodePrinter._print_Pow:
        // exp == -1 -> "1.0/" + parenthesize(base, PREC)
        // exp == 1/2 -> sqrt(base) (raw _print inside call parens)
        // exp == 1/3 -> cbrt(base) (standard != 'C89')
        // otherwise -> pow(base, exp) with raw self._print(base/exp)
        if (c_exp_equal_valued(exp, -1)) {
            return "1.0/" + parenthesize(base, prec, true, depth);
        }
        if (c_exp_equal_valued(exp, 1)) {
            return "sqrt(" + gen(base, true, depth + 1) + ")";
        }
        if (exp->is_Rational() && is_rat(exp, "1", "3")) {
            return "cbrt(" + gen(base, true, depth + 1) + ")";
        }
        return "pow(" + gen(base, true, depth + 1) + ", " + gen(exp, true, depth + 1) + ")";
    }
    // pycode._hprint_Pow with rational=False:
    //   exp is S.Half -> math.sqrt(self._print(base))
    //   (-exp) is S.Half -> 1/math.sqrt(self._print(base))
    //   exp is S.NegativeOne -> "1/" + parenthesize(base, PREC)
    //   else -> parenthesize(base, PREC) + "**" + parenthesize(exp, PREC)
    if (exp->is_Rational() && is_rat(exp, "1", "2")) {
        return "math.sqrt(" + gen(base, false, depth + 1) + ")";
    }
    if (exp->is_Rational() && is_rat(exp, "-1", "2")) {
        return "1/math.sqrt(" + gen(base, false, depth + 1) + ")";
    }
    if (exp->is_Integer() && detail::rat_data(exp).p == -1) {
        return "1/" + parenthesize(base, prec, false, depth);
    }
    return parenthesize(base, prec, false, depth) + "**" +
           parenthesize(exp, prec, false, depth);
}

std::string gen(const ExprPtr& e, bool is_c, int depth) {
    if (!e) throw CodegenError("codegen: null expression");
    if (depth > 400) {
        throw CodegenError("codegen: expression nesting exceeds printer depth limit");
    }
    switch (e->kind()) {
        case NodeKind_Symbol:
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
            return gen_atom(e, is_c);
        case NodeKind_Add:
            return gen_add(e, is_c, depth);
        case NodeKind_Mul:
            return gen_mul(e, is_c, depth);
        case NodeKind_Pow:
            return gen_pow(e, is_c, depth);
        case NodeKind_Exp:
            return (is_c ? "exp(" : "math.exp(") + gen(e->args()[0], is_c, depth + 1) + ")";
        case NodeKind_Log:
            return (is_c ? "log(" : "math.log(") + gen(e->args()[0], is_c, depth + 1) + ")";
        default:
            throw CodegenError("codegen: unsupported node " + printing::sstr(e));
    }
}

}  // namespace

std::string ccode(const ExprPtr& expr) {
    if (!expr) throw CodegenError("ccode: null expression");
    return gen(expr, true, 0);
}

std::string pycode(const ExprPtr& expr) {
    if (!expr) throw CodegenError("pycode: null expression");
    return gen(expr, false, 0);
}

}  // namespace codegen
}  // namespace symcpp
