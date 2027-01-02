// Boundary tests for the SymPy-style cache framework and null-argument
// hardening of cached entry points.
#include "symcpp/core/cache.hpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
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
    if (!condition) throw std::runtime_error("boundary test failed: " + message);
}

template <typename Exception, typename F>
void require_throws(F fn, const std::string& message) {
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (...) {
        throw std::runtime_error("boundary test failed: " + message +
                                 " (wrong exception type)");
    }
    throw std::runtime_error("boundary test failed: " + message +
                             " (did not throw)");
}

std::string env_string(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string(fallback);
}

ExprPtr P(const std::string& text) { return parsing::parse_expr(text); }

std::size_t expected_maxsize_from_env() {
    const std::string size_env = env_string("SYMCPP_CACHE_SIZE", "1000");
    if (size_env == "None" || size_env == "none") {
        return detail::kUnboundedCache;
    }
    if (size_env == "1") return 1;
    if (size_env == "+2") return 2;
    return 1000;
}

void test_mapping_before_registration() {
    // Mapping is static and must work before any cache object is lazily
    // registered.
    require(cache_names().empty(),
            "mapping: no cache should be registered before first use");
    require(sympy_cache_mapping_names().size() == 31,
            "mapping: expected 31 static names");
    const SympyCacheMapping symbol = sympy_cache_mapping("Symbol");
    require(symbol.direct_cacheit &&
                symbol.sympy_function ==
                    "sympy.core.symbol.Symbol.__xnew_cached_",
            "mapping: Symbol entry should be available before use");
    require(cache_names().empty(),
            "mapping: lookup must not lazily register caches");
}

