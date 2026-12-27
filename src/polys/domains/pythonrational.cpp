// SymC++ polys/domains/pythonrational.cpp
// Port of sympy.external.pythonmpq.PythonMPQ (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), restricted to 64-bit normalized
// numerator/denominator storage.
#include "symcpp/polys/domains/pythonrational.hpp"

#include <limits>

#include "domains_internal.hpp"

namespace symcpp {
namespace polys {

namespace {

using polys_detail::Big;
using polys_detail::abs_big;
using polys_detail::gcd_big;
using polys_detail::to_ll;

PythonRational rational_from_big(Big p, Big q) {
    if (q == 0) {
        throw BaseCoreError("PythonRational: zero denominator");
    }
    if (q < 0) {
        p = -p;
        q = -q;
    }
    Big g = gcd_big(p, q);
    if (g != 0) {
        p /= g;
        q /= g;
    }
    long long num = to_ll(p, "PythonRational");
    long long den = to_ll(q, "PythonRational");
    return PythonRational(num, den);
}

int compare_big(const PythonRational& a, const PythonRational& b) {
    Big left = Big(a.numerator()) * Big(b.denominator());
    Big right = Big(b.numerator()) * Big(a.denominator());
    if (left < right) return -1;
    if (left > right) return 1;
    return 0;
}

}  // namespace

PythonRational::PythonRational() : num_(0), den_(1) {}

PythonRational::PythonRational(long long numerator) : num_(numerator), den_(1) {}

PythonRational::PythonRational(long long numerator, long long denominator)
    : num_(0), den_(1) {
    if (denominator == 0) {
        throw BaseCoreError("PythonRational: zero denominator");
    }
    Big p = numerator;
    Big q = denominator;
    if (q < 0) {
        p = -p;
        q = -q;
    }
    Big g = gcd_big(p, q);
    if (g != 0) {
        p /= g;
        q /= g;
    }
    num_ = to_ll(p, "PythonRational");
    den_ = to_ll(q, "PythonRational");
}

long long PythonRational::int_value() const {
    Big t = Big(num_) / Big(den_);
    return to_ll(t, "PythonRational::int_value");
}

long long PythonRational::floor_value() const {
    Big t = polys_detail::floor_div_big(Big(num_), Big(den_));
    return to_ll(t, "PythonRational::floor_value");
}

long long PythonRational::ceil_value() const {
    Big p = num_;
    Big q = den_;
    Big t = polys_detail::floor_div_big(p, q);
    if (p % q != 0) {
        ++t;
    }
    return to_ll(t, "PythonRational::ceil_value");
}

std::string PythonRational::str() const {
    if (den_ == 1) {
        return std::to_string(num_);
    }
    return std::to_string(num_) + "/" + std::to_string(den_);
}

std::string PythonRational::repr() const {
    return "MPQ(" + std::to_string(num_) + "," + std::to_string(den_) + ")";
}

PythonRational PythonRational::abs() const {
    if (num_ == std::numeric_limits<long long>::min()) {
        throw BaseCoreError(
            "PythonRational: absolute value is outside signed 64-bit range");
    }
    return PythonRational(num_ < 0 ? -num_ : num_, den_);
}

PythonRational PythonRational::neg() const {
    if (num_ == std::numeric_limits<long long>::min()) {
        throw BaseCoreError(
            "PythonRational: negation is outside signed 64-bit range");
    }
    return PythonRational(-num_, den_);
}

PythonRational PythonRational::pow(long long exponent) const {
    if (exponent == 0) {
        return PythonRational(1, 1);
    }
    if (num_ == 0) {
        if (exponent < 0) {
            throw BaseCoreError("PythonRational: division by zero");
        }
        return PythonRational(0, 1);
    }
    if (den_ == 1 && (num_ == 1 || num_ == -1)) {
        if (num_ == 1) {
            return PythonRational(1, 1);
        }
        return PythonRational((exponent & 1LL) != 0 ? -1 : 1, 1);
    }

    bool negative_exponent = exponent < 0;
    unsigned long long exp;
    if (negative_exponent) {
        if (exponent == std::numeric_limits<long long>::min()) {
            throw BaseCoreError("PythonRational: power overflow");
        }
        exp = static_cast<unsigned long long>(-exponent);
    } else {
        exp = static_cast<unsigned long long>(exponent);
    }

    long long p = negative_exponent ? den_ : num_;
    long long q = negative_exponent ? num_ : den_;
    Big bp = p;
    Big bq = q;
    if (bq < 0) {
        bp = -bp;
        bq = -bq;
    }
    // Any base other than +/-1 with |exponent| > 64 cannot fit 64-bit
    // numerator/denominator storage.  This guard also prevents constructing
    // huge intermediate cpp_int values for hostile exponents.
    if (exp > 64 && (abs_big(bp) > 1 || bq > 1)) {
        throw BaseCoreError("PythonRational: power overflow");
    }
    Big rp = polys_detail::pow_ui_big(bp, exp);
    Big rq = polys_detail::pow_ui_big(bq, exp);
    return rational_from_big(rp, rq);
}

PythonRational& PythonRational::operator+=(const PythonRational& other) {
    *this = *this + other;
    return *this;
}

PythonRational& PythonRational::operator-=(const PythonRational& other) {
    *this = *this - other;
    return *this;
}

PythonRational& PythonRational::operator*=(const PythonRational& other) {
    *this = *this * other;
    return *this;
}

PythonRational& PythonRational::operator/=(const PythonRational& other) {
    *this = *this / other;
    return *this;
}

PythonRational operator+(PythonRational a, const PythonRational& b) {
    Big p = Big(a.num_) * Big(b.den_) + Big(b.num_) * Big(a.den_);
    Big q = Big(a.den_) * Big(b.den_);
    return rational_from_big(p, q);
}

PythonRational operator-(PythonRational a, const PythonRational& b) {
    Big p = Big(a.num_) * Big(b.den_) - Big(b.num_) * Big(a.den_);
    Big q = Big(a.den_) * Big(b.den_);
    return rational_from_big(p, q);
}

PythonRational operator*(PythonRational a, const PythonRational& b) {
    Big p = Big(a.num_) * Big(b.num_);
    Big q = Big(a.den_) * Big(b.den_);
    return rational_from_big(p, q);
}

PythonRational operator/(PythonRational a, const PythonRational& b) {
    if (b.num_ == 0) {
        throw BaseCoreError("PythonRational: division by zero");
    }
    Big p = Big(a.num_) * Big(b.den_);
    Big q = Big(a.den_) * Big(b.num_);
    return rational_from_big(p, q);
}

PythonRational operator-(const PythonRational& a) { return a.neg(); }

bool operator==(const PythonRational& a, const PythonRational& b) {
    return a.num_ == b.num_ && a.den_ == b.den_;
}

bool operator!=(const PythonRational& a, const PythonRational& b) {
    return !(a == b);
}

bool operator<(const PythonRational& a, const PythonRational& b) {
    return compare_big(a, b) < 0;
}

bool operator<=(const PythonRational& a, const PythonRational& b) {
    return compare_big(a, b) <= 0;
}

bool operator>(const PythonRational& a, const PythonRational& b) {
    return compare_big(a, b) > 0;
}

bool operator>=(const PythonRational& a, const PythonRational& b) {
    return compare_big(a, b) >= 0;
}

bool operator==(const PythonRational& a, long long b) {
    return a.den_ == 1 && a.num_ == b;
}

bool operator!=(const PythonRational& a, long long b) { return !(a == b); }

bool operator<(const PythonRational& a, long long b) {
    return Big(a.num_) < Big(b) * Big(a.den_);
}

bool operator<=(const PythonRational& a, long long b) { return !(a > b); }

bool operator>(const PythonRational& a, long long b) {
    return Big(a.num_) > Big(b) * Big(a.den_);
}

bool operator>=(const PythonRational& a, long long b) { return !(a < b); }

bool operator==(long long a, const PythonRational& b) { return b == a; }

bool operator!=(long long a, const PythonRational& b) { return !(b == a); }

bool operator<(long long a, const PythonRational& b) {
    return Big(a) * Big(b.den_) < Big(b.num_);
}

bool operator<=(long long a, const PythonRational& b) { return !(a > b); }

bool operator>(long long a, const PythonRational& b) {
    return Big(a) * Big(b.den_) > Big(b.num_);
}

bool operator>=(long long a, const PythonRational& b) { return !(a < b); }

}  // namespace polys
}  // namespace symcpp