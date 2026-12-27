// SymC++ core/coreerrors.cpp
#include "symcpp/core/coreerrors.hpp"

namespace symcpp {

LazyExceptionMessage::LazyExceptionMessage(std::function<std::string()> callback)
    : callback_(std::move(callback)) {}

std::string LazyExceptionMessage::str() const {
    if (!callback_) {
        return std::string();
    }
    return callback_();
}

}  // namespace symcpp