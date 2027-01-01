// SymC++ ntheory/residue_ntheory.cpp
#include "symcpp/ntheory/residue_ntheory.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "symcpp/ntheory/factor.hpp"
#include "symcpp/ntheory/primetest.hpp"
#include "ntheory_internal.hpp"

namespace symcpp {

namespace {

using ntheory_detail::Big;
using ntheory_detail::factorint_ll;
using ntheory_detail::gcd_big;
using ntheory_detail::i64;
using ntheory_detail::mod_floor;
using ntheory_detail::mod_inv;
using ntheory_detail::mod_pow;
using ntheory_detail::pow_big;
using ntheory_detail::to_i64;
using ntheory_detail::trailing_zeros_u64;
using ntheory_detail::u64;

long long abs_i64_checked(long long p) {
    if (p == std::numeric_limits<long long>::min()) {
        throw BaseCoreError("ntheory: modulus magnitude overflows 64-bit range");
    }
    return p < 0 ? -p : p;
}

// Roots of x^2 == a (mod p^k), p an odd prime or p == 2 with a not divisible
// by p (the caller handles the p | a branch through sqrt_mod_one).
std::vector<i64> sqrt_mod_prime_power(i64 a, i64 p, i64 k) {
    Big bp = p;
    Big pk = pow_big(bp, static_cast<u64>(k));
    i64 pk_ll = to_i64(pk);
    i64 a_mod = to_i64(mod_floor(Big(a), pk));
    Big a_big = a_mod;
    std::vector<i64> roots;
    if (p == 2) {
        if (a_mod % 8 != 1) return roots;
        if (k <= 3) {
            for (i64 v = 1; v < pk_ll; v += 2) roots.push_back(v);
            return roots;
        }
        Big r = 1;
        for (i64 nx = 3; nx < k; ++nx) {
            Big diff = r * r - a_big;
            Big shifted = ntheory_detail::floor_div(
                diff, Big(1) << static_cast<u64>(nx));
            Big parity = shifted % 2;
            if (parity < 0) parity += 2;
            if (parity != 0) r += Big(1) << static_cast<u64>(nx - 1);
        }
        Big h = Big(1) << static_cast<u64>(k - 1);
        roots.push_back(to_i64(r));
        roots.push_back(to_i64(pk - r));
        roots.push_back(to_i64(mod_floor(r + h, pk)));
        roots.push_back(to_i64(mod_floor(-(r + h), pk)));
        std::sort(roots.begin(), roots.end());
        roots.erase(std::unique(roots.begin(), roots.end()), roots.end());
        return roots;
    }
    if (jacobi_symbol(a_mod, p) != 1) return roots;
    Big res;
    if (p % 4 == 3) {
        res = mod_pow(a_big, (bp + 1) / 4, bp);
    } else if (p % 8 == 5) {
        res = mod_pow(a_big, (bp + 3) / 8, bp);
        if ((res * res) % bp != a_big % bp) {
            res = (res * mod_pow(Big(2), (bp - 1) / 4, bp)) % bp;
        }
    } else {
        unsigned s = trailing_zeros_u64(static_cast<u64>(p - 1));
        Big t = (bp - 1) >> s;
        Big d;
        if (p % 3 == 2) {
            d = 3;
        } else if (p % 5 == 2 || p % 5 == 3) {
            d = 5;
        } else {
            bool found = false;
            for (i64 candidate = 7; candidate < p;) {
                if (jacobi_symbol(p, candidate) == -1) {
                    d = candidate;
                    found = true;
                    break;
                }
                if (candidate > p - 2) break;
                candidate += 2;
            }
            if (!found) {
                throw BaseCoreError(
                    "ntheory: no quadratic nonresidue found in Tonelli-"
                    "Shanks");
            }
        }
        Big A = mod_pow(a_big, t, bp);
        Big D = mod_pow(d, t, bp);
        Big m = 0;
        for (unsigned i = 0; i < s; ++i) {
            Big adm = (A * mod_pow(D, m, bp)) % bp;
            Big exponent = Big(1) << (s - 1 - i);
            adm = mod_pow(adm, exponent, bp);
            if (adm == bp - 1) m += Big(1) << i;
        }
        res = (mod_pow(a_big, (t + 1) / 2, bp) *
               mod_pow(D, m / 2, bp)) %
              bp;
    }
    if (k > 1) {
        Big px = bp;
        unsigned bit_length = 0;
        for (Big temp = k; temp > 0; temp >>= 1) ++bit_length;
        for (unsigned iter = 1; iter < bit_length; ++iter) {
            px *= px;
            Big inv = mod_inv(Big(2) * res, px);
            res = mod_floor(res - (res * res - a_big) * inv, px);
        }
        if ((k & (k - 1)) != 0) {
            Big inv = mod_inv(Big(2) * res, pk);
            res = mod_floor(res - (res * res - a_big) * inv, pk);
        }
    }
    roots.push_back(to_i64(res));
    roots.push_back(to_i64(pk - res));
    std::sort(roots.begin(), roots.end());
    roots.erase(std::unique(roots.begin(), roots.end()), roots.end());
    return roots;
}

std::vector<i64> sqrt_mod_one(i64 a, i64 p, i64 n) {
    Big bp = p;
    Big pn = pow_big(bp, static_cast<u64>(n));
    i64 a_mod = to_i64(mod_floor(Big(a), pn));
    std::vector<i64> roots;
    if (a_mod == 0) {
        Big step = pow_big(bp, static_cast<u64>((n + 1) / 2));
        for (Big x = 0; x < pn; x += step) {
            roots.push_back(to_i64(x));
        }
        return roots;
    }
    i64 reduced = a_mod;
    i64 r = 0;
    while (reduced % p == 0) {
        reduced /= p;
        ++r;
    }
    if (r % 2 == 1) return roots;
    std::vector<i64> base = sqrt_mod_prime_power(reduced, p, n - r);
    if (base.empty()) return roots;
    i64 m = r / 2;
    Big pm = pow_big(bp, static_cast<u64>(m));
    Big step = pow_big(bp, static_cast<u64>(n - m));
    for (std::size_t i = 0; i < base.size(); ++i) {
        Big start = Big(base[i]) * pm;
        for (Big x = start; x < pn; x += step) {
            roots.push_back(to_i64(x));
        }
    }
    return roots;
}

void sort_unique(std::vector<i64>& values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
}

// Upstream sqrt_mod_iter ordering: factorint order, component roots in the
// order returned by _sqrt_mod_prime_power/_sqrt_mod1, then Cartesian product
// in the same nesting order as SymPy's iproduct.
std::vector<i64> sqrt_mod_iter_ordered_impl(i64 a, i64 p) {
    if (p == 0) {
        throw BaseCoreError("ntheory: modulus must be nonzero");
    }
    i64 modulus = abs_i64_checked(p);
    if (modulus == 1) return std::vector<i64>(1, 0);
    i64 a_mod = mod_floor(Big(a), Big(modulus)).convert_to<i64>();
    std::map<i64, i64> f = factorint_ll(modulus);
    std::vector<std::vector<i64> > components;
    std::vector<i64> component_moduli;
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        i64 px = it->first;
        i64 ex = it->second;
        if (px <= 1) continue;
        std::vector<i64> roots;
        if (a_mod % px != 0) {
            roots = sqrt_mod_prime_power(a_mod, px, ex);
        } else {
            roots = sqrt_mod_one(a_mod, px, ex);
        }
        if (roots.empty()) return std::vector<i64>();
        components.push_back(roots);
        component_moduli.push_back(
            to_i64(pow_big(Big(px), static_cast<u64>(ex))));
    }
    if (components.empty()) return std::vector<i64>(1, 0);
    if (components.size() == 1) return components[0];
    std::vector<i64> current(1, 0);
    Big current_modulus = 1;
    for (std::size_t idx = 0; idx < components.size(); ++idx) {
        Big modulus_i = component_moduli[idx];
        Big inv = mod_inv(current_modulus, modulus_i);
        std::vector<i64> next;
        next.reserve(current.size() * components[idx].size());
        for (std::size_t i = 0; i < current.size(); ++i) {
            for (std::size_t j = 0; j < components[idx].size(); ++j) {
                Big cur = current[i];
                Big target = components[idx][j];
                Big diff = target - cur;
                Big t = mod_floor(diff * inv, modulus_i);
                Big value = cur + current_modulus * t;
                next.push_back(to_i64(mod_floor(
                    value, current_modulus * modulus_i)));
            }
        }
        current.swap(next);
        current_modulus *= modulus_i;
    }
    return current;
}

}  // namespace

