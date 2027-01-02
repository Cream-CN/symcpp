// Tests for symcpp/core/cache.hpp and the cached core entry points.
//
// The same binary is run by CTest under several environments:
//   SYMCPP_USE_CACHE=yes|no|debug   SYMCPP_CACHE_SIZE=1000|3|0|<invalid>
#include "symcpp/core/cache.hpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/exprtools.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/integrals/integrals.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/series/limits.hpp"
#include "symcpp/series/series.hpp"
#include "symcpp/simplify/powsimp.hpp"
#include "symcpp/simplify/radsimp.hpp"
#include "symcpp/simplify/simplify.hpp"
#include "symcpp/solvers/solvers.hpp"

using namespace symcpp;

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error("test assertion failed: " + message);
}

std::string env_string(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string(fallback);
}

ExprPtr P(const std::string& text) { return parsing::parse_expr(text); }

void require_cached_ptr(const ExprPtr& a, const ExprPtr& b,
                        const std::string& what) {
    require(a && b, what + ": null result");
    require(a.get() == b.get(), what + ": expected identical cached pointer");
    require(eq(a, b), what + ": cached values must compare equal");
}

void test_mapping() {
    const std::vector<std::string> names = sympy_cache_mapping_names();
    require(names.size() == 31,
            "mapping: expected 31 mapped cache names");
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) {
            require(names[i - 1] < names[i],
                    "mapping: mapped names must be sorted and unique");
        }
        const SympyCacheMapping mapping = sympy_cache_mapping(names[i]);
        require(!mapping.sympy_function.empty(),
                "mapping: sympy function name must not be empty");
    }

    std::size_t direct_count = 0;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (sympy_cache_mapping(names[i]).direct_cacheit) ++direct_count;
    }
    require(direct_count == 15,
            "mapping: expected 15 direct @cacheit correspondences");

    const SympyCacheMapping symbol = sympy_cache_mapping("Symbol");
    require(symbol.direct_cacheit &&
                symbol.sympy_function ==
                    "sympy.core.symbol.Symbol.__xnew_cached_",
            "mapping: Symbol should map to Symbol.__xnew_cached__");
    const SympyCacheMapping add_map = sympy_cache_mapping("Add");
    const SympyCacheMapping mul_map = sympy_cache_mapping("Mul");
    require(add_map.direct_cacheit && mul_map.direct_cacheit &&
                add_map.sympy_function ==
                    "sympy.core.operations.AssocOp.__new__" &&
                mul_map.sympy_function == add_map.sympy_function,
            "mapping: Add/Mul should share AssocOp.__new__");
    const char* function_classes[] = {"exp", "log", "factorial",
                                      "subfactorial", "factorial2",
                                      "RisingFactorial",
                                      "FallingFactorial", "binomial"};
    for (std::size_t i = 0;
         i < sizeof(function_classes) / sizeof(function_classes[0]); ++i) {
        const SympyCacheMapping mapping =
            sympy_cache_mapping(function_classes[i]);
        require(mapping.direct_cacheit &&
                    mapping.sympy_function ==
                        "sympy.core.function.DefinedFunction.__new__",
                "mapping: function class should map to DefinedFunction.__new__");
    }
    const SympyCacheMapping expand_map = sympy_cache_mapping("expand");
    require(expand_map.direct_cacheit &&
                expand_map.sympy_function == "sympy.core.expr.Expr.expand",
            "mapping: expand should map to Expr.expand");
    const SympyCacheMapping simplify_map = sympy_cache_mapping("simplify");
    require(!simplify_map.direct_cacheit &&
                simplify_map.sympy_function ==
                    "sympy.simplify.simplify.simplify",
            "mapping: simplify should map to its non-cacheit entry point");
    const SympyCacheMapping integrate_map = sympy_cache_mapping("integrate");
    const SympyCacheMapping integrate_rational_map =
        sympy_cache_mapping("integrate_rational");
    const SympyCacheMapping integrate_definite_map =
        sympy_cache_mapping("integrate_definite");
    require(!integrate_map.direct_cacheit &&
                !integrate_rational_map.direct_cacheit &&
                !integrate_definite_map.direct_cacheit &&
                integrate_map.sympy_function ==
                    "sympy.integrals.integrals.integrate" &&
                integrate_rational_map.sympy_function ==
                    integrate_map.sympy_function &&
                integrate_definite_map.sympy_function ==
                    integrate_map.sympy_function,
            "mapping: integrate helpers should map to integrate");
    const SympyCacheMapping evalf_map = sympy_cache_mapping("evalf");
    require(!evalf_map.direct_cacheit &&
                evalf_map.sympy_function ==
                    "sympy.core.evalf.EvalfMixin.evalf",
            "mapping: evalf should map to EvalfMixin.evalf");

    bool unknown_threw = false;
    try {
        (void)sympy_cache_mapping("definitely_not_a_cache");
    } catch (const std::out_of_range&) {
        unknown_threw = true;
    }
    require(unknown_threw,
            "mapping: unknown cache name should throw out_of_range");
}

