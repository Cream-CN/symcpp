// SymC++ tests/simplify/simplify_signsimp_api_test.cpp
// Direct API checks for the simplify signsimp slice.
#include <iostream>
#include <string>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/simplify.hpp"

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

void test_atoms_and_adds() {
    check(SS(signsimp(P("x"))) == "x", "symbol atom unchanged");
    check(SS(signsimp(P("-1"))) == "-1", "negative integer unchanged");
    check(SS(signsimp(P("-I"))) == "-I", "negative imaginary unit unchanged");
    check(SS(signsimp(P("-pi"))) == "-pi", "negative pi unchanged");
    check(SS(signsimp(P("y - x"))) == "y - x",
          "standalone negative Add stays canonical default");
    check(SS(signsimp(P("-x - y"))) == "-x - y",
          "standalone all-negative Add unchanged");
    check(SS(signsimp(P("x - y"))) == "x - y",
          "standalone positive-first Add unchanged");
    check(SS(signsimp(P("-x + y"))) == "y - x",
          "canonical add ordering already normalizes -x+y");
    check(SS(signsimp(P("-a - b + c"))) == "-a - b + c",
          "mixed Add stays unchanged at top level");
}

void test_mul_signs() {
    check(SS(signsimp(P("x*(y - x)"))) == "-x*(x - y)",
          "negative Add factor of Mul flips sign");
    check(SS(signsimp(P("x*(x - y)"))) == "x*(x - y)",
          "positive Add factor of Mul stays");
    check(SS(signsimp(P("2*x*(y - x)"))) == "-2*x*(x - y)",
          "rational coefficient combines with extracted sign");
    check(SS(signsimp(P("-2*x*(y - x)"))) == "2*x*(x - y)",
          "negative coefficient cancels extracted sign");
    check(SS(signsimp(P("exp(x)*(y - x)"))) == "-(x - y)*exp(x)",
          "exp factor unaffected while Add factor flips");
    check(SS(signsimp(P("(1 - x)*(y - x)"))) == "(x - 1)*(x - y)",
          "two negative Add factors cancel signs");
    check(SS(signsimp(P("sqrt(2)*(1 - x)"))) == "-sqrt(2)*(x - 1)",
          "irrational coefficient preserves extracted sign");
    check(SS(signsimp(P("x*(1 - x)"))) == "-x*(x - 1)",
          "1-x extracted inside Mul");
    check(SS(signsimp(P("x*(1/x - 1)"))) == "x*(1/x - 1)",
          "compound Add not extractable in this case");
}

void test_pow_signs() {
    check(SS(signsimp(P("(y - x)**2"))) == "(x - y)**2",
          "even integer Pow drops extracted sign");
    check(SS(signsimp(P("(y - x)**3"))) == "-(x - y)**3",
          "odd integer Pow keeps extracted sign");
    check(SS(signsimp(P("(y - x)**(-1)"))) == "-1/(x - y)",
          "negative odd integer Pow keeps extracted sign");
    check(SS(signsimp(P("(y - x)**(-2)"))) == "(x - y)**(-2)",
          "negative even integer Pow drops extracted sign");
    check(SS(signsimp(P("(y - x)**(1/2)"))) == "sqrt(y - x)",
          "half power does not split unknown sign");
    check(SS(signsimp(P("(y - x)**z"))) == "(y - x)**z",
          "symbolic exponent does not extract sign");
    check(SS(signsimp(P("(y - x)**I"))) == "(y - x)**I",
          "imaginary exponent does not extract sign");
    check(SS(signsimp(P("(-x - y)**2"))) == "(x + y)**2",
          "all-negative Add base even power");
    check(SS(signsimp(P("(-x - y)**3"))) == "-(x + y)**3",
          "all-negative Add base odd power");
    check(SS(signsimp(P("1/(y - x)"))) == "-1/(x - y)",
          "reciprocal negative Add");
    check(SS(signsimp(P("(y - x)**2*(x - y)"))) == "(x - y)**3",
          "Pow and Mul signs combine");
    check(SS(signsimp(P("(y - x)**2/(x - y)"))) == "x - y",
          "division combines Pow/Mul signs");
}

void test_nested_functions() {
    check(SS(signsimp(P("log((1 - x)*(1 - y))"))) ==
              "log((x - 1)*(y - 1))",
          "log argument Mul signs canonicalized");
    check(SS(signsimp(P("exp(y - x)"))) == "exp(y - x)",
          "exp argument Add alone remains unchanged");
    check(SS(signsimp(P("log(y - x)"))) == "log(y - x)",
          "log argument Add alone remains unchanged");
    check(SS(signsimp(P("exp(y - x)*(y - x)"))) ==
              "-(x - y)*exp(y - x)",
          "exp Add unchanged while outer Mul factor flips");
    check(SS(signsimp(P("(x*(y - x))**2"))) == "x**2*(x - y)**2",
          "recursive Mul sign inside Pow");
    check(SS(signsimp(P("x*(y - x) + 1"))) == "1 - x*(x - y)",
          "Add containing transformed Mul rebuilds canonically");
    check(SS(signsimp(P("(y - x)**2 + 1"))) == "(x - y)**2 + 1",
          "Add containing transformed Pow rebuilds canonically");
    check(SS(signsimp(P("factorial(x*(y - x))"))) ==
              "factorial(-x*(x - y))",
          "factorial argument is traversed and rebuilt");
    check(SS(signsimp(P("factorial(y - x)"))) == "factorial(y - x)",
          "factorial with standalone Add argument unchanged");
    check(SS(signsimp(P("(y - x)/(x - y)"))) == "-1",
          "opposite Add factors cancel to -1");
    check(SS(signsimp(P("(y - x)/(y - x)"))) == "1",
          "same Add factors cancel to 1");
}

void test_purity_and_repr() {
    ExprPtr orig = P("x*(y - x)");
    std::string before = SR(orig);
    ExprPtr out = signsimp(orig);
    check(SR(orig) == before, "signsimp leaves input unchanged");
    check(!eq(orig, out), "signsimp returns a new canonical form");
    check(SR(out) ==
              "Mul(Integer(-1), Symbol('x'), "
              "Add(Symbol('x'), Mul(Integer(-1), Symbol('y'))))",
          "signsimp result srepr");
    check(SS(signsimp(P("(sqrt(2)*(y - x))**2"))) ==
              "2*(x - y)**2",
          "numeric radical factor squared with sign");
}

}  // namespace

int main() {
    test_atoms_and_adds();
    test_mul_signs();
    test_pow_signs();
    test_nested_functions();
    test_purity_and_repr();
    std::cout << "simplify_signsimp_api: "
              << (g_checks - g_failures) << "/" << g_checks
              << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
