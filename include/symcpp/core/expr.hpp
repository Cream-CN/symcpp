// SymC++ core/expr.hpp
// Port of sympy/core/expr.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_EXPR_HPP
#define SYMCPP_CORE_EXPR_HPP

#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// Base class of non-atomic expressions (sympy.core.expr.Expr).
class Expr : public Basic {
public:
    ~Expr() override;

protected:
    explicit Expr(std::vector<ExprPtr> args);
};

// Ordered views used by Add/Mul printers and sort keys.
// sympy Expr.as_ordered_terms(): monomial (lex) order, highest first.
std::vector<ExprPtr> as_ordered_terms(const ExprPtr& expr);
// sympy Expr.as_ordered_factors(): sorted by default_sort_key.
std::vector<ExprPtr> as_ordered_factors(const ExprPtr& expr);

}  // namespace symcpp

#endif  // SYMCPP_CORE_EXPR_HPP