void test_disabled() {
    require(!cache_enabled(), "cache_enabled() must be false");
    require(!cache_debug(), "cache_debug() must be false");

    clear_cache();
    const ExprPtr x1 = Symbol::make("x");
    const ExprPtr x2 = Symbol::make("x");
    require(x1.get() != x2.get(), "disabled: Symbol::make must allocate fresh nodes");
    require(eq(x1, x2), "disabled: Symbol::make must stay structurally equal");

    const ExprPtr y = Symbol::make("y");
    const ExprPtr s1 = add(x1, y);
    const ExprPtr s2 = add(x1, y);
    require(s1.get() != s2.get(), "disabled: Add::make must allocate fresh nodes");
    require(eq(s1, s2), "disabled: Add::make must stay structurally equal");

    const ExprPtr l1 = log::make(x1);
    const ExprPtr l2 = log::make(x1);
    require(l1.get() != l2.get(), "disabled: log::make must allocate fresh nodes");
    require(eq(l1, l2), "disabled: log::make must stay structurally equal");

    const ExprPtr shifted = add(x1, one());
    const ExprPtr expanded = expand(shifted);
    require(printing::sstr(expanded) == "x + 1", "disabled: expand result mismatch");

    const CacheInfo sym_info = cache_info("Symbol");
    require(sym_info.maxsize == 0, "disabled: Symbol maxsize should be 0");
    require(sym_info.hits == 0 && sym_info.misses == 0 &&
                sym_info.currsize == 0,
            "disabled: Symbol cache should remain empty");
    const CacheInfo expand_info = cache_info("expand");
    require(expand_info.maxsize == 0 && expand_info.hits == 0 &&
                expand_info.misses == 0 && expand_info.currsize == 0,
            "disabled: expand cache should remain empty");

    const std::string report = format_cache();
    require(report.find("Symbol CacheInfo(") != std::string::npos,
            "disabled: registered cache missing from print_cache");
    require(report.find("maxsize=0") != std::string::npos,
            "disabled: print_cache should report maxsize=0");
}

void test_small_lru() {
    require(cache_enabled(), "small: cache should be enabled");
    clear_cache();
    const ExprPtr s0 = Symbol::make("lru_s0");
    const ExprPtr s1 = Symbol::make("lru_s1");
    const ExprPtr s2 = Symbol::make("lru_s2");
    require(cache_info("Symbol").maxsize == 3, "small: expected maxsize 3");
    require(cache_info("Symbol").currsize == 3, "small: expected 3 entries");
    // Touch s0 so s1 becomes the least recently used entry.
    require(Symbol::make("lru_s0").get() == s0.get(), "small: s0 should hit");
    require(cache_info("Symbol").hits == 1, "small: expected one hit");
    const ExprPtr s3 = Symbol::make("lru_s3");
    require(s3.get() != s0.get() && s3.get() != s1.get() && s3.get() != s2.get(),
            "small: distinct symbols");
    require(cache_info("Symbol").currsize == 3,
            "small: LRU must stay bounded at 3");
    const ExprPtr s0_again = Symbol::make("lru_s0");
    require(s0_again.get() == s0.get(), "small: recently used s0 must remain");
    const ExprPtr s2_again = Symbol::make("lru_s2");
    require(s2_again.get() == s2.get(), "small: s2 should remain cached");
    const ExprPtr s1_again = Symbol::make("lru_s1");
    require(s1_again.get() != s1.get(),
            "small: least recently used s1 should have been evicted");
    require(eq(s1_again, s1), "small: evicted symbol must still be equal");
}

