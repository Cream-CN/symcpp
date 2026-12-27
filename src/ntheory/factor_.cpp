// SymC++ ntheory/factor_.cpp
#include "symcpp/ntheory/factor.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/ntheory/digits.hpp"
#include "symcpp/ntheory/primetest.hpp"
#include "ntheory_internal.hpp"

namespace symcpp {

namespace {

using ntheory_detail::Big;
using ntheory_detail::factorint_ll;
using ntheory_detail::gcd_big;
using ntheory_detail::i64;
using ntheory_detail::is_prime_i64;
using ntheory_detail::is_square_u64;
using ntheory_detail::mod_floor;
using ntheory_detail::pow_big;
using ntheory_detail::to_big;
using ntheory_detail::to_i64;
using ntheory_detail::to_u64;
using ntheory_detail::u64;

u64 abs_u64(i64 n) {
    if (n >= 0) return static_cast<u64>(n);
    return static_cast<u64>(-(n + 1)) + 1ULL;
}

u64 pollard_rho(u64 n) {
    if ((n & 1ULL) == 0) return 2;
    if (n % 3ULL == 0) return 3;
    const Big bn = ntheory_detail::to_big_u64(n);
    for (u64 c = 1; c < 2000; ++c) {
        Big x = 2;
        Big y = 2;
        Big d = 1;
        for (int iter = 0; iter < 200000 && d == 1; ++iter) {
            x = (x * x + c) % bn;
            y = (y * y + c) % bn;
            y = (y * y + c) % bn;
            Big diff = x > y ? x - y : y - x;
            d = gcd_big(diff, bn);
        }
        if (d > 1 && d < bn) return to_u64(d);
    }
    throw BaseCoreError("ntheory: factorint could not split a 64-bit composite");
}

void factor_rec(u64 n, std::map<u64, int>& counts) {
    if (n == 1) return;
    if (n <= static_cast<u64>(std::numeric_limits<i64>::max()) &&
        is_prime_i64(static_cast<i64>(n))) {
        counts[n] += 1;
        return;
    }
    u64 root = 0;
    if (is_square_u64(n, &root)) {
        factor_rec(root, counts);
        factor_rec(root, counts);
        return;
    }
    u64 d = pollard_rho(n);
    factor_rec(d, counts);
    factor_rec(n / d, counts);
}

std::map<i64, i64> factorint_impl(i64 n) {
    if (n == 0) {
        std::map<i64, i64> zero;
        zero[0] = 1;
        return zero;
    }
    if (n == 1) return std::map<i64, i64>();
    bool negative = n < 0;
    u64 m = abs_u64(n);
    std::map<u64, int> counts;
    while ((m & 1ULL) == 0) {
        counts[2] += 1;
        m >>= 1;
    }
    u64 d = 3;
    while (d <= 1000 && d * d <= m) {
        while (m % d == 0) {
            counts[d] += 1;
            m /= d;
        }
        d += 2;
    }
    if (m > 1) factor_rec(m, counts);
    std::map<i64, i64> result;
    for (std::map<u64, int>::const_iterator it = counts.begin();
         it != counts.end(); ++it) {
        result[static_cast<i64>(it->first)] = it->second;
    }
    if (negative) result[-1] = 1;
    return result;
}

Big divisor_sigma_internal(i64 n, i64 k) {
    if (k < 0) {
        throw BaseCoreError(
            "ntheory: negative divisor_sigma exponent is outside this slice");
    }
    std::map<i64, i64> f = factorint_impl(n);
    if (k == 0) {
        Big product = 1;
        for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
             ++it) {
            product *= Big(it->second + 1);
        }
        return product;
    }
    Big product = 1;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        Big p = it->first;
        i64 e = it->second;
        if (it->first == -1) {
            if ((k & 1LL) == 0) {
                throw BaseCoreError(
                    "ntheory: divisor sigma is singular for negative n and "
                    "even k");
            }
            return 0;
        }
        if (it->first == 0) continue;
        if (e != 0 && k > std::numeric_limits<i64>::max() / e) {
            throw BaseCoreError("ntheory: 64-bit overflow in divisor_sigma");
        }
        i64 exponent = k * (e + 1);
        Big numerator = pow_big(p, static_cast<u64>(exponent)) - 1;
        Big denominator = pow_big(p, static_cast<u64>(k)) - 1;
        product *= numerator / denominator;
    }
    return product;
}

void gen_divisors(std::size_t idx,
                  const std::vector<std::pair<i64, i64> >& factors,
                  Big current, std::vector<i64>& out) {
    if (idx == factors.size()) {
        out.push_back(to_i64(current));
        return;
    }
    const i64 p = factors[idx].first;
    const i64 e = factors[idx].second;
    Big value = current;
    for (i64 i = 0; i <= e; ++i) {
        gen_divisors(idx + 1, factors, value, out);
        if (i != e) value *= p;
    }
}

