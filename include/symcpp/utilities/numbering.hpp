// SymC++ utilities/numbering.hpp
// Port of sympy/utilities/iterables.py::numbered_symbols for plain Symbols.
#ifndef SYMCPP_UTILITIES_NUMBERING_HPP
#define SYMCPP_UTILITIES_NUMBERING_HPP

#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/utilities/exceptions.hpp"

namespace symcpp {
namespace utilities {

// Infinite stream of Symbols prefix + start, prefix + start + 1, ...
// Excluded Symbols are skipped using SymPy structural equality.  Counter
// overflow raises UtilitiesError instead of wrapping or looping forever.
class NumberedSymbols {
public:
    explicit NumberedSymbols(std::string prefix = "x", long long start = 0,
                             std::vector<ExprPtr> exclude =
                                 std::vector<ExprPtr>())
        : prefix_(std::move(prefix)),
          next_index_(start),
          exclude_(std::move(exclude)),
          overflowed_(false) {}

    ExprPtr next() {
        if (overflowed_) {
            throw UtilitiesError("numbered_symbols index overflow");
        }
        while (true) {
            const std::string name = prefix_ + std::to_string(next_index_);
            ExprPtr sym = Symbol::make(name);
            if (next_index_ == std::numeric_limits<long long>::max()) {
                overflowed_ = true;
            } else {
                ++next_index_;
            }
            if (!is_excluded(sym)) return sym;
            if (overflowed_) {
                throw UtilitiesError("numbered_symbols index overflow");
            }
        }
    }

    std::vector<ExprPtr> take(std::size_t n) {
        std::vector<ExprPtr> out;
        out.reserve(n);
        for (std::size_t i = 0; i < n; ++i) out.push_back(next());
        return out;
    }

    const std::string& prefix() const { return prefix_; }
    long long next_index() const { return next_index_; }
    bool overflowed() const { return overflowed_; }

private:
    bool is_excluded(const ExprPtr& sym) const {
        for (std::size_t i = 0; i < exclude_.size(); ++i) {
            if (eq(sym, exclude_[i])) return true;
        }
        return false;
    }

    std::string prefix_;
    long long next_index_;
    std::vector<ExprPtr> exclude_;
    bool overflowed_;
};

inline NumberedSymbols numbered_symbols(
    std::string prefix = "x", long long start = 0,
    std::vector<ExprPtr> exclude = std::vector<ExprPtr>()) {
    return NumberedSymbols(std::move(prefix), start, std::move(exclude));
}

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_NUMBERING_HPP
