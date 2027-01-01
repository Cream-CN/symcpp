// SymC++ tests/simplify/simplify_clear_coefficients_api_test.cpp
#include <iostream>
#include <string>
#include <utility>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/simplify.hpp"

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
    {
        auto r = clear_coefficients(P("4*y*(6*x + 3) - 2"));
        check(SS(r.first) == "y*(2*x + 1)" && SS(r.second) == "1/6",
              "doc example 4*y*(6*x+3)-2");
    }
    {
        auto r = clear_coefficients(P("2*x + 4"));
        check(SS(r.first) == "x" && SS(r.second) == "-2",
              "linear clear");
    }
    {
        auto r = clear_coefficients(P("x/2 + y"));
        check(SS(r.first) == "x + 2*y" && SS(r.second) == "0",
              "rational coefficients cleared");
    }
    {
        auto r = clear_coefficients(P("(2*x + 2)**2 - 3"));
        check(SS(r.first) == "(x + 1)**2" && SS(r.second) == "3/4",
              "integer power base content");
    }
    {
        auto r = clear_coefficients(P("3/2"));
        check(SS(r.first) == "0" && SS(r.second) == "-3/2",
              "rational input special case");
    }
    {
        auto r = clear_coefficients(P("0"));
        check(SS(r.first) == "0" && SS(r.second) == "0",
              "zero input");
    }
    {
        auto r = clear_coefficients(P("-x/2 - y"));
        check(SS(r.first) == "x + 2*y" && SS(r.second) == "0",
              "negative Add sign normalization");
    }
    {
        auto r = clear_coefficients(P("-2*x + 4"));
        check(SS(r.first) == "x" && SS(r.second) == "2",
              "negative leading coefficient");
    }
    {
        auto r = clear_coefficients(P("2*y*(1 - x)"), P("a"));
        check(SS(r.first) == "y*(x - 1)" &&
                  SS(r.second) == "-a/2",
              "rhs tracked and nested Add sign normalization");
    }
    {
        auto r = clear_coefficients(P("4**((1 + y)/2) - 1"), P("a"));
        check(SR(r.first) ==
                  "Pow(Integer(4), Mul(Rational(1, 2), Symbol('y')))" &&
                  SS(r.second) == "a/2 + 1/2",
              "rational-base exponent content");
    }
    {
        auto r = clear_coefficients(P("3**((5 + y)/2) - 1"), P("a"));
        check(SR(r.first) ==
                  "Pow(Integer(3), Mul(Rational(1, 2), "
                  "Add(Integer(1), Symbol('y'))))" &&
                  SS(r.second) == "a/9 + 1/9",
              "unevaluated rational exponent shape");
    }
    {
        ExprPtr input = P("2*sqrt(2) + 4*sqrt(10)");
        std::string before = SR(input);
        auto r = clear_coefficients(input);
        check(SR(input) == before, "input left unchanged");
        check(SS(r.first) == "2*sqrt(10) + sqrt(2)" && SS(r.second) == "0",
              "symbol-free constant content");
    }
    std::cout << "simplify_clear_coefficients_api: "
              << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
