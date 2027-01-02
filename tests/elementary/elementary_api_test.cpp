// SymC++ tests/elementary/elementary_api_test.cpp
// Direct API tests for the functions.elementary exp/log slice.
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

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

void check_str(const ExprPtr& e, const std::string& want, const std::string& label) {
    const std::string got = printing::sstr(e);
    check(got == want, label + " str: want [" + want + "] got [" + got + "]");
}

void check_repr(const ExprPtr& e, const std::string& want, const std::string& label) {
    const std::string got = printing::srepr(e);
    check(got == want, label + " srepr: want [" + want + "] got [" + got + "]");
}

}  // namespace

int main() {
    const ExprPtr x = symbol("x");
    const ExprPtr y = symbol("y");
    const ExprPtr two = Integer::make(2);
    const ExprPtr three = Integer::make(3);
    const ExprPtr neg2 = Integer::make(-2);
    const ExprPtr half = Rational::make(1, 2);
    const ExprPtr I = imaginary_unit();
    const ExprPtr E = exp1();
    const ExprPtr pi = symcpp::pi();
    const ExprPtr piI = mul(std::vector<ExprPtr>{pi, I});

    // Constants and node metadata.
    check_str(E, "E", "E");
    check_repr(E, "E", "E");
    check_str(pi, "pi", "pi");
    check_repr(pi, "pi", "pi");
    check(E->type_name() == std::string("Exp1"), "Exp1 type_name");
    check(pi->type_name() == std::string("Pi"), "Pi type_name");
    check(!E->is_Number() && !pi->is_Number(), "E/pi are not Number");
    check(expr_is_number(*E) && expr_is_number(*pi), "E/pi is_number");
    check(!expr_is_number(*x), "x is not number");
    const ExprPtr expx = exp::make(x);
    const ExprPtr logx = log::make(x);
    check_str(expx, "exp(x)", "exp(x)");
    check_repr(expx, "exp(Symbol('x'))", "exp(x)");
    check_str(logx, "log(x)", "log(x)");
    check_repr(logx, "log(Symbol('x'))", "log(x)");
    check(expx->class_key() == std::make_tuple(4, 10, std::string("exp")),
          "exp class_key");
    check(logx->class_key() == std::make_tuple(4, 11, std::string("log")),
          "log class_key");
    check(expr_is_number(*exp::make(two)), "exp(2) is_number");
    check(!expr_is_number(*expx), "exp(x) not is_number");

    // exp constructor rules.
    check_str(exp::make(zero()), "1", "exp(0)");
    check_str(exp::make(one()), "E", "exp(1)");
    check_str(exp::make(negative_one()), "exp(-1)", "exp(-1)");
    check_str(exp::make(two), "exp(2)", "exp(2)");
    check_str(exp::make(half), "exp(1/2)", "exp(1/2)");
    check(eq(exp::make(logx), x), "exp(log(x))");
    check_str(exp::make(add(std::vector<ExprPtr>{logx, y})), "x*exp(y)",
              "exp(log(x)+y)");
    check_str(exp::make(mul(std::vector<ExprPtr>{two, logx})), "x**2",
              "exp(2*log(x))");
    check_str(exp::make(add(std::vector<ExprPtr>{logx, log::make(y)})), "x*y",
              "exp(log(x)+log(y))");
    check_str(exp::make(add(std::vector<ExprPtr>{logx, log::make(y), one()})),
              "E*x*y", "exp(log(x)+log(y)+1)");
    check_str(exp::make(add(std::vector<ExprPtr>{logx, two})), "x*exp(2)",
              "exp(log(x)+2)");
    check_str(exp::make(piI), "-1", "exp(I*pi)");
    check_str(exp::make(mul(std::vector<ExprPtr>{two, piI})), "1", "exp(2*I*pi)");
    check_str(exp::make(mul(std::vector<ExprPtr>{half, piI})), "I", "exp(I*pi/2)");
    check_str(exp::make(mul(std::vector<ExprPtr>{Rational::make(3, 2), piI})),
              "-I", "exp(3*I*pi/2)");
    check_str(exp::make(mul(std::vector<ExprPtr>{Rational::make(1, 3), piI})),
              "exp(I*pi/3)", "exp(I*pi/3)");
    check_str(exp::make(mul(std::vector<ExprPtr>{Rational::make(5, 3), piI})),
              "exp(-I*pi/3)", "exp(5*I*pi/3)");
    check_str(exp::make(mul(std::vector<ExprPtr>{Rational::make(5, 2), piI})),
              "I", "exp(5*I*pi/2)");

    // log constructor rules.
    check_str(log::make(one()), "0", "log(1)");
    check_str(log::make(E), "1", "log(E)");
    check_str(log::make(two), "log(2)", "log(2)");
    check_str(log::make(exp::make(two)), "2", "log(exp(2))");
    check_str(log::make(log::make(x)), "log(log(x))", "log(log(x))");
    check_str(log::make(neg2), "log(2) + I*pi", "log(-2)");
    check_str(log::make(half), "-log(2)", "log(1/2)");
    check_str(log::make(I), "I*pi/2", "log(I)");
    check_str(log::make(mul(std::vector<ExprPtr>{negative_one(), I})),
              "-I*pi/2", "log(-I)");
    check_str(log::make(mul(std::vector<ExprPtr>{two, I})),
              "log(2) + I*pi/2", "log(2*I)");
    check_str(log::make(add(std::vector<ExprPtr>{two, mul(std::vector<ExprPtr>{two, I})})),
              "log(2*sqrt(2)) + I*pi/4", "log(2+2*I)");
    check_str(log::make(add(std::vector<ExprPtr>{neg2, mul(std::vector<ExprPtr>{two, I})})),
              "log(2*sqrt(2)) + 3*I*pi/4", "log(-2+2*I)");
    check_str(log::make(add(std::vector<ExprPtr>{one(), I})),
              "log(sqrt(2)) + I*pi/4", "log(1+I)");
    check_str(log::make(add(std::vector<ExprPtr>{half, mul(std::vector<ExprPtr>{half, I})})),
              "log(sqrt(2)/2) + I*pi/4", "log(1/2+I/2)");

    check(eq(log::make(zero()), zoo()), "log(0) returns zoo");
    check(eq(log::make(Float::make(0)), zoo()), "log(Float(0)) returns zoo");
    check(eq(log::make(zoo()), zoo()), "log(zoo) returns zoo");
    check(eq(pow(Float::make(0), Integer::make(-2)), zoo()),
          "Pow(Float(0), -2) returns zoo");
    check(eq(pow(Float::make(0), Float::make(-2)), zoo()),
          "Pow(Float(0), Float(-2)) returns zoo");
    check(eq(pow(Float::make(0), Integer::make(2)), Float::make(0)),
          "Pow(Float(0), 2) returns Float(0)");
    bool exp_zoo_threw = false;
    try {
        exp::make(zoo());
    } catch (const BaseCoreError&) {
        exp_zoo_threw = true;
    }
    check(exp_zoo_threw, "exp(zoo) raises BaseCoreError for NaN slice boundary");

    // Pow integration.
    check_str(pow(E, x), "exp(x)", "E**x");
    check_str(pow(E, two), "exp(2)", "E**2");
    check_str(pow(expx, two), "exp(2*x)", "exp(x)**2");
    check_str(pow(exp::make(two), x), "exp(2*x)", "exp(2)**x");
    check_str(pow(expx, y), "exp(x)**y", "exp(x)**y");
    check_str(pow(expx, negative_one()), "exp(-x)", "exp(x)**-1");

    // Ordering helpers used by str printer.
    check_str(add(std::vector<ExprPtr>{two, E}), "E + 2", "2+E str");
    check_str(add(std::vector<ExprPtr>{x, expx, logx}), "x + exp(x) + log(x)",
              "x+exp(x)+log(x)");
    check_str(mul(std::vector<ExprPtr>{pi, x}), "pi*x", "pi*x");
    check_str(mul(std::vector<ExprPtr>{x, expx}), "x*exp(x)", "x*exp(x)");

    // Assumptions.
    check(ask(E, "positive") == Tri_True && ask(E, "real") == Tri_True &&
              ask(E, "finite") == Tri_True && ask(E, "irrational") == Tri_True &&
              ask(E, "transcendental") == Tri_True && ask(E, "zero") == Tri_False,
          "E assumptions");
    check(ask(pi, "positive") == Tri_True && ask(pi, "rational") == Tri_False,
          "pi assumptions");
    check(ask(exp::make(two), "positive") == Tri_True &&
              ask(exp::make(two), "rational") == Tri_False &&
              ask(exp::make(two), "transcendental") == Tri_True,
          "exp(2) assumptions");
    check(ask(log::make(two), "positive") == Tri_True &&
              ask(log::make(two), "finite") == Tri_True &&
              ask(log::make(two), "rational") == Tri_False &&
              ask(log::make(two), "transcendental") == Tri_True,
          "log(2) assumptions");
    check(ask(expx, "zero") == Tri_False && ask(expx, "real") == Tri_Unknown &&
              ask(expx, "positive") == Tri_Unknown,
          "exp(x) assumptions");
    check(ask(logx, "real") == Tri_Unknown && ask(logx, "zero") == Tri_Unknown &&
              ask(logx, "positive") == Tri_Unknown,
          "log(x) assumptions");
    check(ask(exp::make(pi), "algebraic") == Tri_False &&
              ask(exp::make(pi), "transcendental") == Tri_True,
          "exp(pi) assumptions");
    check(ask(exp::make(mul(std::vector<ExprPtr>{Rational::make(1, 3), piI})),
              "algebraic") == Tri_True,
          "exp(I*pi/3) algebraic");
    check(ask(exp::make(I), "real") == Tri_False &&
              ask(exp::make(I), "finite") == Tri_True,
          "exp(I) assumptions");

    // evalf.
    check_str(evalf(E, 15), "2.71828182845905", "E.evalf(15)");
    check_str(evalf(pi, 15), "3.14159265358979", "pi.evalf(15)");
    check_str(evalf(log::make(two), 15), "0.693147180559945", "log(2).evalf(15)");
    check_str(evalf(log::make(negative_one()), 15), "3.14159265358979*I",
              "log(-1).evalf(15)");
    check_str(evalf(exp::make(two), 15), "7.38905609893065", "exp(2).evalf(15)");
    check_str(evalf(exp::make(negative_one()), 15), "0.367879441171442",
              "exp(-1).evalf(15)");
    check_str(evalf(exp::make(add(std::vector<ExprPtr>{one(), I})), 15),
              "1.46869393991589 + 2.28735528717884*I", "exp(1+I).evalf(15)");
    check_str(evalf(log::make(add(std::vector<ExprPtr>{two, mul(std::vector<ExprPtr>{three, I})})), 15),
              "1.28247467873077 + 0.982793723247329*I", "log(2+3I).evalf(15)");
    check_str(evalf(expx, 15), "exp(x)", "exp(x).evalf(15)");

    std::cout << "elementary api: " << (g_checks - g_failures) << "/" << g_checks
              << " passed\n";
    return g_failures == 0 ? 0 : 1;
}