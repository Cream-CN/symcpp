// SymC++ core/mul.cpp
// Follows sympy/core/mul.py Mul.__new__ / flatten for the first slice.
#include "symcpp/core/mul.hpp"

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

Mul::Mul(const std::vector<ExprPtr>& args) : Expr(args) {}

ExprPtr Mul::from_canonical_args(const std::vector<ExprPtr>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) {
            throw BaseCoreError("Mul::from_canonical_args: null argument");
        }
    }
    return ExprPtr(new Mul(args));
}

namespace {

typedef detail::cpp_int cpp_int;

struct Q {
    cpp_int p;
    cpp_int q;
};

Q q_make(cpp_int p, cpp_int q) {
    if (q < 0) {
        p = -p;
        q = -q;
    }
    if (p == 0) {
        return Q{cpp_int(0), cpp_int(1)};
    }
    cpp_int g = detail::gcd_int(p, q);
    if (g != 1) {
        p /= g;
        q /= g;
    }
    return Q{p, q};
}

Q q_one() { return Q{cpp_int(1), cpp_int(1)}; }

bool q_is_one(const Q& a) { return a.p == 1 && a.q == 1; }
bool q_is_zero(const Q& a) { return a.p == 0; }
bool q_eq(const Q& a, const Q& b) { return a.p == b.p && a.q == b.q; }

Q q_add(const Q& a, const Q& b) {
    return q_make(a.p * b.q + b.p * a.q, a.q * b.q);
}

Q q_mul(const Q& a, const Q& b) {
    return q_make(a.p * b.p, a.q * b.q);
}

Q q_div(const Q& a, const Q& b) {
    return q_make(a.p * b.q, a.q * b.p);
}

Q q_pow_int(const Q& a, const cpp_int& e) {
    if (e >= 0) {
        return q_make(detail::pow_int(a.p, e), detail::pow_int(a.q, e));
    }
    cpp_int ne = -e;
    return q_make(detail::pow_int(a.q, ne), detail::pow_int(a.p, ne));
}

Q q_from_expr(const ExprPtr& e) {
    const detail::RatData& d = detail::rat_data(e);
    return Q{d.p, d.q};
}

ExprPtr q_to_expr(const Q& a) {
    return detail::make_rat(a.p, a.q);
}

// SymPy Rational.gcd: gcd of numerators over lcm of denominators.
Q q_gcd(const Q& a, const Q& b) {
    cpp_int gnum = detail::gcd_int(a.p, b.p);
    cpp_int gden = detail::gcd_int(a.q, b.q);
    cpp_int lden = (a.q / gden) * b.q;
    return q_make(gnum, lden);
}

void floor_divmod(const cpp_int& p, const cpp_int& q, cpp_int& quotient, cpp_int& rem) {
    quotient = p / q;
    rem = p % q;
    if (rem != 0 && rem < 0) {
        rem += q;
        quotient -= 1;
    }
}

bool is_odd(const cpp_int& v) { return (v % 2) != 0; }

struct NumPower {
    Q base;
    Q exp;
};

struct BaseExp {
    Q base;
    Q exp;
};

struct PNew {
    Q exp;
    std::vector<ExprPtr> bases;
};

void scan_zoo_and_zero(const std::vector<ExprPtr>& args, bool& has_zoo,
                       bool& has_zero) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& f = args[i];
        if (f->is_Mul()) {
            scan_zoo_and_zero(f->args(), has_zoo, has_zero);
        } else if (f->is_ComplexInfinity()) {
            has_zoo = true;
        } else if (f->is_Number() &&
                   detail::nv_is_zero(detail::nv_from_expr(f))) {
            has_zero = true;
        }
    }
}

void collect_zoo_rest(const std::vector<ExprPtr>& args,
                      std::vector<ExprPtr>& others) {
    const detail::FactIds& facts = detail::fact_ids();
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& f = args[i];
        if (f->is_Mul()) {
            collect_zoo_rest(f->args(), others);
        } else if (f->is_ComplexInfinity() || f->is_Number()) {
            continue;
        } else if (detail::ask_fact(*f, facts.finite) == Tri_True) {
            continue;
        } else {
            others.push_back(f);
        }
    }
}

