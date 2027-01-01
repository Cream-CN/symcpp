// SymC++ tests/simplify/simplify_collect_const_api_test.cpp
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/radsimp.hpp"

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
    check(SS(collect_const(P("sqrt(3) + sqrt(3)*(1 + sqrt(2))"))) ==
              "sqrt(3)*(sqrt(2) + 2)",
          "doc example radical collection");
    check(SS(collect_const(P("sqrt(3)*s + sqrt(7)*s + sqrt(3) + sqrt(7)"))) ==
              "(sqrt(3) + sqrt(7))*(s + 1)",
          "doc example two radicals");
    {
        std::vector<ExprPtr> vars{P("sqrt(3)")};
        check(SS(collect_const(P("sqrt(3)*s + sqrt(3) + sqrt(7)*s + sqrt(7)"), vars)) ==
                  "sqrt(7)*s + sqrt(3)*(s + 1) + sqrt(7)",
              "explicit single radical target");
    }
    check(SS(collect_const(P("x - y - z"))) == "x - (y + z)",
          "sign-sensitive negative grouping in Add");
    check(SS(collect_const(P("-y - z"))) == "-(y + z)",
          "all-negative terms keep factored minus");
    check(SR(collect_const(P("-y - z"))) ==
              "Mul(Integer(-1), Add(Symbol('y'), Symbol('z')))",
          "unevaluated negative Mul structure");
    {
        std::vector<ExprPtr> vars{P("2")};
        check(SS(collect_const(P("2*x - 2*y - 2*z"), vars)) == "2*(x - y - z)",
              "explicit positive numeric target");
    }
    {
        std::vector<ExprPtr> vars{P("-2")};
        check(SS(collect_const(P("2*x - 2*y - 2*z"), vars)) == "2*x - 2*(y + z)",
              "explicit negative numeric target");
    }
    check(SS(collect_const(P("x + y"))) == "x + y", "nothing to collect");
    check(SS(collect_const(P("x"))) == "x", "non-Add returned unchanged");
    check(SS(collect_const(P("x*y"))) == "x*y", "non-Add product unchanged");
    check(SS(collect_const(P("x*y"), P("x"))) == "x*y", "non-Add with vars unchanged");
    {
        std::vector<ExprPtr> vars{P("x")};
        check(SS(collect_const(P("x*y + x*z + y*z + x"), vars)) ==
                  "x*(y + z + 1) + y*z",
              "explicit symbol target");
    }
    check(SS(collect_const(P("sqrt(2)*x + sqrt(2)*y + x + y"))) ==
              "x + y + sqrt(2)*(x + y)",
          "mixed numeric radical and symbolic terms");
    check(SS(collect_const(P("pi*x + pi*y + pi"))) == "pi*(x + y + 1)",
          "pi as symbolic numeric constant");
    check(SS(collect_const(P("I*x + I*y"))) == "I*(x + y)",
          "imaginary unit factor");
    check(SS(collect_const(P("exp(x)*y + exp(x)*z"))) == "y*exp(x) + z*exp(x)" ||
              SS(collect_const(P("exp(x)*y + exp(x)*z"))) == "(y + z)*exp(x)",
          "exp factor collection");
    check(SS(collect_const(P("2*x + 2*y + 3*x + 3*y"))) == "5*(x + y)",
          "auto collection happens after SymPy Add like-term folding");
    check(SS(collect_const(P("2*x + 2*y + 3*x + 3*y"),
                           std::vector<ExprPtr>(), false)) == "5*x + 5*y",
          "Numbers=false leaves already-folded numeric terms alone");
    {
        std::vector<ExprPtr> vars{P("2"), P("sqrt(2)")};
        check(SS(collect_const(P("2*x + 2*y + sqrt(2)*x + sqrt(2)*y"), vars, false)) ==
                  "2*x + 2*y + sqrt(2)*(x + y)",
              "Numbers=false drops numeric targets");
    }
    {
        ExprPtr input = P("sqrt(3)*s + sqrt(7)*s + sqrt(3) + sqrt(7)");
        std::string before = SR(input);
        std::string out = SS(collect_const(input));
        check(SR(input) == before, "input expression immutability");
        check(out == "(sqrt(3) + sqrt(7))*(s + 1)", "result after immutability check");
    }
    {
        ExprPtr input = P("x - y - z");
        std::string before = SR(input);
        check(SS(collect_const(input)) == "x - (y + z)" && SR(input) == before,
              "sign grouping does not mutate input");
    }
    check(SR(collect_const(P("2*x - 2*y - 2*z"))) ==
              "Mul(Integer(2), Add(Symbol('x'), Mul(Integer(-1), Symbol('y')), "
              "Mul(Integer(-1), Symbol('z'))))",
          "factored numeric coefficient repr");
    std::cout << "simplify_collect_const_api: "
              << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
