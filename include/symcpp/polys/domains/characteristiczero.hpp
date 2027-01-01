// SymC++ polys/domains/characteristiczero.hpp
// Port of sympy/polys/domains/characteristiczero.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Marker mixin for characteristic-zero domains; concrete classes override
// Domain::characteristic() to return 0 and set has_CharacteristicZero().
#ifndef SYMCPP_POLYS_DOMAINS_CHARACTERISTICZERO_HPP
#define SYMCPP_POLYS_DOMAINS_CHARACTERISTICZERO_HPP

namespace symcpp {
namespace polys {

class CharacteristicZero {
public:
    virtual ~CharacteristicZero() {}
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_CHARACTERISTICZERO_HPP