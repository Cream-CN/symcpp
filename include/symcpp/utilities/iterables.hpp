// SymC++ utilities/iterables.hpp
// Port of the deterministic sequence helpers exported by
// sympy/utilities/iterables.py in the frozen upstream checkout
// (0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice scope: is_palindromic, flatten (unlimited levels, homogeneous nested
// std::vector), unflatten, group/group_counts, variations, subsets, cartes,
// prefixes, postfixes, common_prefix, common_suffix, take, uniq, has_dups,
// has_variety, rotate_left, rotate_right, least_rotation, minlex, runs, sift,
// sift_binary, dict_merge and topological_sort.  Python's heterogeneous
// nested lists, generators, reshape templates, capture, numbered_symbols and
// graph component helpers remain for later slices.
#ifndef SYMCPP_UTILITIES_ITERABLES_HPP
#define SYMCPP_UTILITIES_ITERABLES_HPP

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "symcpp/utilities/exceptions.hpp"

namespace symcpp {
namespace utilities {

// ---------------------------------------------------------------------------
// flatten
// ---------------------------------------------------------------------------

template <typename T>
struct is_std_vector : std::false_type {};

template <typename T, typename Alloc>
struct is_std_vector<std::vector<T, Alloc> > : std::true_type {};

template <typename T>
struct flatten_value {
    typedef T type;
};

template <typename T, typename Alloc>
struct flatten_value<std::vector<T, Alloc> > {
    typedef typename flatten_value<T>::type type;
};

template <typename T>
typename std::enable_if<!is_std_vector<T>::value, std::vector<T> >::type
flatten(const std::vector<T>& seq) {
    return seq;
}

template <typename T>
typename std::enable_if<is_std_vector<T>::value,
                        std::vector<typename flatten_value<T>::type> >::type
flatten(const std::vector<T>& seq) {
    typedef typename flatten_value<T>::type Leaf;
    std::vector<Leaf> out;
    for (typename std::vector<T>::const_iterator it = seq.begin();
         it != seq.end(); ++it) {
        std::vector<Leaf> part = flatten(*it);
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

// ---------------------------------------------------------------------------
// small predicates and grouping
// ---------------------------------------------------------------------------

template <typename T>
bool is_palindromic(const std::vector<T>& seq, long long i = 0,
                    long long j = std::numeric_limits<long long>::max()) {
    const long long len = static_cast<long long>(seq.size());
    long long start = i;
    long long stop = j;
    if (start < 0) start += len;
    if (stop < 0) stop += len;
    if (start < 0) start = 0;
    if (start > len) start = len;
    if (stop < 0) stop = 0;
    if (stop > len) stop = len;
    if (stop < start) return true;
    const long long m = (stop - start) / 2;
    for (long long k = 0; k < m; ++k) {
        if (!(seq[static_cast<std::size_t>(start + k)] ==
              seq[static_cast<std::size_t>(stop - 1 - k)])) {
            return false;
        }
    }
    return true;
}

template <typename T>
std::vector<std::vector<T> > unflatten(const std::vector<T>& seq, int n = 2) {
    if (n < 1 || seq.size() % static_cast<std::size_t>(n) != 0) {
        throw UtilitiesError("iter length is not a multiple of " +
                             std::to_string(n));
    }
    std::vector<std::vector<T> > out;
    const std::size_t width = static_cast<std::size_t>(n);
    for (std::size_t i = 0; i < seq.size(); i += width) {
        out.push_back(std::vector<T>(seq.begin() + i, seq.begin() + i + width));
    }
    return out;
}

template <typename T>
std::vector<std::vector<T> > group(const std::vector<T>& seq) {
    std::vector<std::vector<T> > out;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (out.empty() || !(out.back().front() == seq[i])) {
            out.push_back(std::vector<T>(1, seq[i]));
        } else {
            out.back().push_back(seq[i]);
        }
    }
    return out;
}

template <typename T>
std::vector<std::pair<T, std::size_t> > group_counts(const std::vector<T>& seq) {
    std::vector<std::pair<T, std::size_t> > out;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (out.empty() || !(out.back().first == seq[i])) {
            out.push_back(std::make_pair(seq[i], std::size_t(1)));
        } else {
            ++out.back().second;
        }
    }
    return out;
}

template <typename T>
bool has_dups(const std::vector<T>& seq) {
    for (std::size_t i = 0; i < seq.size(); ++i) {
        for (std::size_t j = i + 1; j < seq.size(); ++j) {
            if (seq[i] == seq[j]) return true;
        }
    }
    return false;
}

template <typename T>
bool has_variety(const std::vector<T>& seq) {
    if (seq.empty()) return false;
    for (std::size_t i = 1; i < seq.size(); ++i) {
        if (!(seq[i] == seq[0])) return true;
    }
    return false;
}

template <typename T>
std::vector<T> uniq(const std::vector<T>& seq) {
    std::vector<T> out;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        bool seen = false;
        for (std::size_t j = 0; j < out.size(); ++j) {
            if (out[j] == seq[i]) {
                seen = true;
                break;
            }
        }
        if (!seen) out.push_back(seq[i]);
    }
    return out;
}

// ---------------------------------------------------------------------------
// combinations / variations / prefixes
// ---------------------------------------------------------------------------

namespace detail {

template <typename T>
void combinations_rec(const std::vector<T>& seq, std::size_t start,
                      long long need, std::vector<T>& cur,
                      std::vector<std::vector<T> >& out) {
    if (need == 0) {
        out.push_back(cur);
        return;
    }
    if (need < 0) return;
    const std::size_t n = seq.size();
    if (start >= n) return;
    if (static_cast<std::size_t>(need) > n - start) return;
    for (std::size_t i = start; i + static_cast<std::size_t>(need) <= n; ++i) {
        cur.push_back(seq[i]);
        combinations_rec(seq, i + 1, need - 1, cur, out);
        cur.pop_back();
    }
}

template <typename T>
void combinations_with_replacement_rec(const std::vector<T>& seq,
                                       std::size_t start, long long need,
                                       std::vector<T>& cur,
                                       std::vector<std::vector<T> >& out) {
    if (need == 0) {
        out.push_back(cur);
        return;
    }
    if (need < 0) return;
    const std::size_t n = seq.size();
    for (std::size_t i = start; i < n; ++i) {
        cur.push_back(seq[i]);
        combinations_with_replacement_rec(seq, i, need - 1, cur, out);
        cur.pop_back();
    }
}

template <typename T>
void permutations_rec(const std::vector<T>& seq, std::size_t need,
                      std::vector<bool>& used, std::vector<T>& cur,
                      std::vector<std::vector<T> >& out) {
    if (cur.size() == need) {
        out.push_back(cur);
        return;
    }
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (used[i]) continue;
        used[i] = true;
        cur.push_back(seq[i]);
        permutations_rec(seq, need, used, cur, out);
        cur.pop_back();
        used[i] = false;
    }
}

template <typename T>
void product_rec(const std::vector<T>& seq, std::size_t need,
                 std::vector<T>& cur, std::vector<std::vector<T> >& out) {
    if (cur.size() == need) {
        out.push_back(cur);
        return;
    }
    for (std::size_t i = 0; i < seq.size(); ++i) {
        cur.push_back(seq[i]);
        product_rec(seq, need, cur, out);
        cur.pop_back();
    }
}

template <typename T>
void cartesian_rec(const std::vector<std::vector<T> >& seqs, std::size_t idx,
                   std::vector<T>& cur, std::vector<std::vector<T> >& out) {
    if (idx == seqs.size()) {
        out.push_back(cur);
        return;
    }
    for (std::size_t i = 0; i < seqs[idx].size(); ++i) {
        cur.push_back(seqs[idx][i]);
        cartesian_rec(seqs, idx + 1, cur, out);
        cur.pop_back();
    }
}

}  // namespace detail

