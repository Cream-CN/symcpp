// SymC++ polys/domains/compositedomain.hpp
// Port of sympy/polys/domains/compositedomain.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice boundary: no composite domains (polynomial/fraction fields) are
// instantiated yet.  The base class records the kind flags and the associated
// ground domain so later slices can derive from it without reworking Domain.
#ifndef SYMCPP_POLYS_DOMAINS_COMPOSITEDOMAIN_HPP
#define SYMCPP_POLYS_DOMAINS_COMPOSITEDOMAIN_HPP

#include <cstddef>

#include "symcpp/polys/domains/domain.hpp"

namespace symcpp {
namespace polys {

class CompositeDomain : public Domain {
public:
    // The base ground domain of a composite domain (SymPy: `.domain`).
    virtual const Domain* get_domain() const = 0;
    // Number of composite generators (SymPy: `.ngens`).
    virtual std::size_t ngens() const = 0;

protected:
    CompositeDomain();
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_COMPOSITEDOMAIN_HPP