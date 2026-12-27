// SymC++ printing/str.hpp
// Port of sympy/printing/str.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// First slice: Symbol, Integer, Rational, Add, Mul, Pow.
#ifndef SYMCPP_PRINTING_STR_HPP
#define SYMCPP_PRINTING_STR_HPP

#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {
namespace printing {

std::string sstr(const ExprPtr& expr);

}  // namespace printing
}  // namespace symcpp

#endif  // SYMCPP_PRINTING_STR_HPP