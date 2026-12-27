// SymC++ core/add.hpp
// Port of sympy/core/add.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_ADD_HPP
#define SYMCPP_CORE_ADD_HPP

#include <string>
#include <tuple>
#include <vector>

#include "symcpp/core/expr.hpp"

namespace symcpp {

// Sum of terms with automatic like-term collection (sympy.core.add.Add).
class Add : public Expr {
public:
    // Normalizing constructor; args may be arbitrary expressions.
    static ExprPtr make(const std::vector<ExprPtr>& args);
    // Fast constructor for already canonical, non-empty, sorted args (len >= 2).
    static ExprPtr from_canonical_args(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_Add; }
    const char* type_name() const override { return "Add"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(3, 1, std::string("Add"));
    }

private:
    explicit Add(const std::vector<ExprPtr>& args);
};

ExprPtr add(const std::vector<ExprPtr>& args);
ExprPtr add(const ExprPtr& a, const ExprPtr& b);
ExprPtr sub(const ExprPtr& a, const ExprPtr& b);

}  // namespace symcpp

#endif  // SYMCPP_CORE_ADD_HPP