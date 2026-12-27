// SymC++ polys/domains/conjugatedomain.hpp
// Port of sympy/polys/domains/conjugatedomain.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Marker mixin for domains with conjugation; the identity implementation for
// ZZ/QQ lives in TypedDomain::conjugate().
#ifndef SYMCPP_POLYS_DOMAINS_CONJUGATEDOMAIN_HPP
#define SYMCPP_POLYS_DOMAINS_CONJUGATEDOMAIN_HPP

namespace symcpp {
namespace polys {

class ConjugateDomain {
public:
    virtual ~ConjugateDomain() {}
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_CONJUGATEDOMAIN_HPP