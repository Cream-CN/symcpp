// SymC++ core/numbers.hpp
// Port of sympy/core/numbers.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: exact Integer / Rational and binary Float (no infinities/NaN yet).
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
struct FloatData;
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

    std::size_t compute_hash() const override;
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

// Arbitrary-precision binary floating point number (sympy.core.numbers.Float).
// Stores an mpf tuple (sign, mantissa, exponent, bit count) plus the binary
// precision `_prec`, both hidden behind detail::FloatData.
//
// The factories mirror the Python constructor
//   Float(num, dps=None, precision=None)
// where `dps` counts decimal digits and `precision` counts binary bits:
//   make(...)       -> dps omitted (sympy's default branch, dps=15 unless a
//                      decimal-digit string / integer literal needs more)
//   make(..., dps)  -> dps given
//   make_*_prec(..) -> precision= keyword given
// String inputs follow sympy's _literal_float syntax ("1.5", "1e30", "0.5",
// "1_000.25", ...).  Non-finite inputs ("inf", "nan", float inf/nan) are
// rejected with BaseCoreError: the Infinity/NaN singletons are not part of
// this slice yet.
class Float : public Number {
public:
    // Float(str) / Float(str, dps)
    static ExprPtr make(const std::string& num);
    static ExprPtr make(const std::string& num, long long dps);
    static ExprPtr make_prec(const std::string& num, long long precision);

    // Float(int) / Float(int, dps)
    static ExprPtr make(long long num);
    static ExprPtr make(long long num, long long dps);
    static ExprPtr make_prec(long long num, long long precision);

    // Float(float) / Float(float, dps)
    static ExprPtr make_double(double num);
    static ExprPtr make_double(double num, long long dps);
    static ExprPtr make_double_prec(double num, long long precision);

    // Float(Number) / Float(Number, dps); Integer and Rational inputs land
    // here.  Float input without dps/precision returns the same object.
    static ExprPtr make_from(const ExprPtr& num);
    static ExprPtr make_from(const ExprPtr& num, long long dps);
    static ExprPtr make_from_prec(const ExprPtr& num, long long precision);

    NodeKind kind() const override { return NodeKind_Float; }
    const char* type_name() const override { return "Float"; }

    // Binary precision (sympy Float._prec, in bits).
    long long prec() const;

    // Internal storage accessor (defined in src/core/numval_internal.hpp).
    const detail::FloatData& data() const { return *data_; }

    std::size_t compute_hash() const override;
    bool equals(const Basic& other) const override;

    // Internal: used by src/core/float.cpp factories.
    explicit Float(std::shared_ptr<const detail::FloatData> data);

protected:
    std::shared_ptr<const detail::FloatData> data_;
};

// ImaginaryUnit (sympy.core.numbers.ImaginaryUnit), the singleton I.
class ImaginaryUnit : public Atom {
public:
    NodeKind kind() const override { return NodeKind_ImaginaryUnit; }
    const char* type_name() const override { return "ImaginaryUnit"; }

    std::size_t compute_hash() const override;
    bool equals(const Basic& other) const override;

private:
    ImaginaryUnit();
    friend ExprPtr imaginary_unit();
};

// Exp1 (sympy.core.numbers.Exp1), the singleton E.
class Exp1 : public Atom {
public:
    NodeKind kind() const override { return NodeKind_Exp1; }
    const char* type_name() const override { return "Exp1"; }

    std::size_t compute_hash() const override;
    bool equals(const Basic& other) const override;

private:
    Exp1();
    friend ExprPtr exp1();
};

// Pi (sympy.core.numbers.Pi), the singleton pi.
class Pi : public Atom {
public:
    NodeKind kind() const override { return NodeKind_Pi; }
    const char* type_name() const override { return "Pi"; }

    std::size_t compute_hash() const override;
    bool equals(const Basic& other) const override;

private:
    Pi();
    friend ExprPtr pi();
};

// ComplexInfinity (sympy.core.numbers.ComplexInfinity), the singleton zoo.
// Upstream inherits AtomicExpr (not Number), while is_number is True.
class ComplexInfinity : public Atom {
public:
    NodeKind kind() const override { return NodeKind_ComplexInfinity; }
    const char* type_name() const override { return "ComplexInfinity"; }

    std::size_t compute_hash() const override;
    bool equals(const Basic& other) const override;

private:
    ComplexInfinity();
    friend ExprPtr zoo();
};

// Cached constants (Integer(0), Integer(1), Integer(-1), I, E, pi, zoo).
ExprPtr zero();
ExprPtr one();
ExprPtr negative_one();
ExprPtr imaginary_unit();
ExprPtr exp1();
ExprPtr pi();
ExprPtr zoo();

}  // namespace symcpp

#endif  // SYMCPP_CORE_NUMBERS_HPP