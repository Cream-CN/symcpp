// Source-private port of sympy/core/exprtools.py Factors (subset used by
// collect_const and later factor/gcd-term helpers).
#include "core/exprtools_factors.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace detail {

namespace {

bool is_zero_expr(const ExprPtr& e) {
    return e && eq(e, zero());
}

bool is_one_expr(const ExprPtr& e) {
    return e && eq(e, one());
}

ExprPtr negate_expr(const ExprPtr& e) {
    return mul(negative_one(), e);
}

ExprPtr raw_mul(std::vector<ExprPtr> factors) {
    if (factors.empty()) return one();
    if (factors.size() == 1) return factors[0];
    std::sort(factors.begin(), factors.end(), BasicCompareLess());
    return Mul::from_canonical_args(factors);
}

bool is_negative_number(const ExprPtr& e) {
    if (!e || !e->is_Number()) return false;
    if (is_rational_expr(e)) return rat_sign(e) < 0;
    return ask(e, "extended_negative") == Tri_True;
}

// Numeric sign for Number nodes used in exponent comparisons.
int numeric_sign(const ExprPtr& e) {
    if (is_rational_expr(e)) return rat_sign(e);
    if (e->is_Number()) {
        if (ask(e, "is_zero") == Tri_True) return 0;
        if (ask(e, "is_positive") == Tri_True ||
            ask(e, "extended_positive") == Tri_True) {
            return 1;
        }
        if (ask(e, "is_negative") == Tri_True ||
            ask(e, "extended_negative") == Tri_True) {
            return -1;
        }
    }
    if (is_zero_expr(e)) return 0;
    return 0;
}

ExprPtr abs_number(const ExprPtr& e) {
    if (is_negative_number(e)) return negate_expr(e);
    return e;
}

// sympy Expr.as_coeff_Add(): (rational coefficient, remaining terms).
std::pair<ExprPtr, ExprPtr> as_coeff_add(const ExprPtr& e) {
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        if (!args.empty() && args[0]->is_Number()) {
            if (args.size() == 1) return std::make_pair(args[0], zero());
            std::vector<ExprPtr> rest(args.begin() + 1, args.end());
            return std::make_pair(args[0], Add::make(rest));
        }
        return std::make_pair(zero(), e);
    }
    if (e->is_Number()) return std::make_pair(e, zero());
    return std::make_pair(zero(), e);
}

// sympy Expr.as_coeff_Mul() (numeric atoms extract themselves as coefficient).
std::pair<ExprPtr, ExprPtr> as_coeff_mul_expr(const ExprPtr& e) {
    if (e->is_Number()) return std::make_pair(e, one());
    if (e->is_Mul() && !e->args().empty() && e->args()[0]->is_Number()) {
        const std::vector<ExprPtr>& args = e->args();
        if (args.size() == 2) return std::make_pair(args[0], args[1]);
        std::vector<ExprPtr> rest(args.begin() + 1, args.end());
        return std::make_pair(args[0], Mul::from_canonical_args(rest));
    }
    return std::make_pair(one(), e);
}

void map_add(std::map<ExprPtr, ExprPtr, BasicCompareLess>& factors,
             const ExprPtr& base, const ExprPtr& exp) {
    std::map<ExprPtr, ExprPtr, BasicCompareLess>::iterator it =
        factors.find(base);
    if (it == factors.end()) {
        factors[base] = exp;
    } else {
        it->second = Add::make(std::vector<ExprPtr>{it->second, exp});
    }
}

void add_base_exp(std::map<ExprPtr, ExprPtr, BasicCompareLess>& factors,
                  const ExprPtr& term) {
    ExprPtr base;
    ExprPtr exp;
    if (term->is_Pow()) {
        base = term->args()[0];
        exp = term->args()[1];
    } else if (term->kind() == NodeKind_Exp) {
        base = exp1();
        exp = term->args()[0];
    } else {
        base = term;
        exp = one();
    }
    if (is_rational_expr(base) && !base->is_Integer()) {
        cpp_int p, q;
        rat_parts(base, p, q);
        map_add(factors, make_int(p), exp);
        map_add(factors, make_int(q), negate_expr(exp));
        return;
    }
    map_add(factors, base, exp);
}


