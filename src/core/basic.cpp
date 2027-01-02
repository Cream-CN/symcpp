// SymC++ core/basic.cpp
#include "symcpp/core/basic.hpp"

#include "symcpp/core/numbers.hpp"
#include "symcpp/core/symbol.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {

std::size_t hash_combine(std::size_t seed, std::size_t value) {
    seed ^= value + static_cast<std::size_t>(0x9e3779b97f4a7c15ULL) + (seed << 6) + (seed >> 2);
    return seed;
}

Basic::Basic(std::vector<ExprPtr> args)
    : args_(std::move(args)), hash_cached_(false), hash_cache_(0) {
    for (int i = 0; i < kAssumptionSlots; ++i) {
        assumption_cache_[i] = -1;
    }
}
Basic::~Basic() {}

std::size_t Basic::hash() const {
    if (!hash_cached_) {
        hash_cache_ = compute_hash();
        hash_cached_ = true;
    }
    return hash_cache_;
}

std::size_t Basic::compute_hash() const {
    std::size_t seed = static_cast<std::size_t>(kind());
    for (std::size_t i = 0; i < args_.size(); ++i) {
        seed = hash_combine(seed, args_[i]->hash());
    }
    return seed;
}

bool Basic::equals(const Basic& other) const {
    if (kind() != other.kind() || args_.size() != other.args_.size()) {
        return false;
    }
    for (std::size_t i = 0; i < args_.size(); ++i) {
        if (!eq(args_[i], other.args_[i])) {
            return false;
        }
    }
    return true;
}

namespace {

int class_rank(const Basic& b) {
    // Order of class names from sympy/core/basic.py ordering_of_classes,
    // restricted to the classes implemented in this slice.  SymPy compares
    // type(b).__name__, so Integer singletons sort as Zero / One / NegativeOne
    // and Rational(1, 2) sorts as Half rather than by numeric value.
    switch (b.kind()) {
        case NodeKind_Integer: {
            const detail::RatData& d = static_cast<const Rational&>(b).data();
            if (d.p == 0) return 0;   // Zero
            if (d.p == 1) return 1;   // One
            if (d.p == -1) return 5;  // NegativeOne
            return 8;                 // Integer
        }
        case NodeKind_Rational: {
            const detail::RatData& d = static_cast<const Rational&>(b).data();
            if (d.p == 1 && d.q == 2) return 2;  // Half
            return 9;                            // Rational
        }
        case NodeKind_Float: return 10;          // Float
        case NodeKind_Exp1: return 11;           // Exp1
        case NodeKind_Pi: return 12;             // Pi
        case NodeKind_ImaginaryUnit: return 13;  // ImaginaryUnit
        case NodeKind_Symbol: return 14;         // Symbol
        case NodeKind_Pow: return 30;            // Pow
        case NodeKind_Mul: return 31;            // Mul
        case NodeKind_Add: return 32;            // Add
        // Note: SymPy's ordering_of_classes contains 'Exp'/'Log' (capitalized),
        // while the actual classes are lowercase `exp`/`log`; they are absent
        // from the table and therefore belong to the unknown-class bucket,
        // where Basic.compare orders them by class name.  This puts
        // factorial/binomial before exp < log.
        case NodeKind_RisingFactorial: return 35;  // RisingFactorial
        case NodeKind_FallingFactorial: return 36; // FallingFactorial
        case NodeKind_Factorial: return 37;        // factorial
        case NodeKind_Binomial: return 38;         // binomial
        // Classes absent from ordering_of_classes: ComplexInfinity, exp,
        // log, factorial2, subfactorial and the Boolean classes.  Rank 39 is
        // the "unknown class" bucket, ties are broken by type name.
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_ComplexInfinity:
        case NodeKind_Factorial2:
        case NodeKind_Subfactorial:
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            return 39;
    }
    return 39;
}

int cmp_int(int a, int b) { return (a > b) - (a < b); }
int cmp_ll(long long a, long long b) { return (a > b) - (a < b); }

int cmp_cpp_int(const detail::cpp_int& a, const detail::cpp_int& b) {
    if (a == b) return 0;
    return a < b ? -1 : 1;
}

}  // namespace