std::vector<i64> all_divisors(i64 n) {
    if (n == 0) return std::vector<i64>();
    std::map<i64, i64> f = factorint_impl(n);
    std::vector<std::pair<i64, i64> > factors;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first > 1) factors.push_back(*it);
    }
    std::vector<i64> out;
    gen_divisors(0, factors, Big(1), out);
    std::sort(out.begin(), out.end());
    return out;
}

i64 legendre_exponent_in_factorial(i64 n, i64 p) {
    Big total = 0;
    Big power = p;
    Big bn = n;
    while (power <= bn) {
        total += bn / power;
        if (power > bn / p) break;
        power *= p;
    }
    return to_i64(total);
}

}  // namespace

namespace ntheory_detail {

std::map<i64, i64> factorint_ll(i64 n) { return factorint_impl(n); }

}  // namespace ntheory_detail

Factorization factorint(long long n) { return factorint_impl(n); }

std::vector<long long> primefactors(long long n) {
    std::vector<long long> out;
    std::map<i64, i64> f = factorint_impl(n);
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first > 1) out.push_back(it->first);
    }
    return out;
}

std::vector<long long> divisors(long long n) { return all_divisors(n); }

std::vector<long long> proper_divisors(long long n) {
    if (n == 0) return std::vector<long long>();
    std::vector<long long> out = all_divisors(n);
    u64 magnitude = abs_u64(n);
    if (!out.empty() && static_cast<u64>(out.back()) == magnitude) {
        out.pop_back();
    }
    return out;
}

long long divisor_count(long long n, long long modulus, bool proper) {
    if (modulus == 0) return 0;
    long long value = n;
    if (modulus != 1) {
        Big q = ntheory_detail::floor_div(Big(n), Big(modulus));
        Big r = Big(n) - q * Big(modulus);
        if (r != 0) return 0;
        value = to_i64(q);
    }
    if (value == 0) return 0;
    std::map<i64, i64> f = factorint_impl(value);
    Big count = 1;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first > 1) count *= Big(it->second + 1);
    }
    if (proper && count != 0) count -= 1;
    return to_i64(count);
}

long long proper_divisor_count(long long n, long long modulus) {
    return divisor_count(n, modulus, true);
}

long long divisor_sigma(long long n, long long k) {
    if (n < 1) {
        throw BaseCoreError("ntheory: n should be a positive integer");
    }
    if (k < 0) {
        throw BaseCoreError(
            "ntheory: negative divisor_sigma exponent is outside this slice");
    }
    return to_i64(divisor_sigma_internal(n, k));
}

long long multiplicity(long long p, long long n) {
    if (p <= 1) throw BaseCoreError("ntheory: factor must be > 1");
    if (n == 0) {
        throw BaseCoreError(
            "ntheory: no such integer exists: multiplicity of 0 is "
            "not-defined");
    }
    u64 factor = static_cast<u64>(p);
    u64 value = abs_u64(n);
    long long count = 0;
    while (value % factor == 0) {
        value /= factor;
        ++count;
    }
    return count;
}

long long multiplicity_in_factorial(long long p, long long n) {
    if (p <= 0) {
        throw BaseCoreError("ntheory: expecting positive integer got for p");
    }
    if (n < 0) {
        throw BaseCoreError("ntheory: expecting non-negative integer got for n");
    }
    std::map<i64, i64> f = factorint_impl(p);
    std::map<i64, i64> grouped;  // exponent -> largest prime with that exponent
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first <= 1) continue;
        i64 exponent = it->second;
        if (!grouped.count(exponent) || it->first > grouped[exponent]) {
            grouped[exponent] = it->first;
        }
    }
    if (grouped.empty()) return 0;
    bool first = true;
    i64 best = 0;
    for (std::map<i64, i64>::const_iterator it = grouped.begin();
         it != grouped.end(); ++it) {
        i64 exponent = it->first;
        i64 prime = it->second;
        i64 value = legendre_exponent_in_factorial(n, prime) / exponent;
        if (first || value < best) {
            best = value;
            first = false;
        }
    }
    return best;
}

long long totient(long long n) {
    if (n < 1) {
        throw BaseCoreError("ntheory: n should be a positive integer");
    }
    if (n == 1) return 1;
    std::map<i64, i64> f = factorint_impl(n);
    Big result = n;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first > 1) {
            result = (result / it->first) * (it->first - 1);
        }
    }
    return to_i64(result);
}

