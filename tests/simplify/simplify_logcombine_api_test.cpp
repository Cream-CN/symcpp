// SymC++ tests/simplify/simplify_logcombine_api_test.cpp
// Direct API checks for the simplify logcombine slice (logcombine,
// inversecombine).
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

void test_logcombine_numeric() {
    check(SS(logcombine(P("log(2) + log(3)"))) == "log(6)",
          "numeric logs multiply without force");
    check(SS(logcombine(P("log(2) + log(3) - log(5)"))) == "log(6/5)",
          "numeric logs divide without force");
    check(SS(logcombine(P("2*log(2)"))) == "log(4)",
          "real rational coefficient goes into positive numeric log");
    check(SS(logcombine(P("2*log(2) - 3*log(3)"))) == "log(4/27)",
          "numeric logs with opposite coefficients divide");
    check(SS(logcombine(P("2*log(2) + 3*log(3) + 5*log(5)"))) ==
              "log(337500)",
          "three numeric logs combine");
    check(SS(logcombine(P("(log(2) + 1)/2"))) == "log(sqrt(2)) + 1/2",
          "distributed rational coefficient combines");
    check(SS(logcombine(P("log(2)/2 + log(3)/2"))) == "log(sqrt(6))",
          "same coefficient logs merge inside sqrt");
    check(SS(logcombine(P("log(2)/2 - log(3)/2"))) == "log(sqrt(6)/3)",
          "opposite coefficients numeric logs divide");
    check(SS(logcombine(P("log(2)*log(3)"))) == "log(3**log(2))",
          "multi-log collapse orders by node count/sort key");
    check(SS(logcombine(P("log(2)*log(3)*log(5)"))) ==
              "log(5**log(3**log(2)))",
          "three multi-logs collapse iteratively");
    check(SS(logcombine(P("2*log(2)/log(3)"))) ==
              "log(2**(2/log(3)))",
          "log quotient participates as coefficient key");
}

void test_logcombine_force() {
    check(SS(logcombine(P("a*log(x) + log(y) - log(z)"))) ==
              "a*log(x) + log(y) - log(z)",
          "unknown symbol assumptions block combination by default");
    check(SS(logcombine(P("a*log(x) + log(y) - log(z)"), true)) ==
              "log(x**a*y/z)",
          "force=True combines unassumed symbols");
    check(SS(logcombine(P("log(x) + log(y)"))) == "log(x) + log(y)",
          "log(x)+log(y) unchanged without force");
    check(SS(logcombine(P("log(x) + log(y)"), true)) == "log(x*y)",
          "log(x)+log(y) combines with force");
    check(SS(logcombine(P("log(x) - log(y)"), true)) == "log(x/y)",
          "opposite unknown logs divide with force");
    check(SS(logcombine(P("2*log(x) + log(y)"), true)) == "log(x**2*y)",
          "unknown log exponent combines with force");
    check(SS(logcombine(P("x*log(2) + x*log(3)"))) == "x*log(6)",
          "same non-real coefficient combines without force");
    check(SS(logcombine(P("x*log(2) + x*log(3)"), true)) ==
              "log(6**x)",
          "same coefficient exponentiation with force");
    check(SS(logcombine(P("I*log(2) + log(3)"))) == "log(3) + I*log(2)",
          "I coefficient blocks single-log exponentiation");
    check(SS(logcombine(P("I*log(x) + I*log(y)"), true)) ==
              "I*log(x*y)",
          "complex coefficient preserves outer I");
    check(SS(logcombine(P("-log(x)"))) == "-log(x)",
          "minus one coefficient is never exponentiated");
    check(SS(logcombine(P("(-2)*log(2)"))) == "-log(4)",
          "negative numeric coefficient keeps minus outside");
    check(SS(logcombine(P("-2*log(x)"), true)) == "-log(x**2)",
          "negative symbolic log combines with force");
}

