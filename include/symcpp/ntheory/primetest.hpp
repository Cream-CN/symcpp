// SymC++ ntheory/primetest.hpp
// Port of sympy/ntheory/primetest.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: is_square, mr, isprime and is_mersenne_prime.
#ifndef SYMCPP_NTHEORY_PRIMETEST_HPP
#define SYMCPP_NTHEORY_PRIMETEST_HPP

#include <vector>

namespace symcpp {

bool is_square(long long n);

// Miller-Rabin test with the supplied bases.  Follows SymPy's mr(n, bases):
// n < 2 is false, n == 2 is true, even n > 2 is false, and an empty base list
// is accepted for odd n >= 3.
bool mr(long long n, const std::vector<long long>& bases);

// Deterministic primality test for all signed 64-bit integers.  Internally
// uses the standard 7-base deterministic Miller-Rabin set valid below 2**64.
bool isprime(long long n);

// True when n is a Mersenne prime, i.e. n = 2**p - 1 for a prime p.
bool is_mersenne_prime(long long n);

}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_PRIMETEST_HPP