// SymC++ matrices/exceptions.hpp
// Port of sympy/matrices/exceptions.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// Exceptions are string-carrying std::runtime_error subclasses, mirroring
// the Python exception hierarchy: MatrixError(Exception), ShapeError(
// ValueError, MatrixError), NonSquareMatrixError(ShapeError),
// NonInvertibleMatrixError(ValueError, MatrixError),
// NonPositiveDefiniteMatrixError(ValueError, MatrixError).
#ifndef SYMCPP_MATRICES_EXCEPTIONS_HPP
#define SYMCPP_MATRICES_EXCEPTIONS_HPP

#include <stdexcept>
#include <string>

namespace symcpp {

class MatrixError : public std::runtime_error {
public:
    explicit MatrixError(const std::string& message = std::string())
        : std::runtime_error(message) {}
};

class ShapeError : public MatrixError {
public:
    explicit ShapeError(const std::string& message = std::string())
        : MatrixError(message) {}
};

class NonSquareMatrixError : public ShapeError {
public:
    explicit NonSquareMatrixError(const std::string& message = std::string())
        : ShapeError(message) {}
};

class NonInvertibleMatrixError : public MatrixError {
public:
    explicit NonInvertibleMatrixError(const std::string& message = std::string())
        : MatrixError(message) {}
};

class NonPositiveDefiniteMatrixError : public MatrixError {
public:
    explicit NonPositiveDefiniteMatrixError(
        const std::string& message = std::string())
        : MatrixError(message) {}
};

}  // namespace symcpp

#endif  // SYMCPP_MATRICES_EXCEPTIONS_HPP
