// SymC++ core/mul.hpp
// Port of sympy/core/mul.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_MUL_HPP
#define SYMCPP_CORE_MUL_HPP

#include <string>
#include <tuple>
#include <vector>

#include "symcpp/core/expr.hpp"

namespace symcpp {

// Product of factors with automatic coefficient and power collection
// (sympy.core.mul.Mul).
class Mul : public Expr {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);
    // Fast constructor for already canonical, sorted args (len >= 2).
    static ExprPtr from_canonical_args(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_Mul; }
    const char* type_name() const override { return "Mul"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(3, 0, std::string("Mul"));
    }

private:
    explicit Mul(const std::vector<ExprPtr>& args);
};

ExprPtr mul(const std::vector<ExprPtr>& args);
ExprPtr mul(const ExprPtr& a, const ExprPtr& b);
ExprPtr div(const ExprPtr& a, const ExprPtr& b);

}  // namespace symcpp

#endif  // SYMCPP_CORE_MUL_HPP