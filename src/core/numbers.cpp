// SymC++ core/numbers.cpp
#include "symcpp/core/numbers.hpp"

#include <sstream>
#include <functional>
#include <cctype>
#include <cmath>
#include <cstdint>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/singleton.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

namespace detail {

bool is_number_expr(const ExprPtr& e) { return e && e->is_Number(); }
bool is_rational_expr(const ExprPtr& e) { return e && e->is_Rational(); }
bool is_integer_expr(const ExprPtr& e) { return e && e->is_Integer(); }

const RatData& rat_data(const ExprPtr& e) {
    return static_cast<const Rational&>(*e).data();
}

void rat_parts(const ExprPtr& e, cpp_int& p, cpp_int& q) {
    const RatData& d = rat_data(e);
    p = d.p;
    q = d.q;
}

int rat_sign(const ExprPtr& e) {
    const RatData& d = rat_data(e);
    return (d.p > 0) - (d.p < 0);
}

bool rat_is_negative(const ExprPtr& e) { return rat_data(e).p < 0; }
bool rat_is_zero(const ExprPtr& e) { return rat_data(e).p == 0; }
bool rat_is_one(const ExprPtr& e) { return rat_data(e).p == 1 && rat_data(e).q == 1; }

int rat_cmp(const ExprPtr& a, const ExprPtr& b) {
    const RatData& x = rat_data(a);
    const RatData& y = rat_data(b);
    cpp_int lhs = x.p * y.q;
    cpp_int rhs = y.p * x.q;
    if (lhs == rhs) return 0;
    return lhs < rhs ? -1 : 1;
}

cpp_int abs_int(const cpp_int& v) { return v < 0 ? -v : v; }

cpp_int gcd_int(cpp_int a, cpp_int b) {
    a = abs_int(a);
    b = abs_int(b);
    while (b != 0) {
        cpp_int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

cpp_int pow_int(cpp_int base, cpp_int exp) {
    if (exp < 0) {
        throw BaseCoreError("pow_int: negative exponent");
    }
    if (exp == 0 || base == 1) return cpp_int(1);
    if (base == 0) return cpp_int(0);
    if (base == -1) return (exp & 1) != 0 ? cpp_int(-1) : cpp_int(1);
    // Bound the result bit size before any squaring so hostile exponents
    // (e.g. 2**(10**20) via rational power extraction) cannot request
    // terabytes of limbs.  Normal symbolic powers stay far below this cap.
    const cpp_int base_bits =
        static_cast<cpp_int>(boost::multiprecision::msb(abs_int(base))) + 1;
    const cpp_int estimated_bits = base_bits * exp;
    if (estimated_bits > cpp_int(20000000)) {
        throw BaseCoreError("pow_int: power result exceeds slice size limit");
    }
    cpp_int result = 1;
    while (exp > 0) {
        if ((exp & 1) != 0) {
            result = result * base;
        }
        exp >>= 1;
        if (exp > 0) {
            base = base * base;
        }
    }
    return result;
}

bool exact_nth_root(const cpp_int& v, unsigned long n, cpp_int& root) {
    if (v < 0) return false;
    if (v == 0) {
        root = 0;
        return true;
    }
    if (n == 0) return false;
    if (n == 1 || v == 1) {
        root = v;
        return true;
    }
    // Mirrors SymPy iroot (sympy/external/ntheory.py): for an integer root x>=2,
    // x**n >= 2**n; if n >= bit_length(v) then 2**n >= 2**bit_length(v) > v,
    // so no integer root can exist.  This rejects huge denominators in O(1)
    // without computing 2**n or narrowing a big integer.
    const unsigned long top_bit = boost::multiprecision::msb(v);
    const unsigned long bitlen = top_bit + 1;
    if (n >= bitlen) {
        root = 1;
        return false;
    }
    // Initial upper bound close to v**(1/n): log2(v) from the top 64 bits is
    // scaled by 1/n and a 2^-28 relative slack absorbs the double rounding,
    // keeping x above the true root so Newton decreases monotonically and
    // quadratically (about log2(bitlen) iterations).
    //
    // The old coarse bound g0 = 2**(msb(v)/n + 1) could be up to ~4x the
    // root, where Newton's step is ((n-1)*x + v/x**(n-1))/n and convergence
    // is linear at rate (n-1)/n, needing ~n*ln(x0/root) iterations.  For
    // n = 997 and a 65-bit base that exceeded the 200-iteration cap: exact
    // roots such as (2**65+1)**997 were reported as non-powers, and every
    // call wasted 200 big-integer exponentiations before giving up.
    double l2;
    if (top_bit < 64) {
        l2 = std::log2(v.convert_to<double>());
    } else {
        const cpp_int hi = v >> (top_bit - 63);
        l2 = std::log2(hi.convert_to<double>()) +
             static_cast<double>(top_bit - 63);
    }
    const double r = l2 / static_cast<double>(n);
    const double e = std::floor(r);
    double m = std::exp2(r - e) * (1.0 + 3.7252902984619140625e-9);  // 2^-28
    const unsigned long long mant =
        static_cast<unsigned long long>(m * 4503599627370496.0);  // 2^52
    cpp_int x;
    if (e >= 52.0) {
        x = cpp_int(mant + 1) << static_cast<unsigned>(e - 52.0);
    } else {
        x = cpp_int(mant >> static_cast<unsigned>(52.0 - e)) + 2;
    }
    for (int iter = 0; iter < 200; ++iter) {
        if (x <= 1) break;
        cpp_int t = pow_int(x, cpp_int(n - 1));
        cpp_int next = ((cpp_int(n) - 1) * x + v / t) / cpp_int(n);
        if (next >= x) break;
        x = next;
    }
    // Compensate to floor(v**(1/n)), mirroring iroot's correction loops.
    cpp_int t = pow_int(x, cpp_int(n));
    int guard = 0;
    while (t < v && guard < 16) {
        ++x;
        t = pow_int(x, cpp_int(n));
        ++guard;
    }
    guard = 0;
    while (t > v && guard < 16) {
        if (x == 1) break;
        --x;
        t = pow_int(x, cpp_int(n));
        ++guard;
    }
    root = x;
    return t == v;
}

namespace {

ExprPtr make_int_raw(const cpp_int& v) {
    std::shared_ptr<RatData> d = std::make_shared<RatData>();
    d->p = v;
    d->q = 1;
    return ExprPtr(new Integer(d));
}

ExprPtr make_zero_singleton() { return make_int_raw(cpp_int(0)); }
ExprPtr make_one_singleton() { return make_int_raw(cpp_int(1)); }
ExprPtr make_neg_one_singleton() { return make_int_raw(cpp_int(-1)); }

struct CppIntHash {
    std::size_t operator()(const cpp_int& value) const {
        return std::hash<cpp_int>()(value);
    }
};

struct RatKey {
    cpp_int p;
    cpp_int q;
};

struct RatKeyHash {
    std::size_t operator()(const RatKey& key) const {
        std::size_t seed = CppIntHash()(key.p);
        return hash_combine(seed, CppIntHash()(key.q));
    }
};

struct RatKeyEq {
    bool operator()(const RatKey& a, const RatKey& b) const {
        return a.p == b.p && a.q == b.q;
    }
};

typedef MemoCache<cpp_int, ExprPtr, CppIntHash> IntegerFactoryCache;
typedef MemoCache<RatKey, ExprPtr, RatKeyHash, RatKeyEq> RationalFactoryCache;

IntegerFactoryCache& integer_factory_cache() {
    static IntegerFactoryCache* cache = new IntegerFactoryCache("Integer");
    return *cache;
}

RationalFactoryCache& rational_factory_cache() {
    static RationalFactoryCache* cache = new RationalFactoryCache("Rational");
    return *cache;
}

}  // namespace

ExprPtr make_int(const cpp_int& v) {
    if (v == 0) return zero();
    if (v == 1) return one();
    if (v == -1) return negative_one();
    return cached_expr(integer_factory_cache(), v,
                       [&v]() { return make_int_raw(v); });
}

ExprPtr make_rat(const cpp_int& p, const cpp_int& q) {
    if (q == 0) {
        throw BaseCoreError("Rational: denominator cannot be zero");
    }
    RatKey key{p, q};
    return cached_expr(rational_factory_cache(), key,
                       [&p, &q]() -> ExprPtr {
        cpp_int pp = p;
        cpp_int qq = q;
        if (qq < 0) {
            pp = -pp;
            qq = -qq;
        }
        if (pp == 0) {
            return zero();
        }
        cpp_int g = gcd_int(pp, qq);
        if (g != 1) {
            pp /= g;
            qq /= g;
        }
        if (qq == 1) {
            return make_int(pp);
        }
        std::shared_ptr<RatData> d = std::make_shared<RatData>();
        d->p = pp;
        d->q = qq;
        return ExprPtr(new Rational(d));
    });
}

ExprPtr make_int_str(const std::string& value) {
    // Mirror Python 3.11+ default int_max_str_digits (4300) on plain decimal
    // strings (upstream Integer(str) / sympify(str) fail above 4300 digits).
    std::size_t pos = 0;
    while (pos < value.size() && std::isspace(static_cast<unsigned char>(value[pos]))) ++pos;
    if (pos < value.size() && (value[pos] == '+' || value[pos] == '-')) ++pos;
    bool all_dec = (pos < value.size());
    std::size_t dec_digits = 0;
    for (std::size_t i = pos; i < value.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(value[i]);
        if (c >= '0' && c <= '9') {
            ++dec_digits;
        } else if (c == '_') {
            continue;
        } else {
            all_dec = false;
            break;
        }
    }
    if (all_dec && dec_digits > 4300u) {
        throw BaseCoreError("Integer: decimal string exceeds 4300-digit conversion limit");
    }
    try {
        cpp_int v(value);
        return make_int(v);
    } catch (const std::exception&) {
        throw BaseCoreError("Integer: invalid integer literal '" + value + "'");
    }
}

}  // namespace detail

// ---- Number / Rational / Integer -------------------------------------------

Rational::Rational(std::shared_ptr<const detail::RatData> data)
    : Number(), data_(std::move(data)) {}

Integer::Integer(std::shared_ptr<const detail::RatData> data)
    : Rational(std::move(data)) {}

ExprPtr Rational::make(long long p, long long q) {
    return detail::make_rat(detail::cpp_int(p), detail::cpp_int(q));
}

ExprPtr Rational::make_str(const std::string& p, const std::string& q) {
    detail::cpp_int pp(p);
    detail::cpp_int qq(q);
    return detail::make_rat(pp, qq);
}

bool Rational::is_negative() const { return data_->p < 0; }
bool Rational::is_zero() const { return data_->p == 0; }
bool Rational::is_one() const { return data_->p == 1 && data_->q == 1; }

std::string Rational::p_str() const { return data_->p.convert_to<std::string>(); }
std::string Rational::q_str() const { return data_->q.convert_to<std::string>(); }

std::size_t Rational::compute_hash() const {
    // Hash canonical binary limbs directly; equals() compares cpp_int values.
    // Decimal string conversion on every hash lookup was O(dps^2) plus heap
    // allocation per hash probe.  Skip leading zero limbs so any internal
    // representation of the same integer hashes identically.
    std::size_t seed = static_cast<std::size_t>(kind());
    seed = hash_combine(seed, std::hash<detail::cpp_int>()(data_->p));
    seed = hash_combine(seed, static_cast<std::size_t>(0x5a5a));
    seed = hash_combine(seed, std::hash<detail::cpp_int>()(data_->q));
    return seed;
}

bool Rational::equals(const Basic& other) const {
    if (kind() != other.kind()) {
        return false;
    }
    const Rational& rhs = static_cast<const Rational&>(other);
    return data_->p == rhs.data_->p && data_->q == rhs.data_->q;
}

ExprPtr Integer::make(long long value) {
    return detail::make_int(detail::cpp_int(value));
}

ExprPtr Integer::make_str(const std::string& value) {
    return detail::make_int_str(value);
}

// ---- ImaginaryUnit (I) -----------------------------------------------------

ImaginaryUnit::ImaginaryUnit() : Atom() {}

std::size_t ImaginaryUnit::compute_hash() const {
    return static_cast<std::size_t>(NodeKind_ImaginaryUnit) * 0x9e3779b97f4a7c15ULL;
}

bool ImaginaryUnit::equals(const Basic& other) const {
    return other.kind() == NodeKind_ImaginaryUnit;
}

ExprPtr zero() {
    static ExprPtr value = detail::make_zero_singleton();
    return value;
}

ExprPtr one() {
    static ExprPtr value = detail::make_one_singleton();
    return value;
}

ExprPtr negative_one() {
    static ExprPtr value = detail::make_neg_one_singleton();
    return value;
}

ExprPtr imaginary_unit() {
    static ExprPtr value = ExprPtr(new ImaginaryUnit());
    return value;
}

// ---- Exp1 (E) / Pi (pi) ----------------------------------------------------

Exp1::Exp1() : Atom() {}

std::size_t Exp1::compute_hash() const {
    return static_cast<std::size_t>(NodeKind_Exp1) * 0x9e3779b97f4a7c15ULL;
}

bool Exp1::equals(const Basic& other) const {
    return other.kind() == NodeKind_Exp1;
}

Pi::Pi() : Atom() {}

std::size_t Pi::compute_hash() const {
    return static_cast<std::size_t>(NodeKind_Pi) * 0x9e3779b97f4a7c15ULL;
}

bool Pi::equals(const Basic& other) const {
    return other.kind() == NodeKind_Pi;
}

ExprPtr exp1() {
    static ExprPtr value = ExprPtr(new Exp1());
    return value;
}

ExprPtr pi() {
    static ExprPtr value = ExprPtr(new Pi());
    return value;
}

// ---- ComplexInfinity (zoo) -------------------------------------------------

ComplexInfinity::ComplexInfinity() : Atom() {}

std::size_t ComplexInfinity::compute_hash() const {
    return static_cast<std::size_t>(NodeKind_ComplexInfinity) * 0x9e3779b97f4a7c15ULL;
}

bool ComplexInfinity::equals(const Basic& other) const {
    return other.kind() == NodeKind_ComplexInfinity;
}

ExprPtr zoo() {
    static ExprPtr value = ExprPtr(new ComplexInfinity());
    return value;
}

namespace {

struct NumbersSingletonRegistrar {
    NumbersSingletonRegistrar() {
        SingletonRegistry& reg = S();
        reg.register_factory("Zero", &zero);
        reg.register_factory("One", &one);
        reg.register_factory("NegativeOne", &negative_one);
        reg.register_factory("Half", &half);
        reg.register_factory("ImaginaryUnit", &imaginary_unit);
        reg.register_factory("Exp1", &exp1);
        reg.register_factory("Pi", &pi);
        reg.register_factory("ComplexInfinity", &zoo);
    }
    static ExprPtr half() { return Rational::make(1, 2); }
};

NumbersSingletonRegistrar g_numbers_singleton_registrar;

}  // namespace

}  // namespace symcpp