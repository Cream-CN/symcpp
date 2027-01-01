// SymC++ tests/simplify/simplify_collect_api_test.cpp
// Direct API checks for collect(), collect_dict(), rcollect() and options.
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/core/expand.hpp"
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
std::string SR(const ExprPtr& e) { return printing::srepr(e); }

void test_collect_basic() {
    ExprPtr e = P("a*x**2 + b*x**2 + a*x - b*x + c");
    ExprPtr x = P("x");
    check(SS(collect(e, x)) == "c + x**2*(a + b) + x*(a - b)",
          "collect default groups powers of x");
    CollectOptions exact;
    exact.exact = CollectExactTrue;
    check(SS(collect(e, x, exact)) == "a*x**2 + b*x**2 + c + x*(a - b)",
          "collect exact=True keeps distinct powers separate");
    CollectOptions none;
    none.exact = CollectExactNone;
    check(SS(collect(e, x, none)) == "c + x**2*(a + b) + x*(a - b)",
          "collect exact=None matches default for simple powers");
    check(SS(collect(P("a*x*y + b*x*y + c*x"), std::vector<ExprPtr>{x, P("y")})) ==
              "x*(a*y + b*y + c)",
          "collect accepts a symbol vector");
    check(SS(collect(P("a*x*y + b*x*y + c*x"), std::vector<ExprPtr>{P("y"), x})) ==
              "c*x + y*(a*x + b*x)",
          "collect respects symbol order");
    check(SS(collect(P("a*x**7 + b*x**7"), x)) == "x**7*(a + b)",
          "collect non-exact matches arbitrary powers");
    check(SS(collect(P("a*x**7 + b*x**7"), P("x**7"))) == "x**7*(a + b)",
          "collect matches compound power pattern");
    check(SS(collect(P("a*exp(2*x) + b*exp(2*x)"), P("exp(x)"))) ==
              "(a + b)*exp(2*x)",
          "collect handles exp factors through parse_term");
    check(SS(collect(P("a*x*log(x) + b*x*log(x)"), P("x*log(x)"))) ==
              "x*(a + b)*log(x)",
          "collect matches product patterns");
    check(SS(collect(P("a*x + b*x + c"), P("-x"))) == "c + x*(a + b)",
          "collect pattern -x matches x");
    check(SS(collect(P("a*x + b*x"), x)) == "x*(a + b)",
          "collect is pure and returns canonical result");
    check(SS(rcollect(P("(x**2*y + x*y + x + y)/(x + y)"), P("y"))) ==
              "(x + y*(x**2 + x + 1))/(x + y)",
          "rcollect recursively collects in numerator");
    check(SS(rcollect(P("exp(x*y) + x*y"), P("y"))) == "x*y + exp(x*y)",
          "rcollect traverses exp and Add");
}

void test_collect_dict() {
    ExprPtr e = P("a*x**2 + b*x**2 + a*x - b*x + c");
    CollectDictionary d = collect_dict(e, P("x"));
    check(d.size() == 3, "collect_dict returns three buckets");
    std::string joined;
    for (std::size_t i = 0; i < d.size(); ++i) {
        if (!joined.empty()) joined += " | ";
        joined += SS(d[i].first) + " => " + SS(d[i].second);
    }
    check(joined == "1 => c | x => a - b | x**2 => a + b",
          "collect_dict contents and default_sort_key order");
    CollectOptions exact;
    exact.exact = CollectExactTrue;
    CollectDictionary de = collect_dict(P("a*x**2 + b*x**2 + c*x"), P("x"), exact);
    check(de.size() == 2, "collect_dict exact returns unmatched and x buckets");
    std::string joined_exact;
    for (std::size_t i = 0; i < de.size(); ++i) {
        if (!joined_exact.empty()) joined_exact += " | ";
        joined_exact += SS(de[i].first) + " => " + SS(de[i].second);
    }
    check(joined_exact == "1 => a*x**2 + b*x**2 | x => c",
          "collect_dict exact contents and default_sort_key order");
}

void test_collect_func_and_none() {
    CollectOptions opts;
    opts.func = [](const ExprPtr& v) { return mul(v, v); };
    ExprPtr e = P("a*x + b*x");
    ExprPtr r = collect(e, P("x"), opts);
    check(SS(r) == "x*(a**2 + b**2)**2",
          "collect applies func recursively to coefficient buckets");
    CollectOptions expand_opts;
    expand_opts.func = [](const ExprPtr& v) { return expand(v); };
    check(SS(collect(P("a*(x + 1) + b*(x + 1)"), P("x"), expand_opts)) ==
              "a*x + a + b*x + b",
          "collect with expand callback expands the unmatched bucket");
    CollectOptions none;
    none.exact = CollectExactNone;
    check(SS(collect(P("a*x*y + x*y + b*x + x"),
                     std::vector<ExprPtr>{P("x"), P("y")}, none)) ==
              "x*y*(a + 1) + x*(b + 1)",
          "collect exact=None discovers compound generators");
    check(SS(collect(P("x*exp(x) + 3*x + (y + 2)*exp(x)"), P("x"), none)) ==
              "x*exp(x) + 3*x + (y + 2)*exp(x)",
          "collect exact=None keeps unmatched exp terms grouped");
}

void test_purity_and_callback_count() {
    ExprPtr input = P("a*x**2 + b*x**2 + c*x");
    std::string before = SR(input);
    ExprPtr out = collect(input, P("x"));
    check(SR(input) == before, "collect leaves input unchanged");
    check(SS(out) == "c*x + x**2*(a + b)", "collect output canonical form");
    int calls = 0;
    CollectOptions opts;
    opts.func = [&calls](const ExprPtr& v) {
        ++calls;
        return v;
    };
    collect_dict(input, P("x"), opts);
    check(calls == 2, "collect_dict invokes func once per bucket");
}

}  // namespace

int main() {
    test_collect_basic();
    test_collect_dict();
    test_collect_func_and_none();
    test_purity_and_callback_count();
    std::cout << "simplify_collect_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
