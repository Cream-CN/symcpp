// SymC++ ntheory/residue_ntheory.hpp
// Port of sympy/ntheory/residue_ntheory.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: n_order, primitive_root, is_primitive_root, Legendre/Jacobi/Mobius
// symbols, quadratic residues, is_quad_residue, sqrt_mod and sqrt_mod_iter.
#ifndef SYMCPP_NTHEORY_RESIDUE_NTHEORY_HPP
#define SYMCPP_NTHEORY_RESIDUE_NTHEORY_HPP

#include <vector>

namespace symcpp {

// Multiplicative order of a modulo n (gcd(a, n) must be 1 and n > 1).
long long n_order(long long a, long long n);

// Primitive root modulo p.  Returns false when no primitive root exists
// (SymPy returns None).  Throws for p <= 1.
bool primitive_root(long long p, long long& root);

// True when a generates the multiplicative group modulo p.
bool is_primitive_root(long long a, long long p);

// Legendre symbol (a / p), p an odd prime; returns -1, 0 or 1.
int legendre_symbol(long long a, long long p);

// Jacobi symbol (m / n), n an odd positive integer; returns -1, 0 or 1.
int jacobi_symbol(long long m, long long n);

// Quadratic residuals modulo p: distinct sorted values x*x mod p.
std::vector<long long> quadratic_residues(long long p);

bool is_quad_residue(long long a, long long p);

// Square root of a modulo p (p > 0), following SymPy's sqrt_mod selection
// rule over the factor-order roots (not necessarily the smallest root; e.g.
// sqrt_mod(4, 12) == 4).  Returns false when no root exists.
bool sqrt_mod(long long a, long long p, long long& root);

// All square roots of a modulo p, sorted ascending (equivalent to
// sorted(sqrt_mod_iter(a, p))).
std::vector<long long> sqrt_mod_iter(long long a, long long p);

}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_RESIDUE_NTHEORY_HPP