ExprPtr raw_add_sorted(std::vector<ExprPtr> args) {
    if (args.empty()) return zero();
    if (args.size() == 1) return args[0];
    std::sort(args.begin(), args.end(), BasicCompareLess());
    return Add::from_canonical_args(args);
}

ExprPtr coefficient_of(const ExprPtr& self, const ExprPtr& base) {
    if (self->is_Add()) {
        ExprPtr total = zero();
        for (const ExprPtr& term : self->args()) {
            std::pair<ExprPtr, ExprPtr> cm = as_coeff_mul_expr(term);
            if (eq(cm.second, base)) total = Add::make({total, cm.first});
        }
        return total;
    }
    std::pair<ExprPtr, ExprPtr> cm = as_coeff_mul_expr(self);
    if (eq(cm.second, base)) return cm.first;
    return zero();
}

}  // namespace

std::pair<ExprPtr, ExprPtr> factors_as_base_exp(const ExprPtr& expr) {
    if (expr->is_Pow()) {
        return std::make_pair(expr->args()[0], expr->args()[1]);
    }
    if (expr->kind() == NodeKind_Exp) {
        // ExpBase.as_base_exp() -> (exp(1), arg)
        return std::make_pair(exp1(), expr->args()[0]);
    }
    return std::make_pair(expr, one());
}

ExprPtr extract_additively(const ExprPtr& self, const ExprPtr& c) {
    if (!self || !c) return ExprPtr();
    if (is_zero_expr(c)) return self;
    if (eq(self, c)) return zero();
    if (is_zero_expr(self)) return ExprPtr();

    if (self->is_Number()) {
        if (!c->is_Number()) return ExprPtr();
        ExprPtr diff = sub(self, c);
        int s_self = numeric_sign(self);
        int s_diff = numeric_sign(diff);
        if (s_self > 0) {
            if (s_diff >= 0 &&
                numeric_sign(sub(abs_number(diff), abs_number(self))) < 0) {
                return diff;
            }
        } else if (s_self < 0) {
            if (s_diff <= 0 &&
                numeric_sign(sub(abs_number(diff), abs_number(self))) < 0) {
                return diff;
            }
        }
        return ExprPtr();
    }

    if (c->is_Number()) {
        std::pair<ExprPtr, ExprPtr> ht = as_coeff_add(self);
        ExprPtr xa = extract_additively(ht.first, c);
        if (!xa) return ExprPtr();
        return Add::make({xa, ht.second});
    }

    // Term-wise subtraction over the additive terms of c.  This covers the
    // linear/symbolic exponent differences needed by Factors.div().
    std::vector<ExprPtr> c_terms;
    if (c->is_Add()) {
        c_terms = c->args();
    } else {
        c_terms.push_back(c);
    }
    ExprPtr remaining = self;
    std::vector<ExprPtr> coeffs;
    for (const ExprPtr& a : c_terms) {
        std::pair<ExprPtr, ExprPtr> cm = as_coeff_mul_expr(a);
        ExprPtr co = coefficient_of(remaining, cm.second);
        if (is_zero_expr(co)) return ExprPtr();
        std::pair<ExprPtr, ExprPtr> co_add = as_coeff_add(co);
        ExprPtr xa = extract_additively(co_add.first, cm.first);
        if (!xa) return ExprPtr();
        remaining = sub(remaining, mul(co, cm.second));
        coeffs.push_back(mul(Add::make({co_add.second, xa}), cm.second));
    }
    coeffs.push_back(remaining);
    return Add::make(coeffs);
}

