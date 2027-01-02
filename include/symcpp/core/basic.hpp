// SymC++ core/basic.hpp
// Port of sympy/core/basic.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_BASIC_HPP
#define SYMCPP_CORE_BASIC_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace symcpp {

enum NodeKind {
    NodeKind_Symbol = 1,
    NodeKind_Integer = 2,
    NodeKind_Rational = 3,
    NodeKind_Add = 4,
    NodeKind_Mul = 5,
    NodeKind_Pow = 6,
    NodeKind_ImaginaryUnit = 7,
    NodeKind_Float = 8,
    NodeKind_BooleanTrue = 9,
    NodeKind_BooleanFalse = 10,
    NodeKind_And = 11,
    NodeKind_Or = 12,
    NodeKind_Not = 13,
    NodeKind_Xor = 14,
    NodeKind_Implies = 15,
    NodeKind_Equivalent = 16,
    NodeKind_ITE = 17,
    NodeKind_Exp1 = 18,
    NodeKind_Pi = 19,
    NodeKind_Exp = 20,
    NodeKind_Log = 21,
    NodeKind_ComplexInfinity = 22,
    NodeKind_Factorial = 23,
    NodeKind_Subfactorial = 24,
    NodeKind_Factorial2 = 25,
    NodeKind_RisingFactorial = 26,
    NodeKind_FallingFactorial = 27,
    NodeKind_Binomial = 28,
    NodeKind_FiniteSet = 29,
    NodeKind_Interval = 30,
    NodeKind_Union = 31,
    NodeKind_Intersection = 32,
    NodeKind_Complement = 33,
    NodeKind_EmptySet = 34,
    NodeKind_UniversalSet = 35
};

class Basic;
typedef std::shared_ptr<const Basic> ExprPtr;

std::size_t hash_combine(std::size_t seed, std::size_t value);

// Base class for all expressions (sympy.core.basic.Basic).
class Basic {
public:
    virtual ~Basic();

    virtual NodeKind kind() const = 0;
    virtual const char* type_name() const = 0;

    // (major, minor, name), matching sympy's Basic.class_key().
    virtual std::tuple<int, int, std::string> class_key() const = 0;

    virtual bool is_Atom() const { return false; }
    virtual bool is_Number() const { return false; }
    virtual bool is_Rational() const { return false; }
    virtual bool is_Boolean() const { return false; }

    bool is_Symbol() const { return kind() == NodeKind_Symbol; }
    bool is_Integer() const { return kind() == NodeKind_Integer; }
    bool is_Add() const { return kind() == NodeKind_Add; }
    bool is_Mul() const { return kind() == NodeKind_Mul; }
    bool is_Pow() const { return kind() == NodeKind_Pow; }
    bool is_ImaginaryUnit() const { return kind() == NodeKind_ImaginaryUnit; }
    bool is_Float() const { return kind() == NodeKind_Float; }
    bool is_BooleanTrue() const { return kind() == NodeKind_BooleanTrue; }
    bool is_BooleanFalse() const { return kind() == NodeKind_BooleanFalse; }
    bool is_And() const { return kind() == NodeKind_And; }
    bool is_Or() const { return kind() == NodeKind_Or; }
    bool is_Not() const { return kind() == NodeKind_Not; }
    bool is_Xor() const { return kind() == NodeKind_Xor; }
    bool is_Implies() const { return kind() == NodeKind_Implies; }
    bool is_Equivalent() const { return kind() == NodeKind_Equivalent; }
    bool is_ITE() const { return kind() == NodeKind_ITE; }
    bool is_Exp1() const { return kind() == NodeKind_Exp1; }
    bool is_Pi() const { return kind() == NodeKind_Pi; }
    bool is_Exp() const { return kind() == NodeKind_Exp; }
    bool is_Log() const { return kind() == NodeKind_Log; }
    bool is_ComplexInfinity() const { return kind() == NodeKind_ComplexInfinity; }
    bool is_Factorial() const { return kind() == NodeKind_Factorial; }
    bool is_Subfactorial() const { return kind() == NodeKind_Subfactorial; }
    bool is_Factorial2() const { return kind() == NodeKind_Factorial2; }
    bool is_RisingFactorial() const { return kind() == NodeKind_RisingFactorial; }
    bool is_FallingFactorial() const { return kind() == NodeKind_FallingFactorial; }
    bool is_Binomial() const { return kind() == NodeKind_Binomial; }
    bool is_Set() const {
        return kind() >= NodeKind_FiniteSet && kind() <= NodeKind_UniversalSet;
    }
    bool is_FiniteSet() const { return kind() == NodeKind_FiniteSet; }
    bool is_Interval() const { return kind() == NodeKind_Interval; }
    bool is_Union() const { return kind() == NodeKind_Union; }
    bool is_Intersection() const { return kind() == NodeKind_Intersection; }
    bool is_Complement() const { return kind() == NodeKind_Complement; }
    bool is_EmptySet() const { return kind() == NodeKind_EmptySet; }
    bool is_UniversalSet() const { return kind() == NodeKind_UniversalSet; }

    // Same as sympy Basic.args (stored, canonical order).
    const std::vector<ExprPtr>& args() const { return args_; }

    // Cached structural hash.  Basic nodes are immutable, so the first
    // computation is memoized on the node (see compute_hash() overrides).
    std::size_t hash() const;
    virtual bool equals(const Basic& other) const;

    // Canonical comparison, matching sympy Basic.compare().
    int compare(const Basic& other) const;

    // Per-node memo of assumption answers, the C++ stand-in for the
    // `_assumptions` cache sympy keeps on every instance.  Expressions are
    // immutable, so an answer stays valid for the lifetime of the node.
    // Entries are -1 (not computed), 0 (False), 1 (True) or 2 (None).
    // Library-internal: only core/assumptions.cpp reads or writes it.
    static const int kAssumptionSlots = 32;
    signed char* assumption_cache() const { return assumption_cache_; }

protected:
    explicit Basic(std::vector<ExprPtr> args);

    virtual std::size_t compute_hash() const;

private:
    std::vector<ExprPtr> args_;
    mutable signed char assumption_cache_[kAssumptionSlots];
    mutable bool hash_cached_;
    mutable std::size_t hash_cache_;
};

// Base class for atoms (sympy.core.basic.Atom).
class Atom : public Basic {
public:
    bool is_Atom() const override { return true; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(2, 0, std::string(type_name()));
    }

protected:
    explicit Atom(std::vector<ExprPtr> args = std::vector<ExprPtr>()) : Basic(std::move(args)) {}
};

bool eq(const ExprPtr& a, const ExprPtr& b);
bool eq(const Basic& a, const Basic& b);
int compare(const Basic& a, const Basic& b);
inline int compare(const ExprPtr& a, const ExprPtr& b) { return a->compare(*b); }

}  // namespace symcpp

#endif  // SYMCPP_CORE_BASIC_HPP