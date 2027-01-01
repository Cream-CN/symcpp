// SymC++ polys/domains/rationalfield.cpp
// Port of sympy/polys/domains/rationalfield.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), using PythonRational elements.
#include "symcpp/polys/domains/rationalfield.hpp"

#include "core/rat_internal.hpp"
#include "domains_internal.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/polys/domains/integerring.hpp"

namespace symcpp {
namespace polys {

namespace {

using polys_detail::Big;
using polys_detail::gcd_big;
using polys_detail::to_ll;

std::string coercion_text(const ExprPtr& a) {
    if (!a) {
        return "None";
    }
    return printing::sstr(a);
}

}  // namespace

const RationalField QQ;

RationalField::RationalField() {
    is_Ring_ = true;
    is_Field_ = true;
    is_RationalField_ = true;
    is_QQ_ = true;
    is_Numerical_ = true;
    is_Simple_ = true;
    is_ConjugateDomain_ = true;
    is_PID_ = true;
    has_assoc_Ring_ = true;
    has_assoc_Field_ = true;
    has_CharacteristicZero_ = true;
}

const Domain* RationalField::get_ring() const { return &ZZ; }

PythonRational RationalField::from_sympy(const ExprPtr& a) const {
    if (!a) {
        throw CoercionFailed("expected `Rational` object, got None");
    }
    if (dynamic_cast<const Rational*>(a.get())) {
        const Rational* r = static_cast<const Rational*>(a.get());
        Big p = r->data().p;
        Big q = r->data().q;
        if (q == 0) {
            throw BaseCoreError(
                "QQ.from_sympy: rational is outside signed 64-bit range");
        }
        if (q < 0) {
            p = -p;
            q = -q;
        }
        Big g = polys_detail::gcd_big(p, q);
        if (g != 0) {
            p /= g;
            q /= g;
        }
        if (p < polys_detail::big_lo() || p > polys_detail::big_hi() ||
            q < 0 || q > polys_detail::big_hi()) {
            throw BaseCoreError(
                "QQ.from_sympy: rational is outside signed 64-bit range");
        }
        return PythonRational(p.convert_to<long long>(), q.convert_to<long long>());
    }
    if (a->is_Float()) {
        const detail::Mpf& mpf = detail::float_data(a).mpf;
        if (detail::mpf_is_zero(mpf)) {
            return PythonRational(0, 1);
        }
        if (detail::mpf_is_special(mpf)) {
            throw CoercionFailed("expected `Rational` object, got " +
                                 coercion_text(a));
        }
        if (mpf.exp > 64 || mpf.exp < -64) {
            throw BaseCoreError(
                "QQ.from_sympy: Float value is outside signed 64-bit range");
        }
        Big p, q;
        if (!polys_detail::float_mpf_rational(a, p, q)) {
            throw BaseCoreError(
                "QQ.from_sympy: Float value is outside signed 64-bit range");
        }
        Big g = gcd_big(p, q);
        if (g != 0) {
            p /= g;
            q /= g;
        }
        if (q < 0) {
            p = -p;
            q = -q;
        }
        return PythonRational(to_ll(p, "QQ.from_sympy"),
                              to_ll(q, "QQ.from_sympy"));
    }
    throw CoercionFailed("expected `Rational` object, got " + coercion_text(a));
}

ExprPtr RationalField::to_sympy(const PythonRational& a) const {
    return symcpp::detail::make_rat(Big(a.numerator()), Big(a.denominator()));
}

PythonRational RationalField::convert_from(long long a,
                                           const Domain& base) const {
    if (base.kind() == DomainKind::IntegerRing) {
        return PythonRational(a, 1);
    }
    throw CoercionFailed("cannot convert integer from " + base.str() + " to QQ");
}

PythonRational RationalField::convert_from(const PythonRational& a,
                                           const Domain& base) const {
    if (base.kind() == DomainKind::RationalField) {
        return a;
    }
    throw CoercionFailed("cannot convert rational from " + base.str() +
                         " to QQ");
}

bool RationalField::contains(const ExprPtr& a) const {
    try {
        (void)from_sympy(a);
        return true;
    } catch (const BasePolynomialError&) {
        return false;
    } catch (const BaseCoreError&) {
        return false;
    }
}

PythonRational RationalField::gcd(const PythonRational& a,
                                  const PythonRational& b) const {
    long long p = ZZ.gcd(a.numerator(), b.numerator());
    long long q = ZZ.lcm(a.denominator(), b.denominator());
    return PythonRational(p, q);
}

PythonRational RationalField::lcm(const PythonRational& a,
                                  const PythonRational& b) const {
    long long p = ZZ.lcm(a.numerator(), b.numerator());
    long long q = ZZ.gcd(a.denominator(), b.denominator());
    return PythonRational(p, q);
}

std::tuple<PythonRational, PythonRational, PythonRational>
RationalField::gcdex(const PythonRational& a,
                     const PythonRational& b) const {
    PythonRational d = gcd(a, b);
    if (a.is_zero()) {
        if (b.is_zero()) {
            return std::make_tuple(zero(), one(), zero());
        }
        return std::make_tuple(zero(), d / b, d);
    }
    return std::make_tuple(d / a, zero(), d);
}

bool RationalField::is_square(const PythonRational& a) const {
    return ZZ.is_square(a.numerator()) && ZZ.is_square(a.denominator());
}

bool RationalField::exsqrt(const PythonRational& a,
                           PythonRational& root) const {
    if (a.numerator() < 0) {
        return false;
    }
    long long p_root = 0;
    long long q_root = 0;
    if (!ZZ.exsqrt(a.numerator(), p_root) ||
        !ZZ.exsqrt(a.denominator(), q_root)) {
        return false;
    }
    root = PythonRational(p_root, q_root);
    return true;
}

}  // namespace polys
}  // namespace symcpp