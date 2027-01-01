// SymC++ polys/domains/domain.hpp
// Port of sympy/polys/domains/domain.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice scope: the generic Domain/TypedDomain layer plus the two concrete
// domains ZZ and QQ.  This header exposes no Boost type.
#ifndef SYMCPP_POLYS_DOMAINS_DOMAIN_HPP
#define SYMCPP_POLYS_DOMAINS_DOMAIN_HPP

#include <string>
#include <tuple>
#include <utility>

#include "symcpp/core/basic.hpp"
#include "symcpp/polys/polyerrors.hpp"

namespace symcpp {
namespace polys {

// Domain identifiers known to this slice.  The order is stable and is used by
// the C ABI; future domains get new identifiers without changing the old ones.
enum class DomainKind {
    Unknown = 0,
    IntegerRing = 1,
    RationalField = 2
};

// DomainElement trait (sympy.polys.domains.domainelement.DomainElement).
class DomainElement {
public:
    virtual ~DomainElement();
    virtual const class Domain* parent() const = 0;
};

// Untyped common base carrying the upstream Domain class flags, naming and
// ring/field/unification links.  Typed arithmetic lives in TypedDomain<Er>.
class Domain {
public:
    virtual ~Domain();

    virtual DomainKind kind() const = 0;
    virtual const char* rep() const = 0;
    virtual const char* class_name() const = 0;
    virtual const char* alias() const { return ""; }

    // str(domain); SymPy domains print as their generator/rep name.
    std::string str() const { return std::string(rep()); }

    // Upstream property flags.  Unsupported domains leave the defaults false.
    bool is_Ring() const { return is_Ring_; }
    bool is_Field() const { return is_Field_; }
    bool is_FiniteField() const { return is_FiniteField_; }
    bool is_FF() const { return is_FF_; }
    bool is_IntegerRing() const { return is_IntegerRing_; }
    bool is_ZZ() const { return is_ZZ_; }
    bool is_RationalField() const { return is_RationalField_; }
    bool is_QQ() const { return is_QQ_; }
    bool is_GaussianRing() const { return is_GaussianRing_; }
    bool is_ZZ_I() const { return is_ZZ_I_; }
    bool is_GaussianField() const { return is_GaussianField_; }
    bool is_QQ_I() const { return is_QQ_I_; }
    bool is_RealField() const { return is_RealField_; }
    bool is_RR() const { return is_RR_; }
    bool is_ComplexField() const { return is_ComplexField_; }
    bool is_CC() const { return is_CC_; }
    bool is_AlgebraicField() const { return is_AlgebraicField_; }
    bool is_Algebraic() const { return is_Algebraic_; }
    bool is_CyclotomicField() const { return is_CyclotomicField_; }
    bool is_Cyclotomic() const { return is_Cyclotomic_; }
    bool is_PolynomialRing() const { return is_PolynomialRing_; }
    bool is_Poly() const { return is_Poly_; }
    bool is_FractionField() const { return is_FractionField_; }
    bool is_Frac() const { return is_Frac_; }
    bool is_SymbolicDomain() const { return is_SymbolicDomain_; }
    bool is_EX() const { return is_EX_; }
    bool is_SymbolicRawDomain() const { return is_SymbolicRawDomain_; }
    bool is_EXRAW() const { return is_EXRAW_; }
    bool is_FiniteExtension() const { return is_FiniteExtension_; }
    bool is_Exact() const { return true; }
    bool is_Numerical() const { return is_Numerical_; }
    bool is_Simple() const { return is_Simple_; }
    bool is_ConjugateDomain() const { return is_ConjugateDomain_; }
    bool is_Composite() const { return is_Composite_; }
    bool is_RingExtension() const { return is_RingExtension_; }
    bool is_PID() const { return is_PID_; }
    bool has_assoc_Ring() const { return has_assoc_Ring_; }
    bool has_assoc_Field() const { return has_assoc_Field_; }
    bool has_CharacteristicZero() const { return has_CharacteristicZero_; }

    // characteristic(): 0 for ZZ/QQ; other domains override or throw.
    virtual long long characteristic() const;

    // get_ring()/get_field()/get_exact(): return a singleton pointer owned by
    // the library.  They throw DomainError when no associated domain exists.
    virtual const Domain* get_ring() const;
    virtual const Domain* get_field() const;
    virtual const Domain* get_exact() const { return this; }

    // unify(other): ZZ and QQ unify to QQ; equal domains return themselves.
    // Other pairs throw UnificationFailed.  The returned pointer is owned by
    // the library.
    virtual const Domain* unify(const Domain& other) const;

