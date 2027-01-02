// SymC++ tests/codegen/codegen_api_test.cpp
#include <iostream>
#include <string>
#include "symcpp/codegen/codegen.hpp"
#include "symcpp/parsing/sympify.hpp"
using namespace symcpp;
namespace {
int checks = 0, fails = 0;
void check(bool c, const std::string& w) { ++checks; if (!c) { ++fails; std::cerr << "FAIL: " << w << "\n"; } }
ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }
bool throws_cg(const std::string& s) { try { codegen::ccode(P(s)); } catch (const codegen::CodegenError&) { return true; } catch (...) {} return false; }
void run() {
    check(codegen::ccode(P("2*x+3")) == "2*x + 3", "ccode add");
    check(codegen::pycode(P("2*x+3")) == "2*x + 3", "pycode add");
    check(codegen::ccode(P("x**2+2*x+1")) == "pow(x, 2) + 2*x + 1", "ccode polynomial pow");
    check(codegen::pycode(P("x**2+2*x+1")) == "x**2 + 2*x + 1", "pycode polynomial pow");
    check(codegen::ccode(P("x/2+3/4")) == "(1.0/2.0)*x + 3.0/4.0", "ccode rationals");
    check(codegen::pycode(P("x/2+3/4")) == "(1/2)*x + 3/4", "pycode rationals");
    check(codegen::ccode(P("(x+1)**2")) == "pow(x + 1, 2)", "ccode pow add base");
    check(codegen::pycode(P("(x+1)**2")) == "(x + 1)**2", "pycode pow add base");
    check(codegen::ccode(P("sqrt(x)")) == "sqrt(x)", "ccode sqrt");
    check(codegen::pycode(P("sqrt(x)")) == "math.sqrt(x)", "pycode sqrt");
    check(codegen::ccode(P("exp(x)")) == "exp(x)", "ccode exp");
    check(codegen::pycode(P("exp(x)")) == "math.exp(x)", "pycode exp");
    check(codegen::ccode(P("log(x)")) == "log(x)", "ccode log");
    check(codegen::pycode(P("log(x)")) == "math.log(x)", "pycode log");
    check(codegen::ccode(P("1/x")) == "1.0/x", "ccode reciprocal");
    check(codegen::pycode(P("1/x")) == "1/x", "pycode reciprocal");
    check(codegen::ccode(P("x/(y+1)")) == "x/(y + 1)", "ccode rational function");
    check(codegen::pycode(P("x/(y+1)")) == "x/(y + 1)", "pycode rational function");
    check(codegen::ccode(P("pi")) == "M_PI" && codegen::pycode(P("pi")) == "math.pi", "pi constants");
    check(codegen::ccode(P("E")) == "M_E" && codegen::pycode(P("E")) == "math.e", "E constants");
    check(codegen::ccode(P("I*x")) == "I*x" && codegen::pycode(P("I*x")) == "1j*x", "imaginary unit");
    check(codegen::ccode(P("x**y")) == "pow(x, y)" && codegen::pycode(P("x**y")) == "x**y", "symbolic exponent");
    check(codegen::ccode(P("-x**2/3")) == "-(1.0/3.0)*pow(x, 2)", "negative leading rational");
    check(codegen::pycode(P("-x**2/3")) == "-(1/3)*x**2", "py negative leading rational");
    check(codegen::ccode(P("(x+1)*(x-1)")) == "(x - 1)*(x + 1)", "factor ordering");
    check(codegen::ccode(P("x**2*y")) == "pow(x, 2)*y", "factor ordering power/symbol");
    check(codegen::pycode(P("(1/2)**x")) == "(1/2)**x", "py rational pow base parens");
    check(codegen::pycode(P("(-2)**x")) == "(-2)**x", "py negative pow base parens");
    check(codegen::pycode(P("(x**2)**y")) == "(x**2)**y", "py nested pow parens");
    check(codegen::pycode(P("x**(-1/2)")) == "1/math.sqrt(x)", "py negative half power");
    check(codegen::pycode(P("(x+1)**(-1/2)")) == "1/math.sqrt(x + 1)", "py negative half power add base");
    check(codegen::pycode(P("x**(y+1)")) == "x**(y + 1)", "py add exponent parens");
    check(codegen::pycode(P("(x+1)**(y+1)")) == "(x + 1)**(y + 1)", "py add base and exponent");
    check(codegen::ccode(P("1/(x*y)")) == "1/(x*y)", "ccode product denominator no 1.0");
    check(codegen::pycode(P("1/(x*y)")) == "1/(x*y)", "pycode product denominator");
    check(codegen::ccode(P("(x*y)**(-1)")) == "1/(x*y)", "ccode inverse product");
    check(codegen::ccode(P("x**(1/3)")) == "cbrt(x)" && codegen::pycode(P("x**(1/3)")) == "x**(1/3)", "cube root special case");
    check(codegen::ccode(P("(x+y)**(1/3)")) == "cbrt(x + y)" && codegen::pycode(P("(x+y)**(1/3)")) == "(x + y)**(1/3)", "cube root add base");
    check(throws_cg("x!"), "factorial boundary");
    check(throws_cg("x & y"), "boolean boundary");
    try { codegen::pycode(nullptr); check(false, "null expr"); } catch (const codegen::CodegenError&) { check(true, "null expr"); }
}
}
int main() { run(); std::cout << "codegen_api: " << (checks - fails) << "/" << checks << " checks passed\n"; return fails ? 1 : 0; }
