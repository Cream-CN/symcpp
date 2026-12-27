// SymC++ polys/domains/field.hpp
// Port of sympy/polys/domains/field.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// The concrete RationalField overrides gcd()/lcm() with the integer-ring
// denominator-clearing definitions from upstream Field; the generic defaults
// below handle fields without an associated ring and reject a ring-backed
// field that does not provide numerator/denominator hooks.
#ifndef SYMCPP_POLYS_DOMAINS_FIELD_HPP
#define SYMCPP_POLYS_DOMAINS_FIELD_HPP

#include <tuple>
#include <utility>

#include "symcpp/polys/domains/ring.hpp"

namespace symcpp {
namespace polys {

template <typename Er>
class Field : public Ring<Er> {
public:
    const Domain* get_ring() const override {
        throw DomainError("there is no ring associated with " + this->str());
    }

    const Domain* get_field() const override { return this; }

    Er exquo(const Er& a, const Er& b) const override {
        return this->quo(a, b);
    }

    Er rem(const Er& a, const Er& b) const override {
        (void)a;
        (void)b;
        return this->zero();
    }

    std::pair<Er, Er> div(const Er& a, const Er& b) const override {
        return std::make_pair(this->quo(a, b), this->zero());
    }

    Er gcd(const Er& a, const Er& b) const override {
        (void)a;
        (void)b;
        try {
            this->get_ring();
        } catch (const DomainError&) {
            return this->one();
        }
        throw OperationNotSupported(
            "gcd requires numerator/denominator hooks for " + this->str());
    }

    std::tuple<Er, Er, Er> gcdex(const Er& a, const Er& b) const override {
        Er d = this->gcd(a, b);
        if (this->is_zero(a)) {
            if (this->is_zero(b)) {
                return std::make_tuple(this->zero(), this->one(), this->zero());
            }
            return std::make_tuple(this->zero(), this->exquo(d, b), d);
        }
        return std::make_tuple(this->exquo(d, a), this->zero(), d);
    }

    Er lcm(const Er& a, const Er& b) const override {
        try {
            this->get_ring();
        } catch (const DomainError&) {
            return this->mul(a, b);
        }
        throw OperationNotSupported(
            "lcm requires numerator/denominator hooks for " + this->str());
    }

    Er revert(const Er& a) const override {
        if (!this->is_zero(a)) {
            return this->exquo(this->one(), a);
        }
        throw NotReversible("zero is not reversible");
    }

    bool is_unit(const Er& a) const override { return !this->is_zero(a); }
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_FIELD_HPP