    bool operator==(const Domain& other) const { return kind() == other.kind(); }
    bool operator!=(const Domain& other) const { return !(*this == other); }

protected:
    Domain();

    bool is_Ring_;
    bool is_Field_;
    bool is_FiniteField_;
    bool is_FF_;
    bool is_IntegerRing_;
    bool is_ZZ_;
    bool is_RationalField_;
    bool is_QQ_;
    bool is_GaussianRing_;
    bool is_ZZ_I_;
    bool is_GaussianField_;
    bool is_QQ_I_;
    bool is_RealField_;
    bool is_RR_;
    bool is_ComplexField_;
    bool is_CC_;
    bool is_AlgebraicField_;
    bool is_Algebraic_;
    bool is_CyclotomicField_;
    bool is_Cyclotomic_;
    bool is_PolynomialRing_;
    bool is_Poly_;
    bool is_FractionField_;
    bool is_Frac_;
    bool is_SymbolicDomain_;
    bool is_EX_;
    bool is_SymbolicRawDomain_;
    bool is_EXRAW_;
    bool is_FiniteExtension_;
    bool is_Numerical_;
    bool is_Simple_;
    bool is_ConjugateDomain_;
    bool is_Composite_;
    bool is_RingExtension_;
    bool is_PID_;
    bool has_assoc_Ring_;
    bool has_assoc_Field_;
    bool has_CharacteristicZero_;
};

// Typed arithmetic interface shared by all concrete domains in the slice.
// Er is the native element type: long long for ZZ, PythonRational for QQ.
template <typename Er>
class TypedDomain : public Domain {
public:
    typedef Er Element;

    virtual Er zero() const = 0;
    virtual Er one() const = 0;

    // Conversion to and from SymPy core Integer/Rational expressions.
    virtual Er from_sympy(const ExprPtr& a) const = 0;
    virtual ExprPtr to_sympy(const Er& a) const = 0;

    // String form used in error messages and diagnostics.
    virtual std::string element_str(const Er& a) const = 0;

    // convert(int)
    virtual Er convert_int(long long a) const = 0;

    virtual bool is_zero(const Er& a) const { return a == zero(); }
    virtual bool is_one(const Er& a) const { return a == one(); }
    virtual bool is_positive(const Er& a) const = 0;
    virtual bool is_negative(const Er& a) const = 0;
    virtual bool is_nonpositive(const Er& a) const {
        return is_negative(a) || is_zero(a);
    }
    virtual bool is_nonnegative(const Er& a) const {
        return is_positive(a) || is_zero(a);
    }

    virtual Er neg(const Er& a) const = 0;
    virtual Er pos(const Er& a) const { return a; }
    virtual Er abs(const Er& a) const = 0;
    virtual Er add(const Er& a, const Er& b) const = 0;
    virtual Er sub(const Er& a, const Er& b) const = 0;
    virtual Er mul(const Er& a, const Er& b) const = 0;
    virtual Er pow(const Er& a, long long b) const = 0;

    virtual Er exquo(const Er& a, const Er& b) const = 0;
    virtual Er quo(const Er& a, const Er& b) const = 0;
    virtual Er rem(const Er& a, const Er& b) const = 0;
    virtual std::pair<Er, Er> div(const Er& a, const Er& b) const = 0;

    virtual Er invert(const Er& a, const Er& b) const = 0;
    virtual Er revert(const Er& a) const = 0;
    virtual bool is_unit(const Er& a) const = 0;

    virtual Er gcd(const Er& a, const Er& b) const = 0;
    virtual Er lcm(const Er& a, const Er& b) const = 0;
    // Extended gcd returns (s, t, g) with a*s + b*t == g == gcd(a, b).
    virtual std::tuple<Er, Er, Er> gcdex(const Er& a, const Er& b) const = 0;

    // canonical_unit(a): -1 if a is negative, otherwise +1.
    virtual Er canonical_unit(const Er& a) const {
        return is_negative(a) ? neg(one()) : one();
    }

    virtual bool is_square(const Er& a) const = 0;
    // exsqrt(a): returns true and sets root when a has an exact principal
    // square root in this domain (SymPy returns None when it does not).
    virtual bool exsqrt(const Er& a, Er& root) const = 0;

    // ZZ returns floor(sqrt(a)); other domains throw DomainError unless they
    // provide an inexact square root.
    virtual Er sqrt(const Er& a) const {
        (void)a;
        throw DomainError("sqrt is not implemented for " + str());
    }

    // conjugate(a): identity for ZZ/QQ.
    virtual Er conjugate(const Er& a) const { return a; }
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_DOMAIN_HPP