ExprPtr factors_keep_coeff(const ExprPtr& coeff, const ExprPtr& factors,
                           bool clear, bool sign) {
    ExprPtr c = coeff;
    ExprPtr f = factors;
    if (!c->is_Number()) {
        if (f->is_Number()) {
            std::swap(c, f);
        } else {
            return mul(c, f);
        }
    }
    if (is_one_expr(f)) return c;
    if (is_one_expr(c)) return f;
    if (eq(c, negative_one()) && !sign) return negate_expr(f);
    if (f->is_Add()) {
        if (!clear && is_rational_expr(c) && !c->is_Integer()) {
            std::vector<ExprPtr> args;
            bool has_integer = false;
            for (const ExprPtr& term : f->args()) {
                std::pair<ExprPtr, ExprPtr> cm = as_coeff_mul_expr(term);
                ExprPtr nc = mul(cm.first, c);
                if (nc->is_Integer()) has_integer = true;
                if (is_one_expr(cm.second)) {
                    args.push_back(nc);
                } else if (is_one_expr(nc)) {
                    args.push_back(cm.second);
                } else {
                    args.push_back(raw_mul({nc, cm.second}));
                }
            }
            if (has_integer) return raw_add_sorted(args);
        }
        return raw_mul({c, f});
    }
    if (f->is_Mul()) {
        std::vector<ExprPtr> margs = f->args();
        if (!margs.empty() && margs[0]->is_Number()) {
            margs[0] = mul(margs[0], c);
            if (is_one_expr(margs[0])) margs.erase(margs.begin());
        } else {
            margs.insert(margs.begin(), c);
        }
        return raw_mul(margs);
    }
    ExprPtr ff = f;
    if (f->is_Pow() && f->args()[1]->is_Mul()) {
        // SymPy reconstructs Pow exponents through regular Mul evaluation when
        // multiplying a number by a power; a raw Mul(Rational, Add) exponent
        // therefore becomes an Add.  Re-evaluating the exponent with
        // Mul::make reproduces that form (raw unevaluated exponents otherwise
        // stay raw when the Pow node itself is built).
        const ExprPtr& exp = f->args()[1];
        ExprPtr norm_exp = symcpp::mul(exp->args());
        if (!eq(norm_exp, exp)) {
            ff = symcpp::pow(f->args()[0], norm_exp);
        }
    }
    ExprPtr m = symcpp::mul(c, ff);
    if (m->is_Number() && !ff->is_Number()) return raw_mul({c, ff});
    return m;
}
Factors::Factors() {}

Factors::Factors(std::map<ExprPtr, ExprPtr, BasicCompareLess> factors)
    : factors_(std::move(factors)) {}

