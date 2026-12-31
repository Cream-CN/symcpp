// SymC++ tests/simplify/simplify_radsimp_api_test.cpp
// Direct API checks for the simplify/radsimp second slice (collect_sqrt,
// split_surds, rad_rationalize).
#include <cstddef>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/radsimp.hpp"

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

bool pair_is(const SplitSurdsResult& r, const std::string& g,
             const std::string& a, const std::string& b) {
    return SS(r.g) == g && SS(r.a) == a && SS(r.b) == b;
}

bool throws_core_error(const ExprPtr& e) {
    try {
        split_surds(e);
        return false;
    } catch (const BaseCoreError&) {
        return true;
    }
}

bool rad_throws_core_error(const ExprPtr& n, const ExprPtr& d) {
    try {
        rad_rationalize(n, d);
        return false;
    } catch (const BaseCoreError&) {
        return true;
    }
}

void test_collect_sqrt() {
    check(SS(collect_sqrt(P("a*sqrt(2) + b*sqrt(2)"))) == "sqrt(2)*(a + b)",
          "collect_sqrt combines common radical");
    check(SS(collect_sqrt(P(
              "a*sqrt(2) + b*sqrt(2) + a*sqrt(3) + b*sqrt(3)"))) ==
              "sqrt(2)*(a + b) + sqrt(3)*(a + b)",
          "collect_sqrt handles multiple radicals");
    check(SS(collect_sqrt(P(
              "a*sqrt(2) + b*sqrt(2) + a*sqrt(3) + b*sqrt(5)"))) ==
              "sqrt(3)*a + sqrt(5)*b + sqrt(2)*(a + b)",
          "collect_sqrt preserves untouched terms");
    check(SS(collect_sqrt(P("sqrt(2)*x + sqrt(2)*y/2"))) ==
              "sqrt(2)*(2*x + y)/2",
          "collect_sqrt extracts content denominator");
    check(SS(collect_sqrt(P("2*sqrt(2)*x + 4*sqrt(2)*y"))) ==
              "2*sqrt(2)*(x + 2*y)",
          "collect_sqrt extracts integer content");
    check(SS(collect_sqrt(P("I*x + I*y"))) == "I*(x + y)",
          "collect_sqrt collects I");
    check(SS(collect_sqrt(P("I*sqrt(2)*x + I*sqrt(2)*y"))) ==
              "I*(sqrt(2)*x + sqrt(2)*y)",
          "collect_sqrt orders smaller I before sqrt(2)");
    check(SS(collect_sqrt(P("sqrt(2)*sqrt(3)*x + sqrt(6)*y"))) ==
              "sqrt(6)*(x + y)",
          "collect_sqrt collects canonicalized sqrt(6)");
    check(SS(collect_sqrt(P("sqrt(x)*a + sqrt(x)*b"))) ==
              "a*sqrt(x) + b*sqrt(x)",
          "collect_sqrt leaves non-numeric sqrt(x) alone");
    check(SS(collect_sqrt(P("2*x - 4*y"))) == "2*x - 4*y",
          "collect_sqrt preserves no-radical Add");

    CollectSqrtResult r = collect_sqrt_unevaluated(P("sqrt(2)*a + b"));
    check(r.nrad == 1 && r.args.size() == 2 && SS(r.args[0]) == "b" &&
              SS(r.args[1]) == "sqrt(2)*a",
          "collect_sqrt_unevaluated ordered terms");
    r = collect_sqrt_unevaluated(P("a + b"));
    check(r.nrad == 0 && r.args.size() == 1 && SS(r.args[0]) == "a + b",
          "collect_sqrt_unevaluated wraps radical-free Add");
    r = collect_sqrt_unevaluated(P("sqrt(2)*x + sqrt(2)*y/2"));
    check(r.nrad == 1 && r.args.size() == 1 &&
              SS(r.args[0]) == "sqrt(2)*(2*x + y)/2",
          "collect_sqrt_unevaluated folds content into single arg");
    r = collect_sqrt_unevaluated(P("sqrt(x)*a + sqrt(x)*b"));
    check(r.nrad == 2 && r.args.size() == 2,
          "collect_sqrt_unevaluated counts non-numeric radical terms");
}

void test_split_surds() {
    check(pair_is(split_surds(P("sqrt(2) + sqrt(3)")), "2", "1", "sqrt(3)"),
          "split_surds two terms");
    check(pair_is(split_surds(P("sqrt(3) + sqrt(5)")), "3", "1", "sqrt(5)"),
          "split_surds first gcd retained");
    check(pair_is(split_surds(P(
              "3*sqrt(3) + sqrt(5)/7 + sqrt(6) + sqrt(10) + sqrt(15)")),
              "3", "sqrt(2) + sqrt(5) + 3", "sqrt(10) + sqrt(5)/7"),
          "split_surds upstream example");
    check(pair_is(split_surds(P("sqrt(6) + sqrt(10) + sqrt(14)")), "6",
                  "sqrt(15)/3 + sqrt(21)/3 + 1", "0"),
          "split_surds second gcd pass");
    check(pair_is(split_surds(P("x + sqrt(2)")), "2", "1", "x"),
          "split_surds keeps non-Pow symbol term in b");
    check(pair_is(split_surds(P("sqrt(2) + I")), "2", "1", "I"),
          "split_surds keeps I term in b");
    check(throws_core_error(P("sqrt(2)")),
          "split_surds rejects non-Add input");
    check(throws_core_error(P("x + 1")),
          "split_surds rejects Add with no radical terms");
    check(throws_core_error(P("sqrt(2) + sqrt(x)")),
          "split_surds rejects symbolic radicand");
}

void test_rad_rationalize() {
    std::pair<ExprPtr, ExprPtr> r =
        rad_rationalize(P("sqrt(3)"), P("1 + sqrt(2)/3"));
    check(SS(r.first) == "sqrt(6)/3 - sqrt(3)" && SS(r.second) == "-7/9",
          "rad_rationalize upstream example");
    r = rad_rationalize(P("1"), P("1 + sqrt(2)"));
    check(SS(r.first) == "sqrt(2) - 1" && SS(r.second) == "1",
          "rad_rationalize two-term denominator");
    r = rad_rationalize(P("1"), P("sqrt(2) + sqrt(3) + sqrt(5)"));
    check(SS(r.first) == "6*sqrt(2) + 4*sqrt(3) - 2*sqrt(30)" &&
              SS(r.second) == "24",
          "rad_rationalize three-term denominator");
    r = rad_rationalize(P("x"), P("sqrt(2)"));
    check(SS(r.first) == "x" && SS(r.second) == "sqrt(2)",
          "rad_rationalize leaves non-Add denominator unchanged");
    r = rad_rationalize(P("x + y"), P("sqrt(2) + 1"));
    check(SS(r.first) == "sqrt(2)*x - x + sqrt(2)*y - y" &&
              SS(r.second) == "1",
          "rad_rationalize symbolic numerator");
    r = rad_rationalize(P("0"), P("1 + sqrt(2)"));
    check(SS(r.first) == "0" && SS(r.second) == "1",
          "rad_rationalize zero numerator stays zero");
    check(rad_throws_core_error(P("1"), P("sqrt(2) + sqrt(x)")),
          "rad_rationalize rejects symbolic radicand");
    check(rad_throws_core_error(P("1"), P("x + 1")),
          "rad_rationalize rejects denominator with no radical");
}

}  // namespace

int main() {
    test_collect_sqrt();
    test_split_surds();
    test_rad_rationalize();
    std::cout << (g_checks - g_failures) << "/" << g_checks
              << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
