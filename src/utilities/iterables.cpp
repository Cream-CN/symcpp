// SymC++ utilities/iterables.cpp
// Non-template helpers from sympy/utilities/iterables.py.
#include "symcpp/utilities/iterables.hpp"

#include <iostream>
#include <sstream>
#include <streambuf>

namespace symcpp {
namespace utilities {

std::string capture(const std::function<void()>& func) {
    std::ostringstream out;
    std::streambuf* old_buf = std::cout.rdbuf(out.rdbuf());
    try {
        func();
    } catch (...) {
        std::cout.rdbuf(old_buf);
        throw;
    }
    std::cout.rdbuf(old_buf);
    return out.str();
}

}  // namespace utilities
}  // namespace symcpp
