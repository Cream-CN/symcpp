// SymC++ ntheory/generate.cpp
#include "symcpp/ntheory/generate.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "symcpp/ntheory/primetest.hpp"
#include "ntheory_internal.hpp"

namespace symcpp {

namespace {

using ntheory_detail::Big;
using ntheory_detail::i64;
using ntheory_detail::to_i64;

const long long kSieveLimit = 20000000LL;

class PrimeTable {
public:
    PrimeTable() : limit_(1) {
        composite_.assign(2, false);
        primes_.clear();
    }

    const std::vector<int>& ensure(long long n) {
        if (n > kSieveLimit) {
            throw BaseCoreError(
                "ntheory: sieve limit 20000000 exceeded in this slice");
        }
        if (n > limit_) {
            long long new_limit = limit_ * 2;
            if (new_limit < n) new_limit = n;
            if (new_limit > kSieveLimit) new_limit = kSieveLimit;
            rebuild(new_limit);
        }
        return primes_;
    }

private:
    void rebuild(long long new_limit) {
        std::vector<bool> composite(static_cast<std::size_t>(new_limit + 1),
                                    false);
        for (long long p = 2; p * p <= new_limit; ++p) {
            if (!composite[static_cast<std::size_t>(p)]) {
                for (long long multiple = p * p; multiple <= new_limit;
                     multiple += p) {
                    composite[static_cast<std::size_t>(multiple)] = true;
                }
            }
        }
        std::vector<int> primes;
        for (long long i = 2; i <= new_limit; ++i) {
            if (!composite[static_cast<std::size_t>(i)]) {
                primes.push_back(static_cast<int>(i));
            }
        }
        composite_.swap(composite);
        primes_.swap(primes);
        limit_ = new_limit;
    }

