// Source-private port of sympy/core/exprtools.py Factors.
// Frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86.
//
// The class stores a product as a map from canonical factor bases to their
// exponents (which may themselves be symbolic Add/Mul expressions).  This
// first port covers the operations needed by simplify/radsimp.cpp
// collect_const(): construction from expressions/numbers, as_expr(), mul()
// and div().  Non-commutative parts do not exist in the current core.
#ifndef SYMCPP_SRC_CORE_EXPRTOOLS_FACTORS_HPP
#define SYMCPP_SRC_CORE_EXPRTOOLS_FACTORS_HPP

#include <map>
#include <utility>

#include "symcpp/core/basic.hpp"
#include "core/internal.hpp"

namespace symcpp {
namespace detail {

class Factors {
public:
    // Factors(None) / Factors(1).
    Factors();
    // Factors(expr); mirrors the constructor branches for numbers, atoms,
    // powers and commutative products.
    explicit Factors(const ExprPtr& expr);

    // Factors(dict): normalize -1 / 1 / I exponent entries like upstream.
    static Factors from_map(
        const std::map<ExprPtr, ExprPtr, BasicCompareLess>& raw);

    bool is_one() const { return factors_.empty(); }
    bool is_zero() const;

    ExprPtr as_expr() const;

    Factors mul(const Factors& other) const;
    std::pair<Factors, Factors> div(const Factors& other) const;
    Factors quo(const Factors& other) const;
    Factors rem(const Factors& other) const;
    std::pair<Factors, Factors> normal(const Factors& other) const;
    Factors pow(long long other) const;
    Factors gcd(const Factors& other) const;
    Factors lcm(const Factors& other) const;

    const std::map<ExprPtr, ExprPtr, BasicCompareLess>& factors() const {
        return factors_;
    }

private:
    Factors(std::map<ExprPtr, ExprPtr, BasicCompareLess> factors);

    std::map<ExprPtr, ExprPtr, BasicCompareLess> factors_;
};

// Expr.as_base_exp() restricted to the node kinds of this core: Pow gives
// (base, exp), exp(arg) gives (E, arg) via ExpBase, other expressions give
// (self, 1).
std::pair<ExprPtr, ExprPtr> factors_as_base_exp(const ExprPtr& expr);

// Expr.extract_additively(c): return self - c when matching coefficients move
// towards zero, otherwise a null ExprPtr.  Covers the number / additive /
// single-term cases used by Factors.div().
ExprPtr extract_additively(const ExprPtr& self, const ExprPtr& c);

// Raw Mul/Coeff helpers used only inside core/simplify internals.
ExprPtr factors_keep_coeff(const ExprPtr& coeff, const ExprPtr& factors,
                           bool clear = true, bool sign = false);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_EXPRTOOLS_FACTORS_HPP
