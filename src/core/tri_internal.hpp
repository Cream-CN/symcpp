// Source-private three-valued logic helpers (sympy/core/logic.py).
#ifndef SYMCPP_SRC_CORE_TRI_INTERNAL_HPP
#define SYMCPP_SRC_CORE_TRI_INTERNAL_HPP

#include <vector>

#include "symcpp/core/assumptions.hpp"

namespace symcpp {
namespace detail {

inline bool tri_is_true(Tri v) { return v == Tri_True; }
inline bool tri_is_false(Tri v) { return v == Tri_False; }
inline Tri tri_from_bool(bool b) { return b ? Tri_True : Tri_False; }

// sympy.core.logic.fuzzy_and: True (all True), False (any False), else None.
Tri fuzzy_and(const std::vector<Tri>& args);
// sympy.core.logic.fuzzy_or.
Tri fuzzy_or(const std::vector<Tri>& args);
// sympy.core.logic._fuzzy_group: a single False breaks the group, a None or a
// second False (with quick_exit) makes the answer unknown.
Tri fuzzy_group(const std::vector<Tri>& args, bool quick_exit);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_TRI_INTERNAL_HPP
