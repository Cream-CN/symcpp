// SymC++ ntheory internal helpers (not installed; Boost stays under src/).
#ifndef SYMCPP_NTHEORY_INTERNAL_HPP
#define SYMCPP_NTHEORY_INTERNAL_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/coreerrors.hpp"

namespace symcpp {
namespace ntheory_detail {

using i64 = long long;
using u64 = unsigned long long;
using Big = boost::multiprecision::cpp_int;

inline Big big_lo() { return Big(std::numeric_limits<i64>::min()); }
inline Big big_hi() { return Big(std::numeric_limits<i64>::max()); }

inline Big to_big(i64 n) { return Big(n); }
inline Big to_big_u64(u64 n) { return Big(n); }

inline i64 to_i64(const Big& value) {
    if (value < big_lo() || value > big_hi()) {
        throw BaseCoreError("ntheory: integer result is outside signed 64-bit range");
    }
    return value.convert_to<i64>();
}

inline u64 to_u64(const Big& value) {
    if (value < 0 || value > Big(std::numeric_limits<u64>::max())) {
        throw BaseCoreError("ntheory: integer result is outside unsigned 64-bit range");
    }
    return value.convert_to<u64>();
}

inline Big abs_big(Big value) {
    return value < 0 ? -value : value;
}

inline Big floor_div(const Big& a, const Big& b) {
    if (b == 0) throw BaseCoreError("ntheory: division by zero");
    Big q = a / b;
    Big r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) --q;
    return q;
}

inline Big mod_floor(const Big& a, const Big& m) {
    if (m <= 0) throw BaseCoreError("ntheory: modulus must be positive");
    Big r = a % m;
    if (r < 0) r += m;
    return r;
}

inline i64 mod_floor_ll(i64 a, i64 m) {
    if (m <= 0) throw BaseCoreError("ntheory: modulus must be positive");
    return to_i64(mod_floor(Big(a), Big(m)));
}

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

inline Big lcm_big(const Big& a, const Big& b) {
    if (a == 0 || b == 0) return 0;
    Big g = gcd_big(a, b);
    return abs_big((a / g) * b);
}

inline i64 gcd_ll(i64 a, i64 b) {
    return to_i64(gcd_big(Big(a), Big(b)));
}

inline i64 lcm_ll(i64 a, i64 b) {
    return to_i64(lcm_big(Big(a), Big(b)));
}

inline i64 checked_add(i64 a, i64 b, const char* what) {
    Big r = Big(a) + Big(b);
    if (r < big_lo() || r > big_hi()) {
        throw BaseCoreError(std::string("ntheory: 64-bit overflow in ") + what);
    }
    return r.convert_to<i64>();
}

inline i64 checked_sub(i64 a, i64 b, const char* what) {
    Big r = Big(a) - Big(b);
    if (r < big_lo() || r > big_hi()) {
        throw BaseCoreError(std::string("ntheory: 64-bit overflow in ") + what);
    }
    return r.convert_to<i64>();
}

inline i64 checked_mul(i64 a, i64 b, const char* what) {
    Big r = Big(a) * Big(b);
    if (r < big_lo() || r > big_hi()) {
        throw BaseCoreError(std::string("ntheory: 64-bit overflow in ") + what);
    }
    return r.convert_to<i64>();
}

inline Big pow_big(Big base, u64 exp) {
    Big result = 1;
    while (exp != 0) {
        if (exp & 1ULL) result *= base;
        exp >>= 1;
        if (exp != 0) base *= base;
    }
    return result;
}

inline Big mod_pow(Big base, Big exp, const Big& mod) {
    if (mod <= 0) throw BaseCoreError("ntheory: modulus must be positive");
    if (exp < 0) {
        throw BaseCoreError("ntheory: negative exponent in modular power");
    }
    if (mod == 1) return 0;
    base = mod_floor(base, mod);
    Big result = 1;
    while (exp != 0) {
        if ((exp & 1) != 0) result = (result * base) % mod;
        exp >>= 1;
        if (exp != 0) base = (base * base) % mod;
    }
    return result;
}

inline Big mod_pow_ll(i64 base, i64 exp, i64 mod) {
    if (exp < 0) throw BaseCoreError("ntheory: negative exponent in modular power");
    return mod_pow(Big(base), Big(exp), Big(mod));
}

inline Big mod_inv(const Big& a, const Big& m) {
    if (m <= 0) throw BaseCoreError("ntheory: modulus must be positive");
    Big aa = mod_floor(a, m);
    Big old_r = aa;
    Big r = m;
    Big old_s = 1;
    Big s = 0;
    while (r != 0) {
        Big q = old_r / r;
        Big nr = old_r - q * r;
        old_r = r;
        r = nr;
        Big ns = old_s - q * s;
        old_s = s;
        s = ns;
    }
    if (old_r != 1) {
        throw BaseCoreError("ntheory: modular inverse does not exist");
    }
    return mod_floor(old_s, m);
}

#if defined(__SIZEOF_INT128__)
__extension__ typedef unsigned __int128 u128;
inline u64 mul_mod_u64(u64 a, u64 b, u64 mod) {
    return static_cast<u64>((static_cast<u128>(a) * b) % mod);
}
inline u64 add_mod_u64(u64 a, u64 b, u64 mod) {
    return static_cast<u64>((static_cast<u128>(a) + b) % mod);
}
#else
inline u64 mul_mod_u64(u64 a, u64 b, u64 mod) {
    return to_u64((to_big_u64(a) * to_big_u64(b)) % to_big_u64(mod));
}
inline u64 add_mod_u64(u64 a, u64 b, u64 mod) {
    return to_u64((to_big_u64(a) + to_big_u64(b)) % to_big_u64(mod));
}
#endif

inline u64 pow_mod_u64(u64 base, u64 exp, u64 mod) {
    if (mod == 1) return 0;
    u64 result = 1 % mod;
    base %= mod;
    while (exp != 0) {
        if (exp & 1ULL) result = mul_mod_u64(result, base, mod);
        exp >>= 1;
        if (exp != 0) base = mul_mod_u64(base, base, mod);
    }
    return result;
}

inline u64 gcd_u64(u64 a, u64 b) {
    while (b != 0) {
        u64 r = a % b;
        a = b;
        b = r;
    }
    return a;
}

inline unsigned trailing_zeros_u64(u64 x) {
    unsigned count = 0;
    while (x != 0 && (x & 1ULL) == 0) {
        ++count;
        x >>= 1;
    }
    return count;
}

inline u64 isqrt_u64(u64 n) {
    if (n == 0) return 0;
    u64 r = static_cast<u64>(std::sqrt(static_cast<long double>(n)));
#if defined(__SIZEOF_INT128__)
    while (static_cast<u128>(r + 1) * (r + 1) <= n) ++r;
    while (static_cast<u128>(r) * r > n) --r;
#else
    while (to_big_u64(r + 1) * to_big_u64(r + 1) <= to_big_u64(n)) ++r;
    while (to_big_u64(r) * to_big_u64(r) > to_big_u64(n)) --r;
#endif
    return r;
}

inline bool is_square_u64(u64 n, u64* root_out) {
    u64 r = static_cast<u64>(std::sqrt(static_cast<long double>(n)));
    Big bn = to_big_u64(n);
    while (r > 0 && to_big_u64(r) * to_big_u64(r) > bn) --r;
    while (to_big_u64(r + 1) * to_big_u64(r + 1) <= bn) ++r;
    if (root_out != nullptr) *root_out = r;
    return to_big_u64(r) * to_big_u64(r) == bn;
}

inline bool is_square_i64(i64 n, i64* root_out) {
    if (n < 0) return false;
    u64 root = 0;
    bool ok = is_square_u64(static_cast<u64>(n), &root);
    if (root_out != nullptr) *root_out = static_cast<i64>(root);
    return ok;
}

// Implemented in primetest.cpp / factor_.cpp.
bool is_prime_i64(i64 n);
std::map<i64, i64> factorint_ll(i64 n);

}  // namespace ntheory_detail
}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_INTERNAL_HPP