    long long limit_;
    std::vector<bool> composite_;
    std::vector<int> primes_;
};

PrimeTable& prime_table() {
    static PrimeTable table;
    return table;
}

}  // namespace

long long prime(long long n) {
    if (n < 1) {
        throw BaseCoreError(
            "ntheory: nth must be a positive integer; prime(1) == 2");
    }
    double estimate;
    if (n < 6) {
        estimate = 15.0;
    } else {
        double dn = static_cast<double>(n);
        estimate = dn * (std::log(dn) + std::log(std::log(dn))) + 10.0;
    }
    if (estimate > static_cast<double>(kSieveLimit)) {
        throw BaseCoreError(
            "ntheory: prime(n) exceeds the sieve limit of this slice");
    }
    long long bound = static_cast<long long>(estimate);
    if (bound < 15) bound = 15;
    const std::vector<int>& primes = prime_table().ensure(bound);
    if (static_cast<long long>(primes.size()) >= n) {
        return static_cast<long long>(primes[static_cast<std::size_t>(n - 1)]);
    }
    const std::vector<int>& capped = prime_table().ensure(kSieveLimit);
    if (static_cast<long long>(capped.size()) < n) {
        throw BaseCoreError(
            "ntheory: prime(n) exceeds the sieve limit of this slice");
    }
    return static_cast<long long>(capped[static_cast<std::size_t>(n - 1)]);
}

long long primepi(long long n) {
    if (n < 2) return 0;
    const std::vector<int>& primes = prime_table().ensure(n);
    std::vector<int>::const_iterator it =
        std::upper_bound(primes.begin(), primes.end(), static_cast<int>(n));
    return static_cast<long long>(it - primes.begin());
}

long long nextprime(long long n, long long ith) {
    if (ith <= 0) throw BaseCoreError("ntheory: ith should be positive");
    if (ith > 100000) {
        throw BaseCoreError(
            "ntheory: nextprime ith exceeds the scan limit of this slice");
    }
    long long candidate;
    if (n < 2) {
        candidate = 2;
    } else {
        if (n == std::numeric_limits<long long>::max()) {
            throw BaseCoreError("ntheory: nextprime overflowed 64-bit range");
        }
        candidate = n + 1;
        if (candidate > 2 && (candidate & 1LL) == 0) {
            if (candidate == std::numeric_limits<long long>::max()) {
                throw BaseCoreError("ntheory: nextprime overflowed 64-bit range");
            }
            ++candidate;
        }
    }
    while (true) {
        if (isprime(candidate)) {
            --ith;
            if (ith == 0) return candidate;
        }
        if (candidate == std::numeric_limits<long long>::max()) {
            throw BaseCoreError("ntheory: nextprime overflowed 64-bit range");
        }
        if (candidate == 2) {
            candidate = 3;
        } else {
            if (candidate > std::numeric_limits<long long>::max() - 2) {
                throw BaseCoreError("ntheory: nextprime overflowed 64-bit range");
            }
            candidate += 2;
        }
    }
}

long long prevprime(long long n) {
    if (n <= 2) throw BaseCoreError("ntheory: no preceding primes");
    if (n == 3) return 2;
    long long candidate = n - 1;
    if ((candidate & 1LL) == 0) --candidate;
    while (candidate >= 2) {
        if (isprime(candidate)) return candidate;
        candidate -= 2;
    }
    throw BaseCoreError("ntheory: no preceding primes");
}

std::vector<long long> primerange(long long a, long long b) {
    std::vector<long long> out;
    if (b <= a || b <= 2) return out;
    if (a < 2) a = 2;
    if (b <= kSieveLimit) {
        const std::vector<int>& primes = prime_table().ensure(b);
        std::vector<int>::const_iterator first =
            std::lower_bound(primes.begin(), primes.end(),
                             static_cast<int>(a));
        std::vector<int>::const_iterator last =
            std::lower_bound(primes.begin(), primes.end(),
                             static_cast<int>(b));
        out.reserve(static_cast<std::size_t>(last - first));
        for (std::vector<int>::const_iterator it = first; it != last; ++it) {
            out.push_back(static_cast<long long>(*it));
        }
        return out;
    }
    if (b - a > kSieveLimit) {
        throw BaseCoreError(
            "ntheory: primerange wider than the sieve limit of this slice");
    }
    long long candidate = a;
    if (candidate > 2 && (candidate & 1LL) == 0) ++candidate;
    while (candidate < b) {
        if (isprime(candidate)) out.push_back(candidate);
        if (candidate == 2) {
            candidate = 3;
        } else {
            if (candidate > std::numeric_limits<long long>::max() - 2) break;
            candidate += 2;
        }
    }
    return out;
}

long long primorial(long long n, bool nth) {
    if (n < 1) {
        throw BaseCoreError("ntheory: primorial argument must be >= 1");
    }
    Big product = 1;
    const Big max_value = ntheory_detail::big_hi();
    if (nth) {
        for (long long i = 1; i <= n; ++i) {
            long long p = prime(i);
            product *= p;
            if (product > max_value) {
                throw BaseCoreError(
                    "ntheory: primorial result is outside signed 64-bit range");
            }
        }
        return to_i64(product);
    }
    for (long long i = 1;; ++i) {
        long long p = prime(i);
        if (p > n) break;
        product *= p;
        if (product > max_value) {
            throw BaseCoreError(
                "ntheory: primorial result is outside signed 64-bit range");
        }
    }
    return to_i64(product);
}

long long composite(long long nth) {
    if (nth < 1) {
        throw BaseCoreError(
            "ntheory: nth must be a positive integer; composite(1) == 4");
    }
    if (nth > 5000000) {
        throw BaseCoreError(
            "ntheory: composite(nth) exceeds the scan limit of this slice");
    }
    long long count = 0;
    long long value = 4;
    while (true) {
        if (!isprime(value)) {
            ++count;
            if (count == nth) return value;
        }
        if (value == std::numeric_limits<long long>::max()) {
            throw BaseCoreError("ntheory: composite scan overflowed");
        }
        ++value;
    }
}

long long compositepi(long long n) {
    if (n < 4) return 0;
    return ntheory_detail::checked_sub(
        ntheory_detail::checked_sub(n, primepi(n), "compositepi"), 1,
        "compositepi");
}

}  // namespace symcpp