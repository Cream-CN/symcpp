// SymC++ core/coreerrors.hpp
// Port of sympy/core/coreerrors.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_COREERRORS_HPP
#define SYMCPP_CORE_COREERRORS_HPP

#include <functional>
#include <stdexcept>
#include <string>

namespace symcpp {

// Base class for core related exceptions (sympy.core.coreerrors.BaseCoreError).
class BaseCoreError : public std::runtime_error {
public:
    explicit BaseCoreError(const std::string& message) : std::runtime_error(message) {}
};

// Raised when an expression is not commutative
// (sympy.core.coreerrors.NonCommutativeExpression).
class NonCommutativeExpression : public BaseCoreError {
public:
    explicit NonCommutativeExpression(
        const std::string& message = "expression is not commutative")
        : BaseCoreError(message) {}
};

// Lazy error message: the callback is only evaluated when str() is called
// (sympy.core.coreerrors.LazyExceptionMessage).
class LazyExceptionMessage {
public:
    explicit LazyExceptionMessage(std::function<std::string()> callback);
    std::string str() const;

private:
    std::function<std::string()> callback_;
};

}  // namespace symcpp

#endif  // SYMCPP_CORE_COREERRORS_HPP