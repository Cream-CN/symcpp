// SymC++ tests/solvers/solvers_extras_api_test.cpp
// Direct API checks for linear systems, univariate inequalities and ODEs.
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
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

ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }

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

std::string SolVal(const SolutionMap& sol, const std::string& name) {
    SolutionMap::const_iterator it = sol.find(name);
    if (it == sol.end()) return "<missing>";
    return printing::sstr(it->second);
}

void test_systems() {
    std::vector<SolutionMap> s1 = solve(
        {P("x+y-1"), P("x-y")}, {P("x"), P("y")});
    check(s1.size() == 1 && SolVal(s1[0], "x") == "1/2" &&
              SolVal(s1[0], "y") == "1/2",
          "2x2 linear system");
    std::vector<SolutionMap> s2 = solve(
        {P("2*x+3*y-7"), P("x-y+1")}, {P("x"), P("y")});
    check(s2.size() == 1 && SolVal(s2[0], "x") == "4/5" &&
              SolVal(s2[0], "y") == "9/5",
          "2x2 rational linear system");
    std::vector<SolutionMap> s3 = solve(
        {P("x+2*y-z-6"), P("2*x+y+z-3"), P("3*x-y+2*z-6")},
        {P("x"), P("y"), P("z")});
    check(s3.size() == 1 && SolVal(s3[0], "x") == "9/2" &&
              SolVal(s3[0], "y") == "-3/2" &&
              SolVal(s3[0], "z") == "-9/2",
          "3x3 linear system");
    std::vector<SolutionMap> ss = solve(
        {P("a*x+y-1"), P("x-b*y")}, {P("x"), P("y")});
    check(ss.size() == 1 &&
              SolVal(ss[0], "x") == "b/(a*b + 1)" &&
              SolVal(ss[0], "y") == "1/(a*b + 1)",
          "symbolic coefficient linear system");
    check(solve({P("x+y-1"), P("x+y-2")}, {P("x"), P("y")}).empty(),
          "inconsistent system returns empty list");
    check(throws<SolverNotImplementedError>([&] {
              (void)solve({P("x+y-1")}, {P("x"), P("y")});
          }),
          "underdetermined system boundary");
    check(throws<SolverNotImplementedError>([&] {
              (void)solve({P("x*y-1"), P("x+y")}, {P("x"), P("y")});
          }),
          "nonlinear system boundary");
    check(throws<SolverNotImplementedError>([&] {
              (void)solve({P("1/x-1"), P("x+y")}, {P("x"), P("y")});
          }),
          "rational system boundary");
    check(throws<std::invalid_argument>([&] {
              (void)solve(std::vector<ExprPtr>(), {P("x")});
          }),
          "empty equation list invalid");
    check(throws<std::invalid_argument>([&] {
              (void)solve({P("x")}, std::vector<ExprPtr>());
          }),
          "empty symbol list invalid");
    check(throws<std::invalid_argument>([&] {
              (void)solve({P("x")}, {Integer::make(1)});
          }),
          "non-symbol system variable invalid");
}

std::string Ineq(const std::string& expr, RelationalOp op,
                 const std::string& sym = "x") {
    return printing::sstr(solve_univariate_inequality(P(expr), P(sym), op));
}

