// SymC++ polys/domains/domain.cpp
// Implementation of Domain, DomainElement and CompositeDomain metadata.
#include "symcpp/polys/domains/domain.hpp"

#include "symcpp/polys/domains/compositedomain.hpp"
#include "symcpp/polys/domains/integerring.hpp"
#include "symcpp/polys/domains/rationalfield.hpp"

namespace symcpp {
namespace polys {

DomainElement::~DomainElement() {}

Domain::Domain()
    : is_Ring_(false),
      is_Field_(false),
      is_FiniteField_(false),
      is_FF_(false),
      is_IntegerRing_(false),
      is_ZZ_(false),
      is_RationalField_(false),
      is_QQ_(false),
      is_GaussianRing_(false),
      is_ZZ_I_(false),
      is_GaussianField_(false),
      is_QQ_I_(false),
      is_RealField_(false),
      is_RR_(false),
      is_ComplexField_(false),
      is_CC_(false),
      is_AlgebraicField_(false),
      is_Algebraic_(false),
      is_CyclotomicField_(false),
      is_Cyclotomic_(false),
      is_PolynomialRing_(false),
      is_Poly_(false),
      is_FractionField_(false),
      is_Frac_(false),
      is_SymbolicDomain_(false),
      is_EX_(false),
      is_SymbolicRawDomain_(false),
      is_EXRAW_(false),
      is_FiniteExtension_(false),
      is_Numerical_(false),
      is_Simple_(false),
      is_ConjugateDomain_(false),
      is_Composite_(false),
      is_RingExtension_(false),
      is_PID_(false),
      has_assoc_Ring_(false),
      has_assoc_Field_(false),
      has_CharacteristicZero_(false) {}

Domain::~Domain() {}

long long Domain::characteristic() const {
    throw DomainError("characteristic is not implemented for " + str());
}

const Domain* Domain::get_ring() const {
    throw DomainError("get_ring is not implemented for " + str());
}

const Domain* Domain::get_field() const {
    throw DomainError("get_field is not implemented for " + str());
}

const Domain* Domain::unify(const Domain& other) const {
    if (kind() == other.kind()) {
        return this;
    }
    if (kind() == DomainKind::IntegerRing &&
        other.kind() == DomainKind::RationalField) {
        return &QQ;
    }
    if (kind() == DomainKind::RationalField &&
        other.kind() == DomainKind::IntegerRing) {
        return this;
    }
    throw UnificationFailed("cannot unify " + str() + " and " + other.str());
}

CompositeDomain::CompositeDomain() { is_Composite_ = true; }

}  // namespace polys
}  // namespace symcpp