// SymC++ tests/ntheory/ntheory_api_test.cpp
// Direct API tests for the ntheory slice.
#include <cstddef>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/ntheory/ntheory.hpp"

using namespace symcpp;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool cond, const std::string& what) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

template <typename Exception, typename Fn>
void check_throws(Fn fn, const std::string& label) {
    ++g_checks;
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (const std::exception& ex) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw wrong exception: "
                  << ex.what() << "\n";
        return;
    } catch (...) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw a non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

std::vector<long long> vec(std::initializer_list<long long> values) {
    return std::vector<long long>(values);
}

}  // namespace

int main() {
    // Primality / composition.
    check(!isprime(-7), "isprime negative");
    check(!isprime(0) && !isprime(1), "isprime 0/1");
    check(isprime(2) && isprime(3) && isprime(97), "isprime small primes");
    check(!isprime(91) && !isprime(561), "isprime composites");
    check(isprime(1000003), "isprime 1000003");
    check(isprime(2305843009213693951LL), "isprime Mersenne 2^61-1");
    check(!isprime(std::numeric_limits<long long>::max()),
          "isprime LLONG_MAX composite");
    check(is_square(0) && is_square(16) && is_square(1000000000000LL),
          "is_square true");
    check(!is_square(-1) && !is_square(17), "is_square false");
    check(mr(7, vec({2})) && mr(5, std::vector<long long>()),
          "mr accepts passing bases/empty");
    check(!mr(9, vec({2})) && !mr(561, vec({2, 3})), "mr rejects composites");
    check(mr(7, vec({0})) && mr(7, vec({7})), "mr base divisible by n passes");
    check(is_mersenne_prime(3) && is_mersenne_prime(31) &&
              is_mersenne_prime(2305843009213693951LL),
          "is_mersenne_prime true");
    check(!is_mersenne_prime(1) && !is_mersenne_prime(2) &&
              !is_mersenne_prime(2047),
          "is_mersenne_prime false");

    // Prime generation and counting.
    check(prime(1) == 2 && prime(10) == 29 && prime(100) == 541,
          "prime nth");
    check(primepi(-10) == 0 && primepi(10) == 4 && primepi(1000) == 168,
          "primepi");
    check(nextprime(2) == 3 && nextprime(10, 3) == 17 &&
              nextprime(-10) == 2,
          "nextprime");
    check(prevprime(3) == 2 && prevprime(7) == 5 && prevprime(100) == 97,
          "prevprime");
    check(primerange(2, 10) == vec({2, 3, 5, 7}), "primerange basic");
    check(primerange(10, 2).empty() && primerange(2, 2).empty(),
          "primerange empty");
    check(primorial(1) == 2 && primorial(5) == 2310, "primorial nth");
    check(primorial(1, false) == 1 && primorial(10, false) == 210,
          "primorial bound");
    check(composite(1) == 4 && composite(10) == 18, "composite nth");
    check(compositepi(3) == 0 && compositepi(10) == 5 &&
              compositepi(100) == 74,
          "compositepi");

    // Factorization, divisors and moved combinatorial number functions.
    {
        Factorization f = factorint(-28);
        check(f.size() == 3 && f[-1] == 1 && f[2] == 2 && f[7] == 1,
              "factorint(-28)");
        check(factorint(0).size() == 1 && factorint(0)[0] == 1,
              "factorint(0)");
        check(factorint(1).empty(), "factorint(1)");
        Factorization big = factorint(1000036000099LL);
        check(big.size() == 2 && big[1000003] == 1 && big[1000033] == 1,
              "factorint semiprime");
        check(factorint(600851475143LL).size() == 4,
              "factorint 600851475143");
    }
    check(primefactors(-12) == vec({2, 3}), "primefactors negative");
    check(primefactors(0).empty() && primefactors(1).empty(),
          "primefactors 0/1");
    check(divisors(12) == vec({1, 2, 3, 4, 6, 12}), "divisors 12");
    check(divisors(0).empty() && divisors(1) == vec({1}), "divisors 0/1");
    check(proper_divisors(12) == vec({1, 2, 3, 4, 6}),
          "proper_divisors 12");
    check(proper_divisors(1).empty(), "proper_divisors 1");
    check(divisor_count(12) == 6 && divisor_count(12, 3) == 3 &&
              divisor_count(12, 5) == 0 && divisor_count(0) == 0 &&
              divisor_count(12, 3, true) == 2,
          "divisor_count");
    check(proper_divisor_count(12) == 5 && proper_divisor_count(12, 3) == 2,
          "proper_divisor_count");
    check(divisor_sigma(12) == 28 && divisor_sigma(12, 0) == 6 &&
              divisor_sigma(12, 2) == 210,
          "divisor_sigma");
    check(multiplicity(2, 12) == 2 && multiplicity(2, -12) == 2 &&
              multiplicity(2, 1000) == 3 && multiplicity(4, 64) == 3,
          "multiplicity");
    check(multiplicity_in_factorial(2, 10) == 8 &&
              multiplicity_in_factorial(5, 25) == 6 &&
              multiplicity_in_factorial(6, 10) == 4,
          "multiplicity_in_factorial");
    check(totient(1) == 1 && totient(12) == 4 && totient(1000003) == 1000002,
          "totient");
    check(reduced_totient(1) == 1 && reduced_totient(8) == 2 &&
              reduced_totient(12) == 2 && reduced_totient(100) == 20,
          "reduced_totient");
    check(primenu(12) == 2 && primenu(100) == 2 && primeomega(12) == 3 &&
              primeomega(100) == 4,
          "primenu/primeomega");
    check(mobius(1) == 1 && mobius(6) == 1 && mobius(4) == 0 &&
              mobius(30) == -1,
          "mobius");
    check(core(12) == 3 && core(12, 3) == 12 && core(72, 2) == 2 &&
              core(72, 3) == 9,
          "core");
    check(is_perfect(6) && is_perfect(28) && is_perfect(496) &&
              is_perfect(2305843008139952128LL),
          "is_perfect true");
    check(!is_perfect(1) && !is_perfect(12) && !is_perfect(-6),
          "is_perfect false");
    check(abundance(0) == 1 && abundance(12) == 4 && abundance(15) == -6 &&
              abundance(-6) == 12,
          "abundance");
    check(is_abundant(12) && is_abundant(0) && !is_abundant(6) &&
              !is_abundant(15),
          "is_abundant");
    check(is_deficient(15) && is_deficient(1) && !is_deficient(12) &&
              !is_deficient(0),
          "is_deficient");
    check(is_amicable(220, 284) && is_amicable(1184, 1210) &&
              !is_amicable(220, 220),
          "is_amicable");
    check(is_carmichael(561) && is_carmichael(1729) &&
              !is_carmichael(562) && !is_carmichael(341),
          "is_carmichael");
    check(dra(123, 10) == 6 && dra(-5, 10) == 5 && dra(0, 10) == 0,
          "dra");
    check(drm(123, 10) == 6 && drm(10, 10) == 10 && drm(99, 3) == 0 &&
              drm(-12, 10) == 2,
          "drm");

    // Modular arithmetic.
    check(symmetric_residue(4, 6) == -2 && symmetric_residue(3, 6) == 3 &&
              symmetric_residue(3, 4) == -1 && symmetric_residue(4, -6) == 4,
          "symmetric_residue");
    {
        Congruence out(0, 0);
        check(crt(vec({99, 97, 95}), vec({49, 76, 65}), out) &&
                  out.first == 639985 && out.second == 912285,
              "crt coprime");
        check(!crt(vec({12, 6, 17}), vec({3, 4, 2}), out),
              "crt inconsistent");
        check(crt(vec({6, 10}), vec({4, 6}), out) && out.first == 16 &&
                  out.second == 30,
              "crt non-coprime consistent");
        check(crt(vec({-5, 7}), vec({2, 3}), out) && out.first == -18 &&
                  out.second == -35,
              "crt signed modulus");
        check(crt(vec({6, 10}), vec({4, 6}), out, true, true) &&
                  out.first == -14 && out.second == 30,
              "crt symmetric");
        check(crt(std::vector<long long>(), std::vector<long long>(), out) &&
                  out.first == 0 && out.second == 1,
              "crt empty");
        std::vector<Congruence> pairs;
        pairs.push_back(Congruence(2, 3));
        pairs.push_back(Congruence(3, 5));
        pairs.push_back(Congruence(2, 7));
        check(solve_congruence(pairs, out) && out.first == 23 &&
                  out.second == 105,
              "solve_congruence");
        pairs.clear();
        pairs.push_back(Congruence(2, 3));
        pairs.push_back(Congruence(4, 6));
        check(!solve_congruence(pairs, out), "solve_congruence inconsistent");
    }

    // Residues, roots and symbols.
    check(n_order(2, 7) == 3 && n_order(3, 7) == 6 && n_order(1, 7) == 1,
          "n_order");
    {
        long long root = 0;
        check(primitive_root(7, root) && root == 3, "primitive_root 7");
        check(primitive_root(49, root) && root == 3, "primitive_root 49");
        check(primitive_root(10, root) && root == 3, "primitive_root 10");
        check(!primitive_root(8, root) && !primitive_root(16, root),
              "primitive_root none");
    }
    check(is_primitive_root(3, 7) && !is_primitive_root(2, 7) &&
              is_primitive_root(1, 2),
          "is_primitive_root");
    check(legendre_symbol(2, 7) == 1 && legendre_symbol(3, 7) == -1 &&
              legendre_symbol(0, 7) == 0 && legendre_symbol(-1, 7) == -1,
          "legendre_symbol");
    check(jacobi_symbol(2, 15) == 1 && jacobi_symbol(5, 21) == 1 &&
              jacobi_symbol(0, 9) == 0 && jacobi_symbol(2, 3) == -1 &&
              jacobi_symbol(0, 1) == 1,
          "jacobi_symbol");
    check(quadratic_residues(10) == vec({0, 1, 4, 5, 6, 9}),
          "quadratic_residues");
    check(is_quad_residue(2, 7) && !is_quad_residue(3, 7) &&
              is_quad_residue(0, 8) && is_quad_residue(9, 12),
          "is_quad_residue");
    {
        long long root = 0;
        check(sqrt_mod(4, 12, root) && root == 4, "sqrt_mod 4 mod 12");
        check(sqrt_mod(49, 144, root) && root == 65, "sqrt_mod 49 mod 144");
        check(sqrt_mod(4, 8, root) && root == 2, "sqrt_mod 4 mod 8");
        check(!sqrt_mod(3, 7, root), "sqrt_mod none");
        check(sqrt_mod_iter(4, 12) == vec({2, 4, 8, 10}),
              "sqrt_mod_iter sorted");
        check(sqrt_mod_iter(0, 8) == vec({0, 4}), "sqrt_mod_iter zero");
        check(sqrt_mod_iter(2, 7) == vec({3, 4}), "sqrt_mod_iter roots");
        check(sqrt_mod_iter(3, 7).empty(), "sqrt_mod_iter none");
    }

    // Digits.
    check(digits(123) == vec({10, 1, 2, 3}), "digits decimal");
    check(digits(123, 2) == vec({2, 1, 1, 1, 1, 0, 1, 1}), "digits binary");
    check(digits(-123) == vec({-10, 1, 2, 3}), "digits negative");
    check(digits(5, 2, 4) == vec({2, 0, 1, 0, 1}), "digits padded");
    {
        DigitCounts counts = count_digits(1000);
        check(counts.size() == 2 && counts[0].first == 1 &&
                  counts[0].second == 1 && counts[1].first == 0 &&
                  counts[1].second == 3,
              "count_digits order");
    }
    check(is_palindromic(12321) && is_palindromic(-121) &&
              !is_palindromic(123),
          "is_palindromic");

    // Error paths.
    check_throws<BaseCoreError>([]() { prime(0); }, "prime(0)");
    check_throws<BaseCoreError>([]() { prevprime(2); }, "prevprime(2)");
    check_throws<BaseCoreError>([]() { nextprime(5, 0); },
                                "nextprime ith=0");
    check_throws<BaseCoreError>([]() { primorial(0); }, "primorial(0)");
    check_throws<BaseCoreError>([]() { primorial(16); },
                                "primorial overflow");
    check_throws<BaseCoreError>([]() { composite(0); }, "composite(0)");
    check_throws<BaseCoreError>([]() { multiplicity(2, 0); },
                                "multiplicity n=0");
    check_throws<BaseCoreError>([]() { multiplicity(-2, 12); },
                                "multiplicity p<2");
    check_throws<BaseCoreError>([]() { totient(0); }, "totient(0)");
    check_throws<BaseCoreError>([]() { divisor_sigma(0); },
                                "divisor_sigma(0)");
    check_throws<BaseCoreError>([]() { mobius(0); }, "mobius(0)");
    check_throws<BaseCoreError>([]() { legendre_symbol(2, 9); },
                                "legendre invalid modulus");
    check_throws<BaseCoreError>([]() { jacobi_symbol(1, 8); },
                                "jacobi even modulus");
    check_throws<BaseCoreError>([]() { n_order(4, 6); },
                                "n_order not coprime");
    check_throws<BaseCoreError>([]() { is_primitive_root(2, 4); },
                                "is_primitive_root not coprime");
    check_throws<BaseCoreError>([]() { digits(123, 1); },
                                "digits base 1");
    check_throws<BaseCoreError>([]() { digits(123, 10, 2); },
                                "digits too few slots");
    check_throws<BaseCoreError>([]() {
        long long root = 0;
        sqrt_mod(4, 0, root);
    }, "sqrt_mod modulus 0");
    check_throws<BaseCoreError>([]() {
        Congruence out(0, 0);
        std::vector<Congruence> empty;
        solve_congruence(empty, out);
    }, "solve_congruence empty");

    if (g_failures != 0) {
        std::cerr << "ntheory api failures: " << g_failures << "/" << g_checks
                  << "\n";
        return 1;
    }
    std::cout << "ntheory api: " << g_checks << " checks passed\n";
    return 0;
}