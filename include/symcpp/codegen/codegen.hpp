// SymC++ codegen/codegen.hpp
// First slice of sympy/utilities/codegen.py: C and Python source printers.
#ifndef SYMCPP_CODEGEN_CODEGEN_HPP
#define SYMCPP_CODEGEN_CODEGEN_HPP

#include <stdexcept>
#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {
namespace codegen {

class CodegenError : public std::runtime_error {
public:
    explicit CodegenError(const std::string& message) : std::runtime_error(message) {}
};

std::string ccode(const ExprPtr& expr);
std::string pycode(const ExprPtr& expr);

}  // namespace codegen
}  // namespace symcpp

#endif  // SYMCPP_CODEGEN_CODEGEN_HPP
