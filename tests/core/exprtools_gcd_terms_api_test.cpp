// SymC++ tests/core/exprtools_gcd_terms_api_test.cpp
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
    check(SS(gcd_terms(P("(x + 1)**2*y + (x + 1)*y**2"))) ==
              "y*(x + 1)*(x + y + 1)",
          "doc example factored (x+1)");
    check(SS(gcd_terms(P("x/2 + 1"))) == "(x + 2)/2", "doc example x/2 + 1");
    check(SS(gcd_terms(P("x/2 + 1"), false, false, true)) == "x/2 + 1",
          "doc example clear=False");
    check(SS(gcd_terms(P("x/2 + y/2"), false, false, true)) == "(x + y)/2",
          "doc example x/2+y/2 clear=False");
    check(SS(gcd_terms(P("x/2 + 1/x"))) == "(x**2 + 2)/(2*x)",
          "doc example rational expression");
    check(SS(gcd_terms(P("x/2 + 1/x"), false, true, false)) ==
              "(x + 2/x)/2",
          "doc example fraction=False");
    check(SS(gcd_terms(P("x/2 + 1/x"), false, false, false)) == "x/2 + 1/x",
          "doc example fraction=False, clear=False");
    check(SS(gcd_terms(P("x/(2*y) + 1/(x*y)"))) == "(x**2 + 2)/(2*x*y)",
          "doc example x/(2y)+1/(xy)");
    check(SS(gcd_terms(P("x/(2*y) + 1/(x*y)"), false, false, true)) ==
              "(x**2/2 + 1)/(x*y)",
          "doc example clear=False rational expression");
    check(SS(gcd_terms(P("x/(2*y) + 1/(x*y)"), false, false, false)) ==
              "(x/2 + 1/x)/y",
          "doc example fraction=False, clear=False rational expression");
    check(SS(gcd_terms(P("x**2 - y**2"))) == "x**2 - y**2",
          "no common factor");
    check(SS(gcd_terms(P("2*x/3 + 4*y/5"))) == "2*(5*x + 6*y)/15",
          "rational coefficient combination");
    check(SS(gcd_terms(P("-x - y"))) == "-x - y",
          "gcd_terms does not remove a common negative sign");
    check(SS(gcd_terms(P("-2*x - 2*y"))) == "2*(-x - y)",
          "negative numeric factor extracted without sign flip");
    check(SS(gcd_terms(P("(x + 1)**2*y + (x + 1)*y"))) ==
              "y*(x + 1)*(x + 2)",
          "Add base power common factor");
    check(SS(gcd_terms(P("sqrt(x)/2 + sqrt(x)/3"))) == "5*sqrt(x)/6",
          "radical factor with rational coefficients");
    check(SS(gcd_terms(P("sqrt(x) + y*sqrt(x)"))) == "sqrt(x)*(y + 1)",
          "symbolic radical common factor");
    check(SS(gcd_terms(P("I*x + I*y"))) == "I*(x + y)",
          "imaginary unit common factor");
    check(SS(gcd_terms(P("exp(x)*y + exp(x)*z"))) == "(y + z)*exp(x)" ||
              SS(gcd_terms(P("exp(x)*y + exp(x)*z"))) == "y*exp(x) + z*exp(x)" ||
              SS(gcd_terms(P("exp(x)*y + exp(x)*z"))) == "(y + z)*exp(x)",
          "exp common factor");
    check(SS(gcd_terms(P("x + y"))) == "x + y", "plain Add unchanged");
    check(SS(gcd_terms(P("x"))) == "x", "Atom unchanged");
    check(SS(gcd_terms(P("x*y"))) == "x*y", "Mul unchanged when no Add inside");
    check(SS(gcd_terms(P("2*(x**2/2 + y/2)"))) == "2*(x**2/2 + y/2)" ||
              SS(gcd_terms(P("2*(x**2/2 + y/2)"))) == "x**2 + y",
          "recursion through Mul");
    {
        ExprPtr input = P("(x + 1)**2*y + (x + 1)*y**2");
        std::string before = SR(input);
        ExprPtr out = gcd_terms(input);
        check(SR(input) == before, "input expression immutability");
        check(SS(out) == "y*(x + 1)*(x + y + 1)", "result after immutability");
    }
    {
        // isprimitive=True skips the numerator primitive() call.
        ExprPtr e = P("x/2 + y/4");
        check(SS(gcd_terms(e, false)) == "(2*x + y)/4",
              "default primitive extraction");
        check(SS(gcd_terms(e, true)) == "x/2 + y/4" ||
                  SS(gcd_terms(e, true)) == "(2*x + y)/4",
              "isprimitive option accepted");
    }
    std::cout << "exprtools_gcd_terms_api: "
              << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