int jacobi_symbol(long long m, long long n) {
    if (n <= 0 || (n & 1LL) == 0) {
        throw BaseCoreError("ntheory: n should be an odd positive integer");
    }
    if (n == 1) return 1;
    Big bm = mod_floor(Big(m), Big(n));
    Big bn = n;
    int result = 1;
    while (bm != 0) {
        while ((bm & 1) == 0) {
            bm >>= 1;
            long long current_n8 = to_i64(mod_floor(bn, Big(8)));
            if (current_n8 == 3 || current_n8 == 5) result = -result;
        }
        Big tmp = bm;
        bm = bn;
        bn = tmp;
        if ((bm & 3) == 3 && (bn & 3) == 3) result = -result;
        bm = bm % bn;
    }
    return bn == 1 ? result : 0;
}

int legendre_symbol(long long a, long long p) {
    if (p <= 2 || (p & 1LL) == 0 || !isprime(p)) {
        throw BaseCoreError("ntheory: p should be an odd prime integer");
    }
    long long reduced = mod_floor(Big(a), Big(p)).convert_to<long long>();
    if (reduced == 0) return 0;
    Big value = mod_pow(Big(reduced), (Big(p) - 1) / 2, Big(p));
    return value == 1 ? 1 : -1;
}

long long n_order(long long a, long long n) {
    if (n <= 1) {
        throw BaseCoreError("ntheory: n should be an integer greater than 1");
    }
    long long reduced = mod_floor(Big(a), Big(n)).convert_to<long long>();
    if (reduced == 1) return 1;
    if (gcd_big(Big(reduced), Big(n)) != 1) {
        throw BaseCoreError(
            "ntheory: The two numbers should be relatively prime");
    }
    Big a_order = 1;
    std::map<i64, i64> nf = factorint_ll(n);
    for (std::map<i64, i64>::const_iterator it = nf.begin(); it != nf.end();
         ++it) {
        i64 p = it->first;
        i64 e = it->second;
        if (p <= 1) continue;
        Big pe = pow_big(Big(p), static_cast<u64>(e));
        Big pe_order =
            (Big(p) - 1) * pow_big(Big(p), static_cast<u64>(e - 1));
        std::map<i64, i64> factors = factorint_ll(p - 1);
        if (e > 1) factors[p] = e - 1;
        Big order = 1;
        for (std::map<i64, i64>::const_iterator fit = factors.begin();
             fit != factors.end(); ++fit) {
            i64 px = fit->first;
            i64 ex = fit->second;
            if (px <= 1) continue;
            Big divisor = pow_big(Big(px), static_cast<u64>(ex));
            Big exponent = pe_order / divisor;
            Big x = mod_pow(Big(reduced), exponent, pe);
            while (x != 1) {
                x = mod_pow(x, Big(px), pe);
                order *= px;
            }
        }
        a_order = ntheory_detail::lcm_big(a_order, order);
    }
    return to_i64(a_order);
}

