// SymC++ tests/core/exprtools_factor_terms_api_test.cpp
#include <iostream>
#include <string>

#include "symcpp/core/exprtools.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

using namespace symcpp;
namespace {
int checks = 0, failures = 0;
void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}
ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }
std::string SS(const ExprPtr& e) { return printing::sstr(e); }
std::string SR(const ExprPtr& e) { return printing::srepr(e); }
}  // namespace

int main() {
    check(SS(factor_terms(P("x + x*(2 + 4*y)**3"))) ==
              "x*(8*(2*y + 1)**3 + 1)",
          "doc example nested power factor");
    check(SS(factor_terms(P("x/2 + 1"))) == "x/2 + 1",
          "doc example clear=False keeps x/2 + 1");
    check(SS(factor_terms(P("x/2 + 1"), false, true, false, true)) ==
              "(x + 2)/2",
          "doc example clear=True gives (x + 2)/2");
    check(SS(factor_terms(P("-x - y"))) == "-(x + y)",
          "doc example sign grouping");
    check(SS(factor_terms(P("-x - y"), false, false, false, false)) ==
              "-x - y",
          "doc example sign=False leaves -x - y");
    check(SS(factor_terms(P("-2*x - 2*y"), false, false, false, false)) ==
              "-2*(x + y)",
          "doc example numeric factor with sign=False");
    check(SS(factor_terms(P("2*sqrt(2) + 4*sqrt(10)"), true)) ==
              "2*sqrt(2)*(2*sqrt(5) + 1)",
          "doc example radical=True");
    check(SS(factor_terms(P("(2 + 6*x)**2"))) == "4*(3*x + 1)**2",
          "doc example power base content");
    check(SS(factor_terms(P("(5*(x*(1 + y)) + 2*x*(3 + 3*y))"))) ==
              "11*x*(y + 1)",
          "doc example recursive structural factoring");
    check(SS(factor_terms(P("(2 + 2*x)*(3 + 3*x)"))) == "6*(x + 1)**2",
          "doc example factor combination");
    check(SS(factor_terms(P("(2*x + 2)*(3*x + 3)"))) == "6*(x + 1)**2",
          "doc example expanded product factoring");
    check(SS(factor_terms(P("x*(2*x + 2) + 2"))) ==
              "2*(x*(x + 1) + 1)",
          "doc example recursive Add structure");
    check(SS(factor_terms(P("3**(2 + 2*x)"))) == "3**(2*(x + 1))",
          "rational base power content keeps exponent factored");
    check(SS(factor_terms(P("4**((1 + y)/2)"))) == "4**((y + 1)/2)",
          "rational-base half exponent grouping");
    check(SS(factor_terms(P("3**((5 + y)/2)"))) == "3**((y + 5)/2)",
          "rational-base odd exponent grouping");
    check(SS(factor_terms(P("(2 + 2*x)**2"))) == "4*(x + 1)**2",
          "doc example square content");
    check(SS(factor_terms(P("x/2 + 1/x"))) == "x/2 + 1/x",
          "default fraction=False keeps separate fractions");
    check(SS(factor_terms(P("x/2 + 1/x"), false, false, true, true)) ==
              "(x**2/2 + 1)/x",
          "fraction=True puts over common denominator");
    check(SS(factor_terms(P("x/2 + 1/x"), false, true, true, true)) ==
              "(x**2 + 2)/(2*x)",
          "fraction=True and clear=True also clears content");
    check(SS(factor_terms(P("(x + 1)**2*y + (x + 1)*y**2"))) ==
              "y*(x + 1)*(x + y + 1)",
          "shared Add base factoring");
    check(SS(factor_terms(P("2*x + 2*y"))) == "2*(x + y)",
          "simple numeric factor");
    check(SS(factor_terms(P("sqrt(2)*x + sqrt(8)*y"))) ==
              "sqrt(2)*(x + 2*y)",
          "radical common factor without radical option");
    check(SS(factor_terms(P("sqrt(x)/2 + sqrt(x)/3"))) == "5*sqrt(x)/6",
          "radical rational coefficient combination");
    check(SS(factor_terms(P("1.5*x + 3.0*y"))) == "1.5*x + 3.0*y",
          "Float terms left unchanged");
    check(SS(factor_terms(P("x + y"))) == "x + y", "plain Add unchanged");
    check(SS(factor_terms(P("x"))) == "x", "Atom unchanged");
    check(SS(factor_terms(P("sqrt(4 + 4*sqrt(2))"))) == "2*sqrt(sqrt(2) + 1)",
          "nested radical content extraction");
    {
        ExprPtr input = P("x + x*(2 + 4*y)**3");
        std::string before = SR(input);
        ExprPtr out = factor_terms(input);
        check(SR(input) == before, "input expression immutability");
        check(SS(out) == "x*(8*(2*y + 1)**3 + 1)",
              "result after immutability check");
    }
    std::cout << "exprtools_factor_terms_api: "
              << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
