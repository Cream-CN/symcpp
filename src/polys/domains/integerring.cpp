// SymC++ polys/domains/integerring.cpp
// Port of sympy/polys/domains/integerring.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), using signed 64-bit elements.
#include "symcpp/polys/domains/integerring.hpp"

#include <limits>

#include "core/rat_internal.hpp"
#include "domains_internal.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/polys/domains/rationalfield.hpp"

namespace symcpp {
namespace polys {

namespace {

using polys_detail::Big;
using polys_detail::abs_big;
using polys_detail::gcd_big;
using polys_detail::to_ll;

std::string int_value_text(const long long& a) { return std::to_string(a); }

std::string coercion_text(const ExprPtr& a) {
    if (!a) {
        return "None";
    }
    return printing::sstr(a);
}

}  // namespace

const IntegerRing ZZ;

IntegerRing::IntegerRing() {
    is_Ring_ = true;
    is_IntegerRing_ = true;
    is_ZZ_ = true;
    is_Numerical_ = true;
    is_Simple_ = true;
    is_ConjugateDomain_ = true;
    is_PID_ = true;
    has_assoc_Ring_ = true;
    has_assoc_Field_ = true;
    has_CharacteristicZero_ = true;
}

const Domain* IntegerRing::get_field() const { return &QQ; }

std::string IntegerRing::element_str(const long long& a) const {
    return int_value_text(a);
}

long long IntegerRing::from_sympy(const ExprPtr& a) const {
    if (!a) {
        throw CoercionFailed("expected an integer, got None");
    }
    const Rational* rational = dynamic_cast<const Rational*>(a.get());
    if (rational) {
        if (a->kind() == NodeKind_Integer || rational->q_str() == "1") {
            Big p;
            if (!polys_detail::parse_big_decimal(rational->p_str(), p)) {
                throw CoercionFailed("expected an integer, got " + printing::sstr(a));
            }
            return to_ll(p, "ZZ.from_sympy");
        }
        throw CoercionFailed("expected an integer, got " + printing::sstr(a));
    }
    if (a->is_Float()) {
        const detail::Mpf& mpf = detail::float_data(a).mpf;
        if (detail::mpf_is_zero(mpf)) {
            return 0;
        }
        if (detail::mpf_is_special(mpf)) {
            throw CoercionFailed("expected an integer, got " + printing::sstr(a));
        }
        if (mpf.exp > 64 || mpf.exp < -64) {
            throw BaseCoreError(
                "ZZ.from_sympy: Float value is outside signed 64-bit range");
        }
        Big p, q;
        if (!polys_detail::float_mpf_rational(a, p, q) || q != 1) {
            throw CoercionFailed("expected an integer, got " + printing::sstr(a));
        }
        return to_ll(p, "ZZ.from_sympy");
    }
    throw CoercionFailed("expected an integer, got " + coercion_text(a));
}

ExprPtr IntegerRing::to_sympy(const long long& a) const {
    return symcpp::detail::make_int(Big(a));
}

long long IntegerRing::convert_from(long long a, const Domain& base) const {
    if (base.kind() == DomainKind::IntegerRing) {
        return a;
    }
    throw CoercionFailed("cannot convert integer from " + base.str() + " to ZZ");
}

long long IntegerRing::convert_from(const PythonRational& a,
                                    const Domain& base) const {
    if (base.kind() != DomainKind::RationalField) {
        throw CoercionFailed("cannot convert rational from " + base.str() +
                             " to ZZ");
    }
    if (a.denominator() != 1) {
        throw CoercionFailed(a.str() + " is not an integer");
    }
    return a.numerator();
}

bool IntegerRing::contains(const PythonRational& a) const {
    return a.denominator() == 1;
}

bool IntegerRing::contains(const ExprPtr& a) const {
    try {
        (void)from_sympy(a);
        return true;
    } catch (const BasePolynomialError&) {
        return false;
    } catch (const BaseCoreError&) {
        return false;
    }
}

long long IntegerRing::neg(const long long& a) const {
    if (a == std::numeric_limits<long long>::min()) {
        throw BaseCoreError("ZZ: negation is outside signed 64-bit range");
    }
    return -a;
}

long long IntegerRing::abs(const long long& a) const {
    if (a == std::numeric_limits<long long>::min()) {
        throw BaseCoreError(
            "ZZ: absolute value is outside signed 64-bit range");
    }
    return a < 0 ? -a : a;
}

long long IntegerRing::add(const long long& a, const long long& b) const {
    return to_ll(Big(a) + Big(b), "ZZ.add");
}

long long IntegerRing::sub(const long long& a, const long long& b) const {
    return to_ll(Big(a) - Big(b), "ZZ.sub");
}

long long IntegerRing::mul(const long long& a, const long long& b) const {
    return to_ll(Big(a) * Big(b), "ZZ.mul");
}

long long IntegerRing::pow(const long long& a, long long b) const {
    if (b < 0) {
        throw DomainError("ZZ.pow: negative exponent is not supported");
    }
    if (b == 0) {
        return 1;
    }
    if (a == 0) {
        return 0;
    }
    if (a == 1) {
        return 1;
    }
    if (a == -1) {
        return (b & 1LL) != 0 ? -1 : 1;
    }
    if (b > 63) {
        throw BaseCoreError("ZZ.pow: result is outside signed 64-bit range");
    }
    Big r = polys_detail::pow_ui_big(Big(a), static_cast<unsigned long long>(b));
    return to_ll(r, "ZZ.pow");
}

long long IntegerRing::quo(const long long& a, const long long& b) const {
    if (b == 0) {
        throw DomainError("integer division or modulo by zero");
    }
    if (a == std::numeric_limits<long long>::min() && b == -1) {
        throw BaseCoreError("ZZ.quo: result is outside signed 64-bit range");
    }
    long long q = a / b;
    long long r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) {
        if (q == std::numeric_limits<long long>::min()) {
            throw BaseCoreError("ZZ.quo: result is outside signed 64-bit range");
        }
        --q;
    }
    return q;
}

long long IntegerRing::rem(const long long& a, const long long& b) const {
    if (b == 0) {
        throw DomainError("integer division or modulo by zero");
    }
    if (a == std::numeric_limits<long long>::min() && b == -1) {
        return 0;
    }
    long long r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) {
        r += b;
    }
    return r;
}

