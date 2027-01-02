// SymC++ series/limits.hpp
// First slice of sympy/series/limits.py.  Core has no Infinity/-oo, so finite
// limits (including 0/0 cancellation by L'Hopital) are supported and divergent
// or infinite limits raise LimitError.
#ifndef SYMCPP_SERIES_LIMITS_HPP
#define SYMCPP_SERIES_LIMITS_HPP

#include <stdexcept>
#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {

class LimitError : public std::runtime_error {
public:
    explicit LimitError(const std::string& message) : std::runtime_error(message) {}
};

enum class LimitDirection { Both, Left, Right };

// limit(expr, symbol, point) around finite point (default two-sided).
ExprPtr limit(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point,
              LimitDirection direction = LimitDirection::Both);
// Convenience names for one-sided limits.
ExprPtr limit_left(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point);
ExprPtr limit_right(const ExprPtr& expr, const ExprPtr& symbol, const ExprPtr& point);

}  // namespace symcpp

#endif  // SYMCPP_SERIES_LIMITS_HPP
