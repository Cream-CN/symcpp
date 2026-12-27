// SymC++ polys.domains source-private helpers.  Boost.Multiprecision stays
// confined to src/ and is never included from public headers.
#ifndef SYMCPP_POLYS_DOMAINS_INTERNAL_HPP
#define SYMCPP_POLYS_DOMAINS_INTERNAL_HPP

#include <limits>
#include <string>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"
#include "core/numval_internal.hpp"

namespace symcpp {
namespace polys_detail {

typedef boost::multiprecision::cpp_int Big;

inline Big big_lo() { return Big(std::numeric_limits<long long>::min()); }
inline Big big_hi() { return Big(std::numeric_limits<long long>::max()); }

inline Big abs_big(Big value) { return value < 0 ? -value : value; }

inline Big gcd_big(Big a, Big b) {
    a = abs_big(a);
    b = abs_big(b);
    while (b != 0) {
        Big r = a % b;
        a = b;
        b = r;
    }
    return a;
}

inline long long to_ll(const Big& value, const char* context) {
    if (value < big_lo() || value > big_hi()) {
        throw BaseCoreError(std::string(context) +
                            ": integer result is outside signed 64-bit range");
    }
    return value.convert_to<long long>();
}

inline Big floor_div_big(const Big& a, const Big& b) {
    Big q = a / b;
    Big r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) {
        --q;
    }
    return q;
}

// Python remainder: the sign follows the divisor b (b != 0).
inline Big mod_big(const Big& a, const Big& b) {
    Big r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) {
        r += b;
    }
    return r;
}

inline Big pow_ui_big(Big base, unsigned long long exp) {
    Big result = 1;
    while (exp != 0) {
        if ((exp & 1ULL) != 0) {
            result *= base;
        }
        exp >>= 1ULL;
        if (exp != 0) {
            base *= base;
        }
    }
    return result;
}

// Exact integer square root helper (Big) using Newton iteration.
inline Big isqrt_big(const Big& n) {
    if (n <= 0) {
        return Big(0);
    }
    if (n < 2) {
        return n;
    }
    unsigned bits = boost::multiprecision::msb(n) + 1;
    Big x = Big(1) << ((bits + 1) / 2);
    while (true) {
        Big y = (x + n / x) >> 1;
        if (y >= x) {
            return x;
        }
        x = y;
    }
}

inline bool parse_big_decimal(const std::string& text, Big& out) {
    if (text.empty()) {
        return false;
    }
    try {
        out = Big(text);
    } catch (...) {
        return false;
    }
    return true;
}

// Decimal numerator/denominator strings (as returned by Rational::p_str and
// q_str) normalized to q > 0 and then checked against signed 64-bit storage.
inline bool parse_rational_strings(const std::string& p_text,
                                   const std::string& q_text,
                                   long long& p_out, long long& q_out) {
    Big p, q;
    if (!parse_big_decimal(p_text, p) || !parse_big_decimal(q_text, q)) {
        return false;
    }
    if (q == 0) {
        return false;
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
    if (p < big_lo() || p > big_hi() || q < 0 || q > big_hi()) {
        return false;
    }
    p_out = p.convert_to<long long>();
    q_out = q.convert_to<long long>();
    return true;
}

// Exact binary Float -> rational p/q when both fit comfortably in Big.
// Returns false when the value cannot fit normalized 64-bit storage or is
// non-finite.  The mpf tuple is value = (-1)^sign * man * 2^exp with odd man.
inline bool float_mpf_rational(const ExprPtr& expr, Big& p, Big& q) {
    const detail::FloatData& fd = detail::float_data(expr);
    const detail::Mpf& m = fd.mpf;
    if (detail::mpf_is_zero(m)) {
        p = 0;
        q = 1;
        return true;
    }
    if (detail::mpf_is_special(m)) {
        return false;
    }
    // An odd mantissa shifted beyond 64 bits cannot normalize into 64-bit
    // numerator/denominator storage unless it is zero (handled above).
    if (m.exp > 64 || m.exp < -64) {
        return false;
    }
    Big num = m.man;
    if (m.sign) {
        num = -num;
    }
    Big den = 1;
    if (m.exp >= 0) {
        num <<= static_cast<unsigned>(m.exp);
    } else {
        den <<= static_cast<unsigned>(-m.exp);
    }
    p = num;
    q = den;
    return true;
}

}  // namespace polys_detail
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_INTERNAL_HPP