void test_memo_cache_units() {
    typedef detail::MemoCache<int, std::string, std::hash<int> > IntStringCache;
    IntStringCache cache("boundary_memo_probe");
    const CacheInfo initial = cache.cache_info();
    require(initial.hits == 0 && initial.misses == 0 &&
                initial.currsize == 0,
            "memo: new cache must be empty");
    require(initial.maxsize == expected_maxsize_from_env(),
            "memo: maxsize should match SYMCPP_CACHE_SIZE");

    std::string out;
    require(!cache.get(7, out), "memo: empty cache get must miss");
    require(cache.cache_info().misses == 1,
            "memo: miss should increment misses");

    if (initial.maxsize == detail::kUnboundedCache) {
        const int count = 1200;
        for (int i = 0; i < count; ++i) {
            cache.put(i, "v" + std::to_string(i));
        }
        require(cache.cache_info().currsize ==
                    static_cast<std::size_t>(count),
                "memo: unbounded cache must retain all entries");
        require(cache.get(0, out) && out == "v0",
                "memo: oldest entry must remain in unbounded cache");
        require(cache.get(1199, out) && out == "v1199",
                "memo: newest entry must remain in unbounded cache");
        const std::string report = format_cache();
        require(report.find("boundary_memo_probe CacheInfo(") !=
                    std::string::npos &&
                    report.find("maxsize=None") != std::string::npos,
                "memo: unbounded print_cache should show maxsize=None");
    } else if (initial.maxsize > 0) {
        const std::size_t cap = initial.maxsize;
        const std::size_t insert_count = cap + 5;
        for (std::size_t i = 0; i < insert_count; ++i) {
            cache.put(static_cast<int>(i), "v" + std::to_string(i));
        }
        require(cache.cache_info().currsize == cap,
                "memo: finite cache must stay bounded at maxsize");
        for (std::size_t i = 0; i < 5; ++i) {
            require(!cache.get(static_cast<int>(i), out),
                    "memo: oldest entries should have been evicted");
        }
        for (std::size_t i = insert_count - cap; i < insert_count; ++i) {
            require(cache.get(static_cast<int>(i), out) &&
                        out == "v" + std::to_string(i),
                    "memo: newest entries should remain cached");
        }

        // Updating an existing key must refresh its recency and value.
        cache.cache_clear();
        require(cache.cache_info().currsize == 0 &&
                    cache.cache_info().hits == 0 &&
                    cache.cache_info().misses == 0,
                "memo: cache_clear must reset size and counters");
        if (cap >= 2) {
            for (std::size_t i = 1; i <= cap; ++i) {
                cache.put(static_cast<int>(i), "v" + std::to_string(i));
            }
            cache.put(1, "one-updated");
            require(cache.cache_info().currsize == cap,
                    "memo: updating existing key must not grow cache");
            cache.put(static_cast<int>(cap + 1), "new");
            require(cache_info("boundary_memo_probe").currsize == cap,
                    "memo: inserting at capacity must keep size bounded");
            require(cache.get(1, out) && out == "one-updated",
                    "memo: updated key should stay and hold new value");
            require(!cache.get(2, out),
                    "memo: least recently used key should be evicted");
            require(cache.get(static_cast<int>(cap + 1), out) &&
                        out == "new",
                    "memo: newly inserted key should be cached");
        } else {
            cache.put(1, "one");
            cache.put(1, "one-updated");
            require(cache.cache_info().currsize == 1,
                    "memo: size-1 cache must keep a single entry");
            require(cache.get(1, out) && out == "one-updated",
                    "memo: size-1 cache should keep updated value");
            cache.put(2, "two");
            require(!cache.get(1, out),
                    "memo: size-1 cache must evict old key");
            require(cache.get(2, out) && out == "two",
                    "memo: size-1 cache must keep new key");
        }
    }

    // Exceptions during compute must not be cached.
    typedef detail::MemoCache<int, int, std::hash<int> > IntIntCache;
    IntIntCache call_cache("boundary_call_probe");
    int calls = 0;
    require_throws<std::runtime_error>(
        [&]() {
            (void)detail::cached_call(call_cache, 7, [&]() -> int {
                ++calls;
                if (calls == 1) throw std::runtime_error("compute failed");
                return 42;
            });
        },
        "memo: compute exception should propagate");
    require(calls == 1, "memo: failed compute should run once");
    require(call_cache.cache_info().currsize == 0,
            "memo: failed compute must not populate cache");
    const int v1 = detail::cached_call(call_cache, 7, [&]() -> int {
        ++calls;
        return 42;
    });
    const int v2 = detail::cached_call(call_cache, 7, [&]() -> int {
        ++calls;
        return 99;
    });
    require(v1 == 42 && v2 == 42 && calls == 2,
            "memo: successful compute should be reused");
    // The failed attempt also counted as a miss (same as functools.lru_cache).
    require(call_cache.cache_info().hits == 1 &&
                call_cache.cache_info().misses == 2,
            "memo: cached_call should count misses and hits");
}

void check_option_isolation(
    const std::string& cache_name,
    const std::vector<std::function<ExprPtr()> >& variants,
    const std::string& label) {
    require(!variants.empty(), label + ": no variants supplied");
    std::vector<std::string> expected;
    expected.reserve(variants.size());
    for (std::size_t i = 0; i < variants.size(); ++i) {
        clear_cache();
        expected.push_back(printing::sstr(variants[i]()));
    }
    clear_cache();
    const std::size_t cap = expected_maxsize_from_env();
    // Populate in reverse order so any key collision shows a wrong value.
    for (std::size_t k = 0; k < variants.size(); ++k) {
        const std::size_t i = variants.size() - 1 - k;
        const ExprPtr result = variants[i]();
        require(printing::sstr(result) == expected[i],
                label + ": cached result mismatch for variant " +
                    std::to_string(i));
        const CacheInfo info = cache_info(cache_name);
        if (cap == detail::kUnboundedCache || cap >= variants.size()) {
            require(info.currsize == k + 1,
                    label + ": variant " + std::to_string(i) +
                        " must have a distinct cache key (currsize " +
                        std::to_string(info.currsize) + ", expected " +
                        std::to_string(k + 1) + ")");
        } else {
            require(info.currsize <= cap,
                    label + ": cache size must stay bounded");
        }
    }
    std::size_t hit_end = variants.size();
    if (cap != detail::kUnboundedCache && cap < variants.size()) {
        hit_end = cap;
    }
    for (std::size_t i = 0; i < hit_end; ++i) {
        const CacheInfo before = cache_info(cache_name);
        (void)variants[i]();
        const CacheInfo after = cache_info(cache_name);
        require(after.hits == before.hits + 1,
                label + ": repeated option call should hit the cache");
    }
}