template <typename T>
std::vector<std::vector<T> > variations(const std::vector<T>& seq, int n,
                                        bool repetition = false) {
    std::vector<std::vector<T> > out;
    if (n < 0) throw UtilitiesError("n must be non-negative");
    if (!repetition) {
        if (static_cast<std::size_t>(n) > seq.size()) return out;
        std::vector<bool> used(seq.size(), false);
        std::vector<T> cur;
        detail::permutations_rec(seq, static_cast<std::size_t>(n), used, cur, out);
        return out;
    }
    if (n == 0) {
        out.push_back(std::vector<T>());
        return out;
    }
    std::vector<T> cur;
    detail::product_rec(seq, static_cast<std::size_t>(n), cur, out);
    return out;
}

template <typename T>
std::vector<std::vector<T> > subsets(const std::vector<T>& seq, int k,
                                     bool repetition = false) {
    std::vector<std::vector<T> > out;
    std::vector<T> cur;
    if (repetition) {
        detail::combinations_with_replacement_rec(seq, 0, k, cur, out);
    } else {
        detail::combinations_rec(seq, 0, k, cur, out);
    }
    return out;
}

template <typename T>
std::vector<std::vector<T> > subsets(const std::vector<T>& seq,
                                     bool repetition = false) {
    std::vector<std::vector<T> > out;
    const int n = static_cast<int>(seq.size());
    for (int k = 0; k <= n; ++k) {
        std::vector<std::vector<T> > part = subsets(seq, k, repetition);
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

template <typename T>
std::vector<std::vector<T> > cartes(const std::vector<std::vector<T> >& seqs) {
    std::vector<std::vector<T> > out;
    std::vector<T> cur;
    detail::cartesian_rec(seqs, 0, cur, out);
    return out;
}

template <typename T>
std::vector<std::vector<T> > prefixes(const std::vector<T>& seq) {
    std::vector<std::vector<T> > out;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        out.push_back(std::vector<T>(seq.begin(), seq.begin() + i + 1));
    }
    return out;
}

template <typename T>
std::vector<std::vector<T> > postfixes(const std::vector<T>& seq) {
    std::vector<std::vector<T> > out;
    const std::size_t n = seq.size();
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(std::vector<T>(seq.begin() + (n - i - 1), seq.end()));
    }
    return out;
}

