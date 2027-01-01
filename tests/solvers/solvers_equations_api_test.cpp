// SymC++ tests/solvers/solvers_equations_api_test.cpp
// Direct API checks for the single-equation solve() slice.
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/numbers.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/solvers/solvers.hpp"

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

template <typename Exception, typename Fn>
bool throws(Fn fn) {
    try {
        fn();
    } catch (const Exception&) {
        return true;
    } catch (...) {
    }
    return false;
}

ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }

std::string SolStr(const std::string& expr,
                   const std::string& sym = "x") {
    std::vector<ExprPtr> sols = solve(P(expr), P(sym));
    std::string out;
    for (std::size_t i = 0; i < sols.size(); ++i) {
        if (i != 0) out += " @@ ";
        out += printing::sstr(sols[i]);
    }
    return out;
}

void test_linear_and_identities() {
    check(SolStr("2*x-4") == "2", "linear rational");
    check(SolStr("x/2-1") == "2", "fraction linear");
    check(SolStr("x/3+1/2") == "-3/2", "rational coefficient linear");
    check(SolStr("(x-1)*(x-2)") == "1 @@ 2", "product linear factors");
    check(SolStr("(x-1)*(x-2)*(x-3)") == "1 @@ 2 @@ 3",
          "product of three linear factors");
    check(SolStr("0*x+1") == "", "constant contradiction");
    check(SolStr("0*x") == "", "zero identity no solutions");
    check(SolStr("x-x") == "", "x-x identity no solutions");
    check(SolStr("2", "x") == "", "constant independent of symbol");
    check(SolStr("3*x") == "0", "monomial linear");
    check(SolStr("x") == "0", "bare symbol");
    check(SolStr("x+y", "x") == "-y", "linear with other symbol constant");
    check(SolStr("x-y", "x") == "y", "linear with other symbol sign");
}

void test_symbolic_linear() {
    check(SolStr("a*x+b", "x") == "-b/a", "symbolic slope and intercept");
    check(SolStr("a*x+2*a", "x") == "-2", "symbolic factor cancellation");
    check(SolStr("x/a-b", "x") == "a*b", "symbolic reciprocal coefficient");
    check(SolStr("2*a*x-4*b", "x") == "2*b/a",
          "symbolic linear with rational coefficients");
}

void test_polynomials() {
    check(SolStr("x**2-5*x+6") == "2 @@ 3", "quadratic rational roots");
    check(SolStr("x**2-5*x-2") == "5/2 - sqrt(33)/2 @@ sqrt(33)/2 + 5/2",
          "quadratic irrational roots sorted");
    check(SolStr("x**2+1") == "-I @@ I", "quadratic complex roots");
    check(SolStr("x**2-2") == "-sqrt(2) @@ sqrt(2)",
          "quadratic radical roots");
    check(SolStr("x**2+2*x+1") == "-1", "double rational root deduplicated");
    check(SolStr("x**2-4*x+5") == "2 - I @@ 2 + I", "shifted complex roots");
    check(SolStr("2*x**2+3*x-2") == "-2 @@ 1/2",
          "non-monic quadratic rational roots");
    check(SolStr("3*x**2-2*x-1") == "-1/3 @@ 1", "non-monic roots sorted");
    check(SolStr("x**2") == "0", "zero double root");
    check(SolStr("(x-1)**3") == "1", "multiplicity collapsed in solve list");
    check(SolStr("x**3-6*x**2+11*x-6") == "1 @@ 2 @@ 3",
          "cubic three rational roots");
    check(SolStr("x**3-x") == "-1 @@ 0 @@ 1", "cubic with zero root");
    check(SolStr("x**3-1") == "1 @@ -1/2 - sqrt(3)*I/2 @@ -1/2 + sqrt(3)*I/2",
          "cubic linear times quadratic");
    check(SolStr("x**3+1") == "-1 @@ 1/2 - sqrt(3)*I/2 @@ 1/2 + sqrt(3)*I/2",
          "cubic plus one");
    check(SolStr("x**4-1") == "-1 @@ 1 @@ -I @@ I", "quartic factors");
    check(SolStr("x**4-5*x**2+4") == "-2 @@ -1 @@ 1 @@ 2",
          "quartic four rational roots");
    check(SolStr("x**4-2*x**3-x**2+2*x") == "-1 @@ 0 @@ 1 @@ 2",
          "quartic with zero and rational roots");
    check(SolStr("1/2*x**2-1/2") == "-1 @@ 1", "rational polynomial");
}