bool is_primitive_root(long long a, long long p) {
    if (p <= 1) {
        throw BaseCoreError("ntheory: p should be an integer greater than 1");
    }
    long long reduced = mod_floor(Big(a), Big(p)).convert_to<long long>();
    if (gcd_big(Big(reduced), Big(p)) != 1) {
        throw BaseCoreError(
            "ntheory: The two numbers should be relatively prime");
    }
    if (p <= 4) return reduced == p - 1;
    i64 q0 = 0;
    i64 e = 0;
    if ((p & 1LL) != 0) {
        if (isprime(p)) {
            q0 = p;
            e = 1;
        } else {
            std::map<i64, i64> f = factorint_ll(p);
            if (f.size() != 1) return false;
            q0 = f.begin()->first;
            e = f.begin()->second;
            if (q0 <= 1 || e < 2 || !isprime(q0)) return false;
        }
    } else {
        if (p % 4 == 0) return false;
        i64 half = p / 2;
        if (isprime(half)) {
            q0 = half;
            e = 1;
        } else {
            std::map<i64, i64> f = factorint_ll(half);
            if (f.size() != 1) return false;
            q0 = f.begin()->first;
            e = f.begin()->second;
            if (q0 <= 1 || e < 2 || !isprime(q0)) return false;
        }
    }
    Big group_order =
        (Big(q0) - 1) * pow_big(Big(q0), static_cast<u64>(e - 1));
    std::set<i64> primes;
    std::map<i64, i64> qminus = factorint_ll(q0 - 1);
    for (std::map<i64, i64>::const_iterator it = qminus.begin();
         it != qminus.end(); ++it) {
        if (it->first > 1) primes.insert(it->first);
    }
    if (e > 1) primes.insert(q0);
    for (std::set<i64>::const_iterator it = primes.begin();
         it != primes.end(); ++it) {
        Big exponent = group_order / Big(*it);
        if (mod_pow(Big(reduced), exponent, Big(p)) == 1) return false;
    }
    return true;
}

