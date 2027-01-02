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

CacheBase* find_cache(const std::string& name) {
    const std::vector<CacheBase*>& caches = cache_registry().caches;
    for (std::size_t i = 0; i < caches.size(); ++i) {
        if (caches[i]->cache_name() == name) return caches[i];
    }
    return nullptr;
}

}  // namespace detail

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

}  // namespace symcpp