void test_inequalities() {
    check(Ineq("x**2-1", RelationalOp::Less) == "Interval.open(-1, 1)",
          "quadratic strict bounded interval");
    check(Ineq("x**2-1", RelationalOp::LessEqual) == "Interval(-1, 1)",
          "quadratic non-strict bounded interval");
    check(Ineq("x**2-1", RelationalOp::Equal) == "{-1, 1}",
          "quadratic equality finite set");
    check(Ineq("x**2-3*x+2", RelationalOp::Less) == "Interval.open(1, 2)",
          "quadratic factorized interval");
    check(Ineq("1/x-1", RelationalOp::Greater) == "Interval.open(0, 1)",
          "rational inequality with pole excluded");
    check(Ineq("(x-1)/(x-2)", RelationalOp::LessEqual) ==
              "Interval.Ropen(1, 2)",
          "rational endpoint exclusion");
    check(Ineq("x/(x-1)", RelationalOp::Less) == "Interval.open(0, 1)",
          "rational sign chart");
    check(Ineq("(x-1)/(x+1)", RelationalOp::LessEqual) ==
              "Interval.Lopen(-1, 1)",
          "rational open-closed interval");
    check(Ineq("x**2", RelationalOp::LessEqual) == "{0}",
          "repeated root touches zero");
    check(Ineq("x**2", RelationalOp::Less) == "EmptySet",
          "strict square inequality empty");
    check(Ineq("x**2+1", RelationalOp::LessEqual) == "EmptySet",
          "no real roots empty");
    check(Ineq("x**2-1", RelationalOp::Greater) ==
              "Complement(UniversalSet, Interval(-1, 1))",
          "complement representation outside closed interval");
    check(Ineq("x**2-1", RelationalOp::GreaterEqual) ==
              "Complement(UniversalSet, Interval.open(-1, 1))",
          "complement representation outside open interval");
    check(Ineq("x**2-1", RelationalOp::NotEqual) ==
              "Complement(UniversalSet, {-1, 1})",
          "not-equal complement of finite set");
    check(Ineq("0", RelationalOp::LessEqual) == "UniversalSet",
          "zero less-equal all reals");
    check(Ineq("0", RelationalOp::Less) == "EmptySet",
          "zero less empty");
    check(throws<SolverNotImplementedError>([&] {
              (void)Ineq("2*x-4", RelationalOp::Less);
          }),
          "unbounded half-line boundary");
    check(throws<SolverNotImplementedError>([&] {
              (void)Ineq("x**2-2", RelationalOp::Less);
          }),
          "irrational roots inequality boundary");
    check(throws<SolverNotImplementedError>([&] {
              (void)Ineq("x**5-x+1", RelationalOp::Less);
          }),
          "unsplit polynomial inequality boundary");
    ExprPtr reduced = reduce_inequalities(
        {std::make_pair(P("x"), RelationalOp::Greater),
         std::make_pair(P("x-2"), RelationalOp::Less)},
        P("x"));
    check(printing::sstr(reduced) == "Interval.open(0, 2)",
          "reduce two half-lines to bounded interval");
    ExprPtr reduced2 = reduce_inequalities(
        {std::make_pair(P("x-1"), RelationalOp::GreaterEqual),
         std::make_pair(P("x-3"), RelationalOp::LessEqual)},
        P("x"));
    check(printing::sstr(reduced2) == "Interval(1, 3)",
          "reduce closed inequalities");
    check(printing::sstr(reduce_inequalities({}, P("x"))) == "UniversalSet",
          "reduce empty list universal");
    check(throws<std::invalid_argument>([&] {
              (void)solve_univariate_inequality(P("x"), Integer::make(1),
                                                RelationalOp::Less);
          }),
          "inequality non-symbol invalid");
    check(throws<std::invalid_argument>([&] {
              (void)reduce_inequalities({}, Integer::make(1));
          }),
          "reduce non-symbol invalid");
}

std::string Ode(const std::string& rhs, const std::string& const_name = "C1") {
    std::vector<ExprPtr> sols =
        dsolve(P(rhs), P("x"), P("y"), Symbol::make(const_name));
    std::string out;
    for (std::size_t i = 0; i < sols.size(); ++i) {
        if (i != 0) out += " @@ ";
        out += printing::sstr(sols[i]);
    }
    return out;
}

void test_ode() {
    check(Ode("2*x") == "C1 + x**2", "integrate polynomial RHS");
    check(Ode("0") == "C1", "zero RHS constant solution");
    check(Ode("x") == "C1 + x**2/2", "integrate x");
    check(Ode("x**2") == "C1 + x**3/3", "integrate x squared");
    check(Ode("3*x**2") == "C1 + x**3", "integrate scaled square");
    check(Ode("1") == "C1 + x", "integrate constant one");
    check(Ode("a") == "C1 + a*x", "integrate symbolic constant");
    check(Ode("exp(x)") == "C1 + exp(x)", "integrate exp x");
    check(Ode("exp(2*x)") == "C1 + exp(2*x)/2",
          "integrate exp with constant coefficient");
    check(Ode("y") == "C1*exp(x)", "homogeneous linear y'=y");
    check(Ode("a*y") == "C1*exp(a*x)", "homogeneous linear symbolic coefficient");
    check(Ode("x*y") == "C1*exp(x**2/2)",
          "homogeneous linear variable coefficient");
    check(Ode("x**2*y") == "C1*exp(x**3/3)",
          "homogeneous linear quadratic coefficient");
    check(Ode("y+1") == "C1*exp(x) - 1", "constant linear affine");
    check(Ode("2*y+4") == "C1*exp(2*x) - 2", "constant linear scaled");
    check(Ode("y-1") == "C1*exp(x) + 1", "constant linear sign");
    check(Ode("a*y+1") == "C1*exp(a*x) - 1/a",
          "constant linear symbolic coefficient");
    check(Ode("2*x", "C2") == "C2 + x**2", "custom integration constant");
    check(throws<SolverNotImplementedError>([&] { (void)Ode("y**2"); }),
          "nonlinear ODE boundary");
    check(throws<SolverNotImplementedError>([&] { (void)Ode("x*y+1"); }),
          "variable-coefficient forcing boundary");
    check(throws<SolverNotImplementedError>([&] { (void)Ode("1/y"); }),
          "nonlinear rational ODE boundary");
    check(throws<std::invalid_argument>([&] {
              (void)dsolve(ExprPtr(), P("x"), P("y"));
          }),
          "null RHS invalid");
    check(throws<std::invalid_argument>([&] {
              (void)dsolve(P("1"), P("x"), Integer::make(1));
          }),
          "non-symbol dependent variable invalid");
    check(throws<std::invalid_argument>([&] {
              (void)dsolve(P("y"), P("x"), P("x"));
          }),
          "same independent and dependent symbol invalid");
}

}  // namespace

int main() {
    test_systems();
    test_inequalities();
    test_ode();
    std::cout << "solvers_extras_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
