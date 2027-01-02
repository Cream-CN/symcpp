// Adversarial-input regression tests (cloud-computer hardening pass).
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#include "symcpp/symcpp.h"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expr.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/codegen/codegen.hpp"
#include "symcpp/core/add.hpp"
#include "symcpp/integrals/integrals.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/series/limits.hpp"
#include "symcpp/series/series.hpp"
#include "symcpp/simplify/simplify.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/ntheory/factor.hpp"
#include "symcpp/ntheory/generate.hpp"
#include "symcpp/ntheory/digits.hpp"
#include "symcpp/ntheory/primetest.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/solvers/solvers.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/simplify/powsimp.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/matrices/exceptions.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/polys/domains/integerring.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/domains/rationalfield.hpp"
#include "symcpp/utilities/exceptions.hpp"
#include "symcpp/utilities/py_container.hpp"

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

template <typename E, typename F>
bool throws_as(F f) {
    try {
        f();
    } catch (const E&) {
        return true;
    } catch (...) {
    }
    return false;
}

void test_batch10_boundary_hardening() {
    const ExprPtr x = Symbol::make("x");

    // 1. Core constructors and ordered helpers reject null elements.
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Add::make(std::vector<ExprPtr>{a});
          }),
          "batch10: Add::make null element rejected");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Mul::make(std::vector<ExprPtr>{a});
          }),
          "batch10: Mul::make null element rejected");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Pow::make(a, Integer::make(1));
          }),
          "batch10: Pow::make null base rejected");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Pow::make(Integer::make(2), a);
          }),
          "batch10: Pow::make null exponent rejected");
    check(throws_base([] { (void)as_ordered_factors(ExprPtr()); }),
          "batch10: as_ordered_factors null rejected");
    check(throws_base([] { (void)as_ordered_terms(ExprPtr()); }),
          "batch10: as_ordered_terms null rejected");
    check(printing::sstr(add(std::vector<ExprPtr>())) == "0",
          "batch10: add empty vector identity");
    check(printing::sstr(mul(std::vector<ExprPtr>())) == "1",
          "batch10: mul empty vector identity");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Add::from_canonical_args(std::vector<ExprPtr>{a});
          }),
          "batch10: Add::from_canonical_args null rejected");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Mul::from_canonical_args(std::vector<ExprPtr>{a});
          }),
          "batch10: Mul::from_canonical_args null rejected");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Pow::from_canonical_args(a, Integer::make(1));
          }),
          "batch10: Pow::from_canonical_args null rejected");

    // 2. Boolean logic empty inputs and null elements.
    check(throws_base([] { (void)conjuncts(ExprPtr()); }),
          "batch10: conjuncts null rejected");
    check(throws_base([] { (void)disjuncts(ExprPtr()); }),
          "batch10: disjuncts null rejected");
    check(throws_base([] { (void)distribute_and_over_or(ExprPtr()); }),
          "batch10: distribute_and_over_or null rejected");
    check(throws_base([] { (void)distribute_or_over_and(ExprPtr()); }),
          "batch10: distribute_or_over_and null rejected");
    check(throws_base([] { (void)distribute_xor_over_and(ExprPtr()); }),
          "batch10: distribute_xor_over_and null rejected");
    check(!is_literal(ExprPtr()), "batch10: is_literal null false");
    check(!is_anf(ExprPtr()), "batch10: is_anf null false");
    check(!is_nnf(ExprPtr(), true), "batch10: is_nnf null false");
    check(!is_cnf(ExprPtr()), "batch10: is_cnf null false");
    check(!is_dnf(ExprPtr()), "batch10: is_dnf null false");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              (void)Exclusive::make(std::vector<ExprPtr>{a});
          }),
          "batch10: Exclusive single null rejected");
    check(throws_base([] {
              ExprPtr a = ExprPtr();
              ExprPtr sx = Symbol::make("s");
              (void)Exclusive::make(std::vector<ExprPtr>{sx, a});
          }),
          "batch10: Exclusive pairwise null rejected");
    check(throws_base([] {
              ExprPtr sx = Symbol::make("s");
              std::vector<ExprPtr> clauses(1, ExprPtr());
              (void)to_int_repr(clauses, std::vector<ExprPtr>{sx});
          }),
          "batch10: to_int_repr null clause rejected");
    check(throws_base([] {
              std::vector<ExprPtr> clauses(1, Symbol::make("s"));
              std::vector<ExprPtr> symbols(1, ExprPtr());
              (void)to_int_repr(clauses, symbols);
          }),
          "batch10: to_int_repr null symbol rejected");

    // 3. Matrix null entries, scalar operators, and size overflow.
    check(throws_as<MatrixError>([] {
              Matrix::FlatList flat(1, ExprPtr());
              (void)Matrix(flat);
          }),
          "batch10: Matrix flat null element rejected");
    check(throws_as<MatrixError>([] {
              Matrix::RowList rows(1, Matrix::FlatList(1, ExprPtr()));
              (void)Matrix(rows);
          }),
          "batch10: Matrix rows null element rejected");
    check(throws_as<MatrixError>([] {
              Matrix::FlatList flat(1, ExprPtr());
              (void)Matrix(1, 1, flat);
          }),
          "batch10: Matrix 3-arg null element rejected");
    check(throws_as<MatrixError>([] {
              Matrix::FlatList diag(1, ExprPtr());
              (void)Matrix::diag(diag);
          }),
          "batch10: Matrix::diag null element rejected");
    check(throws_as<MatrixError>([] {
              Matrix m = Matrix::eye(2);
              m.set(0, 0, ExprPtr());
          }),
          "batch10: Matrix::set null value rejected");
    check(throws_as<MatrixError>([] {
              Matrix m = Matrix::eye(2);
              m(0, 0) = ExprPtr();
          }),
          "batch10: Matrix element assignment rejects null");
    check(throws_as<MatrixError>([] {
              Matrix m = Matrix::eye(2);
              m[0] = ExprPtr();
          }),
          "batch10: Matrix flat indexing assignment rejects null");
    check(throws_as<MatrixError>([] {
              Matrix m = Matrix::eye(2);
              (void)m.applyfunc([](const ExprPtr&) { return ExprPtr(); });
          }),
          "batch10: Matrix::applyfunc null result rejected");
    check(throws_as<MatrixError>([] {
              Matrix m = Matrix::eye(2);
              (void)(m * ExprPtr());
          }),
          "batch10: Matrix * null scalar rejected");
    check(throws_as<MatrixError>([] {
              Matrix m = Matrix::eye(2);
              (void)(m / ExprPtr());
          }),
          "batch10: Matrix / null scalar rejected");
    check(throws_as<std::invalid_argument>([] {
              (void)Matrix(2147483648u, 8589934592u, Matrix::FlatList());
          }),
          "batch10: Matrix rows*cols overflow rejected");
    check(throws_as<std::invalid_argument>([] {
              (void)Matrix::zeros(4294967296u, 4294967296u);
          }),
          "batch10: Matrix::zeros overflow rejected");
    check(throws_as<std::invalid_argument>([] {
              (void)Matrix::ones(10000001u, 1u);
          }),
          "batch10: Matrix::ones exceeds element budget rejected");
    check(throws_as<std::invalid_argument>([] {
              (void)Matrix::zeros(0u, 10000001u);
          }),
          "batch10: Matrix zero-row oversized dimension rejected");
    check(throws_as<std::invalid_argument>([] {
              Matrix m = Matrix::eye(2);
              (void)m.reshape(4294967296u, 4294967296u);
          }),
          "batch10: Matrix::reshape overflow rejected");
    // 4. Series, digits padding, and solver container entries.
    check(throws_as<std::invalid_argument>([] {
              ExprPtr sym = Symbol::make("x");
              (void)Series(ExprPtr(), sym, 0);
          }),
          "batch10: Series null expression rejected");
    check(throws_base([] { (void)digits(0, 10, 1000001LL); }),
          "batch10: digits min_digits budget rejected");
    check(throws_as<std::invalid_argument>([] {
              ExprPtr sx = Symbol::make("x");
              (void)solve(std::vector<ExprPtr>{ExprPtr()},
                          std::vector<ExprPtr>{sx});
          }),
          "batch10: solve system null equation rejected");
    check(throws_as<std::invalid_argument>([] {
              ExprPtr sx = Symbol::make("x");
              std::vector<std::pair<ExprPtr, RelationalOp> > inequalities;
              inequalities.push_back(std::make_pair(ExprPtr(), RelationalOp::Less));
              (void)reduce_inequalities(inequalities, sx);
          }),
          "batch10: reduce_inequalities null expression rejected");

    // 5. C ABI null elements in pointer arrays / required output buffers.
    {
        const sym_expr_t* null_args[1] = {NULL};
        check(sym_add(null_args, 1) == NULL &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch10: C ABI sym_add null element rejected");
        check(sym_mul(null_args, 1) == NULL &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch10: C ABI sym_mul null element rejected");
        std::size_t count = 0;
        check(sym_conjuncts(NULL, &count) == NULL &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch10: C ABI sym_conjuncts null expression rejected");
        check(sym_ntheory_factorint(60, NULL, NULL, 5) == -1 &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch10: C ABI factorint null outputs rejected");
    }
}

void test_batch11_boundary_audit() {
    // 1. Matrix::ElementRef must not expose a mutable ExprPtr escape hatch.
    check(!std::is_convertible<Matrix::ElementRef, ExprPtr&>::value,
          "batch11: ElementRef is not convertible to mutable ExprPtr&");
    check(std::is_convertible<Matrix::ElementRef, const ExprPtr&>::value,
          "batch11: ElementRef converts to const ExprPtr&");
    {
        Matrix m = Matrix::eye(2);
        const ExprPtr& view = m(0, 0);
        check(printing::sstr(view) == "1", "batch11: ElementRef read via const ref");
        m(0, 0) = Integer::make(2);
        check(printing::sstr(static_cast<const ExprPtr&>(m(0, 0))) == "2",
              "batch11: ElementRef assignment still works");
        m[1] = Integer::make(3);
        check(printing::sstr(static_cast<const ExprPtr&>(m[1])) == "3",
              "batch11: flat ElementRef assignment still works");
    }

    // 2. Matrix dimension cap bounds zero-element shape amplification.
    check(throws_as<std::invalid_argument>([] {
              (void)Matrix::zeros(0u, 1000001u);
          }),
          "batch11: Matrix zero-row dimension cap");
    check(throws_as<std::invalid_argument>([] {
              (void)Matrix::zeros(2000000u, 1u);
          }),
          "batch11: Matrix single-column dimension cap");
    {
        Matrix empty = Matrix::zeros(0u, 1000000u);
        check(empty.rows() == 0 && empty.cols() == 1000000 && empty.size() == 0,
              "batch11: Matrix zero-row at dimension cap is empty");
    }

    // 3. C ABI domain/polynomial null-pointer audit (previously probe-only).
    {
        check(sym_domain_rep(NULL) == NULL &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch11: C ABI sym_domain_rep null");
        sym_poly_qq_t q = {1, 2};
        check(sym_domain_qq_add(&q, &q, NULL) == -1 &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch11: C ABI sym_domain_qq_add null output");
        check(sym_poly_from_expr(NULL, NULL, 0, NULL) == NULL &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch11: C ABI sym_poly_from_expr null expression");
        check(sym_poly_str(NULL) == NULL &&
                  sym_last_status() == SYM_ERR_INVALID_ARGUMENT,
              "batch11: C ABI sym_poly_str null polynomial");
    }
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


template <typename E, typename F>
bool throws_type(F f) {
    try {
        f();
    } catch (const E&) {
        return true;
    } catch (...) {
    }
    return false;
}

void test_root_cause_regressions() {
    const ExprPtr x = Symbol::make("x");
    const ExprPtr one_e = one();

    // 1. Fuzzer-found crash: rational root with denominator 10**23 on Mul base
    //    (used to truncate q to unsigned long and square `mid` to ~7.7e18).
    check(throws_base([]() {
              return pow(Integer::make(2), Integer::make_str("100000000000000000000"));
          }),
          "pow_int bit budget rejects astronomical integer power");
    check(printing::sstr(pow(parsing::parse_expr("2**100/(x-1)"),
                             parsing::parse_expr("1/10**23"))) ==
              "2**(1/1000000000000000000000)*(1/(x - 1))**(1/100000000000000000000000)",
          "pow 1/10**23 exact SymPy canonical result (no root truncation)");
    check(printing::sstr(parsing::parse_expr("2**(1/100000000000000000000000)")) ==
              "2**(1/100000000000000000000000)",
          "2**(1/10**23) stays unevaluated like SymPy");
    check(eq(pow(Integer::make(1024), Rational::make(1, 10)), Integer::make(2)),
          "exact 10th root of 1024");
    check(eq(parsing::parse_expr("(2**60)**(1/2)"), Integer::make_str("1073741824")),
          "exact sqrt of 2**60");
    (void)one_e;

    // 2. mpf / mpfc exponent & precision arithmetic and mpf_to_str.
    check(throws_base([]() { return evalf(exp::make(Float::make("1e30")), 15); }),
          "evalf exp(1e30) reports overflow instead of huge shift");
    check(throws_base([]() { return evalf(exp::make(Float::make("-1e30")), 15); }),
          "evalf exp(-1e30) reports exponent overflow cleanly");
    check(printing::sstr(evalf(exp::make(Float::make("100")), 15)) == "2.68811714181614e+43",
          "evalf exp(100) value matches SymPy");
    check(printing::sstr(evalf(exp::make(Float::make("1e15")), 15)) ==
              "6.72436267613057e+434294481903251",
          "evalf exp(1e15) huge-exponent float matches SymPy");
    check(printing::sstr(evalf(parsing::parse_expr("pi"), 50)) ==
              "3.1415926535897932384626433832795028841971693993751",
          "evalf pi at 50 digits exact");
    check(throws_base([]() { return evalf(parsing::parse_expr("pi"), 200000); }),
          "evalf precision slice cap rejects 200000 dps");
    check(throws_base([]() { return Float::make("1.5", -3); }),
          "Float negative dps rejected");
    check(throws_base([]() { return Float::make_prec("1.5", -5); }),
          "Float negative binary precision rejected");
    check(throws_base([]() { return Float::make("1.5", 2000000000LL); }),
          "Float huge dps rejected before allocation");
    check(throws_base([]() { return Float::make("1e2000000"); }),
          "Float huge exact decimal exponent rejected before big-int pow");
    check(throws_base([]() { return Float::make("1e-2000000"); }),
          "Float huge negative exact decimal exponent rejected");
    check(printing::sstr(Float::make("1e-1000000")) == "1.00000000000000e-1000000",
          "Float tiny string format uses fast 10**fixdps");

    // 3. ComplexInfinity (zoo) root semantics per SymPy + slice NaN policy.
    check(eq(log::make(zero()), zoo()), "log(0) == zoo");
    check(eq(log::make(Float::make(0)), zoo()), "log(Float(0)) == zoo");
    check(eq(log::make(zoo()), zoo()), "log(zoo) == zoo");
    check(eq(pow(Float::make(0), Integer::make(-2)), zoo()), "Pow(Float(0), -2) == zoo");
    check(eq(pow(Float::make(0), Float::make(-2)), zoo()), "Pow(Float(0), Float(-2)) == zoo");
    check(throws_base([]() { return exp::make(zoo()); }), "exp(zoo) NaN boundary");
    check(throws_base([]() { return add(zoo(), zoo()); }), "zoo+zoo NaN boundary preserved");

    // 4. Codegen: arbitrary precision exponents, precedence and Float rules.
    check(codegen::ccode(parsing::parse_expr("x**(-100000000000000000000)")) ==
              "pow(x, -100000000000000000000)" &&
              codegen::pycode(parsing::parse_expr("x**(-100000000000000000000)")) ==
              "x**(-100000000000000000000)",
          "codegen huge negative exponent without stoll");
    check(codegen::ccode(parsing::parse_expr("-(1/100000000000000000000)*x")) ==
                  "-(1.0/100000000000000000000.0)*x" &&
              codegen::pycode(parsing::parse_expr("-(1/100000000000000000000)*x")) ==
                  "-(1/100000000000000000000)*x",
          "codegen huge negative rational coefficient");
    check(codegen::ccode(Float::make("1.23e-20")) == "1.2300000000000001e-20" &&
              codegen::pycode(Float::make("1.23e-20")) == "1.23000000000000e-20",
          "codegen Float mantissa trailing-zero strip preserves exponent");
    check(codegen::ccode(Float::make("1.5")) == "1.5" &&
              codegen::ccode(Float::make("1.0")) == "1.0" &&
              codegen::ccode(Float::make("1e-20")) == "9.9999999999999995e-21" &&
              codegen::ccode(Float::make("1e20")) == "1.0e+20" &&
              codegen::ccode(Float::make("1e-100000")) == "9.9999999999999997e-100001",
          "codegen Float exact values match SymPy C99");
    struct CodeCase { const char* in; const char* c; const char* py; };
    const CodeCase ccases[] = {
        {"1/(2*x)", "(1.0/2.0)/x", "(1/2)/x"},
        {"1/(2*x*y)", "(1.0/2.0)/(x*y)", "(1/2)/(x*y)"},
        {"x/(2*y)", "(1.0/2.0)*x/y", "(1/2)*x/y"},
        {"-1/(x*y)", "-1/(x*y)", "-1/(x*y)"},
        {"-x/2", "-(1.0/2.0)*x", "-(1/2)*x"},
        {"y*x**(-1/2)", "y/sqrt(x)", "y/math.sqrt(x)"},
        {"y*x**(-1/3)", "y/cbrt(x)", "y/x**(1/3)"},
        {"(-2)**x", "pow(-2, x)", "(-2)**x"},
        {"(1/2)**x", "pow(1.0/2.0, x)", "(1/2)**x"},
        {"x**(-2/3)", "pow(x, -2.0/3.0)", "x**(-2/3)"},
        {"(x+1)**(-3)", "pow(x + 1, -3)", "(x + 1)**(-3)"},
        {"x - I*x", "x - I*x", "x - 1j*x"},
    };
    for (const auto& cc : ccases) {
        ExprPtr e = parsing::parse_expr(cc.in);
        check(codegen::ccode(e) == cc.c && codegen::pycode(e) == cc.py, cc.in);
    }
    check(codegen::ccode(Symbol::make("for")) == "for_" &&
              codegen::pycode(Symbol::make("for")) == "for_" &&
              codegen::ccode(Symbol::make("class")) == "class" &&
              codegen::pycode(Symbol::make("class")) == "class_",
          "codegen reserved keyword suffix");
    check(throws_type<codegen::CodegenError>([]() {
              ExprPtr e = Symbol::make("x");
              for (int i = 0; i < 600; ++i) e = exp::make(e);
              return codegen::ccode(e);
          }),
          "codegen deep nesting raises CodegenError instead of stack overflow");

    // 5. Series: order cap, LLONG_MIN negative exponent (unsigned magnitude),
    //    sparse polynomial coefficients (no dense all_coeffs blowup).
    check(throws_type<SeriesError>([]() {
              return series(parsing::parse_expr("exp(x)"), Symbol::make("x"), 1000000000).sstr();
          }),
          "series huge order rejected cleanly");
    check(throws_type<SeriesError>([]() {
              Series s(exp::make(Symbol::make("x")), Symbol::make("x"), std::numeric_limits<int>::max());
              return s.order();
          }),
          "Series constructor INT_MAX order rejected");
    {
        ExprPtr base = pow(add(x, one()), Integer::make_str("-9223372036854775808"));
        const std::string got = printing::sstr(series(base, x, 4).removeO());
        check(got == "-130772952820555849289114242181943691604795355034256670720*x**3 + "
                     "42535295865117307937533511947398414336*x**2 - 9223372036854775808*x + 1",
              "series with LLONG_MIN exponent exact binomial coefficients (no -ex UB)");
        check(eq(series(parsing::parse_expr("x**100000000 + x"), x, 5).removeO(), x),
              "series sparse degree-10**8 polynomial to order 5");
    }

    // 6. Limits: LLONG_MIN derivative exponent and pow/split without stoll,
    //    resource budgets against upstream >5s hang cases.
    {
        ExprPtr nexp = Integer::make_str("-9223372036854775808");
        ExprPtr num = sub(pow(x, nexp), x);
        ExprPtr den = sub(x, one());
        check(eq(limit(div(num, den), x, one()), Integer::make_str("-9223372036854775809")),
              "limit L'Hopital with LLONG_MIN exponent gives exact SymPy value");
        check(printing::sstr(limit(parsing::parse_expr("x**(-100)"), x, Integer::make(2))) ==
                  "1/1267650600228229401496703205376",
              "limit x**(-100) at x=2 exact");
        check(throws_type<LimitError>([]() {
                  return limit(pow(Symbol::make("x"), Integer::make_str("-1000000000000000000")),
                               Symbol::make("x"), Integer::make(2));
              }),
              "limit huge negative power reports LimitError quickly");
        check(throws_type<LimitError>([]() {
                  ExprPtr e = Symbol::make("x");
                  for (int i = 0; i < 500; ++i) e = log::make(e);
                  return limit(e, Symbol::make("x"), one());
              }),
              "limit deep nesting raises LimitError via depth guard");
    }

    // 7. Integrals: LLONG_MAX n+1 overflow, polynomial product expansion.
    check(eq(integrate(pow(x, Integer::make_str("9223372036854775807")), x),
             parsing::parse_expr("x**9223372036854775808/9223372036854775808")),
          "integrate x**LLONG_MAX without n+1 signed overflow");
    check(eq(simplify(sub(integrate(parsing::parse_expr("(x+1)*(x+2)"), x),
                             parsing::parse_expr("x**3/3 + 3*x**2/2 + 2*x"))),
             zero()),
          "integrate polynomial product expands and matches SymPy");
}


void test_series_root_cause_regressions() {
    ExprPtr x = Symbol::make("x");
    // Fuzz-found hang: binary squaring of series with huge constant term b0 ~ -1.27e30
    // and exponent 1.317e18 required exabytes of integer space in series_mul.
    check(throws_type<SeriesError>([]() {
              return series(parsing::parse_expr(
                                "100*(exp(x) - 1267650600228229401496703205376/(x**2 + 1)**(1/7))"
                                "**1317624576693539401*exp(-850705917302346158566202798210872770560/"
                                "log((1/3)**I)**2)"),
                            Symbol::make("x"), 4);
          }), "hostile large series integer power rejected via budget, no hang");
    check(throws_type<SeriesError>([]() {
              return series(parsing::parse_expr("(2+x)**(10**18)"), Symbol::make("x"), 4);
          }), "(2+x)**10**18 rejected cleanly instead of materializing 10**18-bit integer");
    check(throws_type<SeriesError>([]() {
              return series(parsing::parse_expr("(1/2+x)**(10**17)"), Symbol::make("x"), 4);
          }), "(1/2+x)**10**17 rejected cleanly on denominator power budget");

    // Exact values verified against upstream SymPy.
    check(eq(series(parsing::parse_expr("(2+x)**100"), x, 4).removeO(),
             parsing::parse_expr("1267650600228229401496703205376 + 63382530011411470074835160268800*x + "
                                 "1568717617782433884352170216652800*x**2 + "
                                 "25622387757113086777752113538662400*x**3")),
          "(2+x)**100 series matches SymPy");
    check(eq(series(parsing::parse_expr("(2+x)**(-5)"), x, 4).removeO(),
             parsing::parse_expr("1/32 - 5*x/64 + 15*x**2/128 - 35*x**3/256")),
          "(2+x)**(-5) negative power series matches SymPy without inverse squaring");
    check(eq(series(parsing::parse_expr("(1+x)**(10**18)"), x, 4).removeO(),
             parsing::parse_expr("1 + 1000000000000000000*x + 499999999999999999500000000000000000*x**2 + "
                                 "166666666666666666166666666666666667000000000000000000*x**3")),
          "(1+x)**10**18 binomial series matches SymPy");
    check(eq(series(parsing::parse_expr("(x+x**2)**(10**8)"), x, 4).removeO(), zero()),
          "positive power of series with valuation 1 truncates to zero when ex*d >= n");
    check(eq(series(parsing::parse_expr("(x+x**2)**3"), x, 5).removeO(),
             parsing::parse_expr("x**3 + 3*x**4")),
          "(x+x**2)**3 valuation-shifted power series is exact");
    check(eq(series(parsing::parse_expr("(2-x)**3"), x, 4).removeO(),
             parsing::parse_expr("8 - 12*x + 6*x**2 - x**3")),
          "(2-x)**3 exact via recurrence");
    check(throws_type<SeriesError>([]() {
              return series(parsing::parse_expr("(x**2+x)**(-3)"), Symbol::make("x"), 4);
          }), "negative power of zero-constant series is still a pole SeriesError");
    check(throws_type<SeriesError>([]() {
              return series(parsing::parse_expr("x**100000000000000000000"), Symbol::make("x"), 4);
          }), "long-long overflow exponent still raises SeriesError per slice contract");
}


template <typename F>
bool throws_any_std(F f) {
    try {
        f();
    } catch (const std::exception&) {
        return true;
    } catch (...) {
    }
    return false;
}

void test_exprtools_and_batch2_regressions() {
    ExprPtr x = Symbol::make("x");
    // Fuzz-found minimal hang: limit and simplify both timed out inside
    // factor_terms -> as_content_primitive linear loop over e.p (~10^23).
    const std::string kHostileConstStr =
        "2**(99999999999999999999977/100000000000000000000000) - 3037000499.97605*I";
    ExprPtr hostile_const = parsing::parse_expr(kHostileConstStr);
    check(eq(limit(hostile_const, x, one()), hostile_const),
          "limit of x-free hostile constant returns constant immediately");
    check(eq(limit(hostile_const, x, zero()), hostile_const),
          "limit at 0 of x-free hostile constant returns constant");
    check(eq(simplify(hostile_const), hostile_const),
          "simplify of near-unit huge-numerator radical no longer hangs");
    check(eq(limit(Symbol::make("x"), Symbol::make("x"), Integer::make(7)),
             Integer::make(7)), "limit(x, x, 7) == 7");

    // Term / decompose_power: LLONG_MIN and >LLONG_MAX exponents are exact.
    ExprPtr llmin_pow = pow(x, Integer::make_str("-9223372036854775808"));
    check(eq(simplify(add(llmin_pow, pow(x, Integer::make(-3)))),
             parsing::parse_expr("(x**9223372036854775805 + 1)/x**9223372036854775808")),
          "simplify handles |LLONG_MIN| exponent in Term without narrowing/UB");
    check(eq(simplify(mul(add(llmin_pow, one()), add(llmin_pow, one()))),
             parsing::parse_expr("(x**9223372036854775808 + 1)**2/x**18446744073709551616")),
          "simplify squared LLONG_MIN power exponent keeps exact 2**64 denominator exponent");

    // Integrals: huge degree monomial factor falls through to exact power law.
    ExprPtr big_e = Integer::make_str("100000000000000000000");
    check(eq(integrate(mul(Integer::make(2), pow(x, big_e)), x),
             div(mul(Integer::make(2), pow(x, add(big_e, one()))), add(big_e, one()))),
          "integrate(2*x**10**20, x) uses exact power law instead of throwing");
    check(eq(integrate(add(pow(x, big_e), x), x),
             add(div(pow(x, add(big_e, one())), add(big_e, one())), div(pow(x, Integer::make(2)), Integer::make(2)))),
          "integrate(x**10**20 + x, x) exact on both terms");

    // Solvers: LLONG_MIN coefficients never trigger signed-negation UB.
    check(throws_any_std([]() {
              return solve(parsing::parse_expr("-9223372036854775808*x**2 + x + 1"),
                           Symbol::make("x"));
          }), "solve with LLONG_MIN leading coefficient fails cleanly");
    check(throws_any_std([]() {
              return solve_univariate_inequality(
                  parsing::parse_expr("-9223372036854775808*x**2 + x"),
                  Symbol::make("x"), RelationalOp::Greater);
          }), "solve_univariate_inequality with LLONG_MIN coefficient fails cleanly");
}

void test_batch3_root_cause_regressions() {
    using symcpp::utilities::PyValue;
    using symcpp::utilities::UtilitiesError;

    // 1. Newton isqrt + high-precision transcendental pow: verify against frozen SymPy.
    {
        ExprPtr v = evalf(pow(Integer::make(2), Rational::make(1, 2)), 1500);
        const std::string st = printing::sstr(v);
        check(st.rfind(
                         "1.41421356237309504880168872420969807856967187537694807317667973799") == 0 && st.size() > 1400,
              "evalf(sqrt(2), 1500) matches SymPy prefix after Newton isqrt");
        ExprPtr b = Float::make("1.5", 800);
        ExprPtr r = pow(b, Rational::make(1, 3));
        const std::string sr = printing::sstr(r);
        check(sr.rfind(
                         "1.144714242553331867808042211939677008915906920787931072099052174065674299") == 0,
              "pow(Float(1.5, 800), 1/3) matches SymPy prefix via Newton isqrt path");
    }

    // 2. Exact decimal materialization digit counting without O(dps^2) strings.
    auto fprec = [](const ExprPtr& e) { return static_cast<const Float&>(*e).prec(); };
    check(fprec(Float::make("1e1000000")) == 3321935,
          "Float(1e1000000) precision matches upstream SymPy _prec (3321935) fast");
    check(fprec(Float::make("1e00000000000000000000100")) ==
              fprec(Float::make("1e100")),
          "Float exponent with >18 chars and leading zeros still uses decimal precision rule");

    // 3. mpf working-precision budget rejects runaway transcendental precision.
    {
        ExprPtr wide = Float::make_prec("1.5", 2500000);
        check(throws_type<BaseCoreError>([&]() { return pow(wide, Rational::make(2, 3)); }),
              "pow on 2.5M-bit Float rejects mpf work precision above 2M bits");
    }

    // 4. Python 3.11+ 4,300-digit decimal string limits (upstream parity) and
    //    divide-and-conquer non-decimal literal parsing.
    {
        const std::string ok_dec(4300, '9');
        const std::string bad_dec(4301, '9');
        check(eq(parsing::parse_expr(ok_dec), Integer::make_str(ok_dec)),
              "4300-digit decimal literal in parse_expr succeeds");
        check(throws_type<parsing::ParseError>([&]() { return parsing::parse_expr(bad_dec); }),
              "4301-digit decimal literal in parse_expr throws ParseError like upstream");
        check(throws_type<BaseCoreError>([&]() { return Integer::make_str(bad_dec); }),
              "Integer::make_str rejects >4300 decimal digits");
        check(throws_type<parsing::SympifyError>([&]() { return sympify(bad_dec); }),
              "sympify rejects >4300 decimal digits via ParseError");

        const std::string hexbody(20000, 'f');
        ExprPtr hv = parsing::parse_expr("0x" + hexbody);
        ExprPtr expected = sub(pow(Integer::make(16), Integer::make(20000)), one());
        check(eq(hv, expected), "20k-digit hex literal matches 16**20000 - 1 via dc parser");

        // Underscores across recursive split boundaries.
        std::string messy;
        for (int i = 0; i < 1000; ++i) messy += "ab_";
        messy += "cd";
        std::string clean;
        for (int i = 0; i < messy.size(); ++i) {
            if (messy[i] != '_') clean.push_back(messy[i]);
        }
        check(eq(parsing::parse_expr("0x" + messy), parsing::parse_expr("0x" + clean)),
              "underscore-separated long hex parses identically across dc splits");
    }

    // 5. Binary hash on Rational/Float is consistent with equality and does not
    //    stringify huge numerators/mantissas.
    {
        ExprPtr a1 = Rational::make_str("123456789012345678901234567890", "987654321");
        ExprPtr a2 = Rational::make_str("123456789012345678901234567890", "987654321");
        check(a1->hash() == a2->hash(), "equal large Rationals hash identically");
        ExprPtr i1 = Integer::make_str("123456789012345678901234567890");
        ExprPtr i2 = Integer::make_str("123456789012345678901234567890");
        check(i1->hash() == i2->hash(), "equal large Integers hash identically");
        ExprPtr f1 = Float::make("1.23456789", 100);
        ExprPtr f2 = Float::make("1.23456789", 100);
        check(f1->hash() == f2->hash(), "equal Floats hash identically via limb hash");
    }

    // 6. Matrix/domain conversions use exact cpp_int range checks and preserve
    //    slice exception types instead of stoll(string) out_of_range.
    {
        Matrix m(1, 1, Matrix::FlatList{Rational::make_str("100000000000000000000", "3")});
        check(throws_type<MatrixError>([&]() { m.pow(Integer::make_str("100000000000000000000")); }),
              "Matrix::pow with >LLONG_MAX exponent throws MatrixError");
        Matrix m2(1, 1, Matrix::FlatList{Integer::make_str("100000000000000000000")});
        check(throws_type<MatrixError>([&]() { m2.charpoly_expr(); }),
              "charpoly on >LLONG_MAX rational entry throws MatrixError cleanly");

        polys::IntegerRing zz;
        check(throws_type<BaseCoreError>(
                  [&]() { return zz.from_sympy(Integer::make_str("100000000000000000000")); }),
              "ZZ.from_sympy rejects >64-bit integer with BaseCoreError");
        check(zz.from_sympy(Rational::make(21, 1)) == 21, "ZZ.from_sympy exact integer still works");

        polys::RationalField qq;
        check(throws_type<BaseCoreError>(
                  [&]() { return qq.from_sympy(Rational::make_str("300000000000000000000", "3")); }),
              "QQ.from_sympy rejects >64-bit reduced numerator with BaseCoreError");
        check(qq.from_sympy(Rational::make(3, 4)) == polys::PythonRational(3, 4),
              "QQ.from_sympy exact rational still works");
    }

    // 7. PyValue deep nesting: repr/compare guards throw cleanly at depth >512,
    //    and iterative ~SequenceData frees arbitrarily deep chains (and shared
    //    subtrees with use_count > 1) without stack overflow.
    {
        {
            PyValue v = 1;
            for (int i = 0; i < 300000; ++i) {
                if (i % 2 == 0) v = PyValue::list({v});
                else v = PyValue::tuple({v});
            }
            check(throws_type<UtilitiesError>([&]() { return v.repr(); }),
                  "PyValue 300k-deep repr throws UtilitiesError depth limit");
        }  // scope exit runs iterative destructor (would stack-overflow before fix)

        {
            PyValue base = PyValue::list({1, 2, 3});
            PyValue shared = base;
            PyValue wide = PyValue::list({shared, shared});
            check(wide == PyValue::list({shared, shared}),
                  "PyValue shallow shared-subtree equality holds");
            PyValue deep = wide;
            for (int i = 0; i < 100000; ++i) deep = PyValue::list({deep});
            PyValue copy = deep;  // root itself has use_count == 2 during scope
            check(throws_type<UtilitiesError>([&]() { return (copy == deep); }),
                  "PyValue deep compare throws UtilitiesError depth limit");
            (void)shared;
            (void)wide;
        }  // exercises use_count > 1 branches during iterative teardown

        PyValue l = PyValue::list({PyValue(1)});
        PyValue snap = l;
        l.append(PyValue(2));
        check(l.size() == 2 && snap.size() == 1,
              "PyValue COW snapshot isolation preserved");
    }
}

void test_boolalg_and_cabi_root_cause_regressions() {
    const ExprPtr x = Symbol::make("x");
    const ExprPtr y = Symbol::make("y");

    // 1. Term/bit-list longer than variables: upstream raises Python IndexError;
    //    before fix these read past vector end (SIGSEGV/SIGABRT in Release).
    check(throws_base([&]() { return SOPform({}, {BoolInput(0)}, {}); }),
          "SOPform empty vars with integer 0 minterm throws instead of OOB");
    check(printing::sstr(SOPform({x}, {BoolInput(0)}, {})) == "~x",
          "SOPform 1-var minterm 0 yields ~x");
    // Upstream: POSform([], [0], []) -> False (no IndexError; only SOPform hits
    // _convert_to_varsSOP on the length-1 ibin(0, 0) row).  Keep upstream parity.
    check(printing::sstr(POSform({}, {BoolInput(0)}, {})) == "False",
          "POSform empty vars with minterm 0 returns False like upstream");
    check(throws_base([&]() { return bool_minterm(std::vector<int>{1, 0, 1}, {x}); }),
          "bool_minterm bit-list longer than vars throws BaseCoreError");
    check(throws_base([&]() { return bool_maxterm(std::vector<int>{1, 0, 1, 0}, {x}); }),
          "bool_maxterm bit-list longer than vars throws BaseCoreError");
    check(throws_base([&]() { return bool_monomial(std::vector<int>{1, 1, 1}, {x}); }),
          "bool_monomial bit-list longer than vars throws BaseCoreError");

    // Positive equivalence with frozen SymPy:
    check(printing::sstr(SOPform({x, y}, {BoolInput(0)}, {})) == "~x & ~y",
          "SOPform [x,y] [0] == ~x & ~y");
    check(printing::sstr(SOPform({x, y}, {BoolInput(1)}, {BoolInput(2)})) == "y & ~x",
          "SOPform [x,y] [1] dc [2] == y & ~x");
    check(printing::sstr(POSform({x, y}, {BoolInput(1)}, {})) == "y & ~x",
          "POSform [x,y] [1] == y & ~x");
    check(printing::sstr(bool_minterm(2, {x, y})) == "x & ~y",
          "bool_minterm(2, [x,y]) == x & ~y");

    // C ABI must surface errors as NULL + non-SYM_OK status (never crash).
    {
        const int zero = 0;
        sym_expr_t* r = sym_sop_form(nullptr, 0, &zero, 1, nullptr, 0);
        check(r == nullptr && sym_last_status() != SYM_OK,
              "C ABI sym_sop_form nv=0 minterm=0 returns NULL error");
        if (r) sym_expr_free(r);
        r = sym_bool_minterm(0, nullptr, 0);
        check(r == nullptr && sym_last_status() != SYM_OK,
              "C ABI sym_bool_minterm(0, empty vars) returns NULL error");
        if (r) sym_expr_free(r);
        r = sym_bool_maxterm(0, nullptr, 0);
        check(r == nullptr && sym_last_status() != SYM_OK,
              "C ABI sym_bool_maxterm(0, empty vars) returns NULL error");
        if (r) sym_expr_free(r);
    }

    // 2. ANFform shift UB (n_vars >= 64) and budget; positive small ANF works.
    {
        std::vector<ExprPtr> vars64(64, x);
        check(throws_base([&]() { return ANFform(vars64, {1}); }),
              "ANFform 64 vars does not UB-shift and throws BaseCoreError");
        check(throws_base([&]() { return ANFform(vars64, {}); }),
              "ANFform 64 vars mismatch message path safe");
        std::vector<ExprPtr> vars20(20, x);
        std::vector<int> tv20(1u << 20, 0);
        check(throws_base([&]() { return ANFform(vars20, tv20); }),
              "ANFform 2^20 truth table exceeds slice variable budget");
        check(printing::sstr(ANFform({x, y}, {1, 0, 1, 1})) == "y ^ True ^ (x & y)",
              "ANFform({x,y},{1,0,1,1}) matches SymPy y ^ True ^ (x & y)");
    }

    // 3. Combinatorial enumeration budgets (truth_table / simplify_logic force).
    {
        std::vector<ExprPtr> v17;
        for (int i = 0; i < 17; ++i) {
            v17.push_back(Symbol::make("bv" + std::to_string(i)));
        }
        check(throws_base([&]() { return truth_table(x, v17); }),
              "truth_table 17 vars exceeds slice enumeration budget");
        check(truth_table(x, std::vector<ExprPtr>{x, y}).size() == 4,
              "truth_table 2 vars returns 4 rows");

        std::vector<ExprPtr> preds;
        for (int i = 0; i < 17; ++i) {
            preds.push_back(Or::make({Symbol::make("sv" + std::to_string(i)),
                                      Symbol::make("tw" + std::to_string(i))}));
        }
        ExprPtr big_expr = And::make(preds);
        check(throws_base([&]() { return simplify_logic(big_expr, "", true, true); }),
              "simplify_logic force with 17 predicates hits clean budget guard");

        // Explicit bit-list SOP on 20 variables stays polynomial (no 2^20 table).
        std::vector<ExprPtr> v20;
        for (int i = 0; i < 20; ++i) v20.push_back(Symbol::make("a" + std::to_string(i)));
        std::vector<int> row0(20, 0);
        std::vector<int> row1(20, 0);
        row1[19] = 1;
        ExprPtr s20 = SOPform(v20, {BoolInput(row0), BoolInput(row1)}, {});
        check(printing::sstr(s20).find("a0") != std::string::npos,
              "20-var explicit bit-list SOPform still succeeds");
    }

    // 4. integer_to_term / nextprime slice budgets and C ABI contract.
    {
        check(integer_to_term(5, 8) == std::vector<int>({0, 0, 0, 0, 0, 1, 0, 1}),
              "integer_to_term(5, 8) unchanged");
        check(throws_base([&]() { return integer_to_term(1, 2000000); }),
              "integer_to_term 2M bits exceeds budget");
        check(throws_base([&]() { return integer_to_term(1, -1); }),
              "integer_to_term negative bits still rejected");
        size_t olen = 123;
        int* iv = sym_integer_to_term(1, static_cast<size_t>(2000000000), &olen);
        check(iv == nullptr && sym_last_status() != SYM_OK,
              "C ABI sym_integer_to_term huge bits returns NULL error");
        if (iv) sym_ints_free(iv);

        check(throws_base([&]() { return nextprime(2, 100001); }),
              "nextprime ith=100001 exceeds scan budget");
        check(nextprime(10, 3) == 17, "nextprime(10, 3) still 17");
        check(sym_ntheory_nextprime(2, 1000000000LL) == 0 &&
                  sym_last_status() != SYM_OK,
              "C ABI sym_ntheory_nextprime huge ith returns 0 with error status");
    }

    // 5. anf_coeffs NULL / non-power-of-two length contract via C ABI.
    {
        size_t olen = 0;
        int* bad = sym_anf_coeffs(nullptr, 4, &olen);
        check(bad == nullptr && sym_last_status() != SYM_OK,
              "C ABI sym_anf_coeffs NULL with nonzero len rejected");
        const int three[3] = {1, 0, 1};
        bad = sym_anf_coeffs(three, 3, &olen);
        check(bad == nullptr && sym_last_status() != SYM_OK,
              "C ABI sym_anf_coeffs non-power-of-two rejected");
    }
}

// 6th batch: perfect-power detection on huge integer bases.
void test_perfect_power_root_cause_regressions() {
    // 1. powdenest: perfect_power_decomposition used to trial-divide n up to
    //    sqrt(n), so a prime base near 2^63 (9223372036854775783) cost ~3e9
    //    modulo steps (~28 s Debug) even though the result is unchanged.
    //    Prime-exponent extraction with exact_nth_root returns at once.
    check(printing::sstr(powdenest(parsing::parse_expr("9223372036854775783**x"))) ==
              "9223372036854775783**x",
          "powdenest near-2^63 prime base stays unchanged without trial division");
    check(printing::sstr(powdenest(parsing::parse_expr("9223372036854775807**x"))) ==
              "9223372036854775807**x",
          "powdenest 2^63-1 base stays unchanged");
    check(printing::sstr(powdenest(parsing::parse_expr("64**x"))) == "2**(6*x)",
          "powdenest 64**x == 2**(6*x)");
    check(printing::sstr(powdenest(parsing::parse_expr("36**x"))) == "6**(2*x)",
          "powdenest 36**x == 6**(2*x)");
    check(printing::sstr(powdenest(parsing::parse_expr("72**x"))) == "72**x",
          "powdenest 72**x unchanged");
    check(printing::sstr(powdenest(parsing::parse_expr("2**x*4**x"))) == "2**(3*x)",
          "powdenest 2**x*4**x == 2**(3*x)");
    check(printing::sstr(powdenest(parsing::parse_expr("64**(1/3)"))) == "4",
          "powdenest 64**(1/3) == 4");

    // 2. expand_log on integers above LLONG_MAX: perfect_power_integer used to
    //    try exact_nth_root for every exponent 2..bitlen (composites included);
    //    it now ports SymPy's _perfect_power (small-prime trial division to
    //    bitlen/27 + 24, then Newton roots for p <= bitlen/40 and a rounded
    //    double candidate for larger p), so log(2**2048+1) drops from 496 ms
    //    to a few ms and 65536-bit inputs no longer take minutes.
    ExprPtr n2048 = parsing::parse_expr("2**2048 + 1");
    check(printing::sstr(expand_log(log::make(n2048))) ==
              "log(" + printing::sstr(n2048) + ")",
          "expand_log(log(2**2048+1)) stays unchanged");
    check(printing::sstr(expand_log(log::make(parsing::parse_expr("2**2048")))) ==
              "2048*log(2)",
          "expand_log(log(2**2048)) == 2048*log(2)");
    check(printing::sstr(expand_log(log::make(parsing::parse_expr("3**500")))) ==
              "500*log(3)",
          "expand_log(log(3**500)) == 500*log(3)");
    check(printing::sstr(expand_log(log::make(parsing::parse_expr("(2**100+1)**3")))) ==
              "3*log(1267650600228229401496703205377)",
          "expand_log(log((2**100+1)**3)) splits cube");
    check(printing::sstr(expand_log(log::make(parsing::parse_expr("(2**100+1)**12")))) ==
              "12*log(1267650600228229401496703205377)",
          "expand_log(log((2**100+1)**12)) extracts maximum exponent 12");
    check(printing::sstr(expand_log(log::make(parsing::parse_expr("(2**64+1)**6")))) ==
              "6*log(18446744073709551617)",
          "expand_log(log((2**64+1)**6)) == 6*log(2**64+1)");

    // 3. exact_nth_root's initial guess used to be 2**(msb/n + 1), up to ~4x
    //    the root; Newton then converged only linearly at rate (n-1)/n and
    //    ran past the 200-iteration cap whenever n was in the hundreds, so an
    //    exact power like (2**65+1)**997 (prime exponent, 64805-bit value)
    //    was reported as a non-power after ~minutes of wasted pow_int calls.
    //    The log2-based initial bound converges quadratically instead.
    const char* kBig997 = "36893488147419103363**997";
    check(printing::sstr(expand_log(log::make(parsing::parse_expr(kBig997)))) ==
              "997*log(36893488147419103363)",
          "expand_log(log(b**997)) with 65-bit prime base finds exponent 997");
    check(printing::sstr(parsing::parse_expr(
              "(36893488147419103363**997)**(1/997)")) ==
              "36893488147419103363",
          "rational power evaluation extracts exact 997th root of 65-bit base");
}


void test_batch7_factorint_and_integrate_regressions() {
    // 1. factorint on a close-factor semiprime used to run the arbitrary-
    //    precision Floyd rho loop (~29 ms) because there was no Fermat step
    //    and every rho step used cpp_int modular arithmetic + gcd.  It now
    //    goes through fast 64-bit Miller-Rabin + Fermat difference of squares
    //    (and Brent rho for far factors).
    {
        Factorization f = factorint(1000000016000000063LL);
        check(f.size() == 2 && f[1000000007LL] == 1 && f[1000000009LL] == 1,
              "factorint close semiprime 1000000007*1000000009");
    }
    {
        Factorization f = factorint(2147483511708530239LL);
        check(f.size() == 2 && f[999999937LL] == 1 && f[2147483647LL] == 1,
              "factorint far semiprime via Brent rho");
    }
    {
        Factorization f = factorint(9223372036854775807LL);
        check(f.size() == 6 && f[7] == 2 && f[73] == 1 && f[127] == 1 &&
                  f[337] == 1 && f[92737] == 1 && f[649657] == 1,
              "factorint LLONG_MAX exact factorization");
    }
    {
        Factorization f = factorint(LLONG_MIN);
        check(f.size() == 2 && f[-1] == 1 && f[2] == 63,
              "factorint LLONG_MIN = -2**63");
    }
    check(isprime(9223372036854775783LL),
          "isprime largest prime below 2**63");
    check(!isprime(9223372036854775807LL),
          "isprime(LLONG_MAX) composite");
    check(!isprime(1000000007LL * 1000000009LL),
          "isprime semiprime product composite");

    // 2. integrate() used to run full simplify() on every polynomial
    //    antiderivative, which spent ~1.2 ms factoring out a common x and
    //    returned x*(x**2/3 + x + 1) instead of SymPy's x**3/3 + x**2 + x.
    //    Expanded polynomial antiderivatives now bypass simplify().
    ExprPtr x = Symbol::make("x");
    check(printing::sstr(integrate(parsing::parse_expr("x**2 + 2*x + 1"), x)) ==
              "x**3/3 + x**2 + x",
          "integrate polynomial keeps SymPy expanded canonical form");
    check(printing::sstr(integrate(parsing::parse_expr("x**4"), x)) == "x**5/5",
          "integrate monomial returns x**5/5");
    check(printing::sstr(integrate(parsing::parse_expr("(x+1)*(x+2)"), x)) ==
              "x**3/3 + 3*x**2/2 + 2*x",
          "integrate expanded polynomial product canonical form");
    check(eq(simplify(sub(integrate(parsing::parse_expr("x**2 + 2*x + 1"), x),
                             parsing::parse_expr("x**3/3 + x**2 + x"))),
             zero()),
          "integrate polynomial equals SymPy value");
    check(printing::sstr(integrate(parsing::parse_expr("log(1 + x)"), x)) ==
              "(x + 1)*log(x + 1) - x",
          "non-polynomial integrate still simplifies (log linear)");
}

}  // namespace

int main() {
    test_unicode_super_sub();
    test_float_exponents();
    test_symbol_modifier_bomb();
    test_recursion_guards();
    test_term_to_integer_overflow();
    test_cabi_huge_nargs();
    test_root_cause_regressions();
    test_series_root_cause_regressions();
    test_exprtools_and_batch2_regressions();
    test_batch3_root_cause_regressions();
    test_boolalg_and_cabi_root_cause_regressions();
    test_perfect_power_root_cause_regressions();
    test_batch7_factorint_and_integrate_regressions();
    test_batch10_boundary_hardening();
    test_batch11_boundary_audit();
    if (failures != 0) {
        std::fprintf(stderr, "%d robustness checks failed\n", failures);
        return 1;
    }
    std::puts("robustness: ok");
    return 0;
}