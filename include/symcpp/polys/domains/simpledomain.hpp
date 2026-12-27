// SymC++ polys/domains/simpledomain.hpp
// Port of sympy/polys/domains/simpledomain.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Marker mixin: concrete simple domains also set Domain::is_Simple() through
// the Domain flag initialised by the subclass.  inject()/poly_ring() depend on
// the polynomial-ring layer and are outside this slice.
#ifndef SYMCPP_POLYS_DOMAINS_SIMPLEDOMAIN_HPP
#define SYMCPP_POLYS_DOMAINS_SIMPLEDOMAIN_HPP

namespace symcpp {
namespace polys {

class SimpleDomain {
public:
    virtual ~SimpleDomain() {}
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_SIMPLEDOMAIN_HPP