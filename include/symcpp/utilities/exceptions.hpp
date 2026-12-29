// SymC++ utilities/exceptions.hpp
// Exception type used by the sympy.utilities slices.
#ifndef SYMCPP_UTILITIES_EXCEPTIONS_HPP
#define SYMCPP_UTILITIES_EXCEPTIONS_HPP

#include <stdexcept>
#include <string>

namespace symcpp {
namespace utilities {

// C++ counterpart of ValueError raised by SymPy utility helpers.
class UtilitiesError : public std::runtime_error {
public:
    explicit UtilitiesError(const std::string& message)
        : std::runtime_error(message) {}
};

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_EXCEPTIONS_HPP