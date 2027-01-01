// SymC++ simplify/powsimp.hpp
// Port surface of sympy/simplify/powsimp.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// First slice: powsimp() power-combination pass and powdenest() power
// denesting for the expression core currently available (Symbol, exact
// Rational, Add, Mul, Pow, exp, log).  Assumption-carrying Symbols are not
// part of the core yet, so the force=False branch only combines bases whose
// assumptions the existing three-valued ask() engine can decide.
#ifndef SYMCPP_SIMPLIFY_POWSIMP_HPP
#define SYMCPP_SIMPLIFY_POWSIMP_HPP

#include <string>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/coreerrors.hpp"

namespace symcpp {

// Keyword `combine` of sympy.simplify.powsimp.powsimp.
enum class PowsimpCombine {
    Base,  // "base": combine bases that share an exponent
    Exp,   // "exp": combine exponents that share a base
    All    // "all": exp pass followed by base pass
};

// Matches powsimp(expr, deep=False, combine='all', force=False).
struct PowsimpOptions {
    PowsimpCombine combine;
    bool deep;
    bool force;

    PowsimpOptions()
        : combine(PowsimpCombine::All), deep(false), force(false) {}
};

// powsimp(expr) with default options.
ExprPtr powsimp(const ExprPtr& expr);

// powsimp(expr, deep=..., combine=..., force=...).
ExprPtr powsimp(const ExprPtr& expr, const PowsimpOptions& options);

// Convenience overload taking the upstream keyword spelling
// combine="all" | "exp" | "base".  Throws BaseCoreError for anything else
// (upstream raises ValueError).
ExprPtr powsimp(const ExprPtr& expr, const std::string& combine,
                bool deep = false, bool force = false);

// powdenest(eq, force=False).  The `polar` keyword is not implemented in
// this slice (there is no polar node/assumption support yet); passing
// force=True follows the upstream force path for the supported core.
ExprPtr powdenest(const ExprPtr& expr, bool force = false);

}  // namespace symcpp

#endif  // SYMCPP_SIMPLIFY_POWSIMP_HPP
