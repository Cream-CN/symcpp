// Source-private helpers shared by core and printing implementations.
#ifndef SYMCPP_SRC_CORE_INTERNAL_HPP
#define SYMCPP_SRC_CORE_INTERNAL_HPP

#include <utility>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/expr.hpp"

namespace symcpp {
namespace detail {

// default_sort_key comparison (sympy.core.sorting.default_sort_key).
int sort_key_cmp(const ExprPtr& a, const ExprPtr& b);

struct SortKeyLess {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        return sort_key_cmp(a, b) < 0;
    }
};

struct BasicCompareLess {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        return a->compare(*b) < 0;
    }
};

// (coefficient, rest) like sympy Expr.as_coeff_Mul().
std::pair<ExprPtr, ExprPtr> as_coeff_mul(const ExprPtr& e);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_INTERNAL_HPP