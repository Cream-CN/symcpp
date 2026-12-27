// SymC++ core/numbers.hpp
// Port of sympy/core/numbers.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// First slice: exact Integer / Rational only (no Float, no infinities).
// Boost.Multiprecision stays behind this header; it is never exposed publicly.
#ifndef SYMCPP_CORE_NUMBERS_HPP
#define SYMCPP_CORE_NUMBERS_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <tuple>

#include "symcpp/core/basic.hpp"

namespace symcpp {

namespace detail {
struct RatData;
}

// Base class of exact numbers (sympy.core.numbers.Number).
class Number : public Atom {
public:
    bool is_Number() const override { return true; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(1, 0, std::string("Number"));
    }

protected:
    using Atom::Atom;
};

// Exact rational p/q in lowest terms with q > 0.
// sympy.core.numbers.Rational.
class Rational : public Number {
public:
    static ExprPtr make(long long p, long long q = 1);
    static ExprPtr make_str(const std::string& p, const std::string& q = "1");

    NodeKind kind() const override { return NodeKind_Rational; }
    const char* type_name() const override { return "Rational"; }
    bool is_Rational() const override { return true; }

    bool is_integer() const { return kind() == NodeKind_Integer; }
    bool is_negative() const;
    bool is_zero() const;
    bool is_one() const;

    // Decimal strings of numerator and (positive) denominator.
    std::string p_str() const;
    std::string q_str() const;

    // Internal storage accessor (defined in src/core/rat_internal.hpp).
    const detail::RatData& data() const { return *data_; }

    std::size_t hash() const override;
    bool equals(const Basic& other) const override;

    // Internal: used by src/core/numbers.cpp factories.
    explicit Rational(std::shared_ptr<const detail::RatData> data);

protected:
    std::shared_ptr<const detail::RatData> data_;
};

// Integer (sympy.core.numbers.Integer), a Rational with denominator 1.
class Integer : public Rational {
public:
    static ExprPtr make(long long value);
    static ExprPtr make_str(const std::string& value);

    NodeKind kind() const override { return NodeKind_Integer; }
    const char* type_name() const override { return "Integer"; }

    // Internal: used by src/core/numbers.cpp factories.
    explicit Integer(std::shared_ptr<const detail::RatData> data);
};

// ImaginaryUnit (sympy.core.numbers.ImaginaryUnit), the singleton I.
class ImaginaryUnit : public Atom {
public:
    NodeKind kind() const override { return NodeKind_ImaginaryUnit; }
    const char* type_name() const override { return "ImaginaryUnit"; }

    std::size_t hash() const override;
    bool equals(const Basic& other) const override;

private:
    ImaginaryUnit();
    friend ExprPtr imaginary_unit();
};

// Cached constants (Integer(0), Integer(1), Integer(-1), I).
ExprPtr zero();
ExprPtr one();
ExprPtr negative_one();
ExprPtr imaginary_unit();

}  // namespace symcpp

#endif  // SYMCPP_CORE_NUMBERS_HPP