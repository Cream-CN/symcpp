// SymC++ functions/combinatorial/factorials.hpp
// Port of sympy/functions/combinatorial/factorials.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Slice: factorial, subfactorial, factorial2, RisingFactorial,
// FallingFactorial and binomial.  Gamma rewrites and Mod evaluation are not
// part of this slice.
#ifndef SYMCPP_FUNCTIONS_COMBINATORIAL_FACTORIALS_HPP
#define SYMCPP_FUNCTIONS_COMBINATORIAL_FACTORIALS_HPP

#include <string>
#include <tuple>

#include "symcpp/core/expr.hpp"

namespace symcpp {

// Factorial n! (sympy.functions.combinatorial.factorials.factorial).
class factorial : public Expr {
public:
    static ExprPtr make(const ExprPtr& n);

    const ExprPtr& arg() const { return args()[0]; }

    NodeKind kind() const override { return NodeKind_Factorial; }
    const char* type_name() const override { return "factorial"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10000, std::string("factorial"));
    }

private:
    explicit factorial(const ExprPtr& n);
};

// Derangement !n (sympy.functions.combinatorial.factorials.subfactorial).
class subfactorial : public Expr {
public:
    static ExprPtr make(const ExprPtr& arg);

    const ExprPtr& arg() const { return args()[0]; }

    NodeKind kind() const override { return NodeKind_Subfactorial; }
    const char* type_name() const override { return "subfactorial"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10000, std::string("subfactorial"));
    }

private:
    explicit subfactorial(const ExprPtr& arg);
};

// Double factorial n!! (sympy.functions.combinatorial.factorials.factorial2).
class factorial2 : public Expr {
public:
    static ExprPtr make(const ExprPtr& arg);

    const ExprPtr& arg() const { return args()[0]; }

    NodeKind kind() const override { return NodeKind_Factorial2; }
    const char* type_name() const override { return "factorial2"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10000, std::string("factorial2"));
    }

private:
    explicit factorial2(const ExprPtr& arg);
};

// Rising factorial x*(x+1)*...*(x+k-1)
// (sympy.functions.combinatorial.factorials.RisingFactorial, alias rf).
class RisingFactorial : public Expr {
public:
    static ExprPtr make(const ExprPtr& x, const ExprPtr& k);

    const ExprPtr& x() const { return args()[0]; }
    const ExprPtr& k() const { return args()[1]; }

    NodeKind kind() const override { return NodeKind_RisingFactorial; }
    const char* type_name() const override { return "RisingFactorial"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10000, std::string("RisingFactorial"));
    }

private:
    RisingFactorial(const ExprPtr& x, const ExprPtr& k);
};

// Falling factorial x*(x-1)*...*(x-k+1)
// (sympy.functions.combinatorial.factorials.FallingFactorial, alias ff).
class FallingFactorial : public Expr {
public:
    static ExprPtr make(const ExprPtr& x, const ExprPtr& k);

    const ExprPtr& x() const { return args()[0]; }
    const ExprPtr& k() const { return args()[1]; }

    NodeKind kind() const override { return NodeKind_FallingFactorial; }
    const char* type_name() const override { return "FallingFactorial"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10000, std::string("FallingFactorial"));
    }

private:
    FallingFactorial(const ExprPtr& x, const ExprPtr& k);
};

// Binomial coefficient (sympy.functions.combinatorial.factorials.binomial).
class binomial : public Expr {
public:
    static ExprPtr make(const ExprPtr& n, const ExprPtr& k);

    const ExprPtr& n() const { return args()[0]; }
    const ExprPtr& k() const { return args()[1]; }

    NodeKind kind() const override { return NodeKind_Binomial; }
    const char* type_name() const override { return "binomial"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(4, 10000, std::string("binomial"));
    }

private:
    binomial(const ExprPtr& n, const ExprPtr& k);
};

// Upstream aliases: rf = RisingFactorial, ff = FallingFactorial.
using rf = RisingFactorial;
using ff = FallingFactorial;

}  // namespace symcpp

#endif  // SYMCPP_FUNCTIONS_COMBINATORIAL_FACTORIALS_HPP