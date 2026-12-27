// Source-private exact rational helpers. Boost.Multiprecision is confined to
// src/ (never included from include/symcpp/).
#ifndef SYMCPP_SRC_CORE_RAT_INTERNAL_HPP
#define SYMCPP_SRC_CORE_RAT_INTERNAL_HPP

#include <string>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/basic.hpp"

namespace symcpp {
namespace detail {

typedef boost::multiprecision::cpp_int cpp_int;

// Internal storage behind Integer / Rational.
struct RatData {
    cpp_int p;
    cpp_int q;
};

bool is_number_expr(const ExprPtr& e);
bool is_rational_expr(const ExprPtr& e);
bool is_integer_expr(const ExprPtr& e);
const RatData& rat_data(const ExprPtr& e);
void rat_parts(const ExprPtr& e, cpp_int& p, cpp_int& q);

int rat_sign(const ExprPtr& e);
bool rat_is_negative(const ExprPtr& e);
bool rat_is_zero(const ExprPtr& e);
bool rat_is_one(const ExprPtr& e);
int rat_cmp(const ExprPtr& a, const ExprPtr& b);

cpp_int abs_int(const cpp_int& v);
cpp_int gcd_int(cpp_int a, cpp_int b);
cpp_int pow_int(cpp_int base, cpp_int exp);
// Exact n-th root of v >= 0; returns true and sets root when exact.
bool exact_nth_root(const cpp_int& v, unsigned long n, cpp_int& root);

ExprPtr make_int(const cpp_int& value);
ExprPtr make_rat(const cpp_int& p, const cpp_int& q);
ExprPtr make_int_str(const std::string& value);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_RAT_INTERNAL_HPP