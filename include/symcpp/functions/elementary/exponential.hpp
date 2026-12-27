// SymC++ functions/elementary/exponential.hpp
// Port of sympy/functions/elementary/exponential.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: exp and log (natural logarithm), plus their core evaluation rules.
#ifndef SYMCPP_FUNCTIONS_ELEMENTARY_EXPONENTIAL_HPP
#define SYMCPP_FUNCTIONS_ELEMENTARY_EXPONENTIAL_HPP

#include <string>
#include <tuple>

#include "symcpp/core/expr.hpp"

namespace symcpp {

// Exponential function exp(x) (sympy.functions.elementary.exponential.exp).
class exp : public Expr {
public:
    // Evaluated constructor, equivalent to Python exp(arg).
    static ExprPtr make(const ExprPtr& arg);

    const ExprPtr& arg() const { return args()[0]; }

    NodeKind kind() const override { return NodeKind_Exp; }
    const char* type_name() const override { return "exp"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10, std::string("exp"));
    }

private:
    explicit exp(const ExprPtr& arg);
};

// Natural logarithm log(x) (sympy.functions.elementary.exponential.log).
class log : public Expr {
public:
    // Evaluated constructor, equivalent to Python log(arg).
    static ExprPtr make(const ExprPtr& arg);

    const ExprPtr& arg() const { return args()[0]; }

    NodeKind kind() const override { return NodeKind_Log; }
    const char* type_name() const override { return "log"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 11, std::string("log"));
    }

private:
    explicit log(const ExprPtr& arg);
};

}  // namespace symcpp

#endif  // SYMCPP_FUNCTIONS_ELEMENTARY_EXPONENTIAL_HPP