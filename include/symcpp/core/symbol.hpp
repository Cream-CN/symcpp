// SymC++ core/symbol.hpp
// Port of sympy/core/symbol.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
// First slice: plain commutative Symbols without assumption keywords.
#ifndef SYMCPP_CORE_SYMBOL_HPP
#define SYMCPP_CORE_SYMBOL_HPP

#include <cstddef>
#include <string>
#include <tuple>
#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// Symbolic scalar (sympy.core.symbol.Symbol).
class Symbol : public Atom {
public:
    static ExprPtr make(const std::string& name);

    const std::string& name() const { return name_; }

    NodeKind kind() const override { return NodeKind_Symbol; }
    const char* type_name() const override { return "Symbol"; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(2, 0, std::string("Symbol"));
    }

    std::size_t compute_hash() const override;
    bool equals(const Basic& other) const override;

private:
    explicit Symbol(const std::string& name);
    std::string name_;
};

// Convenience constructors mirroring sympy.symbols().
ExprPtr symbol(const std::string& name);
std::vector<ExprPtr> symbols(const std::string& names);

}  // namespace symcpp

#endif  // SYMCPP_CORE_SYMBOL_HPP