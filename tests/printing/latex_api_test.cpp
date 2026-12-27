// SymC++ tests/printing/latex_api_test.cpp
// Direct API tests for the printing.latex slice.
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/printing/latex.hpp"

using namespace symcpp;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool cond, const std::string& what) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

void check_latex(const ExprPtr& e, const std::string& want,
                 const std::string& label) {
    const std::string got = printing::latex(e);
    check(got == want, label + ": want [" + want + "] got [" + got + "]");
}

void check_latex(const ExprPtr& e, const printing::LatexSettings& settings,
                 const std::string& want, const std::string& label) {
    const std::string got = printing::latex(e, settings);
    check(got == want, label + ": want [" + want + "] got [" + got + "]");
}

}  // namespace

int main() {
    const ExprPtr x = symbol("x");
    const ExprPtr y = symbol("y");
    const ExprPtr z = symbol("z");
    const ExprPtr a = symbol("a");
    const ExprPtr b = symbol("b");
    const ExprPtr p = symbol("p");
    const ExprPtr q = symbol("q");
    const ExprPtr r = symbol("r");
    const ExprPtr one_e = one();
    const ExprPtr two = Integer::make(2);
    const ExprPtr three = Integer::make(3);
    const ExprPtr neg_three = Integer::make(-3);
    const ExprPtr half = Rational::make(1, 2);
    const ExprPtr neg_half = Rational::make(-1, 2);
    const ExprPtr two_thirds = Rational::make(2, 3);
    const ExprPtr neg_two_thirds = Rational::make(-2, 3);
    const ExprPtr three_half = Rational::make(3, 2);
    const ExprPtr neg_three_half = Rational::make(-3, 2);
    const ExprPtr pi_e = symcpp::pi();
    const ExprPtr I = imaginary_unit();
    const ExprPtr z_e = zoo();

    // Default settings: atoms, numbers, constants.
    check_latex(three, "3", "Integer(3)");
    check_latex(neg_three, "-3", "Integer(-3)");
    check_latex(half, "\\frac{1}{2}", "Rational(1,2)");
    check_latex(neg_three_half, "- \\frac{3}{2}", "Rational(-3,2)");
    check_latex(Float::make("0.5"), "0.5", "Float(0.5)");
    check_latex(Float::make("1.5e-10"), "1.5 \\cdot 10^{-10}",
                "Float(1.5e-10)");
    check_latex(I, "i", "I");
    check_latex(exp1(), "e", "E");
    check_latex(pi_e, "\\pi", "pi");
    check_latex(z_e, "\\tilde{\\infty}", "zoo");
    check_latex(x, "x", "Symbol(x)");
    check_latex(symbol("alpha"), "\\alpha", "greek symbol");
    check_latex(symbol("x_12_y2^3"), "x^{3}_{12 y2}",
                "super/subscript symbol");
    check_latex(symbol("alphahatdotprime"), "{\\dot{\\hat{\\alpha}}}'",
                "modifier symbol");

    // Add/Mul/Pow and function/combinatorial/power precedence.
    check_latex(add(std::vector<ExprPtr>{x, y}), "x + y", "x+y");
    check_latex(sub(x, y), "x - y", "x-y");
    check_latex(add(std::vector<ExprPtr>{
                    mul(std::vector<ExprPtr>{Integer::make(-1), x}),
                    mul(std::vector<ExprPtr>{Integer::make(-1), y})}),
                "- x - y", "-x-y");
    check_latex(mul(std::vector<ExprPtr>{three_half, x}), "\\frac{3 x}{2}",
                "(3/2)*x");
    check_latex(mul(std::vector<ExprPtr>{neg_three_half, x}),
                "- \\frac{3 x}{2}", "(-3/2)*x");
    check_latex(symcpp::pow(x, half), "\\sqrt{x}", "sqrt(x)");
    check_latex(symcpp::pow(x, neg_half), "\\frac{1}{\\sqrt{x}}",
                "1/sqrt(x)");
    check_latex(symcpp::pow(x, two_thirds), "x^{\\frac{2}{3}}", "x^(2/3)");
    check_latex(symcpp::pow(x, neg_two_thirds),
                "\\frac{1}{x^{\\frac{2}{3}}}", "x^(-2/3)");
    check_latex(symcpp::pow(x, y), "x^{y}", "x^y");
    check_latex(symcpp::pow(add(x, one_e), y), "\\left(x + 1\\right)^{y}",
                "(x+1)^y");
    check_latex(symcpp::pow(symbol("x^a"), y), "\\left(x^{a}\\right)^{y}",
                "(x^a)^y parenthesize_super");
    check_latex(exp::make(x), "e^{x}", "exp(x)");
    check_latex(symcpp::pow(exp::make(x), y), "\\left(e^{x}\\right)^{y}",
                "exp(x)^y");
    check_latex(log::make(x), "\\log{\\left(x \\right)}", "log(x)");
    check_latex(symcpp::pow(log::make(x), y), "\\log{\\left(x \\right)}^{y}",
                "log(x)^y");
    check_latex(factorial::make(x), "x!", "factorial(x)");
    check_latex(symcpp::pow(factorial::make(x), two), "x!^{2}",
                "factorial(x)^2");
    check_latex(subfactorial::make(x), "!x", "subfactorial(x)");
    check_latex(factorial2::make(x), "x!!", "factorial2(x)");
    check_latex(binomial::make(x, y), "{\\binom{x}{y}}", "binomial(x,y)");
    check_latex(RisingFactorial::make(x, y), "{x}^{\\left(y\\right)}",
                "rf(x,y)");
    check_latex(FallingFactorial::make(x, y), "{\\left(x\\right)}_{y}",
                "ff(x,y)");

    // Mul fraction forms using exact() and exp(-1/2).
    const ExprPtr exp_neg_half_x =
        mul(std::vector<ExprPtr>{exp::make(neg_half), x});
    check_latex(exp_neg_half_x, "\\frac{x}{\\sqrt{e}}",
                "x*exp(-1/2) exact fraction");
    const ExprPtr exp_neg1_x = mul(std::vector<ExprPtr>{
        exp::make(Integer::make(-1)), x});
    check_latex(exp_neg1_x, "\\frac{x}{e}", "x*exp(-1) exact fraction");
    const ExprPtr exp_neg_pi_x = mul(std::vector<ExprPtr>{
        exp::make(mul(std::vector<ExprPtr>{Integer::make(-1), pi_e})), x});
    check_latex(exp_neg_pi_x, "\\frac{x}{e^{\\pi}}",
                "x*exp(-pi) exact fraction");

    // Boolean logic and fallback ITE.
    const ExprPtr and_pq = And::make(std::vector<ExprPtr>{p, q});
    const ExprPtr or_pq = Or::make(std::vector<ExprPtr>{p, q});
    check_latex(and_pq, "p \\wedge q", "And(p,q)");
    check_latex(or_pq, "p \\vee q", "Or(p,q)");
    check_latex(Xor::make(std::vector<ExprPtr>{p, q}), "p \\veebar q",
                "Xor(p,q)");
    check_latex(Implies::make(p, q), "p \\Rightarrow q", "Implies(p,q)");
    check_latex(Equivalent::make(std::vector<ExprPtr>{p, q}),
                "p \\Leftrightarrow q", "Equivalent(p,q)");
    check_latex(Not::make(p), "\\neg p", "Not(p)");
    check_latex(Not::make(and_pq), "\\neg \\left(p \\wedge q\\right)",
                "Not(And(p,q))");
    check_latex(
        Or::make(std::vector<ExprPtr>{and_pq, z}),
        "z \\vee \\left(p \\wedge q\\right)", "Or(And(p,q),z) sorted");
    check_latex(ITE::make(p, q, r), "\\operatorname{ITE}\\left(p, q, r\\right)",
                "ITE(p,q,r)");
    check_latex(boolean_true(), "\\text{True}", "BooleanTrue");
    check_latex(boolean_false(), "\\text{False}", "BooleanFalse");

    // Mode wrappers and printer reuse.
    printing::LatexSettings s;
    check(printing::latex(ExprPtr()) == "", "latex(null) is empty");
    s.mode = "inline";
    {
        printing::LatexPrinter printer(s);
        check(printer.settings().mode == "inline", "settings() keeps mode");
        check(printer.settings().fold_short_frac == 1,
              "inline mode sets fold_short_frac True");
        check(printer.doprint(three_half) == "$3 / 2$",
              "inline auto fold_short_frac");
        check(printer.doprint(add(x, y)) == "$x + y$", "printer reuse");
    }
    s.fold_short_frac = 0;
    check_latex(three_half, s, "$\\frac{3}{2}$",
                "inline with fold_short_frac=False");
    s = printing::LatexSettings();
    s.mode = "equation";
    check_latex(add(x, y), s, "\\begin{equation}x + y\\end{equation}",
                "equation mode");
    s.mode = "equation*";
    check_latex(add(x, y), s, "\\begin{equation*}x + y\\end{equation*}",
                "equation* mode");
    s.mode = "equation";
    s.itex = true;
    check_latex(add(x, y), s, "$$x + y$$", "equation+itex");
    s.mode = "plain";
    check_latex(add(x, y), s, "x + y", "plain overrides itex");
    s.mode = "inline";
    check_latex(add(x, y), s, "$x + y$", "inline overrides itex");
    s.mode = "inline";
    s.itex = false;

    // Option settings: ln, roots, fold_frac_powers, fold_short_frac.
    s = printing::LatexSettings();
    s.ln_notation = true;
    check_latex(log::make(x), s, "\\ln{\\left(x \\right)}", "ln_notation");
    s = printing::LatexSettings();
    s.root_notation = false;
    check_latex(symcpp::pow(x, half), s, "x^{\\frac{1}{2}}",
                "root_notation=False");
    s = printing::LatexSettings();
    s.fold_frac_powers = true;
    check_latex(symcpp::pow(x, two_thirds), s, "x^{2/3}",
                "fold_frac_powers");
    s = printing::LatexSettings();
    s.fold_short_frac = 1;
    check_latex(three_half, s, "3 / 2", "fold_short_frac");

    // Multiplication symbols, including the numbers separator fallback.
    for (int i = 0; i < 4; ++i) {
        s = printing::LatexSettings();
        s.has_mul_symbol = true;
        std::string want_mul;
        std::string want_sci;
        if (i == 0) {
            s.mul_symbol = "dot";
            want_mul = "2 \\cdot x";
            want_sci = "1.5 \\cdot 10^{-10}";
        } else if (i == 1) {
            s.mul_symbol = "times";
            want_mul = "2 \\times x";
            want_sci = "1.5 \\times 10^{-10}";
        } else if (i == 2) {
            s.mul_symbol = "ldot";
            want_mul = R"(2 \,.\, x)";
            want_sci = R"(1.5 \,.\, 10^{-10})";
        } else {
            s.mul_symbol = "";
            want_mul = "2x";
            want_sci = "1.5 \\cdot 10^{-10}";
        }
        check_latex(mul(std::vector<ExprPtr>{two, x}), s, want_mul,
                    "mul_symbol product " + s.mul_symbol);
        check_latex(Float::make("1.5e-10"), s, want_sci,
                    "mul_symbol numbers " + s.mul_symbol);
        check_latex(mul(std::vector<ExprPtr>{three_half, x}), s,
                    s.mul_symbol == "times"  ? "\\frac{3 \\times x}{2}"
                    : s.mul_symbol == "ldot" ? R"(\frac{3 \,.\, x}{2})"
                    : s.mul_symbol == "dot"  ? "\\frac{3 \\cdot x}{2}"
                                             : "\\frac{3x}{2}",
                    "mul_symbol fraction " + s.mul_symbol);
    }

    // Imaginary unit and decimal separator.
    const char* imag_vals[] = {"i", "ri", "ti", "j", "rj", "tj"};
    const char* imag_tex[] = {"i", "\\mathrm{i}", "\\text{i}", "j",
                              "\\mathrm{j}", "\\text{j}"};
    for (int i = 0; i < 6; ++i) {
        s = printing::LatexSettings();
        s.imaginary_unit = imag_vals[i];
        check_latex(I, s, imag_tex[i],
                    std::string("imaginary_unit=") + imag_vals[i]);
    }
    s = printing::LatexSettings();
    s.decimal_separator = "comma";
    check_latex(Float::make("0.5"), s, "0{,}5", "decimal comma");
    check_latex(Float::make("1.5e-10"), s, "1{,}5 \\cdot 10^{-10}",
                "decimal comma scientific");

    // full_prec and min/max bounds.
    s = printing::LatexSettings();
    s.full_prec = true;
    check_latex(Float::make("0.5"), s, "0.500000000000000", "full_prec");
    s = printing::LatexSettings();
    s.has_min = true;
    s.min_fixed = 0;
    check_latex(Float::make("0.5"), s, "5.0 \\cdot 10^{-1}",
                "min_fixed=0");
    s = printing::LatexSettings();
    s.has_max = true;
    s.max_fixed = 0;
    check_latex(Float::make("0.5"), s, "0.5", "max_fixed=0");
    s = printing::LatexSettings();
    s.has_min = true;
    s.min_fixed = -20;
    s.has_max = true;
    s.max_fixed = 20;
    check_latex(Float::make("1.5e10"), s, "15000000000.0",
                "min/max bounded fixed");

    // Parenthesize_super, disable_split_super_sub and symbol_names.
    s = printing::LatexSettings();
    s.parenthesize_super = false;
    check_latex(symcpp::pow(symbol("x^a"), y), s, "{x^{a}}^{y}",
                "parenthesize_super=False");
    s = printing::LatexSettings();
    s.disable_split_super_sub = true;
    check_latex(symbol("x_12_y2^3"), s, "x\\_12\\_y2\\^3",
                "disable_split_super_sub");
    s = printing::LatexSettings();
    s.symbol_names["x"] = "X";
    check_latex(symcpp::pow(x, y), s, "X^{y}", "symbol_names x->X");
    check_latex(symbol("y"), s, "y", "symbol_names leaves y");
    s.symbol_names["x^a"] = "\\xi";
    check_latex(symcpp::pow(symbol("x^a"), y), s, "\\xi^{y}",
                "symbol_names raw replacement");

    // long_frac_ratio.
    const ExprPtr frac = mul(std::vector<ExprPtr>{
        x, add(std::vector<ExprPtr>{y, z}), Rational::make(1, 7)});
    check_latex(frac, "\\frac{x \\left(y + z\\right)}{7}",
                "long fraction default");
    s = printing::LatexSettings();
    s.has_long_frac_ratio = true;
    s.long_frac_ratio = 1;
    check_latex(frac, s, "\\frac{x}{7} \\left(y + z\\right)",
                "long_frac_ratio=1");

    // order="none" preserves canonical argument order.
    s = printing::LatexSettings();
    s.order = "none";
    check_latex(add(std::vector<ExprPtr>{a, b}), s, "a + b",
                "order=none uses args order");

    // Invalid mode validation.
    bool threw = false;
    std::string msg;
    s = printing::LatexSettings();
    s.mode = "bad";
    try {
        printing::LatexPrinter printer(s);
        (void)printer;
    } catch (const BaseCoreError& ex) {
        threw = true;
        msg = ex.what();
    }
    check(threw && msg ==
              "'mode' must be one of 'inline', 'plain', 'equation' or "
              "'equation*'",
          "invalid mode throws BaseCoreError with upstream message");

    std::cout << "latex api: " << (g_checks - g_failures) << "/" << g_checks
              << " passed\n";
    return g_failures == 0 ? 0 : 1;
}