void test_option_key_isolation() {
    const ExprPtr x = Symbol::make("boundary_x");
    const ExprPtr y = Symbol::make("boundary_y");
    const ExprPtr expr = expand(pow(add(x, one()), Integer::make(2)));

    // ExpandOptions: all 16 fields must be part of the key.
    std::vector<ExpandOptions> expand_options;
    ExpandOptions base_expand;
    expand_options.push_back(base_expand);
    bool ExpandOptions::*bool_fields[] = {
        &ExpandOptions::deep,        &ExpandOptions::power_base,
        &ExpandOptions::power_exp,   &ExpandOptions::mul,
        &ExpandOptions::log,         &ExpandOptions::multinomial,
        &ExpandOptions::basic,       &ExpandOptions::func,
        &ExpandOptions::force,       &ExpandOptions::factor,
        &ExpandOptions::exact,       &ExpandOptions::frac,
        &ExpandOptions::numer,       &ExpandOptions::denom,
    };
    for (std::size_t i = 0;
         i < sizeof(bool_fields) / sizeof(bool_fields[0]); ++i) {
        ExpandOptions opt;
        opt.*bool_fields[i] = !(opt.*bool_fields[i]);
        expand_options.push_back(opt);
    }
    ExpandOptions modulus_opt;
    modulus_opt.has_modulus = true;
    modulus_opt.modulus = 2;
    expand_options.push_back(modulus_opt);
    ExpandOptions modulus_only;
    modulus_only.modulus = 5;
    expand_options.push_back(modulus_only);
    require(expand_options.size() == 17,
            "expand: expected 17 distinct option variants");
    std::vector<std::function<ExprPtr()> > expand_variants;
    for (std::size_t i = 0; i < expand_options.size(); ++i) {
        const ExpandOptions opt = expand_options[i];
        expand_variants.push_back(
            [expr, opt]() { return expand(expr, opt); });
    }
    check_option_isolation("expand", expand_variants, "expand");

    // Specific expand option semantics.
    const ExprPtr exp_sum = exp::make(add(x, y));
    ExpandOptions no_power_exp;
    no_power_exp.power_exp = false;
    const std::string no_power_exp_str =
        printing::sstr(expand(exp_sum, no_power_exp));
    require(no_power_exp_str == "exp(boundary_x + boundary_y)",
            "expand: power_exp=false should keep exp(x + y), got " +
                no_power_exp_str);
    const std::string default_exp_str = printing::sstr(expand(exp_sum));
    require(default_exp_str == "exp(boundary_x)*exp(boundary_y)",
            "expand: default should split exp(x + y), got " +
                default_exp_str);

    // PowsimpOptions: combine x deep x force = 12 variants.
    const ExprPtr pow_expr = mul(x, y);
    std::vector<std::function<ExprPtr()> > powsimp_variants;
    const PowsimpCombine combines[] = {PowsimpCombine::All,
                                       PowsimpCombine::Exp,
                                       PowsimpCombine::Base};
    for (std::size_t c = 0; c < 3; ++c) {
        for (int deep = 0; deep <= 1; ++deep) {
            for (int force = 0; force <= 1; ++force) {
                PowsimpOptions opt;
                opt.combine = combines[c];
                opt.deep = (deep != 0);
                opt.force = (force != 0);
                powsimp_variants.push_back(
                    [pow_expr, opt]() { return powsimp(pow_expr, opt); });
            }
        }
    }
    require(powsimp_variants.size() == 12,
            "powsimp: expected 12 option variants");
    check_option_isolation("powsimp", powsimp_variants, "powsimp");

    // powdenest: force false/true.
    const ExprPtr sqrt_xy = pow(mul(x, y), Rational::make(1, 2));
    std::vector<std::function<ExprPtr()> > powdenest_variants;
    powdenest_variants.push_back(
        [sqrt_xy]() { return powdenest(sqrt_xy, false); });
    powdenest_variants.push_back(
        [sqrt_xy]() { return powdenest(sqrt_xy, true); });
    check_option_isolation("powdenest", powdenest_variants, "powdenest");

    // SimplifyOptions: ratio x rational x inverse x doit = 16 variants.
    const ExprPtr rat_expr = P("(x**2 - 1)/(x - 1)");
    std::vector<std::function<ExprPtr()> > simplify_variants;
    const SimplifyRational rationals[] = {SimplifyRationalFalse,
                                         SimplifyRationalTrue};
    for (int ri = 0; ri < 2; ++ri) {
        for (int ra = 0; ra < 2; ++ra) {
            for (int inv = 0; inv <= 1; ++inv) {
                for (int doit = 0; doit <= 1; ++doit) {
                    SimplifyOptions opt;
                    opt.ratio = (ri == 0) ? 1.7 : 2.5;
                    opt.rational = rationals[ra];
                    opt.inverse = (inv != 0);
                    opt.doit = (doit != 0);
                    simplify_variants.push_back(
                        [rat_expr, opt]() { return simplify(rat_expr, opt); });
                }
            }
        }
    }
    require(simplify_variants.size() == 16,
            "simplify: expected 16 option variants");
    check_option_isolation("simplify", simplify_variants, "simplify");

    // radsimp: symbolic x max_terms.
    const ExprPtr rad_expr = div(one(), add(one(), sqrt(Integer::make(2))));
    std::vector<std::function<ExprPtr()> > radsimp_variants;
    const bool symbolic_values[] = {false, true};
    const int max_terms_values[] = {0, 4};
    for (int s = 0; s < 2; ++s) {
        for (int m = 0; m < 2; ++m) {
            const bool symbolic = symbolic_values[s];
            const int max_terms = max_terms_values[m];
            radsimp_variants.push_back([rad_expr, symbolic, max_terms]() {
                return radsimp(rad_expr, symbolic, max_terms);
            });
        }
    }
    check_option_isolation("radsimp", radsimp_variants, "radsimp");

    // factor_terms: radical x clear x fraction x sign = 16 variants.
    const ExprPtr ft_expr = P("x*y + x*z");
    std::vector<std::function<ExprPtr()> > ft_variants;
    for (int r = 0; r <= 1; ++r) {
        for (int c = 0; c <= 1; ++c) {
            for (int f = 0; f <= 1; ++f) {
                for (int s = 0; s <= 1; ++s) {
                    ft_variants.push_back([ft_expr, r, c, f, s]() {
                        return factor_terms(ft_expr, r != 0, c != 0,
                                            f != 0, s != 0);
                    });
                }
            }
        }
    }
    check_option_isolation("factor_terms", ft_variants, "factor_terms");

    // gcd_terms: isprimitive x clear x fraction = 8 variants.
    const ExprPtr gt_expr = P("x + y");
    std::vector<std::function<ExprPtr()> > gt_variants;
    for (int p = 0; p <= 1; ++p) {
        for (int c = 0; c <= 1; ++c) {
            for (int f = 0; f <= 1; ++f) {
                gt_variants.push_back([gt_expr, p, c, f]() {
                    return gcd_terms(gt_expr, p != 0, c != 0, f != 0);
                });
            }
        }
    }
    check_option_isolation("gcd_terms", gt_variants, "gcd_terms");

    // series order key.
    const ExprPtr exp_x = exp::make(x);
    std::vector<std::function<ExprPtr()> > series_variants;
    series_variants.push_back(
        [exp_x, x]() { return series(exp_x, x, 4).removeO(); });
    series_variants.push_back(
        [exp_x, x]() { return series(exp_x, x, 6).removeO(); });
    check_option_isolation("series", series_variants, "series");

    // limit direction key.
    const ExprPtr lim_expr = P("(x**2 - 1)/(x - 1)");
    std::vector<std::function<ExprPtr()> > limit_variants;
    limit_variants.push_back([lim_expr, x]() {
        return limit(lim_expr, x, one(), LimitDirection::Both);
    });
    limit_variants.push_back([lim_expr, x]() {
        return limit(lim_expr, x, one(), LimitDirection::Left);
    });
    limit_variants.push_back([lim_expr, x]() {
        return limit(lim_expr, x, one(), LimitDirection::Right);
    });
    check_option_isolation("limit", limit_variants, "limit");

    // integrate_definite lower/upper key.
    const ExprPtr x_sq = pow(x, Integer::make(2));
    std::vector<std::function<ExprPtr()> > definite_variants;
    definite_variants.push_back([x_sq, x]() {
        return integrate_definite(x_sq, x, zero(), one());
    });
    definite_variants.push_back([x_sq, x]() {
        return integrate_definite(x_sq, x, zero(), Integer::make(2));
    });
    definite_variants.push_back([x_sq, x]() {
        return integrate_definite(x_sq, x, one(), Integer::make(2));
    });
    check_option_isolation("integrate_definite", definite_variants,
                           "integrate_definite");

    // evalf precision / maxn / chop / strict keys.
    const ExprPtr pi_expr = pi();
    std::vector<std::function<ExprPtr()> > evalf_variants;
    for (int nidx = 0; nidx < 2; ++nidx) {
        for (int midx = 0; midx < 2; ++midx) {
            for (int ch = 0; ch <= 1; ++ch) {
                for (int st = 0; st <= 1; ++st) {
                    const int n = nidx == 0 ? 15 : 25;
                    const int maxn = midx == 0 ? 100 : 200;
                    evalf_variants.push_back([pi_expr, n, maxn, ch, st]() {
                        return evalf(pi_expr, n, maxn, ch != 0, st != 0);
                    });
                }
            }
        }
    }
    check_option_isolation("evalf", evalf_variants, "evalf");
}

