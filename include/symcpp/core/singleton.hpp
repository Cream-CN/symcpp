// SymC++ core/singleton.hpp
// Port of sympy/core/singleton.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_CORE_SINGLETON_HPP
#define SYMCPP_CORE_SINGLETON_HPP

#include <functional>
#include <map>
#include <string>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// Process-wide registry holding lazily created singleton expressions,
// the counterpart of sympy's S (SingletonRegistry).
class SingletonRegistry {
public:
    typedef std::function<ExprPtr()> Factory;

    // Register a factory under a name (idempotent: last registration wins).
    void register_factory(const std::string& name, Factory factory);

    // Install (on first access) and return the singleton. Throws
    // std::out_of_range when the name is unknown.
    ExprPtr get(const std::string& name);

    bool is_registered(const std::string& name) const;

private:
    std::map<std::string, Factory> pending_;
    std::map<std::string, ExprPtr> installed_;
};

// Global registry, counterpart of sympy.core.singleton.S.
SingletonRegistry& S();

}  // namespace symcpp

#endif  // SYMCPP_CORE_SINGLETON_HPP