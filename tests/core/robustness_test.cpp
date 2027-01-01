// Adversarial-input regression tests (cloud-computer hardening pass).
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#include "symcpp/symcpp.h"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

using namespace symcpp;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

template <typename F>
bool throws_base(F f) {
    try {
        f();
    } catch (const BaseCoreError&) {
        return true;
    } catch (...) {
    }
    return false;
}

void test_unicode_super_sub() {
    const std::string arabic1 = "\xD9\xA1";     // U+0661
    const std::string arabic2 = "\xD9\xA2";     // U+0662
    const std::string arabic3 = "\xD9\xA3";     // U+0663
    const std::string fullwidth1 = "\xEF\xBC\x91";  // U+FF11
    const std::string emoji = "\xF0\x9F\x98\x80";   // U+1F600
    const std::string alpha = "\xCE\xB1";       // U+03B1
    const std::string super2 = "\xC2\xB2";      // U+00B2

    check(printing::latex(Symbol::make("x" + arabic1)) == "x_{" + arabic1 + "}",
          "unicode Arabic-Indic digit suffix");
    check(printing::latex(Symbol::make("x" + arabic2 + "_" + arabic3)) ==
              "x_{" + arabic2 + " " + arabic3 + "}",
          "unicode sub/super merge");
    check(printing::latex(Symbol::make("x" + arabic1 + "^" + arabic2)) ==
              "x^{" + arabic2 + "}_{" + arabic1 + "}",
          "unicode superscript/subscript split");
    check(printing::latex(Symbol::make("a" + emoji + "1")) == "a" + emoji + "1",
          "emoji is not a word character before digits");
    check(printing::latex(Symbol::make(alpha + arabic2)) == alpha + "_{" + arabic2 + "}",
          "unicode letter + Arabic-Indic digit");
    check(printing::latex(Symbol::make("x" + fullwidth1)) == "x_{" + fullwidth1 + "}",
          "fullwidth digit suffix");
    check(printing::latex(Symbol::make("x" + super2 + arabic1)) ==
              "x" + super2 + "_{" + arabic1 + "}",
          "superscript digit vs decimal digit");
    check(printing::latex(Symbol::make("x" + arabic1 + "__1")) ==
              "x^{1}_{" + arabic1 + "}",
          "double underscore with unicode digit");
}

void test_float_exponents() {
    ExprPtr f = Float::make("1e-1500");
    check(printing::sstr(f) == "1.00000000000000e-1500", "Float negative exponent str");
    check(printing::latex(f) == "1.0 \\cdot 10^{-1500}", "Float negative exponent latex");
    ExprPtr f2 = Float::make("1e-100000");
    check(printing::sstr(f2) == "1.00000000000000e-100000", "Float large negative exponent str");

    check(throws_base([]() { Float::make("1e999999999999999999999999999"); }),
          "Float positive exponent overflow rejected");
    check(throws_base([]() { Float::make("1e-999999999999999999999999999"); }),
          "Float negative exponent underflow rejected");
    check(throws_base([]() { Float::make("1e9223372036854775807"); }),
          "Float LLONG_MAX exponent rejected");
    check(throws_base([]() { Float::make("1e-9223372036854775808"); }),
          "Float LLONG_MIN exponent rejected");

    check(throws_base([]() {
              ExprPtr p = pow(Float::make("10"),
                              Integer::make_str("100000000000000000000"));
              evalf(p, 15);
          }),
          "evalf huge Float exponent reports overflow");
}

void test_symbol_modifier_bomb() {
    std::string name = "x";
    for (int i = 0; i < 10000; ++i) name += "norm";
    const std::string tex = printing::latex(Symbol::make(name));
    check(tex.size() == 170001, "modifier chain length");
    check(tex.compare(0, 16, "\\left\\|{\\left\\|{") == 0, "modifier chain prefix");
}

void test_recursion_guards() {
    {
        ExprPtr e = symbol("x");
        for (int i = 0; i < 600; ++i) e = factorial::make(e);
        check(throws_base([&]() { printing::sstr(e); }), "sstr depth guard");
        check(throws_base([&]() { printing::srepr(e); }), "srepr depth guard");
        check(throws_base([&]() { printing::latex(e); }), "latex depth guard");
    }
    {
        ExprPtr e = symbol("x");
        for (int i = 0; i < 600; ++i) e = factorial::make(e);
        check(throws_base([&]() { ask(e, "real"); }), "assumptions depth guard");
    }
    {
        ExprPtr e = symbol("x");
        for (int i = 0; i < 600; ++i) e = log::make(e);
        check(throws_base([&]() { evalf(e, 15); }), "evalf depth guard");
    }
}

void test_term_to_integer_overflow() {
    check(term_to_integer("101") == 5, "term_to_integer basic");
    check(term_to_integer(std::string(63, '1')) == LLONG_MAX, "term_to_integer max");
    check(throws_base([]() { term_to_integer(std::string(64, '1')); }),
          "term_to_integer overflow throws");
    check(throws_base([]() { term_to_integer(std::string(100, '1')); }),
          "term_to_integer long overflow throws");
}

void test_cabi_huge_nargs() {
    sym_expr_t* x = sym_symbol("x");
    check(x != NULL, "cabi symbol");
    const sym_expr_t* arr[1] = {x};
    const size_t huge = std::numeric_limits<size_t>::max();

    check(sym_add(arr, huge) == NULL && sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_add huge nargs");
    check(sym_mul(arr, huge) == NULL && sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_mul huge nargs");
    check(sym_and(arr, huge) == NULL && sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_and huge nargs");
    check(sym_or(arr, huge) == NULL && sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_or huge nargs");
    size_t rows = 0;
    check(sym_truth_table(x, arr, huge, 0, &rows) == NULL &&
              sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_truth_table huge nargs");
    check(sym_sop_form(arr, huge, NULL, 0, NULL, 0) == NULL &&
              sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_sop_form huge nargs");
    check(sym_pos_form(arr, huge, NULL, 0, NULL, 0) == NULL &&
              sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_pos_form huge nargs");
    check(sym_anf_form(arr, huge, NULL, 0) == NULL &&
              sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_anf_form huge nargs");
    check(sym_bool_minterm(0, arr, huge) == NULL &&
              sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
          "cabi sym_bool_minterm huge nargs");

    const std::string ones(100, '1');
    check(sym_term_to_integer(ones.c_str()) == -1 &&
              sym_last_status() == SYM_ERR_DOMAIN,
          "cabi sym_term_to_integer overflow status");

    sym_expr_free(x);
}

}  // namespace

int main() {
    test_unicode_super_sub();
    test_float_exponents();
    test_symbol_modifier_bomb();
    test_recursion_guards();
    test_term_to_integer_overflow();
    test_cabi_huge_nargs();
    if (failures != 0) {
        std::fprintf(stderr, "%d robustness checks failed\n", failures);
        return 1;
    }
    std::puts("robustness: ok");
    return 0;
}