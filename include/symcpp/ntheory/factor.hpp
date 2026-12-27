// SymC++ ntheory/factor.hpp
// Port of sympy/ntheory/factor_.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86) plus the moved combinatorial
// integer functions from sympy/functions/combinatorial/numbers.py.
// Slice: factorint, primefactors, divisors, proper_divisors, divisor_count,
// proper_divisor_count, divisor_sigma, multiplicity,
// multiplicity_in_factorial, totient, reduced_totient, primenu, primeomega,
// mobius, core, is_perfect, is_abundant, is_deficient, is_amicable,
// is_carmichael, abundance, dra and drm.
#ifndef SYMCPP_NTHEORY_FACTOR_HPP
#define SYMCPP_NTHEORY_FACTOR_HPP

#include <map>
#include <vector>

namespace symcpp {

// Prime factorization as an ordered map.  SymPy returns a dict (entries:
// 0 -> {0: 1}, 1 -> {}, negative n -> the prime factors followed by -1: 1).
// The C++ mapping canonicalizes the map order to ascending key order; the
// numeric content is identical, and order is not semantically meaningful in
// the Python dict.
using Factorization = std::map<long long, long long>;

Factorization factorint(long long n);

// Sorted distinct prime factors greater than 1.
std::vector<long long> primefactors(long long n);

// All positive divisors in ascending order (divisors(0) is empty).
std::vector<long long> divisors(long long n);
std::vector<long long> proper_divisors(long long n);

long long divisor_count(long long n, long long modulus = 1,
                        bool proper = false);
long long proper_divisor_count(long long n, long long modulus = 1);
long long divisor_sigma(long long n, long long k = 1);

// Exponent of p in n (multiplicity(p, n)).
long long multiplicity(long long p, long long n);
long long multiplicity_in_factorial(long long p, long long n);

// Moved to sympy.functions.combinatorial.numbers but exported by ntheory.
long long totient(long long n);
long long reduced_totient(long long n);
long long primenu(long long n);
long long primeomega(long long n);
int mobius(long long n);

// Smallest positive k such that n*k is a t-th power (SymPy core).
long long core(long long n, long long t = 2);

bool is_perfect(long long n);
bool is_abundant(long long n);
bool is_deficient(long long n);
bool is_amicable(long long m, long long n);
bool is_carmichael(long long n);
long long abundance(long long n);

// Additive / multiplicative digital root in base b.
long long dra(long long n, long long b = 10);
long long drm(long long n, long long b = 10);

}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_FACTOR_HPP