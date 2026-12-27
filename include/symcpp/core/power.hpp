// SymC++ core/power.hpp
// Port of sympy/core/power.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_POWER_HPP
#define SYMCPP_CORE_POWER_HPP

#include <string>
#include <tuple>
#include <vector>

#include "symcpp/core/expr.hpp"

namespace symcpp {

// Exponentiation (sympy.core.power.Pow).
class Pow : public Expr {
public:
    static ExprPtr make(const ExprPtr& base, const ExprPtr& exp);
    // Fast constructor for an already canonical power.
    static ExprPtr from_canonical_args(const ExprPtr& base, const ExprPtr& exp);

    const ExprPtr& base() const { return args()[0]; }
    const ExprPtr& exp() const { return args()[1]; }

    NodeKind kind() const override { return NodeKind_Pow; }
    const char* type_name() const override { return "Pow"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(3, 2, std::string("Pow"));
    }

private:
    Pow(const ExprPtr& base, const ExprPtr& exp);
};

ExprPtr pow(const ExprPtr& base, const ExprPtr& exp);
ExprPtr sqrt(const ExprPtr& base);

}  // namespace symcpp

#endif  // SYMCPP_CORE_POWER_HPP