void test_local_cache_unregisters() {
    // Automatic-storage MemoCache instances must unregister on destruction,
    // otherwise later global operations would dereference freed memory.
    const std::vector<std::string> names = cache_names();
    for (std::size_t i = 0; i < names.size(); ++i) {
        require(names[i] != "boundary_memo_probe" &&
                    names[i] != "boundary_call_probe",
                "local cache: destroyed cache must not remain registered");
    }
    require(format_cache().find("boundary_memo_probe") == std::string::npos,
            "local cache: print_cache must not contain destroyed cache");
    clear_cache();
    require(cache_names().size() == names.size(),
            "local cache: clear_cache must not crash or drop entries");
}

void test_pointer_identity_boundary() {
    // Documented cache-key boundary: structurally equal but independently
    // allocated nodes do not share cache entries.
    clear_cache();
    const ExprPtr s1 = Symbol::make("boundary_equiv");
    clear_cache();
    const ExprPtr s2 = Symbol::make("boundary_equiv");
    require(s1.get() != s2.get(), "identity: cleared symbol is a new node");
    require(eq(s1, s2), "identity: cleared symbols remain equal");
    clear_cache();
    const ExprPtr r1 = simplify(s1);
    const ExprPtr r2 = simplify(s2);
    require(eq(r1, r2), "identity: simplification results remain equal");
    const CacheInfo simplify_info = cache_info("simplify");
    const std::size_t expected_entries =
        (simplify_info.maxsize == detail::kUnboundedCache ||
         simplify_info.maxsize >= 2)
            ? 2
            : 1;
    require(simplify_info.currsize == expected_entries,
            "identity: pointer-keyed cache should have two entries (or one "
            "when capacity is 1)");
}

