// SymC++ ntheory/generate.hpp
// Port of sympy/ntheory/generate.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: prime, primepi, nextprime, prevprime, primerange, primorial,
// composite and compositepi.
#ifndef SYMCPP_NTHEORY_GENERATE_HPP
#define SYMCPP_NTHEORY_GENERATE_HPP

#include <vector>

namespace symcpp {

// nth prime (1-based): prime(1) == 2, prime(3) == 5.
long long prime(long long n);

// Number of primes <= n.  Values below 2 return 0.
long long primepi(long long n);

// Smallest prime strictly greater than n; `ith` selects the ith such prime.
long long nextprime(long long n, long long ith = 1);

// Largest prime strictly less than n.  Throws for n < 3.
long long prevprime(long long n);

// Primes p with a <= p < b (half-open interval, as SymPy's primerange).
std::vector<long long> primerange(long long a, long long b);

// Primorial: product of the first n primes when nth is true, otherwise the
// product of all primes <= n.
long long primorial(long long n, bool nth = true);

// nth composite number (1-based): composite(1) == 4.
long long composite(long long nth);

// Number of composite positive integers <= n (SymPy compositepi).
long long compositepi(long long n);

}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_GENERATE_HPP