Factors::Factors(const ExprPtr& expr) {
    if (!expr || is_one_expr(expr)) return;
    if (is_zero_expr(expr)) {
        factors_[zero()] = one();
        return;
    }
    if (expr->is_ImaginaryUnit()) {
        factors_[expr] = one();
        return;
    }
    if (expr->is_Number()) {
        ExprPtr n = expr;
        if (is_negative_number(n)) {
            factors_[negative_one()] = one();
            n = negate_expr(n);
        }
        if (is_one_expr(n)) return;
        if (n->is_Integer() || n->is_Float()) {
            factors_[n] = one();
        } else if (n->is_Rational()) {
            cpp_int p, q;
            rat_parts(n, p, q);
            if (p != 1) factors_[make_int(p)] = one();
            factors_[make_int(q)] = negative_one();
        } else {
            throw BaseCoreError("Factors: expected Float|Rational|Integer");
        }
        return;
    }
    if (expr->is_Atom()) {
        factors_[expr] = one();
        return;
    }

    // General Expr branch: args_cnc (all current nodes are commutative) with
    // the negative coefficient split off, then powers collected from the
    // remaining product.  Imaginary units are counted and stored separately.
    std::vector<ExprPtr> list;
    if (expr->is_Mul()) {
        list = expr->args();
    } else {
        list.push_back(expr);
    }
    if (!list.empty() && list[0]->is_Number() &&
        is_negative_number(list[0]) && !eq(list[0], negative_one())) {
        ExprPtr positive = negate_expr(list[0]);
        list.erase(list.begin());
        list.insert(list.begin(), positive);
        list.insert(list.begin(), negative_one());
    }
    std::vector<ExprPtr> kept;
    int i_count = 0;
    for (const ExprPtr& factor : list) {
        if (factor->is_ImaginaryUnit()) {
            ++i_count;
        } else {
            kept.push_back(factor);
        }
    }
    ExprPtr core;
    if (kept.empty()) {
        core = one();
    } else if (kept.size() == 1) {
        core = kept[0];
    } else {
        core = raw_mul(kept);
    }

    std::map<ExprPtr, ExprPtr, BasicCompareLess> collected;
    if (core->is_Mul()) {
        for (const ExprPtr& term : core->args()) add_base_exp(collected, term);
    } else if (!is_one_expr(core)) {
        add_base_exp(collected, core);
    }
    factors_ = collected;
    if (i_count > 0) {
        map_add(factors_, imaginary_unit(), Integer::make(i_count));
    }
}

bool Factors::is_zero() const {
    std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
        factors_.find(zero());
    return factors_.size() == 1 && it != factors_.end();
}

ExprPtr Factors::as_expr() const {
    if (factors_.empty()) return one();
    std::vector<ExprPtr> args;
    args.reserve(factors_.size());
    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             factors_.begin();
         it != factors_.end(); ++it) {
        const ExprPtr& factor = it->first;
        const ExprPtr& exp = it->second;
        if (!is_one_expr(exp)) {
            if (exp->is_Integer()) {
                std::pair<ExprPtr, ExprPtr> be = factors_as_base_exp(factor);
                ExprPtr e = factors_keep_coeff(exp, be.second, true, false);
                args.push_back(symcpp::pow(be.first, e));
            } else {
                args.push_back(symcpp::pow(factor, exp));
            }
        } else {
            args.push_back(factor);
        }
    }
    return Mul::make(args);
}

Factors Factors::mul(const Factors& other) const {
    if (is_zero() || other.is_zero()) return Factors(zero());
    std::map<ExprPtr, ExprPtr, BasicCompareLess> out = factors_;
    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             other.factors_.begin();
         it != other.factors_.end(); ++it) {
        std::map<ExprPtr, ExprPtr, BasicCompareLess>::iterator found =
            out.find(it->first);
        if (found != out.end()) {
            ExprPtr exp = Add::make({found->second, it->second});
            if (is_zero_expr(exp)) {
                out.erase(found);
            } else {
                found->second = exp;
            }
        } else {
            out[it->first] = it->second;
        }
    }
    return Factors(std::move(out));
}

