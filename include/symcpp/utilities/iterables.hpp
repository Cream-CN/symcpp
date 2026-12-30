// SymC++ utilities/iterables.hpp
// Port of the deterministic sequence helpers exported by
// sympy/utilities/iterables.py in the frozen upstream checkout
// (0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Implemented slice: is_palindromic, flatten (unlimited levels and
// compile-time flatten_levels<Levels>), unflatten, reshape (ReshapeTemplate /
// ReshapedValue preserving LIST/TUPLE/SET nodes), group/group_counts,
// variations, subsets, cartes, prefixes, postfixes, common_prefix,
// common_suffix, take, uniq, has_dups, has_variety, rotate_left,
// rotate_right, least_rotation, minlex, runs, sift, sift_binary, dict_merge,
// topological_sort, strongly_connected_components, connected_components,
// multiset, roundrobin and sequence_partitions[_empty].  capture is declared
// here and implemented in src/utilities/iterables.cpp.  The PyValue overloads
// model Python heterogeneous list/tuple/set containers (and top-level string
// iteration) with copy-on-write value semantics.  Remaining structural
// boundaries: Basic `cls` flattening and NDimArray `args`, infinite generators
// other than numbered_symbols, remaining combinatorial iterator families and
// C ABI exposure of utility templates.
#ifndef SYMCPP_UTILITIES_ITERABLES_HPP
#define SYMCPP_UTILITIES_ITERABLES_HPP

#include <algorithm>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "symcpp/utilities/exceptions.hpp"
#include "symcpp/utilities/py_container.hpp"

