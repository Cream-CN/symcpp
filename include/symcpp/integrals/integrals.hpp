// SymC++ integrals/integrals.hpp
// First slice of sympy/integrals/: indefinite/definite integration covering
// polynomials, linear-denominator rational terms, linear-substitution exp/log
// heuristics and a small integration-by-parts slice.
#ifndef SYMCPP_INTEGRALS_INTEGRALS_HPP
#define SYMCPP_INTEGRALS_INTEGRALS_HPP

#include <stdexcept>
#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {

class IntegralError : public std::runtime_error {
public:
    explicit IntegralError(const std::string& message) : std::runtime_error(message) {}
};

// integrate(expr, symbol): indefinite integral (no constant of integration).
ExprPtr integrate(const ExprPtr& expr, const ExprPtr& symbol);
// integrate_rational(expr, symbol): rational-function slice entry point.
ExprPtr integrate_rational(const ExprPtr& expr, const ExprPtr& symbol);
// integrate_definite(expr, symbol, lower, upper): finite rational endpoints.
ExprPtr integrate_definite(const ExprPtr& expr, const ExprPtr& symbol,
                           const ExprPtr& lower, const ExprPtr& upper);

}  // namespace symcpp

#endif  // SYMCPP_INTEGRALS_INTEGRALS_HPP
