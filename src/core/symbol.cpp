// SymC++ core/symbol.cpp
#include "symcpp/core/symbol.hpp"

#include <cctype>
#include <sstream>

#include "core/cache_internal.hpp"

namespace symcpp {

Symbol::Symbol(const std::string& name) : Atom(), name_(name) {}

namespace {

typedef detail::MemoCache<std::string, ExprPtr, detail::StringHash>
    SymbolCache;

SymbolCache& symbol_cache() {
    static SymbolCache* cache = new SymbolCache("Symbol");
    return *cache;
}

}  // namespace

ExprPtr Symbol::make(const std::string& name) {
    return detail::cached_expr(symbol_cache(), name,
                               [&name]() { return ExprPtr(new Symbol(name)); });
}

std::size_t Symbol::compute_hash() const {
    // FNV-1a over the name; stable and consistent with equals().
    std::size_t h = 1469598103934665603ULL;
    const unsigned char prefix[] = {'S', 'y', 'm', 'b', 'o', 'l'};
    for (std::size_t i = 0; i < sizeof(prefix); ++i) {
        h ^= prefix[i];
        h *= 1099511628211ULL;
    }
    for (std::size_t i = 0; i < name_.size(); ++i) {
        h ^= static_cast<unsigned char>(name_[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

bool Symbol::equals(const Basic& other) const {
    return other.kind() == NodeKind_Symbol && name() == static_cast<const Symbol&>(other).name();
}

ExprPtr symbol(const std::string& name) {
    return Symbol::make(name);
}

std::vector<ExprPtr> symbols(const std::string& names) {
    // Mirrors sympy.symbols() for a plain comma/space separated name list.
    std::vector<ExprPtr> result;
    std::string current;
    for (std::size_t i = 0; i < names.size(); ++i) {
        char ch = names[i];
        if (ch == ',' || std::isspace(static_cast<unsigned char>(ch))) {
            if (!current.empty()) {
                result.push_back(Symbol::make(current));
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        result.push_back(Symbol::make(current));
    }
    return result;
}

}  // namespace symcpp