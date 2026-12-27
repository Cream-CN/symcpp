// SymC++ polys/polyerrors.hpp
// Port of sympy/polys/polyerrors.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Exceptions are string-carrying std::runtime_error subclasses; no Boost type
// is exposed in this public header.
#ifndef SYMCPP_POLYS_POLYERRORS_HPP
#define SYMCPP_POLYS_POLYERRORS_HPP

#include <stdexcept>
#include <string>

namespace symcpp {
namespace polys {

// Base class for polynomial related exceptions
// (sympy.polys.polyerrors.BasePolynomialError).
class BasePolynomialError : public std::runtime_error {
public:
    explicit BasePolynomialError(const std::string& message)
        : std::runtime_error(message) {}
};

// ExactQuotientFailed(f, g, dom): "g does not divide f [in dom]".
// The argument order follows SymPy: f is the dividend and g the divisor.
class ExactQuotientFailed : public BasePolynomialError {
public:
    ExactQuotientFailed(const std::string& f, const std::string& g)
        : BasePolynomialError(g + " does not divide " + f),
          f_(f),
          g_(g),
          dom_(),
          has_dom_(false) {}

    ExactQuotientFailed(const std::string& f, const std::string& g,
                        const std::string& dom)
        : BasePolynomialError(g + " does not divide " + f + " in " + dom),
          f_(f),
          g_(g),
          dom_(dom),
          has_dom_(true) {}

    const std::string& f() const { return f_; }
    const std::string& g() const { return g_; }
    bool has_domain() const { return has_dom_; }
    const std::string& domain() const { return dom_; }

private:
    std::string f_;
    std::string g_;
    std::string dom_;
    bool has_dom_;
};

#define SYMCPP_POLYS_SIMPLE_ERROR(NAME)                                  \
    class NAME : public BasePolynomialError {                            \
    public:                                                              \
        explicit NAME(const std::string& message = std::string())        \
            : BasePolynomialError(message) {}                            \
    }

// Simple exceptions mirroring sympy.polys.polyerrors.  The message is passed
// through verbatim so callers can match upstream wording.
SYMCPP_POLYS_SIMPLE_ERROR(PolynomialDivisionFailed);
SYMCPP_POLYS_SIMPLE_ERROR(OperationNotSupported);
SYMCPP_POLYS_SIMPLE_ERROR(HeuristicGCDFailed);
SYMCPP_POLYS_SIMPLE_ERROR(ModularGCDFailed);
SYMCPP_POLYS_SIMPLE_ERROR(HomomorphismFailed);
SYMCPP_POLYS_SIMPLE_ERROR(IsomorphismFailed);
SYMCPP_POLYS_SIMPLE_ERROR(ExtraneousFactors);
SYMCPP_POLYS_SIMPLE_ERROR(EvaluationFailed);
SYMCPP_POLYS_SIMPLE_ERROR(RefinementFailed);
SYMCPP_POLYS_SIMPLE_ERROR(CoercionFailed);
SYMCPP_POLYS_SIMPLE_ERROR(NotInvertible);
SYMCPP_POLYS_SIMPLE_ERROR(NotReversible);
SYMCPP_POLYS_SIMPLE_ERROR(NotAlgebraic);
SYMCPP_POLYS_SIMPLE_ERROR(DomainError);
SYMCPP_POLYS_SIMPLE_ERROR(PolynomialError);
SYMCPP_POLYS_SIMPLE_ERROR(UnificationFailed);
SYMCPP_POLYS_SIMPLE_ERROR(UnsolvableFactorError);
SYMCPP_POLYS_SIMPLE_ERROR(GeneratorsError);
SYMCPP_POLYS_SIMPLE_ERROR(ComputationFailed);
SYMCPP_POLYS_SIMPLE_ERROR(OptionError);

class GeneratorsNeeded : public GeneratorsError {
public:
    explicit GeneratorsNeeded(const std::string& message = std::string())
        : GeneratorsError(message) {}
};

class UnivariatePolynomialError : public PolynomialError {
public:
    explicit UnivariatePolynomialError(const std::string& message = std::string())
        : PolynomialError(message) {}
};

class MultivariatePolynomialError : public PolynomialError {
public:
    explicit MultivariatePolynomialError(const std::string& message = std::string())
        : PolynomialError(message) {}
};

class PolificationFailed : public PolynomialError {
public:
    explicit PolificationFailed(const std::string& message = std::string())
        : PolynomialError(message) {}
};

class FlagError : public OptionError {
public:
    explicit FlagError(const std::string& message = std::string())
        : OptionError(message) {}
};

#undef SYMCPP_POLYS_SIMPLE_ERROR

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_POLYERRORS_HPP