// SymC++ core/cache_internal.hpp
// Internal helpers and key types shared by the cached core entry points.
#ifndef SYMCPP_CORE_CACHE_INTERNAL_HPP
#define SYMCPP_CORE_CACHE_INTERNAL_HPP

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/cache.hpp"

namespace symcpp {
namespace detail {

struct StringHash {
    std::size_t operator()(const std::string& value) const {
        return std::hash<std::string>()(value);
    }
};

struct ExprPtrPtrHash {
    std::size_t operator()(const ExprPtr& value) const {
        return std::hash<const void*>()(value.get());
    }
};

struct ExprPtrPtrEq {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        return a.get() == b.get();
    }
};

struct ExprVecPtrHash {
    std::size_t operator()(const std::vector<ExprPtr>& values) const {
        std::size_t seed =
            static_cast<std::size_t>(0x9e3779b97f4a7c15ULL);
        for (std::size_t i = 0; i < values.size(); ++i) {
            seed = hash_combine(
                seed, std::hash<const void*>()(values[i].get()));
        }
        seed = hash_combine(seed, values.size());
        return seed;
    }
};

struct ExprVecPtrEq {
    bool operator()(const std::vector<ExprPtr>& a,
                    const std::vector<ExprPtr>& b) const {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (a[i].get() != b[i].get()) return false;
        }
        return true;
    }
};

struct Expr2Key {
    ExprPtr a;
    ExprPtr b;
};

struct Expr2KeyHash {
    std::size_t operator()(const Expr2Key& key) const {
        std::size_t seed = std::hash<const void*>()(key.a.get());
        return hash_combine(seed, std::hash<const void*>()(key.b.get()));
    }
};

struct Expr2KeyEq {
    bool operator()(const Expr2Key& x, const Expr2Key& y) const {
        return x.a.get() == y.a.get() && x.b.get() == y.b.get();
    }
};

struct Expr3Key {
    ExprPtr a;
    ExprPtr b;
    ExprPtr c;
};

struct Expr3KeyHash {
    std::size_t operator()(const Expr3Key& key) const {
        std::size_t seed = std::hash<const void*>()(key.a.get());
        seed = hash_combine(seed, std::hash<const void*>()(key.b.get()));
        return hash_combine(seed, std::hash<const void*>()(key.c.get()));
    }
};

struct Expr3KeyEq {
    bool operator()(const Expr3Key& x, const Expr3Key& y) const {
        return x.a.get() == y.a.get() && x.b.get() == y.b.get() &&
               x.c.get() == y.c.get();
    }
};

struct Expr4Key {
    ExprPtr a;
    ExprPtr b;
    ExprPtr c;
    ExprPtr d;
};

struct Expr4KeyHash {
    std::size_t operator()(const Expr4Key& key) const {
        std::size_t seed = std::hash<const void*>()(key.a.get());
        seed = hash_combine(seed, std::hash<const void*>()(key.b.get()));
        seed = hash_combine(seed, std::hash<const void*>()(key.c.get()));
        return hash_combine(seed, std::hash<const void*>()(key.d.get()));
    }
};

struct Expr4KeyEq {
    bool operator()(const Expr4Key& x, const Expr4Key& y) const {
        return x.a.get() == y.a.get() && x.b.get() == y.b.get() &&
               x.c.get() == y.c.get() && x.d.get() == y.d.get();
    }
};

struct ExprValueEqual {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        return eq(a, b);
    }
};

struct ExprVecValueEqual {
    bool operator()(const std::vector<ExprPtr>& a,
                    const std::vector<ExprPtr>& b) const {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (!eq(a[i], b[i])) return false;
        }
        return true;
    }
};

typedef MemoCache<ExprPtr, ExprPtr, ExprPtrPtrHash, ExprPtrPtrEq> ExprCache;
typedef MemoCache<Expr2Key, ExprPtr, Expr2KeyHash, Expr2KeyEq> Expr2Cache;
typedef MemoCache<Expr3Key, ExprPtr, Expr3KeyHash, Expr3KeyEq> Expr3Cache;
typedef MemoCache<Expr4Key, ExprPtr, Expr4KeyHash, Expr4KeyEq> Expr4Cache;
typedef MemoCache<std::vector<ExprPtr>, ExprPtr, ExprVecPtrHash, ExprVecPtrEq>
    ExprVecCache;

template <typename Cache, typename Key, typename Compute>
ExprPtr cached_expr(Cache& cache, const Key& key, Compute compute) {
    return cached_call_with_equal(cache, key, compute, ExprValueEqual());
}

template <typename Cache, typename Key, typename Compute>
std::vector<ExprPtr> cached_expr_vec(Cache& cache, const Key& key,
                                     Compute compute) {
    return cached_call_with_equal(cache, key, compute, ExprVecValueEqual());
}

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_CORE_CACHE_INTERNAL_HPP
