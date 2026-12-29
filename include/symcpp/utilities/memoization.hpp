// SymC++ utilities/memoization.hpp
// Port of sympy/utilities/memoization.py (recurrence_memo and
// assoc_recurrence_memo) for C++ recurrence sequences.
#ifndef SYMCPP_UTILITIES_MEMOIZATION_HPP
#define SYMCPP_UTILITIES_MEMOIZATION_HPP

#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace symcpp {
namespace utilities {

// Counterpart of @recurrence_memo(initial): cache grows on demand and keeps
// both the whole sequence and slice-style lookup helpers.
template <typename T, typename F>
class RecurrenceMemo {
public:
    RecurrenceMemo(std::vector<T> initial, F recurrence)
        : cache_(std::move(initial)), recurrence_(std::move(recurrence)) {}

    const T& operator()(std::size_t n) {
        if (n < cache_.size()) return cache_[n];
        for (std::size_t i = cache_.size(); i <= n; ++i) {
            cache_.push_back(recurrence_(i, cache_));
        }
        return cache_.back();
    }

    std::size_t cache_length() const { return cache_.size(); }

    const T& fetch_item(std::size_t index) const {
        if (index >= cache_.size()) {
            throw std::out_of_range("recurrence memo index out of range");
        }
        return cache_[index];
    }

    // Python slice cache[start:stop] with non-negative bounds.
    std::vector<T> fetch_range(std::size_t start, std::size_t stop) const {
        if (start > stop) return std::vector<T>();
        if (stop > cache_.size()) stop = cache_.size();
        if (start > cache_.size()) start = cache_.size();
        return std::vector<T>(cache_.begin() +
                                  static_cast<std::ptrdiff_t>(start),
                              cache_.begin() +
                                  static_cast<std::ptrdiff_t>(stop));
    }

private:
    std::vector<T> cache_;
    F recurrence_;
};

template <typename T, typename F>
RecurrenceMemo<T, typename std::decay<F>::type> recurrence_memo(
    std::vector<T> initial, F recurrence) {
    return RecurrenceMemo<T, typename std::decay<F>::type>(
        std::move(initial), std::move(recurrence));
}

// Counterpart of @assoc_recurrence_memo(base_seq): row i stores the base value
// at column 0 and recurrence(i, j, cache) for 1 <= j <= i.  As upstream notes,
// the helper only covers m <= n cases; out-of-range columns raise out_of_range.
template <typename T, typename Base, typename F>
class AssocRecurrenceMemo {
public:
    AssocRecurrenceMemo(Base base, F recurrence)
        : base_(std::move(base)), recurrence_(std::move(recurrence)) {}

    const T& operator()(std::size_t n, std::size_t m) {
        if (n >= cache_.size()) {
            for (std::size_t i = cache_.size(); i <= n; ++i) {
                cache_.push_back(std::vector<T>(1, base_(i)));
                for (std::size_t j = 1; j <= i; ++j) {
                    T value = recurrence_(i, j, cache_);
                    cache_[i].push_back(value);
                }
            }
        }
        if (m >= cache_[n].size()) {
            throw std::out_of_range("associated recurrence column out of range");
        }
        return cache_[n][m];
    }

    std::size_t cache_length() const { return cache_.size(); }

    const std::vector<T>& fetch_row(std::size_t n) const {
        if (n >= cache_.size()) {
            throw std::out_of_range("associated recurrence row out of range");
        }
        return cache_[n];
    }

private:
    std::vector<std::vector<T> > cache_;
    Base base_;
    F recurrence_;
};

template <typename T, typename Base, typename F>
AssocRecurrenceMemo<T, typename std::decay<Base>::type,
                    typename std::decay<F>::type>
assoc_recurrence_memo(Base base, F recurrence) {
    return AssocRecurrenceMemo<T, typename std::decay<Base>::type,
                               typename std::decay<F>::type>(
        std::move(base), std::move(recurrence));
}

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_MEMOIZATION_HPP