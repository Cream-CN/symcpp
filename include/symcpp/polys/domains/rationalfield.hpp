// SymC++ polys/domains/rationalfield.hpp
// Port of sympy/polys/domains/rationalfield.py and pythonrationalfield.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// QQ elements are PythonRational values: normalized signed 64-bit numerator
// and positive denominator.  Overflow throws BaseCoreError.  No Boost type is
// exposed in this header.
#ifndef SYMCPP_POLYS_DOMAINS_RATIONALFIELD_HPP
#define SYMCPP_POLYS_DOMAINS_RATIONALFIELD_HPP

#include <string>
#include <tuple>
#include <utility>

#include "symcpp/polys/domains/domain.hpp"
#include "symcpp/polys/domains/field.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/domains/simpledomain.hpp"
#include "symcpp/polys/domains/characteristiczero.hpp"
#include "symcpp/polys/domains/conjugatedomain.hpp"

namespace symcpp {
namespace polys {

class RationalField : public Field<PythonRational>,
                      public SimpleDomain,
                      public CharacteristicZero,
                      public ConjugateDomain {
public:
    RationalField();

    DomainKind kind() const override { return DomainKind::RationalField; }
    const char* rep() const override { return "QQ"; }
    const char* class_name() const override { return "RationalField"; }
    const char* alias() const override { return "QQ"; }
    long long characteristic() const override { return 0; }
    const Domain* get_ring() const override;
    const Domain* get_field() const override { return this; }

    // Call syntax: QQ(), QQ(3), QQ(3, 2), QQ(PythonRational), QQ(expr).
    PythonRational operator()() const { return PythonRational(0, 1); }
    PythonRational operator()(long long numerator,
                              long long denominator = 1) const {
        return PythonRational(numerator, denominator);
    }
    PythonRational operator()(const PythonRational& a) const { return a; }
    PythonRational operator()(const ExprPtr& a) const { return from_sympy(a); }

    PythonRational from_sympy(const ExprPtr& a) const override;
    ExprPtr to_sympy(const PythonRational& a) const override;
    std::string element_str(const PythonRational& a) const override {
        return a.str();
    }
    PythonRational convert_int(long long a) const override {
        return PythonRational(a, 1);
    }

    // convert()/convert_from() follow Domain.convert_of/from_* for ZZ/QQ.
    // Values from incompatible domains throw CoercionFailed.
    PythonRational convert(long long a) const { return PythonRational(a, 1); }
    PythonRational convert(const PythonRational& a) const { return a; }
    PythonRational convert(const ExprPtr& a) const { return from_sympy(a); }
    PythonRational convert_from(long long a, const Domain& base) const;
    PythonRational convert_from(const PythonRational& a,
                                const Domain& base) const;

    // `a in QQ` for the supported C++/core value types.
    bool contains(long long) const { return true; }
    bool contains(const PythonRational&) const { return true; }
    bool contains(const ExprPtr& a) const;

    bool is_positive(const PythonRational& a) const override { return a > 0; }
    bool is_negative(const PythonRational& a) const override { return a < 0; }

    PythonRational zero() const override { return PythonRational(0, 1); }
    PythonRational one() const override { return PythonRational(1, 1); }
    PythonRational neg(const PythonRational& a) const override { return -a; }
    PythonRational abs(const PythonRational& a) const override {
        return a.abs();
    }
    PythonRational add(const PythonRational& a,
                       const PythonRational& b) const override {
        return a + b;
    }
    PythonRational sub(const PythonRational& a,
                       const PythonRational& b) const override {
        return a - b;
    }
    PythonRational mul(const PythonRational& a,
                       const PythonRational& b) const override {
        return a * b;
    }
    PythonRational pow(const PythonRational& a, long long b) const override {
        return a.pow(b);
    }

    // True division; zero divisor throws BaseCoreError.
    PythonRational exquo(const PythonRational& a,
                         const PythonRational& b) const override {
        return a / b;
    }
    PythonRational quo(const PythonRational& a,
                       const PythonRational& b) const override {
        return a / b;
    }

    // Upstream RationalField.gcd/lcm/gcdex (denominator clearing via ZZ).
    PythonRational gcd(const PythonRational& a,
                       const PythonRational& b) const override;
    PythonRational lcm(const PythonRational& a,
                       const PythonRational& b) const override;
    std::tuple<PythonRational, PythonRational, PythonRational> gcdex(
        const PythonRational& a, const PythonRational& b) const override;

    // Raw numerator and denominator, as returned by QQ.numer/QQ.denom.
    long long numer(const PythonRational& a) const { return a.numerator(); }
    long long denom(const PythonRational& a) const { return a.denominator(); }

    bool is_square(const PythonRational& a) const override;
    bool exsqrt(const PythonRational& a, PythonRational& root) const override;
    PythonRational conjugate(const PythonRational& a) const override {
        return a;
    }
};

// Compatibility alias for the Python ground-types class name.
typedef RationalField PythonRationalField;

// The canonical rational field singleton.
extern const RationalField QQ;

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_RATIONALFIELD_HPP