void test_debug_validation() {
    require(cache_enabled(), "debug: cache should be enabled");
    require(cache_debug(), "debug: cache_debug() must be true");

    clear_cache();
    const ExprPtr x = Symbol::make("dbg_x");
    const ExprPtr x2 = Symbol::make("dbg_x");
    require_cached_ptr(x, x2, "debug Symbol");
    const CacheInfo sym_info = cache_info("Symbol");
    require(sym_info.hits >= 1 && sym_info.misses >= 1,
            "debug: Symbol hits/misses should be counted");

    const ExprPtr expr = P("(x + 1)**2");
    clear_cache();
    const ExprPtr e1 = expand(expr);
    const ExprPtr e2 = expand(expr);
    require_cached_ptr(e1, e2, "debug expand");
    require(printing::sstr(e1) == "x**2 + 2*x + 1",
            "debug: expand result mismatch");
    const CacheInfo expand_info = cache_info("expand");
    require(expand_info.hits >= 1 && expand_info.misses >= 1,
            "debug: expand stats should record a hit");

    // A deliberately impure cached function must trigger the debug mismatch
    // detection on the second call.
    typedef detail::MemoCache<int, int, std::hash<int> > DebugTestCache;
    DebugTestCache& cache = *new DebugTestCache("debug_mismatch_probe");
    int calls = 0;
    std::function<int()> compute = [&calls]() { return calls++; };
    const int first = detail::cached_call_with_equal(
        cache, 1, compute, std::equal_to<int>());
    require(first == 0, "debug probe: first call should return 0");
    bool threw = false;
    try {
        detail::cached_call_with_equal(cache, 1, compute,
                                       std::equal_to<int>());
    } catch (const std::runtime_error& ex) {
        threw = std::string(ex.what()).find("not the same") != std::string::npos;
    }
    require(threw, "debug: mismatched cached value must raise an error");
    require(calls == 2, "debug: fresh computation must run on each call");
}

