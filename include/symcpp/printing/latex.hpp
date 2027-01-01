// SymC++ printing/latex.hpp
// Port of sympy/printing/latex.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: LaTeX printing for the core expression and Boolean nodes currently
// implemented by SymC++ (numbers, symbols, Add/Mul/Pow, exp/log, combinatorial
// factorials, zoo and propositional logic), with the upstream printer
// settings that affect those nodes.
#ifndef SYMCPP_PRINTING_LATEX_HPP
#define SYMCPP_PRINTING_LATEX_HPP

#include <map>
#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {
class Matrix;

namespace printing {

// Keyword settings accepted by sympy.printing.latex.latex().  Defaults match
// LatexPrinter._default_settings.  Tri-state "None" values use the sentinel
// documented on each field.
struct LatexSettings {
    bool full_prec = false;
    bool fold_frac_powers = false;
    bool fold_func_brackets = false;
    // -1 = None (auto: true in inline mode), 0 = False, 1 = True.
    int fold_short_frac = -1;
    std::string inv_trig_style = "abbreviated";
    bool itex = false;
    bool ln_notation = false;
    // false = None; otherwise long_frac_ratio is used.
    bool has_long_frac_ratio = false;
    double long_frac_ratio = 0.0;
    // "plain", "inline", "equation" or "equation*".
    std::string mode = "plain";
    // false = None; otherwise mul_symbol is used (may be "" or "ldot" etc.).
    bool has_mul_symbol = false;
    std::string mul_symbol;
    // Empty string = None.  "old" and "none" select the upstream legacy
    // ordering switches; other values behave like the default ordering.
    std::string order;
    // Overrides for Symbol printing, keyed by Symbol.name().
    std::map<std::string, std::string> symbol_names;
    bool root_notation = true;
    // "i", "ri", "ti", "j", "rj", "tj" or raw LaTeX text.
    std::string imaginary_unit = "i";
    // "period" or "comma".
    std::string decimal_separator = "period";
    bool parenthesize_super = true;
    // Optional mpmath to_str fixed-point bounds (upstream "min"/"max").
    bool has_min = false;
    double min_fixed = 0.0;
    bool has_max = false;
    double max_fixed = 0.0;
    std::string diff_operator = "d";
    bool disable_split_super_sub = false;
};

// Python LatexPrinter counterpart.  The printer is immutable after
// construction and may be reused for any number of expressions.
class LatexPrinter {
public:
    explicit LatexPrinter(const LatexSettings& settings = LatexSettings());

    const LatexSettings& settings() const { return settings_; }
    std::string doprint(const ExprPtr& expr) const;

private:
    LatexSettings settings_;
};

// sympy.printing.latex.latex(expr)
std::string latex(const ExprPtr& expr);
std::string latex(const ExprPtr& expr, const LatexSettings& settings);
std::string latex(const Matrix& expr);
std::string latex(const Matrix& expr, const LatexSettings& settings);

}  // namespace printing
}  // namespace symcpp

#endif  // SYMCPP_PRINTING_LATEX_HPP