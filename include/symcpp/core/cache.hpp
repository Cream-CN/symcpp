// SymC++ core/cache.hpp
// Process-global memoization framework modelled after sympy/core/cache.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Cache entries are process-global and intentionally NOT synchronized: the
// caller must serialize calls (single thread, or hold its own lock around
// SymC++ calls).  This matches the assumption-cache strategy used by Basic.
#ifndef SYMCPP_CORE_CACHE_HPP
#define SYMCPP_CORE_CACHE_HPP

#include <cstddef>
#include <functional>
#include <list>
#include <ostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace symcpp {

struct CacheInfo {
    std::size_t hits;
    std::size_t misses;
    std::size_t maxsize;
    std::size_t currsize;
};

namespace detail {

const std::size_t kUnboundedCache = static_cast<std::size_t>(-1);

enum class CacheMode { Yes, No, Debug };

struct CacheConfig {
    CacheMode mode;
    std::size_t maxsize;
};

// Parsed once from SYMCPP_USE_CACHE (yes/no/debug, default yes) and
// SYMCPP_CACHE_SIZE (non-negative integer or None, default 1000).
const CacheConfig& cache_config();

class CacheBase {
public:
    virtual ~CacheBase() {}
    virtual const std::string& cache_name() const = 0;
    virtual void cache_clear() = 0;
    virtual CacheInfo cache_info() const = 0;
    virtual void cache_print(std::ostream& os) const = 0;
};

void register_cache(CacheBase* cache);
void unregister_cache(CacheBase* cache);
CacheBase* find_cache(const std::string& name);

// Bounded LRU cache.  Key/Value are copied on store; lookups accept any
// compatible reference without allocating a key copy.
template <typename Key, typename Value, typename Hash,
          typename Eq = std::equal_to<Key> >
class MemoCache : public CacheBase {
public:
    typedef Key key_type;
    typedef Value value_type;

    explicit MemoCache(const std::string& name, Hash hash = Hash(),
                       Eq eq = Eq())
        : name_(name), hash_(hash), eq_(eq), maxsize_(0), hits_(0),
          misses_(0), map_(0, hash_, eq_) {
        const CacheConfig& cfg = cache_config();
        if (cfg.mode == CacheMode::No || cfg.maxsize == 0) {
            maxsize_ = 0;
        } else {
            maxsize_ = cfg.maxsize;
        }
        register_cache(this);
    }

    ~MemoCache() override { unregister_cache(this); }

    const std::string& cache_name() const override { return name_; }

    void cache_clear() override {
        entries_.clear();
        map_.clear();
        hits_ = 0;
        misses_ = 0;
    }

    CacheInfo cache_info() const override {
        CacheInfo info;
        info.hits = hits_;
        info.misses = misses_;
        info.maxsize = maxsize_;
        info.currsize = entries_.size();
        return info;
    }

    void cache_print(std::ostream& os) const override {
        CacheInfo info = cache_info();
        os << name_ << " CacheInfo(hits=" << info.hits
           << ", misses=" << info.misses << ", maxsize=";
        if (info.maxsize == kUnboundedCache) {
            os << "None";
        } else {
            os << info.maxsize;
        }
        os << ", currsize=" << info.currsize << ")";
    }

    bool get(const Key& key, Value& out) {
        typename Map::iterator it = map_.find(key);
        if (it == map_.end()) {
            ++misses_;
            return false;
        }
        ++hits_;
        ListIt list_it = it->second;
        entries_.splice(entries_.begin(), entries_, list_it);
        out = list_it->second;
        return true;
    }

    void put(const Key& key, const Value& value) {
        if (maxsize_ == 0) return;
        typename Map::iterator found = map_.find(key);
        if (found != map_.end()) {
            ListIt list_it = found->second;
            list_it->second = value;
            entries_.splice(entries_.begin(), entries_, list_it);
            return;
        }
        if (maxsize_ != kUnboundedCache && entries_.size() >= maxsize_) {
            const Entry& back = entries_.back();
            map_.erase(back.first);
            entries_.pop_back();
        }
        entries_.push_front(Entry(key, value));
        map_.emplace(entries_.front().first, entries_.begin());
    }

private:
    typedef std::pair<Key, Value> Entry;
    typedef std::list<Entry> List;
    typedef typename List::iterator ListIt;
    typedef std::unordered_map<Key, ListIt, Hash, Eq> Map;

    std::string name_;
    Hash hash_;
    Eq eq_;
    std::size_t maxsize_;
    std::size_t hits_;
    std::size_t misses_;
    List entries_;
    Map map_;
};

// Cached call with a debug-equality predicate used when SYMCPP_USE_CACHE=debug.
template <typename Cache, typename Key, typename Compute, typename Equal>
typename Cache::value_type cached_call_with_equal(Cache& cache, const Key& key,
                                                  Compute compute,
                                                  const Equal&) {
    const CacheConfig& cfg = cache_config();
    if (cfg.mode == CacheMode::No || cfg.maxsize == 0) {
        return compute();
    }
    if (cfg.mode == CacheMode::Debug) {
        typename Cache::value_type fresh = compute();
        typename Cache::value_type cached;
        if (cache.get(key, cached)) {
            if (!Equal()(fresh, cached)) {
                throw std::runtime_error("Returned values are not the same");
            }
            return cached;
        }
        cache.put(key, fresh);
        return fresh;
    }
    typename Cache::value_type result;
    if (cache.get(key, result)) return result;
    result = compute();
    cache.put(key, result);
    return result;
}

// Cached call where Value supports operator==.
template <typename Cache, typename Key, typename Compute>
typename Cache::value_type cached_call(Cache& cache, const Key& key,
                                       Compute compute) {
    return cached_call_with_equal(cache, key, compute,
                                  std::equal_to<typename Cache::value_type>());
}

}  // namespace detail

// Public reusable cache building blocks (the same machinery used by the
// cached core entry points).
template <typename Key, typename Value, typename Hash,
          typename Eq = std::equal_to<Key> >
using MemoCache = detail::MemoCache<Key, Value, Hash, Eq>;

template <typename Cache, typename Key, typename Compute>
typename Cache::value_type cached_call(Cache& cache, const Key& key,
                                       Compute compute) {
    return detail::cached_call(cache, key, compute);
}

template <typename Cache, typename Key, typename Compute, typename Equal>
typename Cache::value_type cached_call(Cache& cache, const Key& key,
                                       Compute compute, const Equal& equal) {
    return detail::cached_call_with_equal(cache, key, compute, equal);
}

// Global cache controls mirroring sympy.core.cache.clear_cache/print_cache.
bool cache_enabled();
bool cache_debug();
void clear_cache();
void print_cache(std::ostream& os);
void print_cache();
std::string format_cache();
CacheInfo cache_info(const std::string& name);
std::vector<std::string> cache_names();

// Correspondence between the C++ cache registry names and the frozen SymPy
// implementation.  `sympy_function` is the qualified Python name of the
// mapped function; `direct_cacheit` is true when the frozen SymPy source
// decorates that exact function with @cacheit.
struct SympyCacheMapping {
    std::string sympy_function;
    bool direct_cacheit;
};

// Throws std::out_of_range for an unknown C++ cache name (same contract as
// cache_info()).  The mapping is static and does not depend on whether the
// cache has been lazily registered yet.
SympyCacheMapping sympy_cache_mapping(const std::string& name);

// All C++ cache names covered by sympy_cache_mapping(), sorted
// lexicographically.
std::vector<std::string> sympy_cache_mapping_names();

}  // namespace symcpp

#endif  // SYMCPP_CORE_CACHE_HPP
