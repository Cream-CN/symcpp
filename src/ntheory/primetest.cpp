// SymC++ ntheory/primetest.cpp
#include "symcpp/ntheory/primetest.hpp"

#include <vector>

#include "ntheory_internal.hpp"

namespace symcpp {

namespace {

using ntheory_detail::Big;
using ntheory_detail::i64;
using ntheory_detail::mod_floor;
using ntheory_detail::mod_pow;
using ntheory_detail::to_big;

bool mr_big(const Big& n, const std::vector<Big>& bases) {
    if (n < 2) return false;
    if (n == 2 || n == 3) return true;
    if ((n & 1) == 0) return false;
    Big n_minus_1 = n - 1;
    unsigned s = 0;
    Big d = n_minus_1;
    while ((d & 1) == 0) {
        d >>= 1;
        ++s;
    }
    for (std::size_t i = 0; i < bases.size(); ++i) {
        Big a = mod_floor(bases[i], n);
        if (a == 0) continue;
        Big x = mod_pow(a, d, n);
        if (x == 1 || x == n_minus_1) continue;
        bool witness = true;
        for (unsigned r = 1; r < s; ++r) {
            x = (x * x) % n;
            if (x == n_minus_1) {
                witness = false;
                break;
            }
            if (x == 1) break;
        }
        if (witness) return false;
    }
    return true;
}

bool is_prime_u64_internal(ntheory_detail::u64 n) {
    if (n < 2) return false;
    static const ntheory_detail::u64 small_primes[] = {
        2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    for (std::size_t i = 0; i < sizeof(small_primes) / sizeof(small_primes[0]);
         ++i) {
        ntheory_detail::u64 p = small_primes[i];
        if (n == p) return true;
        if (n % p == 0) return false;
    }
    // Deterministic Miller-Rabin bases for all 64-bit integers
    // (Jaeschke/Sorenson-Webster).  Uses 64-bit modular arithmetic instead of
    // arbitrary-precision Big, which dominated factorint on 63-bit inputs.
    static const ntheory_detail::u64 bases[] = {
        2ULL, 325ULL, 9375ULL, 28178ULL, 450775ULL, 9780504ULL, 1795265022ULL};
    ntheory_detail::u64 d = n - 1;
    unsigned s = 0;
    while ((d & 1ULL) == 0) {
        d >>= 1;
        ++s;
    }
    for (std::size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); ++i) {
        ntheory_detail::u64 a = bases[i] % n;
        if (a == 0) continue;
        ntheory_detail::u64 x = ntheory_detail::pow_mod_u64(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool witness = true;
        for (unsigned r = 1; r < s; ++r) {
            x = ntheory_detail::mul_mod_u64(x, x, n);
            if (x == n - 1) {
                witness = false;
                break;
            }
            if (x == 1) break;
        }
        if (witness) return false;
    }
    return true;
}

}  // namespace

namespace ntheory_detail {

bool is_prime_i64(i64 n) {
    if (n < 2) return false;
    return is_prime_u64_internal(static_cast<u64>(n));
}

}  // namespace ntheory_detail

bool is_square(long long n) {
    return ntheory_detail::is_square_i64(n, nullptr);
}

bool mr(long long n, const std::vector<long long>& bases) {
    if (n < 2) return false;
    if (n == 2 || n == 3) return true;
    if ((n & 1LL) == 0) return false;
    std::vector<Big> big_bases;
    big_bases.reserve(bases.size());
    for (std::size_t i = 0; i < bases.size(); ++i) {
        big_bases.push_back(Big(bases[i]));
    }
    return mr_big(Big(n), big_bases);
}

bool isprime(long long n) {
    if (n < 2) return false;
    return ntheory_detail::is_prime_i64(n);
}

bool is_mersenne_prime(long long n) {
    if (n < 3) return false;
    unsigned long long m = static_cast<unsigned long long>(n) + 1ULL;
    if ((m & (m - 1ULL)) != 0) return false;
    long long exponent = 0;
    while (m > 1ULL) {
        m >>= 1;
        ++exponent;
    }
    if (exponent < 2) return false;
    return isprime(exponent) && isprime(n);
}

}  // namespace symcpp