void test_logcombine_nested_and_mixed() {
    check(SS(logcombine(P("log(x) + log(2)"))) == "log(2*x)",
          "single unknown log joins numeric log when alone in other");
    check(SS(logcombine(P("log(x) + log(y) + log(2)"))) ==
              "log(2) + log(x) + log(y)",
          "two unknown logs stay separate from numeric log without force");
    check(SS(logcombine(P("log(x) + log(y) + log(2)"), true)) ==
              "log(2*x*y)",
          "two unknown logs join numeric log with force");
    check(SS(logcombine(P("exp(x) + log(2) + log(3)"))) ==
              "exp(x) + log(6)",
          "bottom-up combines inside Add containing exp");
    check(SS(logcombine(P("log(log(2) + log(3)) + log(4)"))) ==
              "log(log(1296))",
          "bottom-up combines nested log argument only");
    check(SS(logcombine(P("log(x) + log(2*x)"))) == "log(x) + log(2*x)",
          "unassumed product log does not combine");
    check(SS(logcombine(P("log(x) + log(2*x)"), true)) ==
              "log(2*x**2)",
          "unassumed product logs combine with force");
    check(SS(logcombine(P("log(2)*log(3) + log(5)"))) ==
              "log(5*3**log(2))",
          "collapsed multi-log joins numeric sum log");
    check(SS(logcombine(P("log(x)*log(2)"))) == "log(2)*log(x)",
          "unknown log times numeric log unchanged by coefficient test");
    check(SS(logcombine(P("log(x)*log(2)"), true)) ==
              "log(x**log(2))",
          "unknown log times numeric log collapses with force");
    check(SS(logcombine(P("log(2)**x"))) == "log(2)**x",
          "Pow is not an Add/Mul target");
    check(SS(logcombine(P("log(x)**2 + log(x)"))) ==
              "log(x)**2 + log(x)",
          "log powers are left alone");
}

void test_inversecombine() {
    check(SS(inversecombine(P("log(exp(x))"))) == "x",
          "log(exp(x)) -> x");
    check(SS(inversecombine(P("2*log(exp(3*x))"))) == "6*x",
          "coefficient times log(exp(3*x)) cancels inside");
    check(SS(inversecombine(P("log(exp(exp(x)))"))) == "exp(x)",
          "nested log of exp cancels one layer");
    check(SS(inversecombine(P("log(exp(x)*exp(y))"))) ==
              "log(exp(x)*exp(y))",
          "log of product of exps unchanged");
    check(SS(inversecombine(P("log(exp(x) + y)"))) == "log(y + exp(x))",
          "log of sum containing exp unchanged");
    check(SS(inversecombine(P("log(2**x)"))) == "log(2**x)",
          "log(2**x) is not an inverse pair");
    check(SS(inversecombine(P("exp(log(x)*y)"))) == "exp(y*log(x))",
          "exp of Mul with log unchanged");
    check(SS(inversecombine(P("exp(log(x) + y)"))) == "x*exp(y)",
          "eager exp/log product still canonical");
    check(SS(inversecombine(P("log(exp(x))**2"))) == "x**2",
          "inverse combination inside Pow");
    check(SS(inversecombine(P("log(exp(3*x))*y"))) == "3*x*y",
          "inverse combination inside Mul");
    check(SS(inversecombine(P("log(E)"))) == "1",
          "log(E) evaluates to one");
}

void test_purity_and_repr() {
    ExprPtr orig = P("a*log(x) + log(y) - log(z)");
    std::string before = SR(orig);
    ExprPtr out = logcombine(orig, true);
    check(SR(orig) == before, "logcombine leaves input unchanged");
    check(SS(out) == "log(x**a*y/z)", "logcombine force merged output");
    check(SR(out) ==
              "log(Mul(Symbol('y'), Pow(Symbol('x'), Symbol('a')), "
              "Pow(Symbol('z'), Integer(-1))))",
          "logcombine force srepr");
    check(!eq(orig, out), "logcombine returns a new canonical form");
    check(SS(logcombine(P("x"))) == "x", "atom input is returned as-is");
    check(SS(inversecombine(P("x"))) == "x",
          "inversecombine atom input is returned as-is");
}

}  // namespace

int main() {
    test_logcombine_numeric();
    test_logcombine_force();
    test_logcombine_nested_and_mixed();
    test_inversecombine();
    test_purity_and_repr();
    std::cout << "simplify_logcombine_api: "
              << (g_checks - g_failures) << "/" << g_checks
              << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