void test_rational_equations() {
    check(SolStr("(x-1)/(x-2)") == "1", "rational numerator root");
    check(SolStr("1/x-2") == "1/2", "sum of fractions combines");
    check(SolStr("(x**2-1)/(x-1)") == "-1", "denominator root rejected");
    check(SolStr("1/x") == "", "unit over x no solution");
    check(SolStr("3+2/x") == "-2/3", "constant plus reciprocal");
    check(SolStr("x/(x+1)-2") == "-2", "x over linear minus constant");
    check(SolStr("(x**2-4)/(x-2)") == "-2", "cancelable factor root rejected");
    check(SolStr("x**2/(x-1)") == "0", "zero root with nonzero denominator");
    check(SolStr("(x+1)/(x-1)-2") == "3", "rational equals constant");
    check(SolStr("(x-1)/(x-1)") == "", "identity with removable hole");
    check(SolStr("(x**2+1)/(x**2-1)") == "-I @@ I", "complex numerator over real denominator");
}

void test_elementary() {
    check(SolStr("sqrt(x)-2") == "4", "sqrt equation");
    check(SolStr("sqrt(x)-3") == "9", "sqrt equation odd");
    check(SolStr("sqrt(x)+1") == "", "sqrt extraneous rejected");
    check(SolStr("sqrt(2*x+1)-3") == "4", "sqrt linear inner");
    check(SolStr("sqrt(x+1)-2") == "3", "sqrt shifted inner");
    check(SolStr("sqrt(x+1)+2") == "", "sqrt shifted extraneous rejected");
    check(SolStr("exp(x)-2") == "log(2)", "exp equation");
    check(SolStr("exp(x)-1") == "0", "exp equation zero");
    check(SolStr("2*exp(x)-4") == "log(2)", "scaled exp equation");
    check(SolStr("log(x)-1") == "E", "log equation");
    check(SolStr("log(x)") == "1", "bare log equation");
    check(SolStr("log(2*x)-1") == "E/2", "scaled log argument");
    check(SolStr("log(x+1)-1") == "E - 1", "shifted log argument");
    check(SolStr("log(3*x)") == "1/3", "log times coefficient zero");
    check(SolStr("log(x)-2") == "exp(2)", "log equals 2");
}

void test_inferred_symbol() {
    check(solve(P("2*x-4")).size() == 1 &&
              printing::sstr(solve(P("2*x-4"))[0]) == "2",
          "solve inferred linear");
    check(solve(P("x**2-5*x+6")).size() == 2,
          "solve inferred polynomial");
    check(printing::sstr(solve(P("log(2*x)-1"))[0]) == "E/2",
          "solve inferred log");
}

void test_errors() {
    check(throws< std::invalid_argument>([&] {
              (void)solve(P("2*x-4"), Integer::make(2));
          }),
          "solve non-symbol argument throws invalid_argument");
    try {
        (void)solve(P("x+y"));
        check(false, "solve inferred multiple symbols should throw");
    } catch (const SolverNotImplementedError& e) {
        check(std::string(e.what()).find("exactly one free symbol") !=
                  std::string::npos,
              "solve inferred multiple symbols message");
    }
    check(throws<SolverNotImplementedError>([&] {
              (void)solve(Integer::make(2));
          }),
          "solve inferred no symbol throws");
    try {
        (void)solve(P("x**3-2"), P("x"));
        check(false, "irreducible cubic should throw boundary");
    } catch (const SolverNotImplementedError& e) {
        check(std::string(e.what()) ==
                  "No algorithms are implemented to solve equation x**3 - 2",
              "irreducible cubic boundary message");
    }
    check(throws<SolverNotImplementedError>([&] {
              (void)solve(P("x**2-y**2"), P("x"));
          }),
          "symbolic quadratic boundary throws");
    try {
        (void)solve(P("exp(2*x)-1"), P("x"));
        check(false, "exp periodic argument should throw boundary");
    } catch (const SolverNotImplementedError& e) {
        check(std::string(e.what()).find("exp argument other than the unknown") !=
                  std::string::npos,
              "exp periodic boundary message");
    }
    check(throws<SolverNotImplementedError>([&] {
              (void)solve(P("exp(y)-1"), P("x"));
          }) == false,
          "equation independent of symbol handled by early empty return");
}

}  // namespace

int main() {
    test_linear_and_identities();
    test_symbolic_linear();
    test_polynomials();
    test_rational_equations();
    test_elementary();
    test_inferred_symbol();
    test_errors();
    std::cout << "solvers_equations_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
