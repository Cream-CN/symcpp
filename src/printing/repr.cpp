// SymC++ printing/repr.cpp
// Follows sympy/printing/repr.py srepr for the first slice.
#include "symcpp/printing/repr.hpp"

#include <string>
#include <vector>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace printing {

namespace {

const unsigned kMaxReprPrintDepth = 512;
thread_local unsigned t_repr_print_depth = 0;

struct ReprPrintDepthGuard {
    ReprPrintDepthGuard() {
        if (t_repr_print_depth >= kMaxReprPrintDepth) {
            throw BaseCoreError("printing: maximum recursion depth exceeded");
        }
        ++t_repr_print_depth;
    }
    ~ReprPrintDepthGuard() { --t_repr_print_depth; }
    ReprPrintDepthGuard(const ReprPrintDepthGuard&) = delete;
    ReprPrintDepthGuard& operator=(const ReprPrintDepthGuard&) = delete;
};

std::string py_repr_string(const std::string& s) {
    // Python repr() style for simple identifiers/strings: single quotes.
    bool has_single = s.find('\'') != std::string::npos;
    bool has_double = s.find('"') != std::string::npos;
    char quote = (has_single && !has_double) ? '"' : '\'';
    std::string out;
    out.push_back(quote);
    for (std::size_t i = 0; i < s.size(); ++i) {
        char ch = s[i];
        if (ch == '\\') {
            out += "\\\\";
        } else if (ch == quote) {
            out.push_back('\\');
            out.push_back(quote);
        } else if (ch == '\n') {
            out += "\\n";
        } else if (ch == '\r') {
            out += "\\r";
        } else if (ch == '\t') {
            out += "\\t";
        } else {
            out.push_back(ch);
        }
    }
    out.push_back(quote);
    return out;
}

std::string srepr_impl(const ExprPtr& expr) {
    ReprPrintDepthGuard depth_guard;
    switch (expr->kind()) {
        case NodeKind_Symbol:
            return "Symbol(" +
                   py_repr_string(static_cast<const Symbol&>(*expr).name()) + ")";
        case NodeKind_ImaginaryUnit:
            return "I";
        case NodeKind_Exp1:
            return "E";
        case NodeKind_Pi:
            return "pi";
        case NodeKind_ComplexInfinity:
            return "zoo";
        case NodeKind_EmptySet:
            return "EmptySet";
        case NodeKind_UniversalSet:
            return "UniversalSet";
        case NodeKind_BooleanTrue:
            return "true";
        case NodeKind_BooleanFalse:
            return "false";
        case NodeKind_Integer: {
            const Rational& r = static_cast<const Rational&>(*expr);
            return "Integer(" + r.p_str() + ")";
        }
        case NodeKind_Rational: {
            const Rational& r = static_cast<const Rational&>(*expr);
            return "Rational(" + r.p_str() + ", " + r.q_str() + ")";
        }
        case NodeKind_Float: {
            // sympy ReprPrinter._print_Float:
            //   r = mlib_to_str(expr._mpf_, repr_dps(expr._prec))
            //   "%s('%s', precision=%i)" % (cls, r, expr._prec)
            const detail::FloatData& fd = detail::float_data(*expr);
            const std::string r =
                detail::to_str(fd.mpf, detail::repr_dps(fd.prec));
            return "Float('" + r + "', precision=" +
                   std::to_string(fd.prec) + ")";
        }
        case NodeKind_Add:
        case NodeKind_Mul:
        case NodeKind_Pow:
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement: {
            const std::vector<ExprPtr>& a = expr->args();
            std::string out = std::string(expr->type_name()) + "(";
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i != 0) out += ", ";
                out += srepr_impl(a[i]);
            }
            out += ")";
            return out;
        }
    }
    return std::string();
}

}  // namespace

std::string srepr(const ExprPtr& expr) {
    if (!expr) {
        return std::string();
    }
    return srepr_impl(expr);
}

std::string srepr(const Matrix& matrix) {
    // ReprPrinter._print_MatrixBase: MutableDenseMatrix(...).
    if ((matrix.rows() == 0) != (matrix.cols() == 0)) {
        return "MutableDenseMatrix(" + std::to_string(matrix.rows()) + ", " +
               std::to_string(matrix.cols()) + ", [])";
    }
    std::string out = "MutableDenseMatrix([";
    for (std::size_t i = 0; i < matrix.rows(); ++i) {
        if (i != 0) out += ", ";
        out += "[";
        for (std::size_t j = 0; j < matrix.cols(); ++j) {
            if (j != 0) out += ", ";
            out += srepr(matrix(static_cast<std::ptrdiff_t>(i),
                                static_cast<std::ptrdiff_t>(j)));
        }
        out += "]";
    }
    out += "])";
    return out;
}

}  // namespace printing
}  // namespace symcpp