// SymC++ tests/series/series_api_test.cpp
#include <iostream>
#include <stdexcept>
#include <string>
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/series/series.hpp"
using namespace symcpp;
namespace {
int g_checks = 0, g_failures = 0;
void check(bool c, const std::string& w) { ++g_checks; if (!c) { ++g_failures; std::cerr << "FAIL: " << w << "\n"; } }
ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }
ExprPtr X() { return Symbol::make("x"); }
std::string Rem(const std::string& e, int n) { return printing::sstr(series(P(e), X(), n).removeO()); }
template <typename E, typename F> bool throws(F f) { try { f(); } catch (const E&) { return true; } catch (...) {} return false; }

void test_basic() {
    check(Rem("exp(x)", 5) == "x**4/24 + x**3/6 + x**2/2 + x + 1", "exp series");
    check(Rem("exp(2*x)", 4) == "4*x**3/3 + 2*x**2 + 2*x + 1", "exp scaled series");
    check(Rem("log(1+x)", 5) == "-x**4/4 + x**3/3 - x**2/2 + x", "log series");
    check(Rem("1/(1-x)", 4) == "x**3 + x**2 + x + 1", "geometric series");
    check(Rem("1/(1-x)**2", 4) == "4*x**3 + 3*x**2 + 2*x + 1", "negative integer power series");
    check(Rem("(1+x)**(3/2)", 4) == "-x**3/16 + 3*x**2/8 + 3*x/2 + 1", "binomial 3/2 series");
    check(Rem("(1+x)**(1/2)", 4) == "x**3/16 - x**2/8 + x/2 + 1", "sqrt series");
    check(Rem("2*x**2+3*x+1", 5) == "2*x**2 + 3*x + 1", "polynomial truncation");
    check(Rem("x**5", 5) == "0", "terms at order dropped");
    check(Rem("x**3*exp(x)", 6) == "x**5/2 + x**4 + x**3", "product monomial exp");
    check(Rem("log(1+x)**2", 6) == "-5*x**5/6 + 11*x**4/12 - x**3 + x**2", "square of log series");
    check(Rem("exp(x)*log(1+x)", 5) == "x**3/3 + x**2/2 + x", "product exp log");
}
void test_ops() {
    Series a = series(P("exp(x)"), X(), 5);
    Series b = series(P("log(1+x)"), X(), 5);
    check(printing::sstr((a + b).removeO()) == "-5*x**4/24 + x**3/2 + 2*x + 1", "series add");
    check(printing::sstr(a.sub(b).removeO()) == "7*x**4/24 - x**3/6 + x**2 + 1", "series sub");
    check(printing::sstr(a.neg().removeO()) == "-x**4/24 - x**3/6 - x**2/2 - x - 1", "series neg");
    Series p = series(P("1/(1-x)"), X(), 5);
    check(printing::sstr(p.mul(p).removeO()) == "5*x**4 + 4*x**3 + 3*x**2 + 2*x + 1", "series mul");
    Series q = series(P("1/(1-x)"), X(), 4);
    check(printing::sstr(a.mul(q).removeO()) == "8*x**3/3 + 5*x**2/2 + 2*x + 1", "series mul truncates min order");
    check(printing::sstr(a.div(series(P("1+x"), X(), 5)).removeO()) == "3*x**4/8 - x**3/3 + x**2/2 + 1", "series div");
    check(printing::sstr(series(P("1+x"), X(), 5).pow_int(3).removeO()) == "x**3 + 3*x**2 + 3*x + 1", "series pow_int");
    check(printing::sstr(a.derivative().removeO()) == "x**3/6 + x**2/2 + x + 1", "series derivative");
    check(printing::sstr(a.integral().removeO()) == "x**5/120 + x**4/24 + x**3/6 + x**2/2 + x", "series integral");
    Series t = a.truncate(3);
    check(t.order() == 3 && printing::sstr(t.removeO()) == "x**2/2 + x + 1", "series truncate order");
    check(a.order() == 5 && printing::sstr(a.symbol()) == "x" && a.sstr().find("O(x**5)") != std::string::npos, "series metadata and sstr order marker");
    check(printing::sstr(series(P("x**5"), X(), 5).removeO()) == "0", "zero series");
}
void test_boundaries() {
    check(throws<std::invalid_argument>([] { (void)series(P("exp(x)"), Integer::make(2), 4); }), "non-symbol");
    check(throws<SeriesError>([] { (void)series(P("exp(x)"), X(), 0); }), "zero order");
    check(throws<SeriesError>([] { (void)series(P("exp(x)"), X(), -1); }), "negative order");
    check(throws<SeriesError>([] { (void)series(P("exp(1+x)"), X(), 4); }), "exp nonzero constant boundary");
    check(throws<SeriesError>([] { (void)series(P("log(2+x)"), X(), 4); }), "log non-one constant boundary");
    check(throws<SeriesError>([] { (void)series(P("1/x"), X(), 4); }), "pole inverse boundary");
    check(throws<SeriesError>([] { (void)series(P("(2+x)**(1/2)"), X(), 4); }), "power base constant boundary");
    check(throws<SeriesError>([] { (void)series(P("x**x"), X(), 4); }), "non-rational exponent boundary");
    check(throws<SeriesError>([] { (void)series_around(P("exp(x)"), X(), P("1"), 4); }), "nonzero expansion point boundary");
    check(printing::sstr(series_around(P("exp(x)"), X(), P("0"), 4).removeO()) == "x**3/6 + x**2/2 + x + 1", "zero expansion point");
    check(throws<SeriesError>([] { (void)series(P("x**100000000000000000000"), X(), 4); }), "huge power exponent overflow boundary");
    check(throws<SeriesError>([] { (void)series(P("(1+x)**(1/100000000000000000000)"), X(), 4); }), "huge rational exponent overflow boundary");
    Series x4 = series(P("exp(x)"), X(), 4);
    Series y4 = series(P("exp(y)"), Symbol::make("y"), 4);
    check(throws<SeriesError>([&] { (void)x4.add(y4); }), "series add mismatched symbols");
    check(throws<SeriesError>([&] { (void)x4.mul(y4); }), "series mul mismatched symbols");
    Series direct(P("exp(x)"), X(), 3);
    check(printing::sstr(direct.removeO()) == "x**2/2 + x + 1" && direct.sstr().find("O(x**3)") != std::string::npos, "direct constructor truncates input");
    check(throws<SeriesError>([] { (void)Series(P("1/x"), X(), 3); }), "direct constructor rejects pole");
    check(throws<SeriesError>([] { (void)series(P("(1+x)**(1/2)"), X(), -2); }), "negative order boundary");
}
}
int main() { test_basic(); test_ops(); test_boundaries(); std::cout << "series_api: " << (g_checks - g_failures) << "/" << g_checks << " checks passed\n"; return g_failures ? 1 : 0; }
