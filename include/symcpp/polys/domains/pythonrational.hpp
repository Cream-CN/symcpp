// SymC++ polys/domains/pythonrational.hpp
// Port of sympy.external.pythonmpq.PythonMPQ / sympy.polys.domains.pythonrational
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice representation: signed 64-bit numerator and denominator, always
// normalized to lowest terms with a positive denominator.  Operations that
// overflow throw BaseCoreError (defined in symcpp/core/coreerrors.hpp); this
// header does not include Boost and does not expose any Boost type.
#ifndef SYMCPP_POLYS_DOMAINS_PYTHONRATIONAL_HPP
#define SYMCPP_POLYS_DOMAINS_PYTHONRATIONAL_HPP

#include <cstddef>
#include <string>

namespace symcpp {
namespace polys {

class PythonRational {
public:
    PythonRational();
    PythonRational(long long numerator);  // NOLINT: mirror PythonMPQ(int)
    PythonRational(long long numerator, long long denominator);

    long long numerator() const { return num_; }
    long long denominator() const { return den_; }

    bool is_zero() const { return num_ == 0; }
    bool is_integer() const { return den_ == 1; }
    int sign() const { return (num_ > 0) - (num_ < 0); }

    // Python int(q), math.floor(q), math.ceil(q).  Overflow is reported with
    // BaseCoreError rather than silently wrapping.
    long long int_value() const;
    long long floor_value() const;
    long long ceil_value() const;

    // str(PythonMPQ): "p" when q == 1, otherwise "p/q".
    std::string str() const;
    // repr(PythonMPQ): "MPQ(p,q)".
    std::string repr() const;

    PythonRational pow(long long exponent) const;
    PythonRational abs() const;
    PythonRational neg() const;

    PythonRational& operator+=(const PythonRational& other);
    PythonRational& operator-=(const PythonRational& other);
    PythonRational& operator*=(const PythonRational& other);
    PythonRational& operator/=(const PythonRational& other);

    friend PythonRational operator+(PythonRational a, const PythonRational& b);
    friend PythonRational operator-(PythonRational a, const PythonRational& b);
    friend PythonRational operator*(PythonRational a, const PythonRational& b);
    friend PythonRational operator/(PythonRational a, const PythonRational& b);
    friend PythonRational operator-(const PythonRational& a);

    friend bool operator==(const PythonRational& a, const PythonRational& b);
    friend bool operator!=(const PythonRational& a, const PythonRational& b);
    friend bool operator<(const PythonRational& a, const PythonRational& b);
    friend bool operator<=(const PythonRational& a, const PythonRational& b);
    friend bool operator>(const PythonRational& a, const PythonRational& b);
    friend bool operator>=(const PythonRational& a, const PythonRational& b);

    friend bool operator==(const PythonRational& a, long long b);
    friend bool operator!=(const PythonRational& a, long long b);
    friend bool operator<(const PythonRational& a, long long b);
    friend bool operator<=(const PythonRational& a, long long b);
    friend bool operator>(const PythonRational& a, long long b);
    friend bool operator>=(const PythonRational& a, long long b);

    friend bool operator==(long long a, const PythonRational& b);
    friend bool operator!=(long long a, const PythonRational& b);
    friend bool operator<(long long a, const PythonRational& b);
    friend bool operator<=(long long a, const PythonRational& b);
    friend bool operator>(long long a, const PythonRational& b);
    friend bool operator>=(long long a, const PythonRational& b);

private:
    long long num_;
    long long den_;
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_PYTHONRATIONAL_HPP