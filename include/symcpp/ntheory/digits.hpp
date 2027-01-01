// SymC++ ntheory/digits.hpp
// Port of sympy/ntheory/digits.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_NTHEORY_DIGITS_HPP
#define SYMCPP_NTHEORY_DIGITS_HPP

#include <utility>
#include <vector>

namespace symcpp {

// Base-b digits of n, most significant first, preceded by the signed base
// marker: digits(123) == {10, 1, 2, 3}, digits(-123) == {-10, 1, 2, 3}.
std::vector<long long> digits(long long n, long long base = 10);

// Same, but require at least min_digits digits (left-padded with zeroes after
// the base marker).  Throws when more digits are needed than min_digits.
std::vector<long long> digits(long long n, long long base,
                              long long min_digits);

// Digit multiset in first-occurrence order, excluding the base marker.
using DigitCounts = std::vector<std::pair<long long, long long>>;
DigitCounts count_digits(long long n, long long base = 10);

bool is_palindromic(long long n, long long base = 10);

}  // namespace symcpp

#endif  // SYMCPP_NTHEORY_DIGITS_HPP