// SymC++ core/singleton.cpp
#include "symcpp/core/singleton.hpp"

#include <stdexcept>

namespace symcpp {

void SingletonRegistry::register_factory(const std::string& name, Factory factory) {
    // Re-registration replaces both a pending and an installed instance.
    installed_.erase(name);
    pending_[name] = std::move(factory);
}

bool SingletonRegistry::is_registered(const std::string& name) const {
    return installed_.count(name) != 0 || pending_.count(name) != 0;
}

ExprPtr SingletonRegistry::get(const std::string& name) {
    std::map<std::string, ExprPtr>::const_iterator it = installed_.find(name);
    if (it != installed_.end()) {
        return it->second;
    }
    std::map<std::string, Factory>::iterator pending = pending_.find(name);
    if (pending == pending_.end()) {
        throw std::out_of_range("SingletonRegistry: no singleton registered as '" + name + "'");
    }
    Factory factory = pending->second;
    pending_.erase(pending);
    ExprPtr value = factory();
    installed_[name] = value;
    return value;
}

SingletonRegistry& S() {
    static SingletonRegistry registry;
    return registry;
}

}  // namespace symcpp