namespace symcpp {
namespace utilities {

namespace detail {

const int kMaxRecursionDepth = 512;

inline void check_rec_depth(int depth) {
    if (depth > kMaxRecursionDepth) {
        throw UtilitiesError("maximum recursion depth exceeded");
    }
}

}  // namespace detail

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

namespace detail {

template <typename T>
typename std::enable_if<!is_std_vector<T>::value, std::vector<T> >::type
flatten_impl(const std::vector<T>& seq, int depth) {
    check_rec_depth(depth);
    return seq;
}

template <typename T>
typename std::enable_if<is_std_vector<T>::value,
                        std::vector<typename flatten_value<T>::type> >::type
flatten_impl(const std::vector<T>& seq, int depth) {
    check_rec_depth(depth);
    typedef typename flatten_value<T>::type Leaf;
    std::vector<Leaf> out;
    for (typename std::vector<T>::const_iterator it = seq.begin();
         it != seq.end(); ++it) {
        std::vector<Leaf> part = flatten_impl(*it, depth + 1);
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

template <int Levels, typename Seq, bool IsVec = is_std_vector<Seq>::value>
struct flatten_level_result;

template <int Levels, typename Seq>
struct flatten_level_result<Levels, Seq, false> {
    typedef std::vector<Seq> type;
};

template <typename T>
struct flatten_level_result<0, std::vector<T>, true> {
    typedef std::vector<T> type;
};

template <int Levels, typename T, bool IsVec = is_std_vector<T>::value>
struct flatten_level_next;

template <int Levels, typename T>
struct flatten_level_next<Levels, T, false> {
    typedef std::vector<T> type;
};

template <int Levels, typename T>
struct flatten_level_next<Levels, T, true> {
    typedef typename flatten_level_result<Levels - 1, T, true>::type type;
};

template <int Levels, typename T>
struct flatten_level_result<Levels, std::vector<T>, true>
    : flatten_level_next<Levels, T> {};

template <int Levels, typename T>
typename std::enable_if<
    !is_std_vector<T>::value,
    typename flatten_level_result<Levels, std::vector<T> >::type>::type
flatten_levels_impl(const std::vector<T>& seq, int depth) {
    check_rec_depth(depth);
    return seq;
}

template <int Levels, typename T>
typename std::enable_if<
    is_std_vector<T>::value && Levels == 0,
    typename flatten_level_result<Levels, std::vector<T> >::type>::type
flatten_levels_impl(const std::vector<T>& seq, int depth) {
    check_rec_depth(depth);
    return seq;
}

template <int Levels, typename T>
typename std::enable_if<
    is_std_vector<T>::value && (Levels > 0),
    typename flatten_level_result<Levels, std::vector<T> >::type>::type
flatten_levels_impl(const std::vector<T>& seq, int depth) {
    check_rec_depth(depth);
    typedef typename flatten_level_result<Levels, std::vector<T> >::type Out;
    Out out;
    for (typename std::vector<T>::const_iterator it = seq.begin();
         it != seq.end(); ++it) {
        Out part = flatten_levels_impl<Levels - 1>(*it, depth + 1);
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

}  // namespace detail

template <typename T>
typename std::enable_if<!is_std_vector<T>::value, std::vector<T> >::type
flatten(const std::vector<T>& seq) {
    return detail::flatten_impl(seq, 0);
}

template <typename T>
typename std::enable_if<is_std_vector<T>::value,
                        std::vector<typename flatten_value<T>::type> >::type
flatten(const std::vector<T>& seq) {
    return detail::flatten_impl(seq, 0);
}

// Compile-time counterpart of flatten(iterable, levels=N) for homogeneous
// nested std::vector values.  Levels must be >= 0; levels 0 returns the
// original sequence, levels beyond the nesting depth fully flatten it.
template <int Levels, typename T>
typename detail::flatten_level_result<Levels, std::vector<T> >::type
flatten_levels(const std::vector<T>& seq) {
    static_assert(Levels >= 0, "expected non-negative number of levels");
    return detail::flatten_levels_impl<Levels>(seq, 0);
}

// ---------------------------------------------------------------------------
// reshape (ReshapeTemplate mirrors nested Python list/tuple/set templates)
// ---------------------------------------------------------------------------

struct ReshapeTemplate {
    enum Kind { LIST, TUPLE, SET, COUNT };
    Kind kind;
    int count;
    std::vector<ReshapeTemplate> children;

    ReshapeTemplate() : kind(COUNT), count(0) {}
    ReshapeTemplate(int n) : kind(COUNT), count(n) {}

    static ReshapeTemplate count_of(int n) { return ReshapeTemplate(n); }

    static ReshapeTemplate list_of(
        std::initializer_list<ReshapeTemplate> items) {
        return container(LIST, std::vector<ReshapeTemplate>(items));
    }
    static ReshapeTemplate tuple_of(
        std::initializer_list<ReshapeTemplate> items) {
        return container(TUPLE, std::vector<ReshapeTemplate>(items));
    }
    static ReshapeTemplate set_of(
        std::initializer_list<ReshapeTemplate> items) {
        return container(SET, std::vector<ReshapeTemplate>(items));
    }
    static ReshapeTemplate list_of(std::vector<ReshapeTemplate> items) {
        return container(LIST, std::move(items));
    }
    static ReshapeTemplate tuple_of(std::vector<ReshapeTemplate> items) {
        return container(TUPLE, std::move(items));
    }
    static ReshapeTemplate set_of(std::vector<ReshapeTemplate> items) {
        return container(SET, std::move(items));
    }

private:
    static ReshapeTemplate container(Kind k, std::vector<ReshapeTemplate> ch) {
        ReshapeTemplate t;
        t.kind = k;
        t.count = 0;
        t.children = std::move(ch);
        return t;
    }
};

template <typename T>
struct ReshapedValue {
    enum Kind { LIST, TUPLE, SET, LEAF };
    Kind kind;
    std::vector<T> leaf_values;  // 0 or 1 element; avoids T default ctor
    std::vector<ReshapedValue> children;

    ReshapedValue() : kind(LIST) {}

    static ReshapedValue leaf(const T& value) {
        ReshapedValue node;
        node.kind = LEAF;
        node.leaf_values.push_back(value);
        return node;
    }
    static ReshapedValue container(Kind k,
                                   std::vector<ReshapedValue> kids) {
        ReshapedValue node;
        node.kind = k;
        node.children = std::move(kids);
        return node;
    }
    bool is_leaf() const { return kind == LEAF; }
    const T& value() const {
        if (kind != LEAF || leaf_values.empty()) {
            throw UtilitiesError("reshape node is not a leaf");
        }
        return leaf_values.front();
    }
};

namespace detail {

inline void reshape_validate(const ReshapeTemplate& t, long long& total,
                             bool& negative, int depth) {
    check_rec_depth(depth);
    if (t.kind == ReshapeTemplate::COUNT) {
        if (t.count < 0) negative = true;
        total += static_cast<long long>(t.count);
        return;
    }
    for (std::size_t i = 0; i < t.children.size(); ++i) {
        reshape_validate(t.children[i], total, negative, depth + 1);
    }
}

template <typename T>
ReshapedValue<T> reshape_make_group(const ReshapeTemplate& t,
                                    const std::vector<T>& seq,
                                    std::size_t& pos, int depth) {
    check_rec_depth(depth);
    if (t.kind == ReshapeTemplate::COUNT) {
        throw UtilitiesError("reshape template root must be a sequence");
    }
    typename ReshapedValue<T>::Kind kind = ReshapedValue<T>::LIST;
    if (t.kind == ReshapeTemplate::TUPLE) kind = ReshapedValue<T>::TUPLE;
    if (t.kind == ReshapeTemplate::SET) kind = ReshapedValue<T>::SET;
    std::vector<ReshapedValue<T> > kids;
    for (std::size_t i = 0; i < t.children.size(); ++i) {
        const ReshapeTemplate& item = t.children[i];
        if (item.kind == ReshapeTemplate::COUNT) {
            for (int k = 0; k < item.count; ++k) {
                kids.push_back(ReshapedValue<T>::leaf(seq[pos++]));
            }
        } else {
            kids.push_back(reshape_make_group(item, seq, pos, depth + 1));
        }
    }
    return ReshapedValue<T>::container(kind, std::move(kids));
}

}  // namespace detail

template <typename T>
std::vector<ReshapedValue<T> > reshape(const std::vector<T>& seq,
                                       const ReshapeTemplate& how) {
    if (how.kind == ReshapeTemplate::COUNT) {
        throw UtilitiesError(
            "template must contain nonnegative counts with a positive sum "
            "that divides the sequence length");
    }
    long long total = 0;
    bool negative = false;
    detail::reshape_validate(how, total, negative, 0);
    if (negative || total <= 0 ||
        seq.size() % static_cast<std::size_t>(total) != 0) {
        throw UtilitiesError(
            "template must contain nonnegative counts with a positive sum "
            "that divides the sequence length");
    }
    std::vector<ReshapedValue<T> > out;
    const std::size_t groups =
        seq.size() / static_cast<std::size_t>(total);
    std::size_t pos = 0;
    for (std::size_t g = 0; g < groups; ++g) {
        out.push_back(detail::reshape_make_group(how, seq, pos, 0));
    }
    return out;
}

// ---------------------------------------------------------------------------
// Python heterogeneous nested container helpers (PyValue)
// ---------------------------------------------------------------------------

// flatten(iterable) / flatten(iterable, levels): denest nested PyValue
// list/tuple/set containers.  The two-argument overload follows Python's
// levels semantics: levels==0 returns the input value unchanged, positive
// levels remove that many nesting levels, negative levels throw.
PyValue flatten(const PyValue& iterable);
PyValue flatten(const PyValue& iterable, long long levels);

// unflatten(PyValue, n): group elements into tuples and return a list,
// matching Python unflatten's list-of-tuples result.
PyValue unflatten(const PyValue& iterable, int n = 2);

// reshape(seq, how): preserve seq's outer container kind (list/tuple/set) and
// nested template kinds; template leaves are integer counts and seq elements
// may be arbitrary heterogeneous PyValue leaves/containers.
PyValue reshape(const PyValue& seq, const PyValue& how);
PyValue reshape(const PyValue& seq, const ReshapeTemplate& how);

// is_palindromic for PyValue list/tuple/set containers.
bool is_palindromic(const PyValue& seq, long long i = 0,
                    long long j = std::numeric_limits<long long>::max());

// capture: return text written to std::cout by func().
std::string capture(const std::function<void()>& func);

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
                      std::vector<std::vector<T> >& out, int depth = 0) {
    check_rec_depth(depth);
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
        combinations_rec(seq, i + 1, need - 1, cur, out, depth + 1);
        cur.pop_back();
    }
}

template <typename T>
void combinations_with_replacement_rec(const std::vector<T>& seq,
                                       std::size_t start, long long need,
                                       std::vector<T>& cur,
                                       std::vector<std::vector<T> >& out,
                                       int depth = 0) {
    check_rec_depth(depth);
    if (need == 0) {
        out.push_back(cur);
        return;
    }
    if (need < 0) return;
    const std::size_t n = seq.size();
    for (std::size_t i = start; i < n; ++i) {
        cur.push_back(seq[i]);
        combinations_with_replacement_rec(seq, i, need - 1, cur, out,
                                          depth + 1);
        cur.pop_back();
    }
}

template <typename T>
void permutations_rec(const std::vector<T>& seq, std::size_t need,
                      std::vector<bool>& used, std::vector<T>& cur,
                      std::vector<std::vector<T> >& out, int depth = 0) {
    check_rec_depth(depth);
    if (cur.size() == need) {
        out.push_back(cur);
        return;
    }
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (used[i]) continue;
        used[i] = true;
        cur.push_back(seq[i]);
        permutations_rec(seq, need, used, cur, out, depth + 1);
        cur.pop_back();
        used[i] = false;
    }
}

template <typename T>
void product_rec(const std::vector<T>& seq, std::size_t need,
                 std::vector<T>& cur, std::vector<std::vector<T> >& out,
                 int depth = 0) {
    check_rec_depth(depth);
    if (cur.size() == need) {
        out.push_back(cur);
        return;
    }
    for (std::size_t i = 0; i < seq.size(); ++i) {
        cur.push_back(seq[i]);
        product_rec(seq, need, cur, out, depth + 1);
        cur.pop_back();
    }
}

template <typename T>
void cartesian_rec(const std::vector<std::vector<T> >& seqs, std::size_t idx,
                   std::vector<T>& cur, std::vector<std::vector<T> >& out,
                   int depth = 0) {
    check_rec_depth(depth);
    if (idx == seqs.size()) {
        out.push_back(cur);
        return;
    }
    for (std::size_t i = 0; i < seqs[idx].size(); ++i) {
        cur.push_back(seqs[idx][i]);
        cartesian_rec(seqs, idx + 1, cur, out, depth + 1);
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


// ---------------------------------------------------------------------------
// graph components (iterables.py strongly_connected_components /
// connected_components, iterative Tarjan in the same order as upstream)
// ---------------------------------------------------------------------------

namespace detail {

template <typename T>
std::size_t graph_vertex_index(const std::vector<T>& verts, const T& v) {
    for (std::size_t i = 0; i < verts.size(); ++i) {
        if (verts[i] == v) return i;
    }
    return verts.size();
}

}  // namespace detail

template <typename T>
std::vector<std::vector<T> > strongly_connected_components(
    const std::vector<T>& vertices,
    const std::vector<std::pair<T, T> >& edges) {
    std::vector<T> uniq;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        if (detail::graph_vertex_index(uniq, vertices[i]) == uniq.size()) {
            uniq.push_back(vertices[i]);
        }
    }
    const std::size_t U = uniq.size();
    std::vector<std::vector<std::size_t> > adj(U);
    for (std::size_t e = 0; e < edges.size(); ++e) {
        const std::size_t u =
            detail::graph_vertex_index(uniq, edges[e].first);
        const std::size_t w =
            detail::graph_vertex_index(uniq, edges[e].second);
        if (u == U || w == U) {
            throw UtilitiesError("edge endpoint not in vertex set");
        }
        adj[u].push_back(w);
    }

    std::vector<long long> indices(U, -1);
    std::vector<long long> lowlink(U, -1);
    std::vector<char> in_stack(U, 0);
    std::vector<std::size_t> stack;
    struct Frame {
        std::size_t v;
        std::size_t next;
    };
    std::vector<Frame> callstack;
    std::vector<std::vector<T> > components;

    for (std::size_t root = 0; root < U; ++root) {
        if (indices[root] != -1) continue;
        indices[root] = lowlink[root] = static_cast<long long>(stack.size());
        stack.push_back(root);
        in_stack[root] = 1;
        callstack.push_back(Frame{root, 0});

        while (!callstack.empty()) {
            const std::size_t v1 = callstack.back().v;
            bool advanced = false;
            if (callstack.back().next < adj[v1].size()) {
                const std::size_t v2 = adj[v1][callstack.back().next++];
                advanced = true;
                if (indices[v2] == -1) {
                    indices[v2] = lowlink[v2] =
                        static_cast<long long>(stack.size());
                    stack.push_back(v2);
                    in_stack[v2] = 1;
                    callstack.push_back(Frame{v2, 0});
                } else if (in_stack[v2]) {
                    lowlink[v1] = std::min(lowlink[v1], indices[v2]);
                }
            }
            if (!advanced) {
                if (lowlink[v1] == indices[v1]) {
                    std::vector<T> component;
                    while (true) {
                        if (stack.empty()) {
                            throw UtilitiesError("invalid Tarjan stack state");
                        }
                        const std::size_t x = stack.back();
                        stack.pop_back();
                        in_stack[x] = 0;
                        component.push_back(uniq[x]);
                        if (x == v1) break;
                    }
                    std::reverse(component.begin(), component.end());
                    components.push_back(component);
                }
                callstack.pop_back();
                if (!callstack.empty()) {
                    const std::size_t parent = callstack.back().v;
                    lowlink[parent] =
                        std::min(lowlink[parent], lowlink[v1]);
                }
            }
        }
    }
    return components;
}

template <typename T>
std::vector<std::vector<T> > connected_components(
    const std::vector<T>& vertices,
    const std::vector<std::pair<T, T> >& edges) {
    std::vector<std::pair<T, T> > undirected;
    undirected.reserve(edges.size() * 2);
    for (std::size_t i = 0; i < edges.size(); ++i) {
        undirected.push_back(edges[i]);
        undirected.push_back(std::make_pair(edges[i].second, edges[i].first));
    }
    return strongly_connected_components(vertices, undirected);
}

// ---------------------------------------------------------------------------
// multiset / roundrobin / sequence_partitions
// ---------------------------------------------------------------------------

template <typename T>
std::vector<std::pair<T, std::size_t> > multiset(const std::vector<T>& seq) {
    std::vector<std::pair<T, std::size_t> > out;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < out.size(); ++j) {
            if (out[j].first == seq[i]) {
                ++out[j].second;
                found = true;
                break;
            }
        }
        if (!found) {
            out.push_back(std::make_pair(seq[i], std::size_t(1)));
        }
    }
    return out;
}

template <typename T>
std::vector<T> roundrobin(const std::vector<std::vector<T> >& seqs) {
    std::vector<T> out;
    std::size_t max_len = 0;
    for (std::size_t i = 0; i < seqs.size(); ++i) {
        max_len = std::max(max_len, seqs[i].size());
    }
    for (std::size_t col = 0; col < max_len; ++col) {
        for (std::size_t i = 0; i < seqs.size(); ++i) {
            if (col < seqs[i].size()) out.push_back(seqs[i][col]);
        }
    }
    return out;
}

namespace detail {

template <typename T>
std::vector<std::vector<std::vector<T> > > sequence_partitions_impl(
    const std::vector<T>& l, int n, bool allow_empty, int depth) {
    check_rec_depth(depth);
    std::vector<std::vector<std::vector<T> > > out;
    if (n < 1) return out;
    // Without empty bins every bin consumes at least one element; pruning
    // here also prevents exponential backtracking on infeasible n > len(l).
    if (!allow_empty &&
        (l.empty() || static_cast<std::size_t>(n) > l.size())) {
        return out;
    }
    if (n == 1) {
        if (!l.empty() || allow_empty) {
            out.push_back(std::vector<std::vector<T> >(1, l));
        }
        return out;
    }
    const std::size_t start = allow_empty ? 0 : 1;
    for (std::size_t i = start; i <= l.size(); ++i) {
        if (!allow_empty && i == l.size()) break;
        std::vector<T> head(l.begin(), l.begin() +
                                         static_cast<std::ptrdiff_t>(i));
        std::vector<T> tail(l.begin() + static_cast<std::ptrdiff_t>(i),
                            l.end());
        std::vector<std::vector<std::vector<T> > > sub =
            sequence_partitions_impl(tail, n - 1, allow_empty, depth + 1);
        for (std::size_t k = 0; k < sub.size(); ++k) {
            std::vector<std::vector<T> > part;
            part.reserve(sub[k].size() + 1);
            part.push_back(head);
            part.insert(part.end(), sub[k].begin(), sub[k].end());
            out.push_back(part);
        }
    }
    return out;
}

}  // namespace detail

template <typename T>
std::vector<std::vector<std::vector<T> > > sequence_partitions(
    const std::vector<T>& l, int n) {
    return detail::sequence_partitions_impl(l, n, false, 0);
}

template <typename T>
std::vector<std::vector<std::vector<T> > > sequence_partitions_empty(
    const std::vector<T>& l, int n) {
    return detail::sequence_partitions_impl(l, n, true, 0);
}

// ---------------------------------------------------------------------------
// integer partitions (iterables.py partitions / ordered_partitions)
// ---------------------------------------------------------------------------

struct PartitionInfo {
    std::size_t count;
    std::map<int, std::size_t> parts;
};

namespace detail {

inline std::vector<PartitionInfo> partitions_core(int n, bool has_m, int m_in,
                                                  bool has_k, int k_in) {
    std::vector<PartitionInfo> out;
    if (n <= 0 || (has_m && m_in < 1) || (has_k && k_in < 1) ||
        (has_m && has_k &&
         static_cast<long long>(m_in) * static_cast<long long>(k_in) < n)) {
        PartitionInfo empty_info;
        empty_info.count = 0;
        out.push_back(empty_info);
        return out;
    }
    int m = has_m ? std::min(m_in, n) : n;
    int k = std::min(has_k ? k_in : n, n);
    int q = n / k;
    int r = n % k;
    std::map<int, std::size_t> ms;
    ms[k] = static_cast<std::size_t>(q);
    std::vector<int> keys(1, k);
    if (r) {
        ms[r] = 1;
        keys.push_back(r);
    }
    int room = m - q - (r ? 1 : 0);

    auto emit = [&]() {
        PartitionInfo info;
        info.count = 0;
        for (std::map<int, std::size_t>::const_iterator it = ms.begin();
             it != ms.end(); ++it) {
            info.count += it->second;
        }
        info.parts = ms;
        out.push_back(info);
    };
    emit();

    while (!(keys.size() == 1 && keys[0] == 1)) {
        int reuse = 0;
        if (!keys.empty() && keys.back() == 1) {
            keys.pop_back();
            std::map<int, std::size_t>::iterator it = ms.find(1);
            if (it != ms.end()) {
                reuse = static_cast<int>(it->second);
                ms.erase(it);
            }
            room += reuse;
        }
        int need = 0;
        while (true) {
            if (keys.empty()) return out;
            const int i_orig = keys.back();
            std::map<int, std::size_t>::iterator it = ms.find(i_orig);
            if (it == ms.end()) {
                throw UtilitiesError("invalid partition state");
            }
            const int newcount = static_cast<int>(it->second) - 1;
            it->second = static_cast<std::size_t>(newcount);
            reuse += i_orig;
            if (newcount == 0) {
                keys.pop_back();
                ms.erase(i_orig);
            }
            room += 1;
            const int i = i_orig - 1;
            if (i <= 0) return out;
            const int qq = reuse / i;
            const int rr = reuse % i;
            need = qq + (rr ? 1 : 0);
            if (need > room) {
                if (keys.empty()) return out;
                continue;
            }
            ms[i] = static_cast<std::size_t>(qq);
            keys.push_back(i);
            if (rr) {
                ms[rr] = 1;
                keys.push_back(rr);
            }
            break;
        }
        room -= need;
        emit();
    }
    return out;
}

}  // namespace detail

inline std::vector<std::map<int, std::size_t> > partitions(int n) {
    std::vector<PartitionInfo> infos =
        detail::partitions_core(n, false, 0, false, 0);
    std::vector<std::map<int, std::size_t> > out;
    for (std::size_t i = 0; i < infos.size(); ++i) {
        out.push_back(infos[i].parts);
    }
    return out;
}

inline std::vector<std::map<int, std::size_t> > partitions(int n, int m) {
    std::vector<PartitionInfo> infos =
        detail::partitions_core(n, true, m, false, 0);
    std::vector<std::map<int, std::size_t> > out;
    for (std::size_t i = 0; i < infos.size(); ++i) {
        out.push_back(infos[i].parts);
    }
    return out;
}

inline std::vector<std::map<int, std::size_t> > partitions(int n, int m,
                                                           int k) {
    std::vector<PartitionInfo> infos =
        detail::partitions_core(n, true, m, true, k);
    std::vector<std::map<int, std::size_t> > out;
    for (std::size_t i = 0; i < infos.size(); ++i) {
        out.push_back(infos[i].parts);
    }
    return out;
}

inline std::vector<PartitionInfo> partitions_with_size(int n) {
    return detail::partitions_core(n, false, 0, false, 0);
}

inline std::vector<PartitionInfo> partitions_with_size(int n, int m) {
    return detail::partitions_core(n, true, m, false, 0);
}

inline std::vector<PartitionInfo> partitions_with_size(int n, int m, int k) {
    return detail::partitions_core(n, true, m, true, k);
}

// ordered_partitions mirrors iterables.py::ordered_partitions.
inline std::vector<std::vector<int> > ordered_partitions(int n, int m = -1,
                                                         bool sort = true) {
    std::vector<std::vector<int> > out;
    if (n < 1 || (m != -1 && m < 1)) {
        out.push_back(std::vector<int>());
        return out;
    }
    if (m == -1) {
        std::vector<int> a(static_cast<std::size_t>(n), 1);
        int y = -1;
        int v = n;
        while (v > 0) {
            --v;
            int x = a[static_cast<std::size_t>(v)] + 1;
            while (y >= 2 * x) {
                a[static_cast<std::size_t>(v)] = x;
                y -= x;
                ++v;
            }
            const int w = v + 1;
            while (x <= y) {
                a[static_cast<std::size_t>(v)] = x;
                if (w < static_cast<int>(a.size())) {
                    a[static_cast<std::size_t>(w)] = y;
                } else {
                    throw UtilitiesError("ordered_partitions index out of range");
                }
                out.push_back(std::vector<int>(
                    a.begin(),
                    a.begin() + static_cast<std::ptrdiff_t>(w + 1)));
                ++x;
                --y;
            }
            a[static_cast<std::size_t>(v)] = x + y;
            y = a[static_cast<std::size_t>(v)] - 1;
            out.push_back(std::vector<int>(
                a.begin(), a.begin() + static_cast<std::ptrdiff_t>(w)));
        }
        return out;
    }
    if (m == 1) {
        out.push_back(std::vector<int>(1, n));
        return out;
    }
    if (n == m) {
        out.push_back(std::vector<int>(static_cast<std::size_t>(n), 1));
        return out;
    }
    for (int b = 1; b <= n / m; ++b) {
        std::vector<int> a(static_cast<std::size_t>(m), b);
        const int x = n - b * m;
        if (x == 0) {
            if (sort) out.push_back(a);
        } else if (!sort && x <= m) {
            std::vector<std::vector<int> > axs =
                ordered_partitions(x, -1, false);
            for (std::size_t q = 0; q < axs.size(); ++q) {
                const std::vector<int>& ax = axs[q];
                const std::size_t mi = ax.size();
                if (mi > a.size()) {
                    throw UtilitiesError("ordered_partitions slice mismatch");
                }
                const std::size_t start = a.size() - mi;
                a.resize(start);
                for (std::size_t i = 0; i < ax.size(); ++i) {
                    a.push_back(ax[i] + b);
                }
                out.push_back(a);
                a.resize(start);
                a.insert(a.end(), mi, b);
            }
        } else {
            for (int mi = 1; mi < m; ++mi) {
                std::vector<std::vector<int> > axs =
                    ordered_partitions(x, mi, true);
                for (std::size_t q = 0; q < axs.size(); ++q) {
                    const std::vector<int>& ax = axs[q];
                    if (ax.size() > a.size()) {
                        throw UtilitiesError(
                            "ordered_partitions slice mismatch");
                    }
                    const std::size_t start = a.size() - ax.size();
                    a.resize(start);
                    for (std::size_t i = 0; i < ax.size(); ++i) {
                        a.push_back(ax[i] + b);
                    }
                    out.push_back(a);
                    a.resize(start);
                    a.insert(a.end(), static_cast<std::size_t>(mi),
                             b);
                }
            }
        }
    }
    return out;
}

// binary_partitions generates one vector copy per yielded state.  Upstream
// yields the same mutable list reference; materializing it without copying
// aliases later mutations, which is why the C++ API returns independent values.
inline std::vector<std::vector<int> > binary_partitions(int n) {
    std::vector<std::vector<int> > out;
    if (n < 1) return out;
    int power = 1;
    while (power < n) {
        if (power > std::numeric_limits<int>::max() / 2) {
            throw UtilitiesError("binary_partitions input too large");
        }
        power <<= 1;
    }
    int acc = 0;
    std::vector<int> partition;
    while (power > 0) {
        if (acc + power <= n) {
            partition.push_back(power);
            acc += power;
        }
        power >>= 1;
    }
    int last_num = static_cast<int>(partition.size()) - 1 - (n & 1);
    while (last_num >= 0) {
        out.push_back(partition);
        if (partition[static_cast<std::size_t>(last_num)] == 2) {
            partition[static_cast<std::size_t>(last_num)] = 1;
            partition.push_back(1);
            --last_num;
            continue;
        }
        partition.push_back(1);
        partition[static_cast<std::size_t>(last_num)] >>= 1;
        const int x_init = partition[static_cast<std::size_t>(last_num)];
        partition[static_cast<std::size_t>(last_num + 1)] = x_init;
        const int x0 = x_init;
        ++last_num;
        int x = x0;
        while (x > 1) {
            const int tail = static_cast<int>(partition.size()) - last_num - 1;
            if (x <= tail) {
                const std::size_t drop = static_cast<std::size_t>(x - 1);
                if (drop >= partition.size()) {
                    partition.clear();
                } else {
                    partition.resize(partition.size() - drop);
                }
                ++last_num;
                if (last_num >= static_cast<int>(partition.size())) {
                    partition.resize(static_cast<std::size_t>(last_num + 1));
                }
                partition[static_cast<std::size_t>(last_num)] = x;
            } else {
                x >>= 1;
            }
        }
    }
    out.push_back(std::vector<int>(static_cast<std::size_t>(n), 1));
    return out;
}

// ---------------------------------------------------------------------------
// multiset combinations / permutations, signs
// ---------------------------------------------------------------------------

namespace detail {

template <typename T>
void multiset_combinations_rec(
    const std::vector<std::pair<T, int> >& g, int n,
    std::vector<std::vector<T> >& out, int depth) {
    check_rec_depth(depth);
    if (n < 0) throw UtilitiesError("n cannot be negative");
    long long N = 0;
    for (std::size_t i = 0; i < g.size(); ++i) N += g[i].second;
    if (n == 0) {
        out.push_back(std::vector<T>());
        return;
    }
    if (n > N) return;
    for (std::size_t i = 0; i < g.size(); ++i) {
        const T& k = g[i].first;
        int v = g[i].second;
        if (v >= n) {
            out.push_back(std::vector<T>(static_cast<std::size_t>(n), k));
            v = n - 1;
        }
        const int top = std::min(n, v);
        for (int vv = top; vv >= 1; --vv) {
            std::vector<std::pair<T, int> > suffix(g.begin() +
                                                       static_cast<std::ptrdiff_t>(i + 1),
                                                   g.end());
            std::vector<std::vector<T> > tail;
            multiset_combinations_rec(suffix, n - vv, tail, depth + 1);
            for (std::size_t j = 0; j < tail.size(); ++j) {
                std::vector<T> rv(static_cast<std::size_t>(vv), k);
                rv.insert(rv.end(), tail[j].begin(), tail[j].end());
                if (static_cast<int>(rv.size()) == n) out.push_back(rv);
            }
        }
    }
}

template <typename T>
std::vector<std::pair<T, int> > sorted_multiset_groups(
    const std::vector<T>& m) {
    std::vector<T> vals = m;
    std::sort(vals.begin(), vals.end());
    std::vector<std::pair<T, int> > g;
    for (std::size_t i = 0; i < vals.size(); ++i) {
        if (g.empty() || !(g.back().first == vals[i])) {
            g.push_back(std::make_pair(vals[i], 1));
        } else {
            ++g.back().second;
        }
    }
    return g;
}

template <typename T>
void multiset_permutations_core(
    std::vector<std::pair<T, int> >& do_groups, int size, bool has_size,
    std::vector<std::vector<T> >& out, int depth) {
    check_rec_depth(depth);
    long long SUM = 0;
    std::vector<std::size_t> active;
    for (std::size_t i = 0; i < do_groups.size(); ++i) {
        if (do_groups[i].second > 0) {
            active.push_back(i);
            SUM += do_groups[i].second;
        }
    }
    if (active.empty() || (has_size && (size > SUM || size < 1))) {
        if ((active.empty() && !has_size) || (has_size && size == 0)) {
            out.push_back(std::vector<T>());
        }
        return;
    }
    if (has_size && size == 1) {
        for (std::size_t a = 0; a < active.size(); ++a) {
            out.push_back(std::vector<T>(
                1, do_groups[active[a]].first));
        }
        return;
    }
    if (active.size() == 1) {
        const std::size_t idx = active[0];
        int v = do_groups[idx].second;
        if (has_size) {
            v = (size <= v) ? size : 0;
        }
        if (v > 0) {
            out.push_back(std::vector<T>(static_cast<std::size_t>(v),
                                         do_groups[idx].first));
        }
        return;
    }
    bool all_one = true;
    for (std::size_t a = 0; a < active.size(); ++a) {
        if (do_groups[active[a]].second != 1) {
            all_one = false;
            break;
        }
    }
    if (all_one) {
        std::vector<T> keys;
        for (std::size_t a = 0; a < active.size(); ++a) {
            keys.push_back(do_groups[active[a]].first);
        }
        const int r = has_size ? size : static_cast<int>(keys.size());
        std::vector<std::vector<T> > perms = variations(keys, r, false);
        out.insert(out.end(), perms.begin(), perms.end());
        return;
    }
    const int target = has_size ? size : static_cast<int>(SUM);
    for (std::size_t a = 0; a < active.size(); ++a) {
        const std::size_t idx = active[a];
        const T k = do_groups[idx].first;
        --do_groups[idx].second;
        std::vector<std::vector<T> > sub;
        multiset_permutations_core(do_groups, target - 1, true, sub,
                                   depth + 1);
        for (std::size_t j = 0; j < sub.size(); ++j) {
            if (!sub[j].empty()) {
                std::vector<T> rv;
                rv.reserve(sub[j].size() + 1);
                rv.push_back(k);
                rv.insert(rv.end(), sub[j].begin(), sub[j].end());
                out.push_back(rv);
            }
        }
        ++do_groups[idx].second;
    }
}

}  // namespace detail

template <typename T>
std::vector<std::vector<T> > multiset_combinations(const std::vector<T>& m,
                                                   int n) {
    if (n < 0) throw UtilitiesError("n cannot be negative");
    std::vector<std::vector<T> > out;
    if (n > static_cast<int>(m.size())) return out;
    std::vector<std::pair<T, int> > g = detail::sorted_multiset_groups(m);
    detail::multiset_combinations_rec(g, n, out, 0);
    return out;
}

template <typename T>
std::vector<std::vector<T> > multiset_permutations(const std::vector<T>& m) {
    std::vector<std::pair<T, int> > g = detail::sorted_multiset_groups(m);
    std::vector<std::vector<T> > out;
    detail::multiset_permutations_core(g, 0, false, out, 0);
    return out;
}

template <typename T>
std::vector<std::vector<T> > multiset_permutations(const std::vector<T>& m,
                                                   int size) {
    std::vector<std::pair<T, int> > g = detail::sorted_multiset_groups(m);
    std::vector<std::vector<T> > out;
    detail::multiset_permutations_core(g, size, true, out, 0);
    return out;
}

namespace detail {

template <typename T>
void permute_signs_rec(const std::vector<T>& t,
                       const std::vector<std::size_t>& nonzero,
                       long long pos, std::vector<T>& cur,
                       std::vector<std::vector<T> >& out, int depth) {
    check_rec_depth(depth);
    if (pos < 0) {
        out.push_back(cur);
        return;
    }
    const std::size_t idx = nonzero[static_cast<std::size_t>(pos)];
    const T orig = t[idx];
    cur[idx] = orig;
    permute_signs_rec(t, nonzero, pos - 1, cur, out, depth + 1);
    cur[idx] = -orig;
    permute_signs_rec(t, nonzero, pos - 1, cur, out, depth + 1);
    cur[idx] = orig;
}

}  // namespace detail

template <typename T>
std::vector<std::vector<T> > permute_signs(const std::vector<T>& t) {
    std::vector<std::size_t> nonzero;
    for (std::size_t i = 0; i < t.size(); ++i) {
        if (!(t[i] == T(0))) nonzero.push_back(i);
    }
    std::vector<std::vector<T> > out;
    std::vector<T> cur = t;
    detail::permute_signs_rec(t, nonzero,
                              static_cast<long long>(nonzero.size()) - 1,
                              cur, out, 0);
    return out;
}

template <typename T>
std::vector<std::vector<T> > signed_permutations(const std::vector<T>& t) {
    std::vector<std::vector<T> > perms = multiset_permutations(t);
    std::vector<std::vector<T> > out;
    for (std::size_t i = 0; i < perms.size(); ++i) {
        std::vector<std::vector<T> > signed_part = permute_signs(perms[i]);
        out.insert(out.end(), signed_part.begin(), signed_part.end());
    }
    return out;
}

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_ITERABLES_HPP