// SymC++ ntheory/modular.cpp
#include "symcpp/ntheory/modular.hpp"

#include <vector>

#include "ntheory_internal.hpp"

namespace symcpp {

namespace {

using ntheory_detail::Big;
using ntheory_detail::gcd_big;
using ntheory_detail::i64;
using ntheory_detail::mod_inv;
using ntheory_detail::to_i64;
using ntheory_detail::u64;

Big python_mod(const Big& a, const Big& m) {
    if (m == 0) {
        throw BaseCoreError("ntheory: integer modulo by zero");
    }
    Big r = a % m;
    if (r != 0 && ((r < 0) != (m < 0))) r += m;
    return r;
}

i64 symmetric_residue_big(const Big& a, const Big& m) {
    if (m == 0) return to_i64(a);
    Big r = python_mod(a, m);
    Big half = ntheory_detail::floor_div(m, Big(2));
    if (r <= half) return to_i64(r);
    return to_i64(r - m);
}

bool combine_positive(const std::vector<Congruence>& congruences,
                      Big& residue_out, Big& modulus_out,
                      bool& has_any) {
    Big a = 0;
    Big m = 1;
    has_any = false;
    for (std::size_t i = 0; i < congruences.size(); ++i) {
        i64 r = congruences[i].first;
        i64 mod = congruences[i].second;
        if (mod == 0) {
            throw BaseCoreError("ntheory: integer modulo by zero");
        }
        Big modulus = mod < 0 ? -Big(mod) : Big(mod);
        Big a2 = python_mod(Big(r), modulus);
        Big g = gcd_big(m, modulus);
        Big diff = a2 - a;
        if (diff % g != 0) return false;
        Big m1 = m / g;
        Big m2 = modulus / g;
        Big t = 0;
        if (m2 != 1) {
            Big inv = mod_inv(m1, m2);
            t = python_mod((diff / g) * inv, m2);
        }
        a = a + m * t;
        m = m * m2;
        a = ntheory_detail::mod_floor(a, m);
        has_any = true;
    }
    residue_out = a;
    modulus_out = m;
    return true;
}

}  // namespace

long long symmetric_residue(long long a, long long m) {
    return symmetric_residue_big(Big(a), Big(m));
}

bool solve_congruence(const std::vector<Congruence>& congruences,
                      Congruence& out, bool symmetric) {
    if (congruences.empty()) {
        throw BaseCoreError(
            "ntheory: solve_congruence requires at least one congruence");
    }
    Big residue = 0;
    Big modulus = 1;
    bool has_any = false;
    if (!combine_positive(congruences, residue, modulus, has_any)) {
        return false;
    }
    long long negative_count = 0;
    for (std::size_t i = 0; i < congruences.size(); ++i) {
        if (congruences[i].second < 0) ++negative_count;
    }
    Big signed_modulus =
        (negative_count % 2) == 0 ? modulus : -modulus;
    Big signed_residue = python_mod(residue, signed_modulus);
    if (symmetric) {
        signed_residue = Big(symmetric_residue_big(signed_residue,
                                                   signed_modulus));
    }
    out.first = to_i64(signed_residue);
    out.second = to_i64(signed_modulus);
    return true;
}

bool crt(const std::vector<long long>& moduli,
         const std::vector<long long>& residues, Congruence& out,
         bool symmetric, bool check) {
    if (moduli.size() != residues.size()) {
        throw BaseCoreError("ntheory: crt expects equal-length arrays");
    }
    if (moduli.empty()) {
        out.first = 0;
        out.second = 1;
        return true;
    }
    if (check) {
        bool pairwise = true;
        for (std::size_t i = 0; i < moduli.size() && pairwise; ++i) {
            for (std::size_t j = i + 1; j < moduli.size(); ++j) {
                Big mi = moduli[i] < 0 ? -Big(moduli[i]) : Big(moduli[i]);
                Big mj = moduli[j] < 0 ? -Big(moduli[j]) : Big(moduli[j]);
                if (gcd_big(mi, mj) != 1) {
                    pairwise = false;
                    break;
                }
            }
        }
        if (!pairwise) {
            std::vector<Congruence> congruences;
            congruences.reserve(moduli.size());
            for (std::size_t i = 0; i < moduli.size(); ++i) {
                congruences.push_back(
                    Congruence(residues[i], moduli[i]));
            }
            return solve_congruence(congruences, out, symmetric);
        }
    }
    std::vector<Congruence> congruences;
    congruences.reserve(moduli.size());
    for (std::size_t i = 0; i < moduli.size(); ++i) {
        congruences.push_back(Congruence(residues[i], moduli[i]));
    }
    return solve_congruence(congruences, out, symmetric);
}

}  // namespace symcpp