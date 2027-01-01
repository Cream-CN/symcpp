// SymC++ tests/simplify/simplify_main_api_test.cpp
// Direct API checks for simplify() main pipeline, count_ops(), and radsimp().
#include <iostream>
#include <string>

#include "symcpp/core/mul.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/radsimp.hpp"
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

void test_count_ops() {
    check(count_ops(P("x")) == 0, "count_ops atom");
    check(count_ops(P("2")) == 0, "count_ops integer");
    check(count_ops(P("1/2")) == 1, "count_ops rational DIV");
    check(count_ops(P("x+y")) == 1, "count_ops Add");
    check(count_ops(P("2*x")) == 1, "count_ops Mul");
    check(count_ops(P("2*x+3*y")) == 3, "count_ops mixed Add/Mul");
    check(count_ops(P("x**2")) == 1, "count_ops Pow");
    check(count_ops(P("1/x")) == 1, "count_ops reciprocal");
    check(count_ops(P("exp(x)")) == 1, "count_ops exp");
    check(count_ops(P("log(2)")) == 1, "count_ops log");
    check(count_ops(P("exp(x)+log(2)")) == 3, "count_ops nested");
}

void test_simplify_basic() {
    ExprPtr orig = P("(x**2-1)/(x-1)");
    std::string before = SR(orig);
    check(SS(simplify(orig)) == "x + 1", "simplify rational cancel");
    check(SR(orig) == before, "simplify leaves input unchanged");
    check(SS(simplify(P("(x+y)**2-(x-y)**2"))) == "4*x*y",
          "simplify expand difference of squares");
    check(SS(simplify(P("1/x+1/y"))) == "(x + y)/(x*y)",
          "simplify common denominator");
    check(SS(simplify(P("1/(sqrt(2)+1)"))) == "sqrt(2) - 1",
          "simplify radical denominator");
    check(SS(simplify(P("exp(x)*exp(y)"))) == "exp(x + y)",
          "simplify exp product");
    check(SS(simplify(P("log(2)+log(3)"))) == "log(6)",
          "simplify log combine");
    check(SS(simplify(P("factorial(n)/factorial(n-1)"))) == "n",
          "simplify factorial ratio");
    check(SS(simplify(P("binomial(n+1,k+1)/binomial(n,k)"))) ==
              "(n + 1)/(k + 1)",
          "simplify binomial ratio");
    check(SS(simplify(P("x"))) == "x", "simplify atom");
    check(SS(simplify(P("x-y"))) == "x - y", "simplify sign form");
}

void test_simplify_options() {
    SimplifyOptions inv;
    inv.inverse = true;
    check(SS(simplify(P("log(exp(x))"))) == "log(exp(x))",
          "default inverse does not cancel");
    check(SS(simplify(P("log(exp(2*x))"), inv)) == "2*x",
          "inverse option cancels log(exp)");

    SimplifyOptions rat_true;
    rat_true.rational = SimplifyRationalTrue;
    check(SS(simplify(P("1.5*x+3.0*y"), rat_true)) == "3*x/2 + 3*y",
          "rational=True converts Floats to Rationals");
    check(SS(simplify(P("0.333333333333333*x"), rat_true)) == "x/3",
          "rational=True approximates repeating decimal");

    SimplifyOptions rat_none;
    rat_none.rational = SimplifyRationalNone;
    check(SS(simplify(P("0.25*x**2+0.5*x"), rat_none)) ==
              "0.25*x*(x + 2.0)",
          "rational=None restores Floats");

    SimplifyOptions ratio1;
    ratio1.ratio = 1.0;
    check(SS(simplify(P("1/(sqrt(2)+1)"), ratio1)) == "sqrt(2) - 1",
          "ratio option still simplifies shorter result");

    ExprPtr original = P("x*(y+z)+x*y");
    SimplifyOptions custom;
    custom.measure = [original](const ExprPtr& e) -> double {
        return eq(e, original) ? 1.0 : 100.0;
    };
    check(eq(simplify(original, custom), original),
          "custom measure ratio guard returns original");
    check(SS(simplify(original)) == "x*(2*y + z)",
          "default simplify without custom measure");

    SimplifyOptions no_doit;
    no_doit.doit = false;
    check(SS(simplify(P("x+x"), no_doit)) == "2*x",
          "doit=False accepted for core nodes");

    ExprPtr s = simplify(P("(x**2-1)/(x-1)"));
    check(eq(simplify(s), s), "simplify idempotent on basic result");
}

void test_radsimp() {
    ExprPtr orig = P("1/(2+sqrt(2))");
    std::string before = SR(orig);
    ExprPtr r = radsimp(orig);
    check(SS(r) == "(2 - sqrt(2))/2", "radsimp numeric denominator");
    check(SR(r) ==
              "Mul(Rational(1, 2), Add(Integer(2), Mul(Integer(-1), "
              "Pow(Integer(2), Rational(1, 2)))))",
          "radsimp raw Mul repr");
    check(SR(orig) == before, "radsimp leaves input unchanged");
    check(SS(radsimp(P("1/(a+b*sqrt(c))"), false)) ==
              "1/(a + b*sqrt(c))",
          "radsimp symbolic=False leaves symbolic denominator");
    check(SS(radsimp(P("1/(1+sqrt(2)+sqrt(3)+sqrt(5))"), true, 2)) ==
              "1/(sqrt(2) + sqrt(3) + sqrt(5) + 1)",
          "radsimp max_terms guard");
    check(SS(radsimp(P("sqrt(2)"))) == "sqrt(2)",
          "radsimp atom-like input");
    check(SS(radsimp(P("x+y"))) == "x + y",
          "radsimp non-radical Add unchanged");
}

}  // namespace

int main() {
    test_count_ops();
    test_simplify_basic();
    test_simplify_options();
    test_radsimp();
    std::cout << "simplify_main_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
