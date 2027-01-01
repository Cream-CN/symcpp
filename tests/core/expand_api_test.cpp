// SymC++ tests/core/expand_api_test.cpp
// Direct API tests for core.expand.
#include <iostream>
#include <string>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/parsing/sympify.hpp"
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

std::string ex(const std::string& text) {
    return printing::sstr(expand(parse_expr(text)));
}

std::string expect_str(const std::string& text, const std::string& want,
                       const std::string& label) {
    const std::string got = ex(text);
    check(got == want, label + ": want [" + want + "] got [" + got + "]");
    return got;
}

template <typename Exception, typename Fn>
void check_throws(Fn fn, const std::string& label) {
    ++g_checks;
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (const std::exception& e) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw wrong exception: "
                  << e.what() << "\n";
        return;
    } catch (...) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

}  // namespace

int main() {
    expect_str("(x + y)**2", "x**2 + 2*x*y + y**2", "square");
    expect_str("(x + y)**3", "x**3 + 3*x**2*y + 3*x*y**2 + y**3", "cube");
    expect_str("(x + y)*(x - z)", "x**2 + x*y - x*z - y*z", "product");
    expect_str("(x + y)**(1/2)", "sqrt(x + y)", "sqrt stays");
    expect_str("(x + y)**(3/2)", "x*sqrt(x + y) + y*sqrt(x + y)",
               "half power splits");
    expect_str("(x + y)**(-2)", "1/(x**2 + 2*x*y + y**2)", "negative power");
    expect_str("x*(x + 1)**2", "x**3 + 2*x**2 + x", "distribute");
    expect_str("(x + y)/z", "x/z + y/z", "div add");

    // exp/log expansions.
    expect_str("exp(x + y)", "exp(x)*exp(y)", "exp add");
    expect_str("exp(x + y)*(x + y)", "x*exp(x)*exp(y) + y*exp(x)*exp(y)",
               "exp times add");
    expect_str("exp(x + 2)", "exp(2)*exp(x)", "exp constant split");
    expect_str("log(8)", "3*log(2)", "log perfect power");
    expect_str("log(1/8)", "-3*log(2)", "log rational perfect power");
    expect_str("log(12)", "log(12)", "log composite default");
    expect_str("log(2/3)", "log(2) - log(3)", "log rational ratio");
    expect_str("log(8*x)", "3*log(2) + log(x)", "log product");

    // Numeric-base power expansion must keep 2**x*2**y as a product.
    const std::string pe = ex("2**(x + y)");
    check(pe == "2**x*2**y", "2**(x+y) -> 2**x*2**y, got " + pe);
    expect_str("2**x*3**x", "6**x", "same exponent bases still combine");
    expect_str("3**(x + 2*y)", "3**x*3**(2*y)", "numeric power_exp");

    // Complex / multinomial.
    expect_str("(1 + I)**3", "-2 + 2*I", "complex cube");
    expect_str("(1/2 + I/3)**5", "-199/2592 + 61*I/3888", "complex fifth");
    expect_str("(x + I)**2", "x**2 + 2*I*x - 1", "symbolic complex square");
    expect_str("(x + exp(x + 1))**2",
               "x**2 + 2*E*x*exp(x) + exp(2)*exp(2*x)",
               "multinomial with exp");

    // Options object.
    ExpandOptions o;
    check(o.deep && o.power_base && o.power_exp && o.mul && o.log &&
              o.multinomial && o.basic && !o.func && !o.force && !o.factor &&
              !o.exact && !o.frac && !o.numer && !o.denom && !o.has_modulus &&
              o.modulus == 0,
          "default options");
    o = ExpandOptions();
    o.multinomial = false;
    const std::string no_multi = printing::sstr(expand(parse_expr("(x + y)**2"), o));
    check(no_multi == "(x + y)**2", "multinomial disabled: " + no_multi);

    o = ExpandOptions();
    o.log = false;
    const std::string no_log = printing::sstr(expand(parse_expr("log(x*y)"), o));
    check(no_log == "log(x*y)", "log disabled: " + no_log);

    o = ExpandOptions();
    o.power_exp = false;
    const std::string no_pexp = printing::sstr(expand(parse_expr("exp(x + y)"), o));
    check(no_pexp == "exp(x + y)", "power_exp disabled: " + no_pexp);

    o = ExpandOptions();
    o.has_modulus = true;
    o.modulus = 5;
    check(printing::sstr(expand(parse_expr("(3*x + 1)**2"), o)) ==
              "4*x**2 + x + 1",
          "modulus 5");
    o.modulus = 7;
    check(printing::sstr(expand(parse_expr("x*(x + 1)**2 + 7"), o)) ==
              "x**3 + 2*x**2 + x",
          "modulus constant");

    o = ExpandOptions();
    o.frac = true;
    check(printing::sstr(expand(parse_expr("(x + y)*y/x/(x + 1)"), o)) ==
              "(x*y + y**2)/(x**2 + x)",
          "frac option");
    o = ExpandOptions();
    o.numer = true;
    check(printing::sstr(expand(parse_expr("(x + y)*y/x/(x + 1)"), o)) ==
              "(x*y + y**2)/(x*(x + 1))",
          "numer option");
    o = ExpandOptions();
    o.denom = true;
    check(printing::sstr(expand(parse_expr("(x + y)*y/x/(x + 1)"), o)) ==
              "y*(x + y)/(x**2 + x)",
          "denom option");

    // Wrapper functions.
    check(printing::sstr(expand_mul(parse_expr("exp(x + y)*(x + y)"))) ==
              "x*exp(x + y) + y*exp(x + y)",
          "expand_mul");
    check(printing::sstr(expand_multinomial(parse_expr("(x + exp(x + 1))**2"))) ==
              "x**2 + 2*x*exp(x + 1) + exp(2*x + 2)",
          "expand_multinomial");
    check(printing::sstr(expand_log(parse_expr("log(x*y**2)"), true, true)) ==
              "log(x) + 2*log(y)",
          "expand_log force");
    check(printing::sstr(expand_log(parse_expr("log(12)"), true, false, true)) ==
              "2*log(2) + log(3)",
          "expand_log factor");
    check(printing::sstr(expand_power_base(parse_expr("(2*x)**y"), true, true)) ==
              "2**y*x**y",
          "expand_power_base force");
    check(printing::sstr(expand_power_base(parse_expr("(x**2*y)**z"))) ==
              "(x**2*y)**z",
          "expand_power_base no force");
    check(printing::sstr(expand_power_exp(parse_expr("2**(x + y)"))) ==
              "2**x*2**y",
          "expand_power_exp numeric base");
    check(printing::sstr(expand_func(parse_expr("binomial(x, 3)"))) ==
              "x*(x - 2)*(x - 1)/6",
          "expand_func binomial");

    // Errors.
    check_throws<BaseCoreError>(
        []() {
            ExpandOptions bad;
            bad.has_modulus = true;
            bad.modulus = 0;
            expand(parse_expr("x"), bad);
        },
        "modulus zero");
    check_throws<BaseCoreError>(
        []() {
            ExpandOptions bad;
            bad.has_modulus = true;
            bad.modulus = -3;
            expand(parse_expr("x"), bad);
        },
        "modulus negative");
    check_throws<BaseCoreError>([]() { expand(ExprPtr()); }, "null expr");

    std::cout << "expand api: " << (g_checks - g_failures) << "/" << g_checks
              << " checks passed\n";
    if (g_failures != 0) {
        std::cerr << "expand api failures: " << g_failures << "\n";
        return 1;
    }
    return 0;
}