template <typename T>
std::vector<T> take(const std::vector<T>& seq, long long n) {
    if (n <= 0) return std::vector<T>();
    const std::size_t count =
        std::min(static_cast<std::size_t>(n), seq.size());
    return std::vector<T>(seq.begin(), seq.begin() + count);
}

template <typename T>
std::vector<T> common_prefix(const std::vector<std::vector<T> >& seqs) {
    if (seqs.empty()) return std::vector<T>();
    for (std::size_t i = 0; i < seqs.size(); ++i) {
        if (seqs[i].empty()) return std::vector<T>();
    }
    if (seqs.size() == 1) return seqs[0];
    std::size_t min_len = seqs[0].size();
    for (std::size_t i = 1; i < seqs.size(); ++i) {
        min_len = std::min(min_len, seqs[i].size());
    }
    std::size_t count = 0;
    while (count < min_len) {
        bool all_equal = true;
        for (std::size_t j = 1; j < seqs.size(); ++j) {
            if (!(seqs[j][count] == seqs[0][count])) {
                all_equal = false;
                break;
            }
        }
        if (!all_equal) break;
        ++count;
    }
    return std::vector<T>(seqs[0].begin(), seqs[0].begin() +
                                             static_cast<std::ptrdiff_t>(count));
}

template <typename T>
std::vector<T> common_suffix(const std::vector<std::vector<T> >& seqs) {
    if (seqs.empty()) return std::vector<T>();
    for (std::size_t i = 0; i < seqs.size(); ++i) {
        if (seqs[i].empty()) return std::vector<T>();
    }
    if (seqs.size() == 1) return seqs[0];
    std::size_t min_len = seqs[0].size();
    for (std::size_t i = 1; i < seqs.size(); ++i) {
        min_len = std::min(min_len, seqs[i].size());
    }
    std::size_t count = 0;
    while (count < min_len) {
        const std::size_t off = count + 1;
        bool all_equal = true;
        for (std::size_t j = 1; j < seqs.size(); ++j) {
            if (!(seqs[j][seqs[j].size() - off] ==
                  seqs[0][seqs[0].size() - off])) {
                all_equal = false;
                break;
            }
        }
        if (!all_equal) break;
        ++count;
    }
    if (count == 0) return std::vector<T>();
    return std::vector<T>(seqs[0].end() - static_cast<std::ptrdiff_t>(count),
                          seqs[0].end());
}