void test_cache_clear_boundaries() {
    clear_cache();
    clear_cache();
    const std::vector<std::string> names = cache_names();
    require(!names.empty(), "clear: caches should have been registered");
    for (std::size_t i = 1; i < names.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            require(names[i] != names[j],
                    "clear: cache names must be unique");
        }
    }
    for (std::size_t i = 0; i < names.size(); ++i) {
        const CacheInfo info = cache_info(names[i]);
        require(info.currsize == 0 && info.hits == 0 && info.misses == 0,
                "clear: repeated clear_cache should zero all stats");
    }
    const std::string report = format_cache();
    require(report.find("CacheInfo(") != std::string::npos,
            "clear: format_cache should contain CacheInfo entries");
    require(report.empty() || report[report.size() - 1] == '\n',
            "clear: format_cache lines should end with newline");
}

void test_null_boundaries() {
    const ExprPtr x = Symbol::make("boundary_null_x");
    const ExprPtr y = Symbol::make("boundary_null_y");
    const ExprPtr exp_x = exp::make(x);
    const ExprPtr rat = div(one(), add(one(), sqrt(Integer::make(2))));
    const ExprPtr pi_expr = pi();

    require_throws<BaseCoreError>(
        []() { (void)expand(ExprPtr()); }, "expand(null)");
    require_throws<BaseCoreError>(
        []() { (void)simplify(ExprPtr()); }, "simplify(null)");
    require_throws<BaseCoreError>(
        []() { (void)logcombine(ExprPtr()); }, "logcombine(null)");
    require_throws<BaseCoreError>(
        []() { (void)inversecombine(ExprPtr()); },
        "inversecombine(null)");
    require_throws<BaseCoreError>(
        []() { (void)signsimp(ExprPtr()); }, "signsimp(null)");
    require_throws<BaseCoreError>(
        []() { (void)powsimp(ExprPtr()); }, "powsimp(null)");
    require_throws<BaseCoreError>(
        []() { (void)powdenest(ExprPtr()); }, "powdenest(null)");
    require_throws<BaseCoreError>(
        []() { (void)radsimp(ExprPtr()); }, "radsimp(null)");
    require_throws<BaseCoreError>(
        []() { (void)clear_coefficients(ExprPtr()); },
        "clear_coefficients(null)");
    require_throws<BaseCoreError>(
        [x]() { (void)clear_coefficients(x, ExprPtr()); },
        "clear_coefficients(expr, null)");
    require_throws<BaseCoreError>(
        []() { (void)fraction(ExprPtr()); }, "fraction(null)");
    require_throws<BaseCoreError>(
        []() { (void)numer(ExprPtr()); }, "numer(null)");
    require_throws<BaseCoreError>(
        []() { (void)denom(ExprPtr()); }, "denom(null)");
    require_throws<BaseCoreError>(
        []() { (void)collect_sqrt(ExprPtr()); }, "collect_sqrt(null)");
    require_throws<BaseCoreError>(
        []() { (void)collect_sqrt_unevaluated(ExprPtr()); },
        "collect_sqrt_unevaluated(null)");
    require_throws<BaseCoreError>(
        []() { (void)split_surds(ExprPtr()); }, "split_surds(null)");
    require_throws<BaseCoreError>(
        []() { (void)rad_rationalize(ExprPtr(), ExprPtr()); },
        "rad_rationalize(null, null)");
    require_throws<BaseCoreError>(
        []() { (void)collect(ExprPtr(), Symbol::make("z")); },
        "collect(null, z)");
    require_throws<BaseCoreError>(
        [x]() { (void)collect(x, ExprPtr()); }, "collect(x, null)");
    require_throws<BaseCoreError>(
        []() { (void)collect_dict(ExprPtr(), Symbol::make("z")); },
        "collect_dict(null, z)");
    require_throws<BaseCoreError>(
        [x]() { (void)collect_dict(x, ExprPtr()); },
        "collect_dict(x, null)");
    require_throws<BaseCoreError>(
        []() { (void)rcollect(ExprPtr(), Symbol::make("z")); },
        "rcollect(null, z)");
    require_throws<BaseCoreError>(
        [x]() { (void)rcollect(x, ExprPtr()); }, "rcollect(x, null)");
    require_throws<BaseCoreError>(
        []() { (void)collect_const(ExprPtr()); }, "collect_const(null)");
    require_throws<BaseCoreError>(
        [x]() { (void)collect_const(x, ExprPtr()); },
        "collect_const(x, null)");
    std::vector<ExprPtr> null_syms;
    null_syms.push_back(x);
    null_syms.push_back(ExprPtr());
    require_throws<BaseCoreError>(
        [x, null_syms]() { (void)collect(x, null_syms); },
        "collect(x, [x, null])");
    require_throws<BaseCoreError>(
        [x, null_syms]() { (void)collect_dict(x, null_syms); },
        "collect_dict(x, [x, null])");
    require_throws<BaseCoreError>(
        [x, null_syms]() { (void)rcollect(x, null_syms); },
        "rcollect(x, [x, null])");
    require_throws<BaseCoreError>(
        [x, null_syms]() { (void)collect_const(x, null_syms); },
        "collect_const(x, [x, null])");
    require_throws<BaseCoreError>(
        []() { (void)evalf(ExprPtr()); }, "evalf(null)");

    require_throws<IntegralError>(
        [x]() { (void)integrate(ExprPtr(), x); }, "integrate(null, x)");
    require_throws<IntegralError>(
        []() { (void)integrate(Symbol::make("x"), ExprPtr()); },
        "integrate(x, null)");
    require_throws<IntegralError>(
        [x]() { (void)integrate_rational(ExprPtr(), x); },
        "integrate_rational(null, x)");
    require_throws<IntegralError>(
        []() { (void)integrate_rational(Symbol::make("x"), ExprPtr()); },
        "integrate_rational(x, null)");
    require_throws<IntegralError>(
        [x]() {
            (void)integrate_definite(ExprPtr(), x, zero(), one());
        },
        "integrate_definite(null, x, 0, 1)");
    require_throws<IntegralError>(
        []() {
            (void)integrate_definite(Symbol::make("x"), ExprPtr(), zero(),
                                     one());
        },
        "integrate_definite(x, null, 0, 1)");
    require_throws<IntegralError>(
        [x]() {
            (void)integrate_definite(x, x, ExprPtr(), one());
        },
        "integrate_definite(x, x, null, 1)");

    require_throws<LimitError>(
        [x]() { (void)limit(ExprPtr(), x, zero()); }, "limit(null, x, 0)");
    require_throws<LimitError>(
        []() { (void)limit(Symbol::make("x"), ExprPtr(), zero()); },
        "limit(x, null, 0)");
    require_throws<LimitError>(
        []() { (void)limit(Symbol::make("x"), Symbol::make("x"), ExprPtr()); },
        "limit(x, x, null)");

    require_throws<std::invalid_argument>(
        [x]() { (void)series(ExprPtr(), x, 6); }, "series(null, x, 6)");
    require_throws<std::invalid_argument>(
        [exp_x]() { (void)series(exp_x, ExprPtr(), 6); },
        "series(exp(x), null, 6)");
    require_throws<SeriesError>(
        [exp_x, x]() { (void)series(exp_x, x, 0); },
        "series(exp(x), x, 0)");
    require_throws<SeriesError>(
        [exp_x, x]() { (void)series(exp_x, x, -5); },
        "series(exp(x), x, -5)");
    require_throws<std::invalid_argument>(
        [x]() { (void)solve(ExprPtr(), x); }, "solve(null, x)");
    require_throws<std::invalid_argument>(
        []() { (void)solve(Symbol::make("x"), ExprPtr()); },
        "solve(x, null)");
    require_throws<std::invalid_argument>(
        []() { (void)solve(ExprPtr()); }, "solve(null)");

    // Documented non-throwing boundary behavior.
    require(!gcd_terms(ExprPtr()), "gcd_terms(null) should return null");
    require(!factor_terms(ExprPtr()), "factor_terms(null) should return null");
    require(count_ops(ExprPtr()) == 0, "count_ops(null) should return 0");

    // Null failures must not populate the cache with a bogus value or
    // increment cache statistics.
    clear_cache();
    (void)simplify(x);
    clear_cache();
    const CacheInfo before_simplify = cache_info("simplify");
    require_throws<BaseCoreError>(
        []() { (void)simplify(ExprPtr()); }, "simplify(null) repeated");
    const CacheInfo after_simplify = cache_info("simplify");
    require(after_simplify.currsize == before_simplify.currsize &&
                after_simplify.hits == before_simplify.hits &&
                after_simplify.misses == before_simplify.misses,
            "null: simplify failure must not touch cache stats");

    clear_cache();
    (void)integrate_rational(x, x);
    clear_cache();
    const CacheInfo before_int = cache_info("integrate_rational");
    require_throws<IntegralError>(
        [x]() { (void)integrate_rational(ExprPtr(), x); },
        "integrate_rational(null, x) repeated");
    const CacheInfo after_int = cache_info("integrate_rational");
    require(after_int.currsize == before_int.currsize &&
                after_int.hits == before_int.hits &&
                after_int.misses == before_int.misses,
            "null: integrate_rational failure must not touch cache stats");

    // Constructor failures must not poison constructor caches.
    clear_cache();
    const ExprPtr half = Rational::make(1, 2);
    (void)half;
    clear_cache();
    const CacheInfo before_rational = cache_info("Rational");
    bool threw = false;
    try {
        (void)Rational::make(1, 0);
    } catch (const std::exception&) {
        threw = true;
    }
    require(threw, "null: Rational(1, 0) must throw");
    const CacheInfo after_rational = cache_info("Rational");
    require(after_rational.currsize == before_rational.currsize &&
                after_rational.hits == before_rational.hits &&
                after_rational.misses == before_rational.misses,
            "null: failed Rational construction must not touch cache stats");

    threw = false;
    clear_cache();
    (void)exp::make(x);
    clear_cache();
    const CacheInfo before_exp = cache_info("exp");
    try {
        (void)exp::make(ExprPtr());
    } catch (const std::exception&) {
        threw = true;
    }
    require(threw, "null: exp::make(null) must throw");
    const CacheInfo after_exp = cache_info("exp");
    require(after_exp.currsize == before_exp.currsize &&
                after_exp.hits == before_exp.hits &&
                after_exp.misses == before_exp.misses,
            "null: failed exp construction must not touch cache stats");

    // Invalid option values and non-null-argument boundaries.
    require_throws<BaseCoreError>(
        [x]() { (void)powsimp(x, std::string("bad")); },
        "powsimp bad combine keyword");
    require_throws<BaseCoreError>(
        []() { (void)powsimp(ExprPtr(), std::string("bad")); },
        "powsimp(null, bad)");
    (void)radsimp(rat, true, 0);
    (void)radsimp(rat, true, -1);
    (void)radsimp(x, false, 4);
    (void)powsimp(x, std::string("all"), true, true);
    (void)evalf(pi_expr, 0);
    (void)evalf(pi_expr, -1);
    (void)evalf(pi_expr, 1, -1);
    (void)limit(x, x, zero());
    (void)series(exp_x, x, 6);
}

}  // namespace

int main() {
    try {
        // Trigger configuration parsing first: invalid env values throw here
        // and make invalid-config CTest variants exit non-zero.
        const bool enabled = cache_enabled();
        require(enabled, "boundary: expected cache enabled in this variant");
        require(!cache_debug(), "boundary: debug mode not used here");

        test_mapping_before_registration();
        test_memo_cache_units();
        test_local_cache_unregisters();
        test_option_key_isolation();
        test_pointer_identity_boundary();
        test_null_boundaries();
        test_cache_clear_boundaries();

        std::printf("cache_boundary_test passed\n");
        return 0;
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "cache_boundary_test failed: %s\n", ex.what());
        return 2;
    }
}
