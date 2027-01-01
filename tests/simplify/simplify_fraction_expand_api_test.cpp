// SymC++ tests/simplify/simplify_fraction_expand_api_test.cpp
// Direct API checks for fraction_expand, numer_expand, denom_expand and the
// expand_fraction/expand_numer/expand_denom aliases.
#include <iostream>
#include <string>

#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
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

void test_fraction_expand() {
    check(SS(fraction_expand(P("(x + 1)**2/y"))) ==
              "(x**2 + 2*x + 1)/y",
          "fraction_expand expands numerator");
    check(SS(fraction_expand(P("exp(-x)/(x + 1)"))) ==
              "1/(x*exp(x) + exp(x))",
          "fraction_expand splits exp(-x) then expands denominator");
    ExpandOptions exact;
    exact.exact = true;
    check(SS(fraction_expand(P("exp(-x)/(x + 1)"), exact)) ==
              "exp(-x)/(x + 1)",
          "fraction_expand exact keeps symbolic negative exp in numerator");
    check(SS(fraction_expand(P("(1/x + 1/y)/(x + y)"))) ==
              "(1/y + 1/x)/(x + y)",
          "fraction_expand keeps nested symbolic fractions when terms do not cancel");
    check(SS(expand_fraction(P("(x + 1)**2/y"))) ==
              "(x**2 + 2*x + 1)/y",
          "expand_fraction alias matches fraction_expand");
}

void test_numer_expand() {
    check(SS(numer_expand(P("(x + 1)**2/y"))) ==
              "(x**2 + 2*x + 1)/y",
          "numer_expand expands numerator only");
    check(SS(numer_expand(P("(x + 1)/(y + 1)"))) ==
              "(x + 1)/(y + 1)",
          "numer_expand keeps symbolic denominator");
    check(SS(numer_expand(P("exp(-x)"))) == "exp(-x)",
          "numer_expand default keeps exp(-x)");
    ExpandOptions exact;
    exact.exact = true;
    check(SS(numer_expand(P("exp(-x)/(x + 1)"), exact)) ==
              "exp(-x)/(x + 1)",
          "numer_expand exact keeps denominator and numerator");
    check(SS(numer_expand(P("(1/x + 1/y)/(x + y)"))) ==
              "(1/y + 1/x)/(x + y)",
          "numer_expand keeps nested symbolic fractions when terms do not cancel");
    check(SS(expand_numer(P("(x + 1)**2/y"))) ==
              "(x**2 + 2*x + 1)/y",
          "expand_numer alias matches numer_expand");
}

void test_denom_expand() {
    check(SS(denom_expand(P("(x + 1)**(-2)/(y + 1)"))) ==
              "1/((x + 1)**2*(y + 1))",
          "denom_expand collects negative powers into denominator");
    check(SS(denom_expand(P("1/(x + 1) + 1/(y + 1)"))) ==
              "1/(y + 1) + 1/(x + 1)",
          "denom_expand leaves sum of simple fractions");
    check(SS(denom_expand(P("exp(-x)/(x + 1)"))) ==
              "exp(-x)/(x + 1)",
          "denom_expand keeps symbolic negative exp in numerator");
    ExpandOptions exact;
    exact.exact = true;
    check(SS(denom_expand(P("exp(-x)/(x + 1)"), exact)) ==
              "exp(-x)/(x + 1)",
          "denom_expand exact keeps symbolic negative exp in numerator");
    check(SS(expand_denom(P("(x + 1)/(x*(y + 1))"))) ==
              "(x + 1)/(x*(y + 1))",
          "expand_denom alias preserves factored symbolic denominator");
}

void test_hints_and_purity() {
    ExpandOptions opts;
    opts.deep = false;
    check(SS(fraction_expand(P("((x + 1)/(y + 1))**2"), opts)) ==
              "(x**2 + 2*x + 1)/(y**2 + 2*y + 1)",
          "deep=false hints are forwarded to expand");
    ExprPtr orig = P("(x + 1)**2/y");
    std::string before = SR(orig);
    ExprPtr out = fraction_expand(orig);
    check(SR(orig) == before, "fraction_expand leaves input unchanged");
    check(!eq(orig, out), "fraction_expand returns a new canonical form");
    check(SR(out) ==
              "Mul(Pow(Symbol('y'), Integer(-1)), "
              "Add(Integer(1), Pow(Symbol('x'), Integer(2)), "
              "Mul(Integer(2), Symbol('x'))))",
          "fraction_expand result srepr");
    check(eq(expand_numer(P("(x + 1)/y")),
             numer_expand(P("(x + 1)/y"))),
          "expand_numer alias returns equal expression");
    check(eq(expand_fraction(P("(x + 1)/y")),
             fraction_expand(P("(x + 1)/y"))),
          "expand_fraction alias returns equal expression");
    check(eq(expand_denom(P("(x + 1)/y")),
             denom_expand(P("(x + 1)/y"))),
          "expand_denom alias returns equal expression");
}

}  // namespace

int main() {
    test_fraction_expand();
    test_numer_expand();
    test_denom_expand();
    test_hints_and_purity();
    std::cout << "simplify_fraction_expand_api: "
              << (g_checks - g_failures) << "/" << g_checks
              << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