// ---------------------------------------------------------------------------
// rotations and lexicographic helpers
// ---------------------------------------------------------------------------

template <typename T>
std::vector<T> rotate_left(const std::vector<T>& x, long long y) {
    if (x.empty()) return std::vector<T>();
    const long long n = static_cast<long long>(x.size());
    long long shift = y % n;
    if (shift < 0) shift += n;
    std::vector<T> out(x.begin() + shift, x.end());
    out.insert(out.end(), x.begin(), x.begin() + shift);
    return out;
}

template <typename T>
std::vector<T> rotate_right(const std::vector<T>& x, long long y) {
    if (x.empty()) return std::vector<T>();
    const long long n = static_cast<long long>(x.size());
    long long shift = y % n;
    if (shift < 0) shift += n;
    return rotate_left(x, n - shift);
}

template <typename T>
struct IdentityKey {
    const T& operator()(const T& x) const { return x; }
};

template <typename T, typename Key>
std::size_t least_rotation(const std::vector<T>& x, Key key) {
    if (x.empty()) return 0;
    std::vector<T> s(x.begin(), x.end());
    s.insert(s.end(), x.begin(), x.end());
    std::vector<long long> f(s.size(), -1);
    long long k = 0;
    for (long long j = 1; j < static_cast<long long>(s.size()); ++j) {
        const T& sj = s[static_cast<std::size_t>(j)];
        long long i = f[static_cast<std::size_t>(j - k - 1)];
        while (i != -1 &&
               !(sj == s[static_cast<std::size_t>(k + i + 1)])) {
            if (key(sj) < key(s[static_cast<std::size_t>(k + i + 1)])) {
                k = j - i - 1;
            }
            i = f[static_cast<std::size_t>(i)];
        }
        if (!(sj == s[static_cast<std::size_t>(k + i + 1)])) {
            if (key(sj) < key(s[static_cast<std::size_t>(k)])) k = j;
            f[static_cast<std::size_t>(j - k)] = -1;
        } else {
            f[static_cast<std::size_t>(j - k)] = i + 1;
        }
    }
    return static_cast<std::size_t>(k);
}

template <typename T>
std::size_t least_rotation(const std::vector<T>& x) {
    return least_rotation(x, IdentityKey<T>());
}

template <typename T>
std::vector<T> minlex(const std::vector<T>& seq, bool directed = true) {
    std::vector<T> best = rotate_left(
        seq, static_cast<long long>(least_rotation(seq, IdentityKey<T>())));
    if (!directed) {
        std::vector<T> rseq(seq.rbegin(), seq.rend());
        std::vector<T> rbest = rotate_left(
            rseq, static_cast<long long>(
                      least_rotation(rseq, IdentityKey<T>())));
        if (std::lexicographical_compare(rbest.begin(), rbest.end(),
                                         best.begin(), best.end())) {
            best = rbest;
        }
    }
    return best;
}

template <typename T, typename Comparator>
std::vector<std::vector<T> > runs(const std::vector<T>& seq,
                                  Comparator op = std::greater<T>()) {
    std::vector<std::vector<T> > cycles;
    if (seq.empty()) return cycles;
    std::vector<T> run(1, seq[0]);
    for (std::size_t i = 1; i < seq.size(); ++i) {
        if (op(seq[i], run.back())) {
            run.push_back(seq[i]);
        } else {
            cycles.push_back(run);
            run.assign(1, seq[i]);
        }
    }
    if (!run.empty()) cycles.push_back(run);
    return cycles;
}

template <typename T>
std::vector<std::vector<T> > runs(const std::vector<T>& seq) {
    return runs(seq, std::greater<T>());
}

template <typename T>
std::vector<std::vector<T> > rotations(const std::vector<T>& seq, int dir = 1) {
    std::vector<std::vector<T> > out;
    std::vector<T> cur = seq;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        out.push_back(cur);
        cur = rotate_left(cur, dir);
    }
    return out;
}

// ---------------------------------------------------------------------------
// sift / dict_merge / topological_sort
// ---------------------------------------------------------------------------

