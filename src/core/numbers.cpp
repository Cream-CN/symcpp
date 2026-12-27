// SymC++ core/numbers.cpp
#include "symcpp/core/numbers.hpp"

#include <sstream>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/singleton.hpp"
#include "core/rat_internal.hpp"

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
    cpp_int result = 1;
    while (exp > 0) {
        if ((exp & 1) != 0) {
            result *= base;
        }
        exp >>= 1;
        if (exp > 0) {
            base *= base;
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
    if (n == 1) {
        root = v;
        return true;
    }
    unsigned long top_bit = boost::multiprecision::msb(v);
    cpp_int lo = 1;
    cpp_int hi = cpp_int(1) << static_cast<unsigned long>(top_bit / n + 2);
    while (lo <= hi) {
        cpp_int mid = (lo + hi) >> 1;
        cpp_int c = pow_int(mid, cpp_int(n));
        if (c == v) {
            root = mid;
            return true;
        }
        if (c < v) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return false;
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

}  // namespace

ExprPtr make_int(const cpp_int& v) {
    if (v == 0) return zero();
    if (v == 1) return one();
    if (v == -1) return negative_one();
    return make_int_raw(v);
}

ExprPtr make_rat(const cpp_int& p, const cpp_int& q) {
    if (q == 0) {
        throw BaseCoreError("Rational: denominator cannot be zero");
    }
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
}

ExprPtr make_int_str(const std::string& value) {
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

std::size_t Rational::hash() const {
    std::size_t seed = static_cast<std::size_t>(kind());
    const std::string ps = p_str();
    const std::string qs = q_str();
    for (std::size_t i = 0; i < ps.size(); ++i) {
        seed = hash_combine(seed, static_cast<unsigned char>(ps[i]));
    }
    seed = hash_combine(seed, 0x2f);
    for (std::size_t i = 0; i < qs.size(); ++i) {
        seed = hash_combine(seed, static_cast<unsigned char>(qs[i]));
    }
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

std::size_t ImaginaryUnit::hash() const {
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

std::size_t Exp1::hash() const {
    return static_cast<std::size_t>(NodeKind_Exp1) * 0x9e3779b97f4a7c15ULL;
}

bool Exp1::equals(const Basic& other) const {
    return other.kind() == NodeKind_Exp1;
}

Pi::Pi() : Atom() {}

std::size_t Pi::hash() const {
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

std::size_t ComplexInfinity::hash() const {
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