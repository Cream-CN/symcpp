// SymC++ polys/polytools.hpp
// Port of sympy/polys/polytools.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// First slice: sparse multivariate polynomials over ZZ/QQ.  Expressions are
// built from Integer/Rational/Symbol/Add/Mul/Pow (non-negative integer
// powers) with all free symbols listed as generators; generators themselves
// are identified by symbol name.  No Boost type is exposed here.
//
// Slice boundaries (see docs/symcpp-mapping.md): no composite domains such as
// ZZ[y], no Float coefficients/RR/CC, no modular or extension domains, no
// factor_list/factor/cancel/GroebnerBasis/root isolation; multivariate
// gcd/lcm/cofactors/sqf_part/is_sqf and multivariate resultant/discriminant
// report OperationNotSupported.  Top-level expression-returning wrappers
// (gcd(expr, expr), factor(expr), ...) are not part of this slice yet.
#ifndef SYMCPP_POLYS_POLYTOOLS_HPP
#define SYMCPP_POLYS_POLYTOOLS_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/basic.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/polys/domains.hpp"

namespace symcpp {
namespace polys {

struct PolyData;
struct PolyAccess;

class Poly;

// Result of Poly.eval(): a Poly when some generators remain, otherwise an
// Expr (mirroring SymPy's Poly/Expr dual return).
class PolyOrExpr {
public:
    explicit PolyOrExpr(const Poly& poly);
    explicit PolyOrExpr(const ExprPtr& expr);

    bool is_poly() const { return is_poly_; }
    const Poly& as_poly() const;
    ExprPtr as_expr() const;
    std::string str() const;

private:
    bool is_poly_;
    std::shared_ptr<Poly> poly_;
    ExprPtr expr_;
};

// Generic sparse polynomial (sympy.polys.polytools.Poly).
//
// Terms are stored with coefficients as PythonRational values and monomials
// as exponent vectors in generator order.  The default term order is lex
// descending (leading term first), matching DMP's default order for the
// built-in dict representation.
class Poly {
public:
    Poly(const Poly&) = default;
    Poly& operator=(const Poly&) = default;

    static Poly from_expr(const ExprPtr& expr,
                          const std::vector<std::string>& gens = {},
                          const std::string& domain = std::string());
    static Poly from_dict(
        const std::vector<std::string>& gens,
        const std::map<std::vector<int>, PythonRational>& rep,
        const std::string& domain = std::string());
    static Poly zero(const std::vector<std::string>& gens,
                     const std::string& domain = std::string());
    static Poly one(const std::vector<std::string>& gens,
                    const std::string& domain = std::string());

    const std::vector<std::string>& gens() const;
    const Domain* domain() const;
    std::string domain_name() const;

    ExprPtr as_expr() const;
    std::string str() const;
    std::string repr() const { return str(); }
    std::size_t hash() const;

    // Non-zero terms in lex descending order.  as_dict() mirrors native=True
    // with exponent tuples as keys (ascending exponent order).
    std::vector<std::pair<std::vector<int>, ExprPtr>> terms() const;
    std::vector<ExprPtr> coeffs() const;
    std::vector<std::vector<int>> monoms() const;
    std::map<std::vector<int>, PythonRational> as_dict() const;
    // Univariate helpers (upstream DMP all_* representation).
    std::vector<ExprPtr> all_coeffs() const;
    std::vector<std::vector<int>> all_monoms() const;
    std::vector<std::pair<std::vector<int>, ExprPtr>> all_terms() const;
    std::size_t length() const;

    // degree() returns -1 for the zero polynomial (upstream -oo).
    long long degree(int gen = 0) const;
    long long degree(const std::string& gen) const;
    std::vector<long long> degree_list() const;
    long long total_degree() const;
    ExprPtr LC() const;
    ExprPtr TC() const;
    std::vector<int> LM() const;
    std::pair<std::vector<int>, ExprPtr> LT() const;
    ExprPtr coeff_monomial(const std::vector<int>& monom) const;

    bool is_zero() const;
    bool is_one() const;
    bool is_monic() const;
    bool is_primitive() const;
    bool is_ground() const;
    bool is_linear() const;
    bool is_quadratic() const;
    bool is_monomial() const;
    bool is_homogeneous() const;
    bool is_univariate() const;
    bool is_multivariate() const;
    // -1 for zero (-oo); returns false when upstream returns None.
    bool homogeneous_order(long long& out) const;

    bool eq(const Poly& other, bool strict = false) const;
    bool eq(const ExprPtr& other) const;
    bool operator==(const Poly& other) const { return eq(other); }
    bool operator!=(const Poly& other) const { return !eq(other); }

    Poly neg() const;
    Poly abs() const;
    Poly add(const Poly& g) const;
    Poly sub(const Poly& g) const;
    Poly mul(const Poly& g) const;
    Poly add_ground(const ExprPtr& g) const;
    Poly sub_ground(const ExprPtr& g) const;
    Poly mul_ground(const ExprPtr& g) const;
    Poly sqr() const;
    Poly pow(int n) const;

    std::pair<Poly, Poly> div(const Poly& g, bool auto_ = true) const;
    Poly rem(const Poly& g, bool auto_ = true) const;
    Poly quo(const Poly& g, bool auto_ = true) const;
    Poly exquo(const Poly& g, bool auto_ = true) const;

    Poly gcd(const Poly& g) const;
    Poly lcm(const Poly& g) const;
    std::pair<Poly, Poly> cofactors(const Poly& g) const;

    ExprPtr content() const;
    std::pair<ExprPtr, Poly> primitive() const;
    Poly monic(bool auto_ = true) const;

    Poly diff() const;
    Poly diff(int gen, int times = 1) const;
    Poly diff(const std::string& gen, int times = 1) const;

    PolyOrExpr eval(int gen, const ExprPtr& value, bool auto_ = true) const;
    PolyOrExpr eval(const std::string& gen, const ExprPtr& value,
                    bool auto_ = true) const;
    PolyOrExpr eval(int gen, long long value, bool auto_ = true) const;
    PolyOrExpr eval(const std::string& gen, long long value,
                    bool auto_ = true) const;

    Poly homogenize(const std::string& s) const;
    Poly sqf_part() const;
    bool is_sqf() const;

    // Univariate only; coefficients returned as Expr.
    ExprPtr resultant(const Poly& g) const;
    ExprPtr discriminant() const;

private:
    explicit Poly(std::shared_ptr<PolyData> data);
    std::shared_ptr<PolyData> data_;
    friend struct PolyAccess;
};

// sympy.polys.polytools.poly
Poly poly(const ExprPtr& expr, const std::vector<std::string>& gens = {},
          const std::string& domain = std::string());

}  // namespace polys

using polys::Poly;
using polys::PolyOrExpr;
using polys::poly;

}  // namespace symcpp

#endif  // SYMCPP_POLYS_POLYTOOLS_HPP