// SymC++ polys/domains/ring.hpp
// Port of sympy/polys/domains/ring.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#ifndef SYMCPP_POLYS_DOMAINS_RING_HPP
#define SYMCPP_POLYS_DOMAINS_RING_HPP

#include <utility>

#include "symcpp/polys/domains/domain.hpp"

namespace symcpp {
namespace polys {

template <typename Er>
class Ring : public TypedDomain<Er> {
public:
    const Domain* get_ring() const override { return this; }

    Er exquo(const Er& a, const Er& b) const override {
        Er r = this->rem(a, b);
        if (!this->is_zero(r)) {
            throw ExactQuotientFailed(this->element_str(a), this->element_str(b),
                                      this->str());
        }
        return this->quo(a, b);
    }

    std::pair<Er, Er> div(const Er& a, const Er& b) const override {
        Er q = this->quo(a, b);
        Er r = this->rem(a, b);
        return std::make_pair(q, r);
    }

    Er invert(const Er& a, const Er& b) const override {
        Er s, t, h;
        std::tie(s, t, h) = this->gcdex(a, b);
        if (this->is_one(h)) {
            return this->rem(s, b);
        }
        throw NotInvertible("zero divisor");
    }

    Er revert(const Er& a) const override {
        Er minus_a = this->neg(a);
        if (this->is_one(a) || this->is_one(minus_a)) {
            return a;
        }
        throw NotReversible("only units are reversible in a ring");
    }

    bool is_unit(const Er& a) const override {
        try {
            this->revert(a);
            return true;
        } catch (const NotReversible&) {
            return false;
        }
    }
};

}  // namespace polys
}  // namespace symcpp

#endif  // SYMCPP_POLYS_DOMAINS_RING_HPP