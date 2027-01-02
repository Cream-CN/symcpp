// SymC++ printing/repr.hpp
// Port of sympy/printing/repr.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// First slice: Symbol, Integer, Rational, Add, Mul, Pow.
#ifndef SYMCPP_PRINTING_REPR_HPP
#define SYMCPP_PRINTING_REPR_HPP

#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {
class Matrix;

namespace printing {

std::string srepr(const ExprPtr& expr);
std::string srepr(const Matrix& expr);

}  // namespace printing
}  // namespace symcpp

#endif  // SYMCPP_PRINTING_REPR_HPP