long long IntegerRing::gcd(const long long& a, const long long& b) const {
    return to_ll(gcd_big(Big(a), Big(b)), "ZZ.gcd");
}

long long IntegerRing::lcm(const long long& a, const long long& b) const {
    if (a == 0 || b == 0) {
        return 0;
    }
    Big g = gcd_big(Big(a), Big(b));
    Big l = (abs_big(Big(a)) / g) * abs_big(Big(b));
    return to_ll(l, "ZZ.lcm");
}

std::tuple<long long, long long, long long> IntegerRing::gcdex(
    const long long& a, const long long& b) const {
    // Mirrors sympy.external.ntheory.gcdext plus IntegerRing.gcdex's
    // (s, t, g) reordering for the Python ground types.
    if (a == 0 || b == 0) {
        Big aa = a;
        Big bb = b;
        Big g = abs_big(aa != 0 ? aa : bb);
        if (g == 0) {
            return std::make_tuple(0, 0, 0);
        }
        return std::make_tuple(to_ll(aa / g, "ZZ.gcdex"),
                               to_ll(bb / g, "ZZ.gcdex"),
                               to_ll(g, "ZZ.gcdex"));
    }

    long long sign_a = a < 0 ? -1 : 1;
    long long sign_b = b < 0 ? -1 : 1;
    Big aa = abs_big(Big(a));
    Big bb = abs_big(Big(b));
    Big x = 1, r = 0;
    Big y = 0, s = 1;
    Big A = aa;
    Big B = bb;
    while (B != 0) {
        Big q = A / B;
        Big c = A % B;
        A = B;
        B = c;
        Big next_x = r;
        r = x - q * r;
        x = next_x;
        Big next_y = s;
        s = y - q * s;
        y = next_y;
    }
    x *= sign_a;
    y *= sign_b;
    return std::make_tuple(to_ll(x, "ZZ.gcdex"), to_ll(y, "ZZ.gcdex"),
                           to_ll(A, "ZZ.gcdex"));
}

std::pair<long long, long long> IntegerRing::half_gcdex(
    const long long& a, const long long& b) const {
    long long s, t, h;
    std::tie(s, t, h) = gcdex(a, b);
    (void)t;
    return std::make_pair(s, h);
}

std::tuple<long long, long long, long long> IntegerRing::cofactors(
    const long long& a, const long long& b) const {
    long long g = gcd(a, b);
    return std::make_tuple(g, quo(a, g), quo(b, g));
}

long long IntegerRing::sqrt(const long long& a) const {
    if (a < 0) {
        throw DomainError("ZZ.sqrt: square root of a negative integer");
    }
    return to_ll(polys_detail::isqrt_big(Big(a)), "ZZ.sqrt");
}

bool IntegerRing::is_square(const long long& a) const {
    if (a < 0) {
        return false;
    }
    Big root = polys_detail::isqrt_big(Big(a));
    return root * root == Big(a);
}

bool IntegerRing::exsqrt(const long long& a, long long& root) const {
    if (a < 0) {
        return false;
    }
    Big r = polys_detail::isqrt_big(Big(a));
    if (r * r != Big(a)) {
        return false;
    }
    root = to_ll(r, "ZZ.exsqrt");
    return true;
}

long long IntegerRing::factorial(const long long& a) const {
    if (a < 0) {
        throw DomainError("ZZ.factorial: negative input");
    }
    if (a > 20) {
        throw BaseCoreError(
            "ZZ.factorial: result is outside signed 64-bit range");
    }
    Big r = 1;
    for (long long i = 2; i <= a; ++i) {
        r *= i;
    }
    return to_ll(r, "ZZ.factorial");
}

}  // namespace polys
}  // namespace symcpp