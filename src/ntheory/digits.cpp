// SymC++ ntheory/digits.cpp
#include "symcpp/ntheory/digits.hpp"

#include <algorithm>
#include <string>

#include "ntheory_internal.hpp"

namespace symcpp {

namespace {

using ntheory_detail::i64;
using ntheory_detail::u64;

u64 magnitude_u64(i64 n) {
    if (n >= 0) return static_cast<u64>(n);
    return static_cast<u64>(-(n + 1)) + 1ULL;
}

std::vector<i64> digits_impl(i64 n, i64 base, bool padded, i64 min_digits) {
    if (base < 2) {
        throw BaseCoreError("ntheory: b must be greater than 1");
    }
    if (padded && min_digits > 1000000) {
        throw BaseCoreError("ntheory: min_digits exceeds slice limit of 1000000");
    }
    u64 divisor = static_cast<u64>(base);
    u64 value = magnitude_u64(n);
    std::vector<i64> out;
    while (value >= divisor) {
        out.push_back(static_cast<i64>(value % divisor));
        value /= divisor;
    }
    out.push_back(static_cast<i64>(value));
    out.push_back(n < 0 ? -base : base);
    std::reverse(out.begin(), out.end());
    i64 digit_count = static_cast<i64>(out.size() - 1);
    if (padded) {
        if (min_digits < 0) min_digits = 0;
        if (digit_count > min_digits) {
            throw BaseCoreError(
                "ntheory: For " + std::to_string(n) + ", at least " +
                std::to_string(digit_count) + " digits are needed.");
        }
        if (digit_count < min_digits) {
            out.insert(out.begin() + 1,
                       static_cast<std::size_t>(min_digits - digit_count), 0);
        }
    }
    return out;
}

}  // namespace

std::vector<long long> digits(long long n, long long base) {
    return digits_impl(n, base, false, 0);
}

std::vector<long long> digits(long long n, long long base,
                              long long min_digits) {
    return digits_impl(n, base, true, min_digits);
}

DigitCounts count_digits(long long n, long long base) {
    std::vector<i64> ds = digits_impl(n, base, false, 0);
    DigitCounts counts;
    for (std::size_t i = 1; i < ds.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < counts.size(); ++j) {
            if (counts[j].first == ds[i]) {
                ++counts[j].second;
                found = true;
                break;
            }
        }
        if (!found) counts.push_back(std::make_pair(ds[i], 1LL));
    }
    return counts;
}

bool is_palindromic(long long n, long long base) {
    std::vector<i64> ds = digits_impl(n, base, false, 0);
    std::size_t left = 1;
    std::size_t right = ds.size() - 1;
    while (left < right) {
        if (ds[left] != ds[right]) return false;
        ++left;
        --right;
    }
    return true;
}

}  // namespace symcpp