bool primitive_root(long long p, long long& root) {
    if (p <= 1) {
        throw BaseCoreError("ntheory: p should be an integer greater than 1");
    }
    if (p <= 4) {
        root = p - 1;
        return true;
    }
    bool p_even = (p % 2 == 0);
    long long q = 0;
    if (!p_even) {
        q = p;
    } else if (p % 4 != 0) {
        q = p / 2;
    } else {
        return false;
    }
    long long q0 = 0;
    long long e = 0;
    if (isprime(q)) {
        q0 = q;
        e = 1;
    } else {
        std::map<i64, i64> f = factorint_ll(q);
        if (f.size() != 1) return false;
        q0 = f.begin()->first;
        e = f.begin()->second;
        if (q0 <= 1 || e < 2 || !isprime(q0)) return false;
    }
    if (p_even) {
        for (long long i = 3; i < p;) {
            if (i % q0 != 0 && is_primitive_root(i, p)) {
                root = i;
                return true;
            }
            if (i > p - 3) break;
            i += 2;
        }
        return false;
    }
    long long g = 0;
    for (long long candidate = 2; candidate < q0; ++candidate) {
        if (is_primitive_root(candidate, q0)) {
            g = candidate;
            break;
        }
    }
    if (g == 0) return false;
    if (e == 1) {
        root = g;
        return true;
    }
    Big q_squared = pow_big(Big(q0), 2);
    if (mod_pow(Big(g), Big(q0 - 1), q_squared) != 1) {
        root = g;
        return true;
    }
    for (long long i = g + 1; i < p; ++i) {
        if (i % q0 != 0 && is_primitive_root(i, p)) {
            root = i;
            return true;
        }
    }
    return false;
}

std::vector<long long> sqrt_mod_iter(long long a, long long p) {
    std::vector<i64> roots = sqrt_mod_iter_ordered_impl(a, p);
    sort_unique(roots);
    return roots;
}

bool sqrt_mod(long long a, long long p, long long& root) {
    if (p == 0) {
        throw BaseCoreError("ntheory: modulus must be nonzero");
    }
    long long modulus = abs_i64_checked(p);
    std::vector<i64> roots = sqrt_mod_iter_ordered_impl(a, modulus);
    long long half = modulus / 2;
    bool has_middle = false;
    long long middle = 0;
    for (std::size_t i = 0; i < roots.size(); ++i) {
        long long r = roots[i];
        if (r < half) {
            root = r;
            return true;
        } else if (r > half) {
            root = modulus - r;
            return true;
        } else {
            has_middle = true;
            middle = r;
        }
    }
    if (has_middle) {
        root = middle;
        return true;
    }
    return false;
}

std::vector<long long> quadratic_residues(long long p) {
    if (p < 1) {
        if (p == 0) {
            throw BaseCoreError(
                "ntheory: pow() 3rd argument cannot be 0");
        }
        return std::vector<long long>();
    }
    std::set<long long> values;
    for (long long i = 0; i <= p / 2;) {
        Big square = (Big(i) * Big(i)) % Big(p);
        values.insert(to_i64(square));
        if (i == p / 2) break;
        ++i;
    }
    return std::vector<long long>(values.begin(), values.end());
}

bool is_quad_residue(long long a, long long p) {
    if (p < 1) throw BaseCoreError("ntheory: p must be > 0");
    long long av = mod_floor(Big(a), Big(p)).convert_to<long long>();
    long long pv = p;
    if (av < 2 || pv < 3) return true;
    unsigned t = trailing_zeros_u64(static_cast<u64>(pv));
    if (t > 0) {
        Big mask = Big(1) << t;
        long long peeled = to_i64(mod_floor(Big(av), mask));
        if (peeled != 0) {
            u64 value = static_cast<u64>(peeled);
            unsigned r = trailing_zeros_u64(value);
            if ((r % 2) == 1 || ((value >> r) & 6ULL) != 0) return false;
        }
        pv >>= t;
        av = mod_floor(Big(av), Big(pv)).convert_to<long long>();
        if (av < 2 || pv < 3) return true;
    }
    int j = jacobi_symbol(av, pv);
    if (j == -1 || isprime(pv)) return j == 1;
    std::map<i64, i64> f = factorint_ll(pv);
    for (std::map<i64, i64>::const_iterator it = f.begin(); it != f.end();
         ++it) {
        i64 px = it->first;
        i64 ex = it->second;
        if (px <= 1) continue;
        if (av % px != 0) {
            if (jacobi_symbol(av, px) != 1) return false;
        } else {
            Big power = pow_big(Big(px), static_cast<u64>(ex));
            long long peeled = to_i64(mod_floor(Big(av), power));
            if (peeled == 0) continue;
            long long reduced = peeled;
            long long r = 0;
            while (reduced % px == 0) {
                reduced /= px;
                ++r;
            }
            if ((r % 2) == 1 || jacobi_symbol(reduced, px) != 1) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace symcpp