std::pair<Factors, Factors> Factors::div(const Factors& other) const {
    if (other.is_zero()) {
        throw BaseCoreError("Factors division by zero");
    }
    if (is_zero()) {
        return std::make_pair(Factors(zero()), Factors());
    }
    std::map<ExprPtr, ExprPtr, BasicCompareLess> quo = factors_;
    std::map<ExprPtr, ExprPtr, BasicCompareLess> rem;

    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             other.factors_.begin();
         it != other.factors_.end(); ++it) {
        const ExprPtr& factor = it->first;
        ExprPtr exp = it->second;
        std::map<ExprPtr, ExprPtr, BasicCompareLess>::iterator found =
            quo.find(factor);
        if (found != quo.end()) {
            ExprPtr d = sub(found->second, exp);
            if (d->is_Number()) {
                int sgn = numeric_sign(d);
                if (sgn <= 0) quo.erase(factor);
                if (sgn >= 0) {
                    if (sgn > 0) quo[factor] = d;
                    continue;
                }
                exp = negate_expr(d);
            } else {
                ExprPtr r = extract_additively(found->second, exp);
                if (r) {
                    if (!is_zero_expr(r)) {
                        quo[factor] = r;
                    } else {
                        quo.erase(factor);
                    }
                } else {
                    ExprPtr other_exp = exp;
                    std::pair<ExprPtr, ExprPtr> scsa = as_coeff_add(found->second);
                    if (!is_zero_expr(scsa.first)) {
                        std::pair<ExprPtr, ExprPtr> ocoa = as_coeff_add(other_exp);
                        ExprPtr diff = sub(scsa.first, ocoa.first);
                        int diff_sign = numeric_sign(diff);
                        if (diff_sign > 0) {
                            quo[factor] = sub(found->second, ocoa.first);
                            other_exp = ocoa.second;
                        } else if (diff_sign < 0) {
                            quo[factor] = sub(found->second, scsa.first);
                            other_exp = sub(ocoa.second, diff);
                        } else {
                            quo[factor] = scsa.second;
                            other_exp = ocoa.second;
                        }
                    }
                    if (!is_zero_expr(other_exp)) {
                        rem[factor] = other_exp;
                    }
                }
                continue;
            }
        }
        rem[factor] = exp;
    }
    return std::make_pair(Factors(std::move(quo)), Factors(std::move(rem)));
}


Factors Factors::from_map(
    const std::map<ExprPtr, ExprPtr, BasicCompareLess>& raw) {
    std::map<ExprPtr, ExprPtr, BasicCompareLess> factors = raw;
    // Tidy exponents of -1, 1 and I with numeric exponents (exprtools.Factors
    // dict branch).
    ExprPtr i1 = one();
    std::vector<ExprPtr> special_keys;
    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             factors.begin();
         it != factors.end(); ++it) {
        if (eq(it->first, negative_one()) || is_one_expr(it->first) ||
            it->first->is_ImaginaryUnit()) {
            if (it->second->is_Number()) special_keys.push_back(it->first);
        }
    }
    for (const ExprPtr& key : special_keys) {
        ExprPtr exp = factors[key];
        factors.erase(key);
        i1 = symcpp::mul(i1, symcpp::pow(key, exp));
    }
    if (!is_one_expr(i1)) {
        std::vector<ExprPtr> terms;
        if (i1->is_Mul()) {
            terms = i1->args();
        } else {
            terms.push_back(i1);
        }
        for (const ExprPtr& a : terms) {
            if (eq(a, negative_one())) {
                factors[negative_one()] = one();
            } else if (a->is_ImaginaryUnit()) {
                factors[a] = one();
            } else if (a->is_Pow()) {
                map_add(factors, a->args()[0], a->args()[1]);
            } else if (is_one_expr(a)) {
                factors[a] = one();
            } else if (eq(a, negative_one())) {
                factors[a] = one();
            } else if (is_negative_number(a) && eq(negate_expr(a), one())) {
                factors[negate_expr(a)] = one();
                factors[negative_one()] = one();
            } else {
                throw BaseCoreError("Factors: unexpected factor in tidy");
            }
        }
    }
    return Factors(std::move(factors));
}

Factors Factors::quo(const Factors& other) const {
    return div(other).first;
}

Factors Factors::rem(const Factors& other) const {
    return div(other).second;
}

Factors Factors::pow(long long other) const {
    if (other < 0) {
        throw BaseCoreError("Factors.pow: expected non-negative integer");
    }
    std::map<ExprPtr, ExprPtr, BasicCompareLess> out;
    if (other != 0) {
        for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
                 factors_.begin();
             it != factors_.end(); ++it) {
            out[it->first] = symcpp::mul(it->second, Integer::make(other));
        }
    }
    return from_map(out);
}