void test_full_api() {
    require(cache_enabled(), "full: cache should be enabled");
    const std::string size_env = env_string("SYMCPP_CACHE_SIZE", "1000");
    const std::size_t expected_max =
        (size_env == "None" || size_env == "none")
            ? detail::kUnboundedCache
            : static_cast<std::size_t>(std::strtoull(size_env.c_str(), nullptr, 10));
    // --- Basic API reporting and clear_cache -------------------------------
    clear_cache();
    const ExprPtr x = Symbol::make("x");
    const ExprPtr y = Symbol::make("y");
    require_cached_ptr(x, Symbol::make("x"), "Symbol");
    const CacheInfo sym_info = cache_info("Symbol");
    require(sym_info.maxsize == expected_max,
            "full: Symbol maxsize should match SYMCPP_CACHE_SIZE");
    require(sym_info.hits >= 1 && sym_info.misses >= 2,
            "full: Symbol cache stats should count lookups");
    require(sym_info.currsize >= 2, "full: Symbol currsize");
    bool unknown_threw = false;
    try {
        (void)cache_info("definitely_not_a_cache");
    } catch (const std::out_of_range&) {
        unknown_threw = true;
    }
    require(unknown_threw, "full: unknown cache name should throw out_of_range");
    std::ostringstream printed;
    print_cache(printed);
    require(printed.str().find("Symbol CacheInfo(hits=") != std::string::npos,
            "full: print_cache(ostream) missing Symbol entry");
    require(printed.str().find("maxsize=") != std::string::npos,
            "full: print_cache(ostream) missing CacheInfo fields");

    // --- Structural hash caching ------------------------------------------
    clear_cache();
    const ExprPtr h1 = Symbol::make("hash_probe");
    clear_cache();
    const ExprPtr h2 = Symbol::make("hash_probe");
    require(h1.get() != h2.get(), "hash probe symbols should be distinct nodes");
    const ExprPtr he1 = add(h1, one());
    const ExprPtr he2 = add(h2, one());
    require(he1.get() != he2.get(), "hash probe expressions should be distinct nodes");
    require(eq(he1, he2), "hash probe expressions should be equal");
    const std::size_t hash_a = he1->hash();
    const std::size_t hash_b = he2->hash();
    require(hash_a == hash_b, "equal expressions must have equal cached hashes");
    require(he1->hash() == hash_a, "repeated hash() must be stable");

    // --- Number factories --------------------------------------------------
    clear_cache();
    const ExprPtr i1 = Integer::make(123456789LL);
    const ExprPtr i2 = Integer::make(123456789LL);
    require_cached_ptr(i1, i2, "Integer::make");
    require(cache_info("Integer").hits >= 1, "Integer cache hit expected");
    const ExprPtr r1 = Rational::make(1234567LL, 7654321LL);
    const ExprPtr r2 = Rational::make(1234567LL, 7654321LL);
    require_cached_ptr(r1, r2, "Rational::make");
    require(cache_info("Rational").hits >= 1, "Rational cache hit expected");
    require(printing::sstr(r1) == "1234567/7654321", "Rational value mismatch");
    // Distinct raw fractions that normalize to the same value remain valid.
    const ExprPtr r3 = Rational::make(2LL, 4LL);
    require(eq(r3, Rational::make(1LL, 2LL)), "Rational normalization");
    require(printing::sstr(r3) == "1/2", "normalized rational mismatch");

    // --- Pow / exp / log ---------------------------------------------------
    clear_cache();
    const ExprPtr seven = Integer::make(7);
    const ExprPtr p1 = Pow::make(x, seven);
    const ExprPtr p2 = Pow::make(x, seven);
    require_cached_ptr(p1, p2, "Pow::make");
    require(cache_info("Pow").hits >= 1, "Pow cache hit expected");
    clear_cache();
    const ExprPtr l1 = log::make(x);
    const ExprPtr l2 = log::make(x);
    require_cached_ptr(l1, l2, "log::make");
    require(cache_info("log").hits >= 1, "log cache hit expected");
    clear_cache();
    const ExprPtr ex1 = exp::make(x);
    const ExprPtr ex2 = exp::make(x);
    require_cached_ptr(ex1, ex2, "exp::make");
    require(cache_info("exp").hits >= 1, "exp cache hit expected");
    bool null_log_threw = false;
    try {
        (void)log::make(ExprPtr());
    } catch (const BaseCoreError&) {
        null_log_threw = true;
    }
    require(null_log_threw, "log::make(null) must throw");

    // --- Add / Mul ---------------------------------------------------------
    clear_cache();
    const ExprPtr a1 = add(x, y);
    const ExprPtr a2 = add(x, y);
    require_cached_ptr(a1, a2, "Add::make");
    require(cache_info("Add").hits >= 1, "Add cache hit expected");
    const ExprPtr m1 = mul(x, y);
    const ExprPtr m2 = mul(x, y);
    require_cached_ptr(m1, m2, "Mul::make");
    require(cache_info("Mul").hits >= 1, "Mul cache hit expected");

    // --- Factorial / binomial family --------------------------------------
    clear_cache();
    const ExprPtr twenty = Integer::make(20);
    require_cached_ptr(factorial::make(twenty), factorial::make(twenty),
                       "factorial::make");
    require(cache_info("factorial").hits >= 1, "factorial cache hit expected");
    const ExprPtr six = Integer::make(6);
    require_cached_ptr(subfactorial::make(six), subfactorial::make(six),
                       "subfactorial::make");
    require(cache_info("subfactorial").hits >= 1,
            "subfactorial cache hit expected");
    require_cached_ptr(factorial2::make(seven), factorial2::make(seven),
                       "factorial2::make");
    require(cache_info("factorial2").hits >= 1,
            "factorial2 cache hit expected");
    require_cached_ptr(RisingFactorial::make(x, six),
                       RisingFactorial::make(x, six), "RisingFactorial::make");
    require(cache_info("RisingFactorial").hits >= 1,
            "RisingFactorial cache hit expected");
    require_cached_ptr(FallingFactorial::make(x, six),
                       FallingFactorial::make(x, six), "FallingFactorial::make");
    require(cache_info("FallingFactorial").hits >= 1,
            "FallingFactorial cache hit expected");
    require_cached_ptr(binomial::make(six, Integer::make(3)),
                       binomial::make(six, Integer::make(3)), "binomial::make");
    require(cache_info("binomial").hits >= 1, "binomial cache hit expected");

    // --- expand / options --------------------------------------------------
    const ExprPtr expand_expr = P("(x + y + 1)**4");
    clear_cache();
    const ExprPtr e1 = expand(expand_expr);
    const ExprPtr e2 = expand(expand_expr);
    require_cached_ptr(e1, e2, "expand");
    require(cache_info("expand").hits >= 1, "expand cache hit expected");
    ExpandOptions no_basic;
    no_basic.basic = false;
    const ExprPtr e3 = expand(expand_expr, no_basic);
    const ExprPtr e4 = expand(expand_expr, no_basic);
    require_cached_ptr(e3, e4, "expand(no_basic)");
    require(cache_info("expand").currsize >= 2,
            "expand option variants must use distinct keys");
    // expand_log vs expand_mul on a log node must not collide in the cache.
    const ExprPtr log_prod = log::make(mul(x, Integer::make(2)));
    const ExprPtr log_expanded = expand_log(log_prod);
    const ExprPtr mul_expanded = expand_mul(log_prod);
    require(printing::sstr(log_expanded) == "log(2) + log(x)",
            "expand_log result mismatch");
    require(eq(mul_expanded, log_prod),
            "expand_mul must leave log(2*x) unchanged");
    require(!eq(log_expanded, mul_expanded),
            "expand_log and expand_mul results must stay distinct");
    bool bad_modulus_threw = false;
    try {
        ExpandOptions bad;
        bad.has_modulus = true;
        bad.modulus = 0;
        clear_cache();
        (void)expand(expand_expr, bad);
    } catch (const BaseCoreError&) {
        bad_modulus_threw = true;
    }
    require(bad_modulus_threw, "expand with invalid modulus must throw");
    const CacheInfo bad_info = cache_info("expand");
    require(bad_info.currsize == 0,
            "failed expand must not populate the cache");

    // --- simplify and custom measure --------------------------------------
    const ExprPtr rat = P("(x**2 - 1)/(x - 1)");
    clear_cache();
    const ExprPtr s1 = simplify(rat);
    const ExprPtr s2 = simplify(rat);
    require_cached_ptr(s1, s2, "simplify");
    require(printing::sstr(s1) == "x + 1", "simplify result mismatch");
    require(cache_info("simplify").hits >= 1, "simplify cache hit expected");
    int measure_calls = 0;
    SimplifyOptions custom;
    custom.measure = [&measure_calls](const ExprPtr&) {
        ++measure_calls;
        return 1.0;
    };
    const CacheInfo before_custom = cache_info("simplify");
    (void)simplify(rat, custom);
    (void)simplify(rat, custom);
    const CacheInfo after_custom = cache_info("simplify");
    require(measure_calls > 0, "custom simplify measure should be called");
    require(after_custom.hits == before_custom.hits &&
                after_custom.misses == before_custom.misses,
            "custom simplify measure must bypass the cache");
    const ExprPtr s3 = simplify(rat);
    require(s3.get() == s1.get(),
            "default simplify entry must remain cached after custom measure");

    // --- simplify helpers --------------------------------------------------
    const ExprPtr log_sum = add(log::make(x), log::make(y));
    clear_cache();
    require_cached_ptr(logcombine(log_sum), logcombine(log_sum), "logcombine");
    require(cache_info("logcombine").hits >= 1,
            "logcombine cache hit expected");
    const ExprPtr log_force = logcombine(log_sum, true);
    (void)log_force;
    require(cache_info("logcombine").currsize >= 2,
            "logcombine force option must use a distinct key");
    clear_cache();
    require_cached_ptr(inversecombine(log::make(exp::make(x))),
                       inversecombine(log::make(exp::make(x))),
                       "inversecombine");
    require(cache_info("inversecombine").hits >= 1,
            "inversecombine cache hit expected");
    clear_cache();
    require_cached_ptr(signsimp(add(x, y)), signsimp(add(x, y)), "signsimp");
    require(cache_info("signsimp").hits >= 1, "signsimp cache hit expected");
    clear_cache();
    require_cached_ptr(powsimp(mul(x, y)), powsimp(mul(x, y)), "powsimp");
    require(cache_info("powsimp").hits >= 1, "powsimp cache hit expected");
    clear_cache();
    const ExprPtr nested_pow = pow(pow(x, Integer::make(2)), Integer::make(3));
    require_cached_ptr(powdenest(nested_pow), powdenest(nested_pow), "powdenest");
    require(cache_info("powdenest").hits >= 1, "powdenest cache hit expected");
    clear_cache();
    require_cached_ptr(radsimp(div(one(), add(one(), x))),
                       radsimp(div(one(), add(one(), x))), "radsimp");
    require(cache_info("radsimp").hits >= 1, "radsimp cache hit expected");
    clear_cache();
    const ExprPtr terms_expr = add(mul(x, y), mul(x, y));
    require_cached_ptr(factor_terms(terms_expr), factor_terms(terms_expr),
                       "factor_terms");
    require(cache_info("factor_terms").hits >= 1,
            "factor_terms cache hit expected");
    clear_cache();
    require_cached_ptr(gcd_terms(add(mul(x, y), mul(x, y))),
                       gcd_terms(add(mul(x, y), mul(x, y))), "gcd_terms");
    require(cache_info("gcd_terms").hits >= 1, "gcd_terms cache hit expected");

    // --- series ------------------------------------------------------------
    const ExprPtr exp_x = exp::make(x);
    clear_cache();
    const Series ser1 = series(exp_x, x, 6);
    const Series ser2 = series(exp_x, x, 6);
    require(ser1.order() == 6 && ser2.order() == 6, "series order mismatch");
    require_cached_ptr(ser1.removeO(), ser2.removeO(), "series removeO");
    require(cache_info("series").hits >= 1, "series cache hit expected");
    const Series ser3 = series(exp_x, x, 5);
    require(ser3.order() == 5 && !eq(ser3.removeO(), ser1.removeO()),
            "series order must be part of the cache key");
    require(cache_info("series").currsize >= 2,
            "series order variants must use distinct keys");

    // --- limits ------------------------------------------------------------
    const ExprPtr lim_expr = div(sub(pow(x, Integer::make(2)), one()),
                                 sub(x, one()));
    clear_cache();
    const ExprPtr lim1 = limit(lim_expr, x, one(), LimitDirection::Both);
    const ExprPtr lim2 = limit(lim_expr, x, one(), LimitDirection::Both);
    require_cached_ptr(lim1, lim2, "limit");
    require(printing::sstr(lim1) == "2", "limit result mismatch");
    require(cache_info("limit").hits >= 1, "limit cache hit expected");
    // Errors must not be cached.  Debug mode skips cache accounting because
    // the fresh computation throws before the cache lookup.
    if (!cache_debug()) {
        const ExprPtr divergent = div(one(), x);
        const CacheInfo before_err = cache_info("limit");
        for (int i = 0; i < 2; ++i) {
            bool threw = false;
            try {
                (void)limit(divergent, x, zero(), LimitDirection::Both);
            } catch (const LimitError&) {
                threw = true;
            }
            require(threw, "limit(1/x, x, 0) must throw LimitError");
        }
        const CacheInfo after_err = cache_info("limit");
        require(after_err.currsize == before_err.currsize,
                "failed limit must not be stored in the cache");
        require(after_err.misses == before_err.misses + 2,
                "failed limit should be recomputed on every call");
    }

    // --- integrals ---------------------------------------------------------
    const ExprPtr x_sq = pow(x, Integer::make(2));
    const ExprPtr x_neg = pow(x, Integer::make(-1));
    clear_cache();
    require_cached_ptr(integrate(x_sq, x), integrate(x_sq, x), "integrate");
    require(printing::sstr(integrate(x_sq, x)) == "x**3/3",
            "integrate polynomial mismatch");
    require(cache_info("integrate").hits >= 1, "integrate cache hit expected");
    clear_cache();
    require_cached_ptr(integrate_rational(x_neg, x),
                       integrate_rational(x_neg, x), "integrate_rational");
    require(cache_info("integrate_rational").hits >= 1,
            "integrate_rational cache hit expected");
    clear_cache();
    require_cached_ptr(integrate_definite(x, x, zero(), one()),
                       integrate_definite(x, x, zero(), one()),
                       "integrate_definite");
    require(printing::sstr(integrate_definite(x, x, zero(), one())) == "1/2",
            "integrate_definite mismatch");
    require(cache_info("integrate_definite").hits >= 1,
            "integrate_definite cache hit expected");

    // --- solve -------------------------------------------------------------
    clear_cache();
    const ExprPtr z = Symbol::make("z");
    const ExprPtr quad = sub(pow(z, Integer::make(2)), one());
    const std::vector<ExprPtr> sol1 = solve(quad, z);
    const std::vector<ExprPtr> sol2 = solve(quad, z);
    require(sol1.size() == 2 && sol2.size() == 2, "solve solution count");
    for (std::size_t i = 0; i < sol1.size(); ++i) {
        require_cached_ptr(sol1[i], sol2[i], "solve element");
    }
    require(cache_info("solve").hits >= 1, "solve cache hit expected");
    const std::vector<ExprPtr> sol3 = solve(quad);
    require(sol3.size() == 2 && eq(sol3[0], sol1[0]) && eq(sol3[1], sol1[1]),
            "solve(equation) should match solve(equation, symbol)");
    require(cache_info("solve").hits >= 2,
            "solve(equation) should reuse the (equation, symbol) cache");

    // --- evalf -------------------------------------------------------------
    clear_cache();
    const ExprPtr v1 = evalf(pi(), 40);
    const ExprPtr v2 = evalf(pi(), 40);
    require_cached_ptr(v1, v2, "evalf");
    require(cache_info("evalf").hits >= 1, "evalf cache hit expected");
    const ExprPtr v3 = N(pi(), 40);
    require(v3.get() == v1.get(), "N() should reuse evalf cache");
    const ExprPtr v4 = evalf(pi(), 30);
    require(v4.get() != v1.get(), "evalf precision must be part of the key");
    require(cache_info("evalf").currsize >= 2,
            "evalf precision variants must be distinct entries");

    // --- clear_cache resets state and forces recomputation -----------------
    const ExprPtr before_clear = expand(expand_expr);
    clear_cache();
    const CacheInfo cleared = cache_info("expand");
    require(cleared.hits == 0 && cleared.misses == 0 &&
                cleared.currsize == 0,
            "clear_cache must reset hits/misses/currsize");
    const ExprPtr after_clear = expand(expand_expr);
    require(after_clear.get() != before_clear.get(),
            "after clear_cache expand must recompute a fresh node");
    require(eq(after_clear, before_clear),
            "recomputed expand result must stay structurally equal");

    // Every cache exercised by this full test must be covered by the static
    // C++ cache name -> SymPy function mapping, and vice versa.
    const std::vector<std::string> registered = cache_names();
    const std::vector<std::string> mapped = sympy_cache_mapping_names();
    require(registered.size() == mapped.size(),
            "full: registered cache count must match mapping count");
    for (std::size_t i = 0; i < registered.size(); ++i) {
        (void)sympy_cache_mapping(registered[i]);
        bool found = false;
        for (std::size_t j = 0; j < mapped.size(); ++j) {
            if (mapped[j] == registered[i]) found = true;
        }
        require(found, "full: registered cache missing from mapping");
    }
}

}  // namespace

int main() {
    try {
        // Trigger configuration parsing first: invalid env values throw here
        // and make the invalid-config CTest variants exit non-zero.
        const bool enabled = cache_enabled();
        const bool debug = cache_debug();
        const std::string use_env = env_string("SYMCPP_USE_CACHE", "yes");
        const std::string size_env = env_string("SYMCPP_CACHE_SIZE", "1000");
        if (use_env == "debug") {
            require(debug, "debug env should enable debug mode");
        } else if (use_env == "no" || size_env == "0") {
            require(!enabled, "no/0 env should disable caching");
        } else {
            require(enabled, "yes env should enable caching");
        }
        test_mapping();
        if (!enabled) {
            test_disabled();
        } else if (use_env == "debug") {
            test_debug_validation();
        } else if (size_env == "3") {
            test_small_lru();
        } else {
            test_full_api();
        }
        std::printf("cache_api_test passed (enabled=%d debug=%d)\n",
                    enabled ? 1 : 0, debug ? 1 : 0);
        return 0;
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "cache_api_test failed: %s\n", ex.what());
        return 2;
    }
}