long long reduced_totient(long long n) {
    if (n < 1) {
        throw BaseCoreError("ntheory: n should be a positive integer");
    }
    if (n == 1) return 1;
    std::map<i64, i64> f = factorint_impl(n);
    Big result = 1;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        i64 p = it->first;
        i64 e = it->second;
        if (p <= 1) continue;
        Big component;
        if (p == 2) {
            if (e == 1) {
                component = 1;
            } else if (e == 2) {
                component = 2;
            } else {
                component = pow_big(Big(2), static_cast<u64>(e - 2));
            }
        } else {
            component =
                (Big(p) - 1) * pow_big(Big(p), static_cast<u64>(e - 1));
        }
        result = ntheory_detail::lcm_big(result, component);
    }
    return to_i64(result);
}

long long primenu(long long n) {
    if (n < 1) {
        throw BaseCoreError("ntheory: n should be a positive integer");
    }
    std::map<i64, i64> f = factorint_impl(n);
    long long count = 0;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first > 1) ++count;
    }
    return count;
}

long long primeomega(long long n) {
    if (n < 1) {
        throw BaseCoreError("ntheory: n should be a positive integer");
    }
    std::map<i64, i64> f = factorint_impl(n);
    long long total = 0;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first > 1) total += it->second;
    }
    return total;
}

int mobius(long long n) {
    if (n < 1) {
        throw BaseCoreError("ntheory: n should be a positive integer");
    }
    std::map<i64, i64> f = factorint_impl(n);
    int prime_count = 0;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first <= 1) continue;
        if (it->second > 1) return 0;
        ++prime_count;
    }
    return (prime_count & 1) ? -1 : 1;
}

long long core(long long n, long long t) {
    if (n <= 0) {
        throw BaseCoreError("ntheory: n must be a positive integer");
    }
    if (t <= 1) throw BaseCoreError("ntheory: t must be >= 2");
    std::map<i64, i64> f = factorint_impl(n);
    Big result = 1;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first <= 1) continue;
        i64 exponent = it->second % t;
        if (exponent != 0) {
            result *= pow_big(Big(it->first), static_cast<u64>(exponent));
        }
    }
    return to_i64(result);
}

bool is_perfect(long long n) {
    if (n < 1) return false;
    if ((n & 1LL) == 1) {
        // Every odd perfect number is larger than 10**2000, far outside the
        // signed 64-bit slice; SymPy's odd branch therefore returns False.
        return false;
    }
    u64 value = static_cast<u64>(n);
    unsigned bits = 0;
    for (u64 x = value; x != 0; x >>= 1) ++bits;
    u64 m = static_cast<u64>(bits + 1) >> 1;
    Big candidate = pow_big(Big(2), m - 1) * (pow_big(Big(2), m) - 1);
    if (candidate != Big(value)) return false;
    Big mersenne = pow_big(Big(2), m) - 1;
    if (mersenne > ntheory_detail::big_hi()) return false;
    return is_mersenne_prime(to_i64(mersenne));
}

long long abundance(long long n) {
    Big sigma = divisor_sigma_internal(n, 1);
    Big value = sigma - Big(2) * Big(n);
    return to_i64(value);
}

bool is_abundant(long long n) {
    if (is_perfect(n)) return false;
    if (n % 6 == 0) return true;
    return abundance(n) > 0;
}

bool is_deficient(long long n) {
    if (is_perfect(n)) return false;
    return abundance(n) < 0;
}

bool is_amicable(long long m, long long n) {
    if (m == n) return false;
    Big sm = divisor_sigma_internal(m, 1);
    Big sn = divisor_sigma_internal(n, 1);
    Big total = Big(m) + Big(n);
    return total == sm && total == sn;
}

bool is_carmichael(long long n) {
    if (n < 561) return false;
    if ((n & 1LL) == 0) return false;
    if (isprime(n)) return false;
    std::map<i64, i64> f = factorint_impl(n);
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        if (it->first <= 1) continue;
        if (it->second != 1) return false;
        if ((n - 1) % (it->first - 1) != 0) return false;
    }
    return true;
}

long long dra(long long n, long long b) {
    if (b <= 1) {
        throw BaseCoreError("ntheory: Base should be an integer greater than 1");
    }
    Big magnitude = abs_u64(n);
    if (magnitude == 0) return 0;
    Big result = 1 + mod_floor(magnitude - 1, Big(b - 1));
    return to_i64(result);
}

long long drm(long long n, long long b) {
    if (b <= 1) {
        throw BaseCoreError("ntheory: Base should be an integer greater than 1");
    }
    Big value = abs_u64(n);
    Big base = b;
    while (value > base) {
        Big product = 1;
        while (value > 1) {
            Big quotient = value / base;
            Big remainder = value % base;
            if (remainder == 0) return 0;
            product *= remainder;
            value = quotient;
        }
        value = product;
    }
    return to_i64(value);
}

}  // namespace symcpp