Factors Factors::gcd(const Factors& other) const {
    std::map<ExprPtr, ExprPtr, BasicCompareLess> out;
    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             factors_.begin();
         it != factors_.end(); ++it) {
        std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator jt =
            other.factors_.find(it->first);
        if (jt != other.factors_.end()) {
            ExprPtr diff = sub(it->second, jt->second);
            if (numeric_sign(diff) < 0) {
                out[it->first] = it->second;
            } else {
                out[it->first] = jt->second;
            }
        }
    }
    return from_map(out);
}

Factors Factors::lcm(const Factors& other) const {
    std::map<ExprPtr, ExprPtr, BasicCompareLess> out = factors_;
    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             other.factors_.begin();
         it != other.factors_.end(); ++it) {
        std::map<ExprPtr, ExprPtr, BasicCompareLess>::iterator found =
            out.find(it->first);
        if (found != out.end()) {
            ExprPtr diff = sub(it->second, found->second);
            if (numeric_sign(diff) > 0) found->second = it->second;
        } else {
            out[it->first] = it->second;
        }
    }
    return from_map(out);
}

std::pair<Factors, Factors> Factors::normal(const Factors& other) const {
    if (other.is_zero()) return std::make_pair(Factors(), Factors(zero()));
    if (is_zero()) return std::make_pair(Factors(zero()), Factors());
    std::map<ExprPtr, ExprPtr, BasicCompareLess> self_factors = factors_;
    std::map<ExprPtr, ExprPtr, BasicCompareLess> other_factors = other.factors_;
    for (std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator it =
             factors_.begin();
         it != factors_.end(); ++it) {
        const ExprPtr& factor = it->first;
        const ExprPtr& self_exp = it->second;
        std::map<ExprPtr, ExprPtr, BasicCompareLess>::const_iterator jt =
            other.factors_.find(factor);
        if (jt == other.factors_.end()) continue;
        ExprPtr other_exp = jt->second;
        ExprPtr exp = sub(self_exp, other_exp);
        if (is_zero_expr(exp)) {
            self_factors.erase(factor);
            other_factors.erase(factor);
            continue;
        }
        if (exp->is_Number()) {
            int sgn = numeric_sign(exp);
            if (sgn > 0) {
                self_factors[factor] = exp;
                other_factors.erase(factor);
            } else if (sgn < 0) {
                self_factors.erase(factor);
                other_factors[factor] = negate_expr(exp);
            } else {
                self_factors.erase(factor);
                other_factors.erase(factor);
            }
            continue;
        }
        ExprPtr r = extract_additively(self_exp, other_exp);
        if (r) {
            if (!is_zero_expr(r)) {
                self_factors[factor] = r;
                other_factors.erase(factor);
            } else {
                self_factors.erase(factor);
                other_factors.erase(factor);
            }
            continue;
        }
        std::pair<ExprPtr, ExprPtr> scsa = as_coeff_add(self_exp);
        if (!is_zero_expr(scsa.first)) {
            std::pair<ExprPtr, ExprPtr> ocoa = as_coeff_add(other_exp);
            ExprPtr diff = sub(scsa.first, ocoa.first);
            int sgn = numeric_sign(diff);
            if (sgn > 0) {
                self_factors[factor] = sub(self_exp, ocoa.first);
                other_exp = ocoa.second;
            } else if (sgn < 0) {
                self_factors[factor] = sub(self_exp, scsa.first);
                other_factors[factor] = sub(other_exp, scsa.first);
                other_exp = sub(ocoa.second, diff);
            } else {
                self_factors[factor] = scsa.second;
                other_exp = ocoa.second;
            }
        }
        if (!is_zero_expr(other_exp)) {
            other_factors[factor] = other_exp;
        } else {
            other_factors.erase(factor);
        }
    }
    return std::make_pair(Factors(std::move(self_factors)),
                          Factors(std::move(other_factors)));
}

}  // namespace detail
}  // namespace symcpp
