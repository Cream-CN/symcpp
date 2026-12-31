// SymC++ tests/simplify/simplify_api_test.cpp
// Direct API checks for the simplify first slice (powsimp, powdenest,
// fraction, numer, denom).
#include <iostream>
#include <string>
#include <utility>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/powsimp.hpp"
#include "symcpp/simplify/radsimp.hpp"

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

ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }

std::string SS(const ExprPtr& e) { return printing::sstr(e); }
std::string SR(const ExprPtr& e) { return printing::srepr(e); }

void test_powsimp_defaults_and_exp() {
    PowsimpOptions defaults;
    check(defaults.combine == PowsimpCombine::All && !defaults.deep &&
              !defaults.force,
          "PowsimpOptions defaults match upstream signature");
    check(SS(powsimp(P("x**y*x**z"))) == "x**(y + z)", "powsimp combines exponents");
    check(SS(powsimp(P("x**y*x**z"), "exp")) == "x**(y + z)",
          "string combine=exp overload");
    check(SS(powsimp(P("exp(x)*exp(y)"))) == "exp(x + y)",
          "powsimp combines exp product");
    check(SS(powsimp(P("x**y*x**z"), "base")) == "x**y*x**z",
          "combine=base leaves different exponents alone");
    PowsimpOptions base_force;
    base_force.combine = PowsimpCombine::Base;
    base_force.force = true;
    check(SS(powsimp(P("x**a*y**a"), base_force)) == "(x*y)**a",
          "combine=base force combines same exponent bases");
    check(SS(powsimp(P("sqrt(x)*sqrt(y)"), "all", false, true)) == "sqrt(x*y)",
          "combine=all force merges radicals");
    check(SS(powsimp(P("x**a*y**a"), base_force)) == "(x*y)**a",
          "base force with fraction-free symbols");
    check(SS(powsimp(P("x**2*y*sqrt(x*sqrt(y))"))) ==
              "(x*sqrt(y))**(5/2)",
          "rational-power Mul base reassembly");
    check(SS(powsimp(P("4**x*2**y"))) == "2**(2*x + y)",
          "integer-base denesting participates in exponent combining");
    check(SS(powsimp(P("8**a"), "exp")) == "2**(3*a)",
          "combine=exp denests perfect-power integer base");
    check(SS(powsimp(P("log(exp(x)*exp(y))"))) == "log(exp(x)*exp(y))",
          "deep=False leaves log argument alone");
    PowsimpOptions deep;
    deep.deep = true;
    check(SS(powsimp(P("log(exp(x)*exp(y))"), deep)) == "log(exp(x + y))",
          "deep=True recurses into log argument (non-expanded outer log)");
}

void test_powdenest() {
    check(SS(powdenest(P("(x**2)**y"))) == "(x**2)**y",
          "powdenest keeps nested powers without assumptions");
    check(SS(powdenest(P("(x**2)**y"), true)) == "x**(2*y)",
          "powdenest force flattens nested powers");
    check(SS(powdenest(P("sqrt(x**2*y**2)"))) == "sqrt(x**2*y**2)",
          "powdenest keeps radical product without assumptions");
    check(SS(powdenest(P("sqrt(x**2*y**2)"), true)) == "x*y",
          "powdenest force distributes positive radical");
    check(SS(powdenest(P("exp(3*x*log(2))"))) == "2**(3*x)",
          "powdenest exp-log denesting");
    check(SS(powdenest(P("exp(3*y*log(x))"))) == "x**(3*y)",
          "powdenest exp-log denesting with symbolic arg");
    check(SS(powdenest(P("x**(-y)"), true)) == "x**(-y)",
          "powdenest force round-trips negative symbolic exponent");
    check(SS(powdenest(P("(x*y)**(-a)"), true)) == "(1/(x*y))**a",
          "powdenest force negative outer exponent");
    check(SS(powdenest(P("x**2*y*sqrt(x*sqrt(y))"), true)) ==
              "x**(5/2)*y**(5/4)",
          "powdenest force combines nested radicals");
    check(SS(powdenest(P("8**a"))) == "2**(3*a)",
          "powdenest denests perfect-power integer base");
    check(SR(powdenest(P("(x**2)**y"), true)) ==
              "Pow(Symbol('x'), Mul(Integer(2), Symbol('y')))",
          "powdenest force srepr");
}

void test_fraction() {
    std::pair<ExprPtr, ExprPtr> r = fraction(P("x/y"));
    check(SS(r.first) == "x" && SS(r.second) == "y", "fraction x/y");
    check(SS(fraction(P("x")).second) == "1", "fraction integer second is 1");
    r = fraction(P("1/y**2"));
    check(SS(r.first) == "1" && SS(r.second) == "y**2",
          "fraction reciprocal power");
    r = fraction(P("x*y/2"));
    check(SS(r.first) == "x*y" && SS(r.second) == "2",
          "fraction rational coefficient");
    r = fraction(P("-3/4"));
    check(SS(r.first) == "-3" && SS(r.second) == "4",
          "fraction negative rational");
    r = fraction(P("2*x**(-y)"));
    check(SS(r.first) == "2" && SS(r.second) == "x**y",
          "fraction extracts negative symbolic exponent");
    r = fraction(P("exp(-x)"));
    check(SS(r.first) == "1" && SS(r.second) == "exp(x)",
          "fraction splits exp(-x)");
    r = fraction(P("exp(-x)"), true);
    check(SS(r.first) == "exp(-x)" && SS(r.second) == "1",
          "fraction exact keeps symbolic exp(-x) numerator");
    r = fraction(P("x**(-2*y)"));
    check(SS(r.first) == "1" && SS(r.second) == "x**(2*y)",
          "fraction extracts negative Mul exponent");
    r = fraction(P("x**(-3/2)"), true);
    check(SS(r.first) == "1" && SS(r.second) == "x**(3/2)",
          "fraction exact splits negative numeric Rational exponent");
    ExprPtr e = P("1/x + 1/y");
    r = fraction(e);
    check(eq(r.first, e) && SS(r.second) == "1",
          "fraction does not rewrite Add");
    check(SS(numer(P("x*y/2"))) == "x*y", "numer wrapper");
    check(SS(denom(P("x*y/2"))) == "2", "denom wrapper");
    check(SS(numer(P("exp(-x)"), true)) == "exp(-x)",
          "numer exact wrapper");
    check(SS(denom(P("exp(-x)"), true)) == "1", "denom exact wrapper");
}

void test_error_and_purity() {
    bool threw = false;
    try {
        powsimp(P("x"), "invalid");
    } catch (const BaseCoreError&) {
        threw = true;
    }
    check(threw, "invalid combine spelling throws BaseCoreError");
    ExprPtr orig = P("x**y*x**z");
    std::string before = SR(orig);
    ExprPtr out = powsimp(orig);
    check(SR(orig) == before, "powsimp leaves input unchanged");
    check(!eq(orig, out), "powsimp returns a new canonical form");
}

}  // namespace

int main() {
    test_powsimp_defaults_and_exp();
    test_powdenest();
    test_fraction();
    test_error_and_purity();
    std::cout << "simplify_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