std::pair<ExprPtr, ExprPtr> split_coeff_mul_like_sympy(const ExprPtr& e) {
    // SymPy's e.as_coeff_Mul(): numbers are (e, 1), non-Mul expressions
    // are (1, e), and Muls split off their numeric coefficient.
    if (e->is_Number()) {
        return std::make_pair(e, one());
    }
    return detail::as_coeff_mul(e);
}

// SymPy Mul.flatten helpers _gather / _gather_if_needed.  With
// only_if_needed=true this is _gather_if_needed; otherwise it is _gather.
// Distinct exponent terms of the same base remain separate entries, which is
// why x**y*x**z keeps both powers instead of becoming x**(y + z).
std::vector<std::pair<ExprPtr, ExprPtr> > gather_powers(
    const std::vector<std::pair<ExprPtr, ExprPtr> >& in, bool only_if_needed) {
    bool duplicate_base = false;
    for (std::size_t i = 0; i < in.size() && !duplicate_base; ++i) {
        for (std::size_t j = i + 1; j < in.size(); ++j) {
            if (eq(in[i].first, in[j].first)) {
                duplicate_base = true;
                break;
            }
        }
    }
    if (only_if_needed && !duplicate_base) {
        std::vector<std::pair<ExprPtr, ExprPtr> > out;
        out.reserve(in.size());
        for (std::size_t i = 0; i < in.size(); ++i) {
            const std::pair<ExprPtr, ExprPtr> cm =
                split_coeff_mul_like_sympy(in[i].second);
            const ExprPtr ne =
                eq(cm.first, one()) ? cm.second
                                    : mul(std::vector<ExprPtr>{cm.first, cm.second});
            out.push_back(std::make_pair(in[i].first, ne));
        }
        return out;
    }

    struct TermGroup {
        ExprPtr term;
        std::vector<ExprPtr> coeffs;
    };
    struct BaseGroup {
        ExprPtr base;
        std::vector<TermGroup> terms;
    };
    std::vector<BaseGroup> groups;
    for (std::size_t i = 0; i < in.size(); ++i) {
        const std::pair<ExprPtr, ExprPtr> cm =
            split_coeff_mul_like_sympy(in[i].second);
        BaseGroup* bg = nullptr;
        for (std::size_t g = 0; g < groups.size(); ++g) {
            if (eq(groups[g].base, in[i].first)) {
                bg = &groups[g];
                break;
            }
        }
        if (bg == nullptr) {
            BaseGroup fresh;
            fresh.base = in[i].first;
            groups.push_back(fresh);
            bg = &groups.back();
        }
        TermGroup* tg = nullptr;
        for (std::size_t t = 0; t < bg->terms.size(); ++t) {
            if (eq(bg->terms[t].term, cm.second)) {
                tg = &bg->terms[t];
                break;
            }
        }
        if (tg == nullptr) {
            TermGroup fresh;
            fresh.term = cm.second;
            bg->terms.push_back(fresh);
            tg = &bg->terms.back();
        }
        tg->coeffs.push_back(cm.first);
    }

    std::vector<std::pair<ExprPtr, ExprPtr> > out;
    for (std::size_t g = 0; g < groups.size(); ++g) {
        for (std::size_t t = 0; t < groups[g].terms.size(); ++t) {
            const ExprPtr c = Add::make(groups[g].terms[t].coeffs);
            const ExprPtr term = groups[g].terms[t].term;
            const ExprPtr ne =
                eq(c, one()) ? term : mul(std::vector<ExprPtr>{c, term});
            out.push_back(std::make_pair(groups[g].base, ne));
        }
    }
    return out;
}

