// SymC++ polys/domains/groundtypes.hpp
// Port of sympy/polys/domains/groundtypes.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// SymC++ has one native element representation per domain (long long for ZZ,
// PythonRational for QQ), so the runtime ground-type switch collapses to a
// descriptive enum.  The C++ slice follows the Python ground types' exact
// integer semantics (floor division, Python remainder, gcd >= 0).
#ifndef SYMCPP_POLYS_DOMAINS_GROUNDTYPES_HPP
#define SYMCPP_POLYS_DOMAINS_GROUNDTYPES_HPP

namespace symcpp {
namespace polys {

enum class GroundType {
    Python = 0
};

inline GroundType ground_type() { return GroundType::Python; }
inline const char* ground_type_name() { return "python"; }

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_GROUNDTYPES_HPP