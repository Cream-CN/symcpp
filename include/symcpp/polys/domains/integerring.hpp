// SymC++ polys/domains/integerring.hpp
// Port of sympy/polys/domains/integerring.py and pythonintegerring.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// ZZ elements are signed 64-bit integers (long long).  Arithmetic mirrors
// Python integers (floor division, sign-of-divisor remainder, non-negative
// gcd/lcm) and reports 64-bit overflow as BaseCoreError.  No Boost type is
// exposed in this header.
#ifndef SYMCPP_POLYS_DOMAINS_INTEGERRING_HPP
#define SYMCPP_POLYS_DOMAINS_INTEGERRING_HPP

#include <string>
#include <tuple>
#include <utility>

#include "symcpp/polys/domains/domain.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/domains/ring.hpp"
#include "symcpp/polys/domains/simpledomain.hpp"
#include "symcpp/polys/domains/characteristiczero.hpp"
#include "symcpp/polys/domains/conjugatedomain.hpp"

namespace symcpp {
namespace polys {

class RationalField;

class IntegerRing : public Ring<long long>,
                    public SimpleDomain,
                    public CharacteristicZero,
                    public ConjugateDomain {
public:
    IntegerRing();

    DomainKind kind() const override { return DomainKind::IntegerRing; }
    const char* rep() const override { return "ZZ"; }
    const char* class_name() const override { return "IntegerRing"; }
    const char* alias() const override { return "ZZ"; }
    long long characteristic() const override { return 0; }
    const Domain* get_field() const override;

    // Call syntax: ZZ(3), ZZ(expr).  All signed 64-bit values are valid ZZ
    // elements.
    long long operator()(long long a) const { return a; }
    long long operator()(const ExprPtr& a) const { return from_sympy(a); }

    long long from_sympy(const ExprPtr& a) const override;
    ExprPtr to_sympy(const long long& a) const override;
    std::string element_str(const long long& a) const override;
    long long convert_int(long long a) const override { return a; }

    // convert()/convert_from() follow Domain.convert_of/from_* for the two
    // domains in this slice.  Values from incompatible domains throw
    // CoercionFailed; QQ -> ZZ succeeds only for integral rationals.
    long long convert(long long a) const { return a; }
    long long convert(const ExprPtr& a) const { return from_sympy(a); }
    long long convert_from(long long a, const Domain& base) const;
    long long convert_from(const PythonRational& a, const Domain& base) const;

    // `a in ZZ` for the supported C++/core value types.
    bool contains(long long) const { return true; }
    bool contains(const PythonRational& a) const;
    bool contains(const ExprPtr& a) const;

    bool is_positive(const long long& a) const override { return a > 0; }
    bool is_negative(const long long& a) const override { return a < 0; }

    long long zero() const override { return 0; }
    long long one() const override { return 1; }
    long long neg(const long long& a) const override;
    long long abs(const long long& a) const override;
    long long add(const long long& a, const long long& b) const override;
    long long sub(const long long& a, const long long& b) const override;
    long long mul(const long long& a, const long long& b) const override;
    long long pow(const long long& a, long long b) const override;

    // Python //, %, divmod; zero divisor throws DomainError.
    long long quo(const long long& a, const long long& b) const override;
    long long rem(const long long& a, const long long& b) const override;

    long long gcd(const long long& a, const long long& b) const override;
    long long lcm(const long long& a, const long long& b) const override;
    std::tuple<long long, long long, long long> gcdex(
        const long long& a, const long long& b) const override;

    // ZZ's ring helpers: numer(a) == a, denom(a) == 1.
    long long numer(const long long& a) const { return a; }
    long long denom(const long long&) const { return 1; }
    std::pair<long long, long long> half_gcdex(const long long& a,
                                               const long long& b) const;
    std::tuple<long long, long long, long long> cofactors(
        const long long& a, const long long& b) const;

    // isqrt/sqrtrem; negative input throws DomainError.  exsqrt returns false
    // (SymPy None) when the remainder is non-zero.
    long long sqrt(const long long& a) const override;
    bool is_square(const long long& a) const override;
    bool exsqrt(const long long& a, long long& root) const override;
    long long factorial(const long long& a) const;
    long long conjugate(const long long& a) const override { return a; }
};

// Compatibility alias for the Python ground-types class name.
typedef IntegerRing PythonIntegerRing;

// The canonical integer ring singleton.
extern const IntegerRing ZZ;

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_INTEGERRING_HPP