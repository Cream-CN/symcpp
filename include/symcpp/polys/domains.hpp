// SymC++ polys/domains.hpp
// Umbrella header for the sympy.polys.domains slice (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_POLYS_DOMAINS_HPP
#define SYMCPP_POLYS_DOMAINS_HPP

#include "symcpp/polys/polyerrors.hpp"
#include "symcpp/polys/domains/characteristiczero.hpp"
#include "symcpp/polys/domains/compositedomain.hpp"
#include "symcpp/polys/domains/conjugatedomain.hpp"
#include "symcpp/polys/domains/domainelement.hpp"
#include "symcpp/polys/domains/domain.hpp"
#include "symcpp/polys/domains/field.hpp"
#include "symcpp/polys/domains/groundtypes.hpp"
#include "symcpp/polys/domains/integerring.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/domains/rationalfield.hpp"
#include "symcpp/polys/domains/ring.hpp"
#include "symcpp/polys/domains/simpledomain.hpp"

namespace symcpp {
// Convenience aliases at the root namespace, matching `from sympy import ZZ, QQ`.
using polys::IntegerRing;
using polys::QQ;
using polys::RationalField;
using polys::ZZ;
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_HPP