int Basic::compare(const Basic& other) const {
    if (this == &other) {
        return 0;
    }
    int r1 = class_rank(*this);
    int r2 = class_rank(other);
    if (r1 != r2) {
        return r1 < r2 ? -1 : 1;
    }
    // Classes absent from SymPy's ordering_of_classes share rank 39, so when
    // both sides are unknown-rank classes compare type names lexicographically
    // (sympy.core.basic._cmp_name).
    if (kind() != other.kind() && r1 == 39 && r2 == 39) {
        const std::string n1 = type_name();
        const std::string n2 = other.type_name();
        if (n1 != n2) return n1 < n2 ? -1 : 1;
    }
    switch (kind()) {
        case NodeKind_Integer: {
            const detail::RatData& a = static_cast<const Rational&>(*this).data();
            const detail::RatData& b = static_cast<const Rational&>(other).data();
            return cmp_cpp_int(a.p, b.p);
        }
        case NodeKind_Rational: {
            // sympy Rational._hashable_content() == (p, q).
            const detail::RatData& a = static_cast<const Rational&>(*this).data();
            const detail::RatData& b = static_cast<const Rational&>(other).data();
            int c = cmp_cpp_int(a.p, b.p);
            if (c != 0) return c;
            return cmp_cpp_int(a.q, b.q);
        }
        case NodeKind_Float: {
            // sympy Float._hashable_content() == (_mpf_, _prec) compared as
            // tuples (sign, man, exp, bc, prec).
            const detail::FloatData& a = detail::float_data(static_cast<const Basic&>(*this));
            const detail::FloatData& b = detail::float_data(other);
            int c = cmp_int(a.mpf.sign, b.mpf.sign);
            if (c != 0) return c;
            c = cmp_cpp_int(a.mpf.man, b.mpf.man);
            if (c != 0) return c;
            c = cmp_ll(a.mpf.exp, b.mpf.exp);
            if (c != 0) return c;
            c = cmp_ll(a.mpf.bc, b.mpf.bc);
            if (c != 0) return c;
            return cmp_ll(a.prec, b.prec);
        }
        case NodeKind_Symbol: {
            const std::string& a = static_cast<const Symbol&>(*this).name();
            const std::string& b = static_cast<const Symbol&>(other).name();
            if (a == b) return 0;
            return a < b ? -1 : 1;
        }
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_ComplexInfinity:
            return 0;
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2: {
            return symcpp::compare(*args_[0], *other.args_[0]);
        }
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial: {
            int c = symcpp::compare(*args_[0], *other.args_[0]);
            if (c != 0) return c;
            return symcpp::compare(*args_[1], *other.args_[1]);
        }
        case NodeKind_Pow: {
            int c = symcpp::compare(*args_[0], *other.args_[0]);
            if (c != 0) return c;
            return symcpp::compare(*args_[1], *other.args_[1]);
        }
        case NodeKind_Mul:
        case NodeKind_Add:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Xor:
        case NodeKind_Equivalent:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet: {
            int c = cmp_int(static_cast<int>(args_.size()), static_cast<int>(other.args_.size()));
            if (c != 0) return c;
            for (std::size_t i = 0; i < args_.size(); ++i) {
                c = symcpp::compare(*args_[i], *other.args_[i]);
                if (c != 0) return c;
            }
            return 0;
        }
        case NodeKind_Not:
        case NodeKind_Implies:
        case NodeKind_ITE: {
            int c = cmp_int(static_cast<int>(args_.size()), static_cast<int>(other.args_.size()));
            if (c != 0) return c;
            for (std::size_t i = 0; i < args_.size(); ++i) {
                c = symcpp::compare(*args_[i], *other.args_[i]);
                if (c != 0) return c;
            }
            return 0;
        }
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
            return 0;
    }
    return 0;
}

bool eq(const Basic& a, const Basic& b) {
    if (&a == &b) return true;
    return a.equals(b);
}

bool eq(const ExprPtr& a, const ExprPtr& b) {
    if (a.get() == b.get()) return true;
    if (!a || !b) return false;
    return a->equals(*b);
}

int compare(const Basic& a, const Basic& b) {
    return a.compare(b);
}

}  // namespace symcpp