template <typename T, typename KeyFunc>
std::vector<std::pair<
    typename std::decay<decltype(std::declval<KeyFunc>()(
        std::declval<const T&>()))>::type,
    std::vector<T> > >
sift(const std::vector<T>& seq, KeyFunc keyfunc) {
    typedef typename std::decay<decltype(keyfunc(std::declval<const T&>()))>::type Key;
    std::vector<std::pair<Key, std::vector<T> > > out;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        const Key key = keyfunc(seq[i]);
        bool found = false;
        for (std::size_t j = 0; j < out.size(); ++j) {
            if (out[j].first == key) {
                out[j].second.push_back(seq[i]);
                found = true;
                break;
            }
        }
        if (!found) {
            out.push_back(std::make_pair(key, std::vector<T>(1, seq[i])));
        }
    }
    return out;
}

template <typename T, typename Pred>
std::pair<std::vector<T>, std::vector<T> > sift_binary(
    const std::vector<T>& seq, Pred pred) {
    std::vector<T> true_items;
    std::vector<T> false_items;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (pred(seq[i])) {
            true_items.push_back(seq[i]);
        } else {
            false_items.push_back(seq[i]);
        }
    }
    return std::make_pair(true_items, false_items);
}

template <typename K, typename V>
std::vector<std::pair<K, V> > dict_merge(
    const std::vector<std::vector<std::pair<K, V> > >& dicts) {
    std::vector<std::pair<K, V> > merged;
    for (std::size_t d = 0; d < dicts.size(); ++d) {
        for (std::size_t i = 0; i < dicts[d].size(); ++i) {
            const K& key = dicts[d][i].first;
            const V& value = dicts[d][i].second;
            bool found = false;
            for (std::size_t j = 0; j < merged.size(); ++j) {
                if (merged[j].first == key) {
                    merged[j].second = value;
                    found = true;
                    break;
                }
            }
            if (!found) merged.push_back(std::make_pair(key, value));
        }
    }
    return merged;
}

template <typename T, typename Key>
std::vector<T> topological_sort(const std::vector<T>& vertices,
                                const std::vector<std::pair<T, T> >& edges_in,
                                Key key) {
    std::vector<T> L;
    std::vector<T> S;
    // S = set(V) - {target of every edge}
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const T& v = vertices[i];
        bool is_target = false;
        for (std::size_t e = 0; e < edges_in.size(); ++e) {
            if (edges_in[e].second == v) {
                is_target = true;
                break;
            }
        }
        if (is_target) continue;
        bool duplicate = false;
        for (std::size_t j = 0; j < S.size(); ++j) {
            if (S[j] == v) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) S.push_back(v);
    }
    std::sort(S.begin(), S.end(),
              [&key](const T& a, const T& b) { return key(b) < key(a); });

    std::vector<std::pair<T, T> > E = edges_in;
    while (!S.empty()) {
        const T node = S.back();
        S.pop_back();
        L.push_back(node);
        std::size_t idx = 0;
        while (idx < E.size()) {
            if (E[idx].first == node) {
                const T v = E[idx].second;
                E.erase(E.begin() + static_cast<std::ptrdiff_t>(idx));
                bool still_target = false;
                for (std::size_t k = 0; k < E.size(); ++k) {
                    if (E[k].second == v) {
                        still_target = true;
                        break;
                    }
                }
                if (!still_target) {
                    const auto kv = key(v);
                    std::size_t pos = S.size();
                    for (std::size_t i = 0; i < S.size(); ++i) {
                        if (key(S[i]) < kv) {
                            pos = i;
                            break;
                        }
                    }
                    S.insert(S.begin() + static_cast<std::ptrdiff_t>(pos), v);
                }
                // do not advance idx after erase: the next edge shifted in
            } else {
                ++idx;
            }
        }
    }
    if (!E.empty()) throw UtilitiesError("cycle detected");
    return L;
}

template <typename T>
std::vector<T> topological_sort(const std::vector<T>& vertices,
                                const std::vector<std::pair<T, T> >& edges) {
    return topological_sort(vertices, edges, IdentityKey<T>());
}

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_ITERABLES_HPP