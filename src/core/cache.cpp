// SymC++ core/cache.cpp
// Registry and configuration for symcpp/core/cache.hpp.
#include "symcpp/core/cache.hpp"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>

namespace symcpp {
namespace detail {

namespace {

std::string lower_ascii(const std::string& s) {
    std::string out(s);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(
            std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

std::string env_or(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    if (!value) return std::string(fallback);
    return std::string(value);
}

CacheConfig parse_cache_config() {
    const std::string use = lower_ascii(env_or("SYMCPP_USE_CACHE", "yes"));
    CacheMode mode;
    if (use == "yes") {
        mode = CacheMode::Yes;
    } else if (use == "no") {
        mode = CacheMode::No;
    } else if (use == "debug") {
        mode = CacheMode::Debug;
    } else {
        throw std::runtime_error(
            "unrecognized value for SYMCPP_USE_CACHE: " + use);
    }

    const std::string size_str = env_or("SYMCPP_CACHE_SIZE", "1000");
    std::size_t maxsize = 1000;
    if (lower_ascii(size_str) == "none") {
        maxsize = kUnboundedCache;
    } else {
        if (size_str.empty()) {
            throw std::runtime_error(
                "SYMCPP_CACHE_SIZE must be a valid integer or None. Got: " +
                size_str);
        }
        std::size_t i = 0;
        while (i < size_str.size() &&
               std::isspace(static_cast<unsigned char>(size_str[i]))) {
            ++i;
        }
        if (i == size_str.size() || size_str[i] == '-') {
            throw std::runtime_error(
                "SYMCPP_CACHE_SIZE must be a valid integer or None. Got: " +
                size_str);
        }
        errno = 0;
        char* end = nullptr;
        unsigned long long parsed = std::strtoull(size_str.c_str() + i, &end, 10);
        if (errno == ERANGE || end == size_str.c_str() + i) {
            throw std::runtime_error(
                "SYMCPP_CACHE_SIZE must be a valid integer or None. Got: " +
                size_str);
        }
        while (*end != '\0' &&
               std::isspace(static_cast<unsigned char>(*end))) {
            ++end;
        }
        if (*end != '\0' ||
            parsed > static_cast<unsigned long long>(
                         std::numeric_limits<std::size_t>::max())) {
            throw std::runtime_error(
                "SYMCPP_CACHE_SIZE must be a valid integer or None. Got: " +
                size_str);
        }
        maxsize = static_cast<std::size_t>(parsed);
    }
    CacheConfig cfg;
    cfg.mode = mode;
    cfg.maxsize = maxsize;
    return cfg;
}

struct CacheRegistry {
    std::vector<CacheBase*> caches;
};

CacheRegistry& cache_registry() {
    static CacheRegistry* registry = new CacheRegistry();
    return *registry;
}

}  // namespace

const CacheConfig& cache_config() {
    static const CacheConfig cfg = parse_cache_config();
    return cfg;
}

void register_cache(CacheBase* cache) {
    cache_registry().caches.push_back(cache);
}

void unregister_cache(CacheBase* cache) {
    std::vector<CacheBase*>& caches = cache_registry().caches;
    for (std::vector<CacheBase*>::iterator it = caches.begin();
         it != caches.end(); ++it) {
        if (*it == cache) {
            caches.erase(it);
            return;
        }
    }
}

CacheBase* find_cache(const std::string& name) {
    const std::vector<CacheBase*>& caches = cache_registry().caches;
    for (std::size_t i = 0; i < caches.size(); ++i) {
        if (caches[i]->cache_name() == name) return caches[i];
    }
    return nullptr;
}

}  // namespace detail

namespace {

struct SympyCacheMapEntry {
    const char* name;
    const char* sympy_function;
    bool direct_cacheit;
};

const SympyCacheMapEntry kSympyCacheMap[] = {
    {"Add", "sympy.core.operations.AssocOp.__new__", true},
    {"FallingFactorial", "sympy.core.function.DefinedFunction.__new__", true},
    {"Integer", "sympy.core.numbers.Integer.__new__", true},
    {"Mul", "sympy.core.operations.AssocOp.__new__", true},
    {"Pow", "sympy.core.power.Pow.__new__", true},
    {"Rational", "sympy.core.numbers.Rational.__new__", true},
    {"RisingFactorial", "sympy.core.function.DefinedFunction.__new__", true},
    {"Symbol", "sympy.core.symbol.Symbol.__xnew_cached_", true},
    {"binomial", "sympy.core.function.DefinedFunction.__new__", true},
    {"evalf", "sympy.core.evalf.EvalfMixin.evalf", false},
    {"exp", "sympy.core.function.DefinedFunction.__new__", true},
    {"expand", "sympy.core.expr.Expr.expand", true},
    {"factor_terms", "sympy.core.exprtools.factor_terms", false},
    {"factorial", "sympy.core.function.DefinedFunction.__new__", true},
    {"factorial2", "sympy.core.function.DefinedFunction.__new__", true},
    {"gcd_terms", "sympy.core.exprtools.gcd_terms", false},
    {"integrate", "sympy.integrals.integrals.integrate", false},
    {"integrate_definite", "sympy.integrals.integrals.integrate", false},
    {"integrate_rational", "sympy.integrals.integrals.integrate", false},
    {"inversecombine", "sympy.simplify.simplify.inversecombine", false},
    {"limit", "sympy.series.limits.limit", false},
    {"log", "sympy.core.function.DefinedFunction.__new__", true},
    {"logcombine", "sympy.simplify.simplify.logcombine", false},
    {"powdenest", "sympy.simplify.powsimp.powdenest", false},
    {"powsimp", "sympy.simplify.powsimp.powsimp", false},
    {"radsimp", "sympy.simplify.radsimp.radsimp", false},
    {"series", "sympy.series.series.series", false},
    {"signsimp", "sympy.simplify.simplify.signsimp", false},
    {"simplify", "sympy.simplify.simplify.simplify", false},
    {"solve", "sympy.solvers.solvers.solve", false},
    {"subfactorial", "sympy.core.function.DefinedFunction.__new__", true},
};

}  // namespace

bool cache_enabled() {
    const detail::CacheConfig& cfg = detail::cache_config();
    return cfg.mode != detail::CacheMode::No && cfg.maxsize != 0;
}

bool cache_debug() {
    return detail::cache_config().mode == detail::CacheMode::Debug;
}

void clear_cache() {
    const std::vector<detail::CacheBase*>& caches =
        detail::cache_registry().caches;
    for (std::size_t i = 0; i < caches.size(); ++i) {
        caches[i]->cache_clear();
    }
}

void print_cache(std::ostream& os) {
    const std::vector<detail::CacheBase*>& caches =
        detail::cache_registry().caches;
    for (std::size_t i = 0; i < caches.size(); ++i) {
        caches[i]->cache_print(os);
        os << '\n';
    }
}

void print_cache() { print_cache(std::cout); }

std::string format_cache() {
    std::ostringstream out;
    print_cache(out);
    return out.str();
}

CacheInfo cache_info(const std::string& name) {
    detail::CacheBase* cache = detail::find_cache(name);
    if (!cache) {
        throw std::out_of_range("unknown symcpp cache: " + name);
    }
    return cache->cache_info();
}

std::vector<std::string> cache_names() {
    const std::vector<detail::CacheBase*>& caches =
        detail::cache_registry().caches;
    std::vector<std::string> names;
    names.reserve(caches.size());
    for (std::size_t i = 0; i < caches.size(); ++i) {
        names.push_back(caches[i]->cache_name());
    }
    return names;
}

SympyCacheMapping sympy_cache_mapping(const std::string& name) {
    const std::size_t count =
        sizeof(kSympyCacheMap) / sizeof(kSympyCacheMap[0]);
    for (std::size_t i = 0; i < count; ++i) {
        if (name == kSympyCacheMap[i].name) {
            SympyCacheMapping mapping;
            mapping.sympy_function = kSympyCacheMap[i].sympy_function;
            mapping.direct_cacheit = kSympyCacheMap[i].direct_cacheit;
            return mapping;
        }
    }
    throw std::out_of_range("unknown symcpp cache: " + name);
}

std::vector<std::string> sympy_cache_mapping_names() {
    const std::size_t count =
        sizeof(kSympyCacheMap) / sizeof(kSympyCacheMap[0]);
    std::vector<std::string> names;
    names.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        names.push_back(kSympyCacheMap[i].name);
    }
    return names;
}

}  // namespace symcpp
