// SymC++ core/assumptions.hpp
// Port of sympy/core/assumptions.py + sympy/core/facts.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Every SymPy object answers questions such as ``expr.is_positive`` through a
// propositional rule engine: each class may implement ``_eval_is_<fact>``
// handlers, and the answers are completed by the implication tables compiled
// from the rules in sympy/core/assumptions.py.  This header exposes the same
// query interface with three-valued results.
#ifndef SYMCPP_CORE_ASSUMPTIONS_HPP
#define SYMCPP_CORE_ASSUMPTIONS_HPP

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// Three-valued logic, matching sympy's True / False / None.
enum Tri {
    Tri_False = 0,
    Tri_True = 1,
    Tri_Unknown = 2
};

// sympy.core.logic.fuzzy_not.
Tri tri_not(Tri value);
// "True" / "False" / "None", as Python prints them.
const char* tri_str(Tri value);

// Fact names known to this build, sorted; a superset of the upstream
// `_assume_defined` set only by "polar".
const std::vector<std::string>& fact_names();
bool is_known_fact(const std::string& fact);

// Equivalent of `getattr(expr, "is_<fact>")`.
Tri ask(const ExprPtr& expr, const std::string& fact);
Tri ask(const Basic& expr, const std::string& fact);

// sympy.core.assumptions.assumptions(): the facts that could be decided.
std::map<std::string, Tri> known_assumptions(const ExprPtr& expr);

// sympy Expr.is_number: no free symbols; computed structurally, not by the
// rule engine.
bool expr_is_number(const Basic& expr);

// Typed shortcuts mirroring the `is_*` properties.
#define SYMCPP_DECLARE_ASSUMPTION(name) \
    inline Tri is_##name(const ExprPtr& expr) { return ask(expr, #name); }
SYMCPP_DECLARE_ASSUMPTION(algebraic)
SYMCPP_DECLARE_ASSUMPTION(commutative)
SYMCPP_DECLARE_ASSUMPTION(complex)
SYMCPP_DECLARE_ASSUMPTION(composite)
SYMCPP_DECLARE_ASSUMPTION(even)
SYMCPP_DECLARE_ASSUMPTION(extended_negative)
SYMCPP_DECLARE_ASSUMPTION(extended_nonnegative)
SYMCPP_DECLARE_ASSUMPTION(extended_nonpositive)
SYMCPP_DECLARE_ASSUMPTION(extended_nonzero)
SYMCPP_DECLARE_ASSUMPTION(extended_positive)
SYMCPP_DECLARE_ASSUMPTION(extended_real)
SYMCPP_DECLARE_ASSUMPTION(finite)
SYMCPP_DECLARE_ASSUMPTION(imaginary)
SYMCPP_DECLARE_ASSUMPTION(infinite)
SYMCPP_DECLARE_ASSUMPTION(integer)
SYMCPP_DECLARE_ASSUMPTION(irrational)
SYMCPP_DECLARE_ASSUMPTION(negative)
SYMCPP_DECLARE_ASSUMPTION(noninteger)
SYMCPP_DECLARE_ASSUMPTION(nonnegative)
SYMCPP_DECLARE_ASSUMPTION(nonpositive)
SYMCPP_DECLARE_ASSUMPTION(nonzero)
SYMCPP_DECLARE_ASSUMPTION(odd)
SYMCPP_DECLARE_ASSUMPTION(polar)
SYMCPP_DECLARE_ASSUMPTION(positive)
SYMCPP_DECLARE_ASSUMPTION(prime)
SYMCPP_DECLARE_ASSUMPTION(rational)
SYMCPP_DECLARE_ASSUMPTION(real)
SYMCPP_DECLARE_ASSUMPTION(transcendental)
SYMCPP_DECLARE_ASSUMPTION(zero)
SYMCPP_DECLARE_ASSUMPTION(number)
#undef SYMCPP_DECLARE_ASSUMPTION

}  // namespace symcpp

#endif  // SYMCPP_CORE_ASSUMPTIONS_HPP
