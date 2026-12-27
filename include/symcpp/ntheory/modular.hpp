// SymC++ ntheory/modular.hpp
// Port of sympy/ntheory/modular.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_NTHEORY_MODULAR_HPP
#define SYMCPP_NTHEORY_MODULAR_HPP

#include <utility>
#include <vector>

namespace symcpp {

// Canonical residue in (-m/2, m/2], with SymPy's tie rule (m/2 stays
// positive for even m).
long long symmetric_residue(long long a, long long m);

using Congruence = std::pair<long long, long long>;  // (residue, modulus)

// Chinese remainder theorem.  Returns false when the system is inconsistent.
// On success writes (solution, lcm_of_moduli) to out.
// With symmetric=true the returned solution is passed through
// symmetric_residue.  check is kept for SymPy API parity: check=true runs the
// explicit non-coprime consistency path, while check=false uses the same
// general merge as a safe fallback for non-coprime inputs (it does not
// reproduce SymPy's unchecked gf_crt artefact).
bool crt(const std::vector<long long>& moduli,
         const std::vector<long long>& residues, Congruence& out,
         bool symmetric = false, bool check = true);

// Solve a system of congruences x == residue (mod modulus).  Returns false
// when the system has no solution.  At least one congruence is required;
// an empty system throws BaseCoreError (SymPy's solve_congruence also has no
// defined result for an empty iterable).
bool solve_congruence(const std::vector<Congruence>& congruences,
                      Congruence& out, bool symmetric = false);

}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_MODULAR_HPP