ExprPtr mul_impl(const std::vector<ExprPtr>& args) {
    bool has_zoo = false;
    bool has_zero = false;
    scan_zoo_and_zero(args, has_zoo, has_zero);
    if (has_zoo) {
        if (has_zero) {
            // zoo*0 == nan upstream; NaN is not part of this slice.
            throw BaseCoreError("Mul: NaN result is not supported in this slice");
        }
        // Mul.__new__: zoo absorbs all finite factors; zoo*zoo == zoo.
        std::vector<ExprPtr> others;
        collect_zoo_rest(args, others);
        if (others.empty()) {
            return zoo();
        }
        ExprPtr rest = mul(others);
        if (rest->is_Number()) {
            return zoo();
        }
        std::vector<ExprPtr> factors;
        factors.push_back(zoo());
        if (rest->is_Mul()) {
            const std::vector<ExprPtr>& ra = rest->args();
            factors.insert(factors.end(), ra.begin(), ra.end());
        } else {
            factors.push_back(rest);
        }
        return Mul::from_canonical_args(factors);
    }

    detail::NumVal acc = detail::nv_one();
    std::vector<NumPower> pnum;
    Q neg1e = Q{cpp_int(0), cpp_int(1)};
    std::vector<std::pair<ExprPtr, ExprPtr> > c_powers;
    // Numeric bases with non-rational exponents are kept apart from c_powers,
    // as in Mul.flatten's num_exp: they are recombined only with bases that
    // carry the exact same exponent (2**x*3**x -> 6**x, but 2**x*2**y stays
    // a product 2**x*2**y like upstream).
    std::vector<std::pair<ExprPtr, ExprPtr> > num_exp;

    // Mul.flatten PART 1 iterates `for o in seq` while doing
    // `seq.extend(o.args)` for nested Muls and `seq.append(Pow(b, e))` for
    // negative rational powers: new items go to the end of the work list.
    // The visit order decides Float rounding order for `coeff *= o`.
    std::vector<ExprPtr> seq(args.begin(), args.end());
    for (std::size_t idx = 0; idx < seq.size(); ++idx) {
        const ExprPtr f = seq[idx];
        if (f->is_Mul()) {
            const std::vector<ExprPtr>& nested = f->args();
            seq.insert(seq.end(), nested.begin(), nested.end());
            continue;
        }
        if (f->is_Number()) {
            acc = detail::nv_mul(acc, detail::nv_from_expr(f));
            continue;
        }
        if (f->is_ImaginaryUnit()) {
            neg1e = q_add(neg1e, q_make(1, 2));
            continue;
        }

        ExprPtr base = f;
        ExprPtr e = one();
        const bool is_pow = f->is_Pow();
        if (is_pow) {
            base = f->args()[0];
            e = f->args()[1];
        } else if (f->is_Exp()) {
            // SymPy ExpBase.as_base_exp(): exp(x) contributes
            // (exp(1), x) to Mul.flatten's c_powers, so products such as
            // exp(-x)*exp(x) cancel through the ordinary exponent gather.
            base = exp1();
            e = f->args()[0];
        }

        if (is_pow && base->is_Number() && e->is_Rational()) {
            if (e->is_Integer()) {
                // coeff *= Pow(b, e)
                const ExprPtr val = Pow::make(base, e);
                if (val->is_Number()) {
                    acc = detail::nv_mul(acc, detail::nv_from_expr(val));
                    continue;
                }
                if (!eq(val, f)) {
                    seq.push_back(val);
                    continue;
                }
            } else {
                const detail::RatData& ed = detail::rat_data(e);
                if (ed.p < 0) {
                    // seq.append(Pow(b, e)); continue
                    seq.push_back(Pow::make(base, e));
                    continue;
                }
                if (base->is_Float()) {
                    // Pow(Float, Rational) normally evaluates eagerly; a raw
                    // Pow reaching here is re-queued once via Pow::make.
                    const ExprPtr val = Pow::make(base, e);
                    if (val->is_Number()) {
                        acc = detail::nv_mul(acc, detail::nv_from_expr(val));
                        continue;
                    }
                    if (!eq(val, f)) {
                        seq.push_back(val);
                        continue;
                    }
                } else {
                    // Rational base with positive non-integer rational exp:
                    // neg1e += e and b = -b when b is negative; pnum_rat[b].
                    const detail::RatData& bd = detail::rat_data(base);
                    ExprPtr pos_base = base;
                    if (bd.p < 0) {
                        neg1e = q_add(neg1e, q_make(ed.p, ed.q));
                        pos_base = detail::make_rat(-bd.p, bd.q);
                    }
                    Q bq = q_from_expr(pos_base);
                    if (!q_is_one(bq)) {
                        pnum.push_back(NumPower{bq, q_make(ed.p, ed.q)});
                    }
                    continue;
                }
            }
        }

        // Matches Mul.flatten: a numeric base with a non-rational exponent
        // goes to num_exp when the base is positive or the exponent is
        // integer.  Everything else stays in c_powers (no early per-base
        // merging here; _gather_if_needed below handles it).
        if (is_pow && base->is_Number()) {
            const detail::FactIds& facts = detail::fact_ids();
            const bool base_positive =
                detail::ask_fact(*base, facts.positive) == Tri_True;
            const bool exp_integer =
                detail::ask_fact(*e, facts.integer) == Tri_True;
            if (base_positive || exp_integer) {
                num_exp.push_back(std::make_pair(base, e));
                continue;
            }
        }
        c_powers.push_back(std::make_pair(base, e));
    }

    if (detail::nv_is_zero(acc)) {
        return zero();
    }

    // ---- numeric rational powers (pnum_rat) --------------------------------
    std::vector<BaseExp> base_exp;
    for (std::size_t i = 0; i < pnum.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < base_exp.size(); ++j) {
            if (q_eq(base_exp[j].base, pnum[i].base)) {
                base_exp[j].exp = q_add(base_exp[j].exp, pnum[i].exp);
                found = true;
                break;
            }
        }
        if (!found) {
            base_exp.push_back(BaseExp{pnum[i].base, pnum[i].exp});
        }
    }

    struct ExpGroup {
        Q exp;
        std::vector<Q> bases;
    };
    std::vector<ExpGroup> comb_e;
    for (std::size_t i = 0; i < base_exp.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < comb_e.size(); ++j) {
            if (q_eq(comb_e[j].exp, base_exp[i].exp)) {
                comb_e[j].bases.push_back(base_exp[i].base);
                found = true;
                break;
            }
        }
        if (!found) {
            ExpGroup g;
            g.exp = base_exp[i].exp;
            g.bases.push_back(base_exp[i].base);
            comb_e.push_back(g);
        }
    }

    struct RatPair {
        Q b;
        Q e;
    };
    std::vector<RatPair> num_rat;
    for (std::size_t i = 0; i < comb_e.size(); ++i) {
        Q b = q_one();
        for (std::size_t j = 0; j < comb_e[i].bases.size(); ++j) {
            b = q_mul(b, comb_e[i].bases[j]);
        }
        Q e = comb_e[i].exp;
        if (e.q == 1) {
            acc = detail::nv_mul(acc, detail::nv_from_expr(q_to_expr(q_pow_int(b, e.p))));
            continue;
        }
        if (e.p > e.q) {
            cpp_int e_i = e.p / e.q;
            cpp_int ep = e.p - e_i * e.q;
            acc = detail::nv_mul(acc, detail::nv_from_expr(q_to_expr(q_pow_int(b, e_i))));
            e = q_make(ep, e.q);
        }
        num_rat.push_back(RatPair{b, e});
    }

    std::vector<PNew> pnew;
    std::size_t i = 0;
    while (i < num_rat.size()) {
        Q bi = num_rat[i].b;
        Q ei = num_rat[i].e;
        if (q_is_one(bi)) {
            ++i;
            continue;
        }
        std::vector<RatPair> grow;
        for (std::size_t j = i + 1; j < num_rat.size(); ++j) {
            Q bj = num_rat[j].b;
            Q ej = num_rat[j].e;
            Q g = q_gcd(bi, bj);
            if (!q_is_one(g)) {
                Q e = q_add(ei, ej);
                if (e.q == 1) {
                    acc = detail::nv_mul(acc, detail::nv_from_expr(q_to_expr(q_pow_int(g, e.p))));
                } else {
                    if (e.p > e.q) {
                        cpp_int e_i = e.p / e.q;
                        cpp_int ep = e.p - e_i * e.q;
                        acc = detail::nv_mul(acc,
                                             detail::nv_from_expr(q_to_expr(q_pow_int(g, e_i))));
                        e = q_make(ep, e.q);
                    }
                    grow.push_back(RatPair{g, e});
                }
                num_rat[j].b = q_div(bj, g);
                bi = q_div(bi, g);
                if (q_is_one(bi)) break;
            }
        }

        if (!q_is_one(bi)) {
            ExprPtr obj = Pow::make(q_to_expr(bi), q_to_expr(ei));
            if (obj->is_Number()) {
                acc = detail::nv_mul(acc, detail::nv_from_expr(obj));
            } else {
                std::vector<ExprPtr> parts;
                if (obj->is_Mul()) {
                    parts = obj->args();
                } else {
                    parts.push_back(obj);
                }
                for (std::size_t k = 0; k < parts.size(); ++k) {
                    if (parts[k]->is_Number()) {
                        acc = detail::nv_mul(acc, detail::nv_from_expr(parts[k]));
                    } else if (parts[k]->is_Pow()) {
                        const ExprPtr& pb = parts[k]->args()[0];
                        const ExprPtr& pe = parts[k]->args()[1];
                        Q eqv = pe->is_Rational() ? q_from_expr(pe)
                                                  : Q{cpp_int(0), cpp_int(1)};
                        bool found = false;
                        for (std::size_t n = 0; n < pnew.size(); ++n) {
                            if (q_eq(pnew[n].exp, eqv)) {
                                pnew[n].bases.push_back(pb);
                                found = true;
                                break;
                            }
                        }
                        if (!found) {
                            PNew pn;
                            pn.exp = eqv;
                            pn.bases.push_back(pb);
                            pnew.push_back(pn);
                        }
                    } else {
                        // Fallback: keep as a new pending power with exp 0 sum;
                        // should not occur for numeric bases (no factor added).
                    }
                }
            }
        }

        num_rat.insert(num_rat.end(), grow.begin(), grow.end());
        ++i;
    }

    // Combine bases that share the same exponent.
    std::vector<std::pair<Q, ExprPtr> > pnew_exprs;
    for (std::size_t n = 0; n < pnew.size(); ++n) {
        ExprPtr product = mul(pnew[n].bases);
        pnew_exprs.push_back(std::make_pair(pnew[n].exp, product));
    }

    // ---- symbolic powers (c_powers) part 2 ---------------------------------
    std::vector<ExprPtr> sym_factors;
    std::vector<std::pair<ExprPtr, ExprPtr> > pending =
        gather_powers(c_powers, true);
    for (int iter = 0; iter < 2; ++iter) {
        // Upstream c_part.append(p) keeps p as a separate factor.  Bases are
        // not merged again here; after Pow evaluation we only retry _gather
        // if a base changed and now collides with another base.
        bool changed = false;
        std::vector<std::pair<ExprPtr, ExprPtr> > next_pending;
        std::vector<ExprPtr> next_factors;
        for (std::size_t k = 0; k < pending.size(); ++k) {
            const ExprPtr& b = pending[k].first;
            const ExprPtr& e = pending[k].second;
            if (e->is_Rational() && detail::rat_is_zero(e)) {
                continue;
            }
            ExprPtr p;
            bool e_one = e->is_Integer() && detail::rat_is_one(e);
            if (e_one && b->is_Number()) {
                acc = detail::nv_mul(acc, detail::nv_from_expr(b));
                continue;
            }
            p = e_one ? b : Pow::make(b, e);
            if (p->is_Number()) {
                acc = detail::nv_mul(acc, detail::nv_from_expr(p));
                continue;
            }
            ExprPtr nb = b;
            ExprPtr ne = e;
            if (p->is_Pow() && !b->is_Pow()) {
                const ExprPtr& pb = p->args()[0];
                const ExprPtr& pe = p->args()[1];
                if (!eq(pb, b)) {
                    changed = true;
                    nb = pb;
                    ne = pe;
                }
            }
            next_pending.push_back(std::make_pair(nb, ne));
            next_factors.push_back(p);
        }

        bool duplicate_base = false;
        for (std::size_t i = 0; i < next_pending.size() && !duplicate_base; ++i) {
            for (std::size_t j = i + 1; j < next_pending.size(); ++j) {
                if (eq(next_pending[i].first, next_pending[j].first)) {
                    duplicate_base = true;
                    break;
                }
            }
        }
        if (changed && duplicate_base && iter == 0) {
            pending = gather_powers(next_pending, false);
            continue;
        }
        sym_factors = next_factors;
        break;
    }

    // num_exp: numeric bases that share the exact same exponent combine,
    // e.g. 2**x*3**x -> 6**x, while 2**x*2**y remain two factors.
    if (!num_exp.empty()) {
        std::vector<std::pair<ExprPtr, std::vector<ExprPtr> > > inv_exp;
        for (std::size_t k = 0; k < num_exp.size(); ++k) {
            const ExprPtr& e = num_exp[k].second;
            if (e->is_Rational() && detail::rat_is_zero(e)) continue;
            bool found = false;
            for (std::size_t j = 0; j < inv_exp.size(); ++j) {
                if (eq(inv_exp[j].first, e)) {
                    inv_exp[j].second.push_back(num_exp[k].first);
                    found = true;
                    break;
                }
            }
            if (!found) {
                std::vector<ExprPtr> bases(1, num_exp[k].first);
                inv_exp.push_back(std::make_pair(e, bases));
            }
        }
        for (std::size_t j = 0; j < inv_exp.size(); ++j) {
            const ExprPtr combined_base = mul(inv_exp[j].second);
            const ExprPtr p = Pow::make(combined_base, inv_exp[j].first);
            if (p->is_Number()) {
                acc = detail::nv_mul(acc, detail::nv_from_expr(p));
            } else {
                sym_factors.push_back(p);
            }
        }
    }

    if (detail::nv_is_zero(acc)) {
        return zero();
    }

    std::vector<ExprPtr> factors = sym_factors;

    // ---- neg1e handling (lines 668-690 of mul.py) --------------------------
    if (!q_is_zero(neg1e)) {
        cpp_int n_floor;
        cpp_int rem;
        floor_divmod(neg1e.p, neg1e.q, n_floor, rem);
        if (is_odd(n_floor)) {
            acc = detail::nv_neg(acc);
        }
        if (neg1e.q == 2) {
            factors.push_back(imaginary_unit());
        } else if (rem != 0) {
            Q remq = q_make(rem, neg1e.q);
            bool joined = false;
            for (std::size_t n = 0; n < pnew_exprs.size(); ++n) {
                if (q_eq(pnew_exprs[n].first, remq)) {
                    ExprPtr b = pnew_exprs[n].second;
                    if (b->is_Number() && detail::numval_sign_expr(b) > 0) {
                        pnew_exprs[n].second = mul(std::vector<ExprPtr>{negative_one(), b});
                        joined = true;
                        break;
                    }
                }
            }
            if (!joined) {
                factors.push_back(
                    Pow::from_canonical_args(negative_one(), q_to_expr(remq)));
            }
        }
    }

    for (std::size_t n = 0; n < pnew_exprs.size(); ++n) {
        ExprPtr pn = Pow::make(pnew_exprs[n].second, q_to_expr(pnew_exprs[n].first));
        if (pn->is_Number()) {
            acc = detail::nv_mul(acc, detail::nv_from_expr(pn));
        } else {
            // c_part.extend([Pow(b, e) ...]) keeps a Mul result as one arg.
            factors.push_back(pn);
        }
    }

    if (detail::nv_is_zero(acc)) {
        return zero();
    }

    ExprPtr acc_expr = detail::nv_to_expr(acc);
    bool acc_is_one = detail::nv_is_one(acc);

    // sympy Mul.__new__: a numeric coefficient in front of a lone Add
    // distributes over that Add, e.g. 2*(x + 1) -> 2*x + 2.
    if (!acc_is_one && factors.size() == 1 && factors[0]->is_Add()) {
        const std::vector<ExprPtr>& add_args = factors[0]->args();
        std::vector<ExprPtr> distributed;
        distributed.reserve(add_args.size());
        for (std::size_t n = 0; n < add_args.size(); ++n) {
            distributed.push_back(mul(std::vector<ExprPtr>{acc_expr, add_args[n]}));
        }
        return add(distributed);
    }

    if (!acc_is_one) {
        factors.push_back(acc_expr);
    }

    if (factors.empty()) {
        return one();
    }
    if (factors.size() == 1) {
        return factors[0];
    }

    std::sort(factors.begin(), factors.end(), detail::BasicCompareLess());
    return Mul::from_canonical_args(factors);
}

}  // namespace

typedef detail::ExprVecCache MulCache;

MulCache& mul_cache() {
    static MulCache* cache = new MulCache("Mul");
    return *cache;
}

ExprPtr Mul::make(const std::vector<ExprPtr>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) throw BaseCoreError("Mul::make: null argument");
    }
    return detail::cached_expr(mul_cache(), args,
                               [&args]() { return mul_impl(args); });
}

ExprPtr mul(const std::vector<ExprPtr>& args) {
    return Mul::make(args);
}

ExprPtr mul(const ExprPtr& a, const ExprPtr& b) {
    return Mul::make(std::vector<ExprPtr>{a, b});
}

ExprPtr div(const ExprPtr& a, const ExprPtr& b) {
    return Mul::make(std::vector<ExprPtr>{a, Pow::make(b, negative_one())});
}

}  // namespace symcpp