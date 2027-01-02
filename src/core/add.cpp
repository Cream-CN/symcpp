// SymC++ core/add.cpp
// Follows sympy/core/add.py Add.__new__ / Add.flatten for the current slice.
// Coefficients are NumVal values so mixed Rational/Float terms combine with
// sympy's operator-dispatch precision rules.
#include "symcpp/core/add.hpp"

#include <algorithm>
#include <map>

#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "core/assumptions_internal.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/cache_internal.hpp"

namespace symcpp {

Add::Add(const std::vector<ExprPtr>& args) : Expr(args) {}

ExprPtr Add::from_canonical_args(const std::vector<ExprPtr>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) {
            throw BaseCoreError("Add::from_canonical_args: null argument");
        }
    }
    return ExprPtr(new Add(args));
}

namespace {

typedef detail::ExprVecCache AddCache;

AddCache& add_cache() {
    static AddCache* cache = new AddCache("Add");
    return *cache;
}

ExprPtr add_make_impl(const std::vector<ExprPtr>& args) {
    detail::NumVal constant = detail::nv_zero();

    // Group like terms in sympy's Basic.compare order (upstream uses a
    // hash dict; Basic.compare is the structural total order Add args are
    // sorted by anyway).  Using default_sort_key here instead rebuilds the
    // full key for every map comparison, which dominates expand() on large
    // sums.
    std::map<ExprPtr, detail::NumVal, detail::BasicCompareLess> like;

    // Add.flatten iterates `for o in seq` while doing `seq.extend(o_args)`
    // for nested Adds: nested terms are appended to the end of the work list
    // instead of being visited depth-first.  The order matters for Float
    // accumulation (`coeff += o`, `terms[s] += c`).
    std::vector<ExprPtr> seq(args.begin(), args.end());
    bool zoo_seen = false;
    for (std::size_t idx = 0; idx < seq.size(); ++idx) {
        const ExprPtr& f = seq[idx];
        if (f->is_Add()) {
            const std::vector<ExprPtr>& nested = f->args();
            seq.insert(seq.end(), nested.begin(), nested.end());
            continue;
        }
        if (f->is_ComplexInfinity()) {
            if (zoo_seen) {
                // zoo + zoo == nan upstream; NaN is not part of this slice.
                throw BaseCoreError("Add: NaN result is not supported in this slice");
            }
            zoo_seen = true;
            continue;
        }
        if (f->is_Number()) {
            // coeff += o
            constant = detail::nv_add(constant, detail::nv_from_expr(f));
            continue;
        }
        ExprPtr coeff = one();
        ExprPtr rest = f;
        if (f->is_Mul()) {
            std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(f);
            coeff = cm.first;
            rest = cm.second;
        }
        const detail::NumVal b = detail::nv_from_expr(coeff);
        std::map<ExprPtr, detail::NumVal, detail::BasicCompareLess>::iterator it = like.find(rest);
        if (it == like.end()) {
            like[rest] = b;
        } else {
            // terms[s] = terms.get(s, S.Zero) + c
            it->second = detail::nv_add(it->second, b);
        }
    }

    std::vector<ExprPtr> terms;
    for (std::map<ExprPtr, detail::NumVal, detail::BasicCompareLess>::const_iterator it =
             like.begin();
         it != like.end(); ++it) {
        // if c.is_zero: continue
        if (detail::nv_is_zero(it->second)) {
            continue;
        }
        // elif c is S.One: newseq.append(s); else: Mul(c, s)
        if (detail::nv_is_one(it->second)) {
            terms.push_back(it->first);
        } else {
            ExprPtr c = detail::nv_to_expr(it->second);
            if (it->first->is_Add()) {
                // sympy Add.flatten: elif s.is_Add:
                //     newseq.append(Mul(c, s, evaluate=False))
                // Keep the raw Mul so later Add rebuilds do not distribute
                // a coefficient that was intentionally kept factored (e.g.
                // collect_const's 2*(x + y) term).
                std::vector<ExprPtr> raw{c, it->first};
                std::sort(raw.begin(), raw.end(), detail::BasicCompareLess());
                terms.push_back(Mul::from_canonical_args(raw));
            } else {
                terms.push_back(mul(std::vector<ExprPtr>{c, it->first}));
            }
        }
    }

    if (!detail::nv_is_zero(constant)) {
        terms.push_back(detail::nv_to_expr(constant));
    }

    if (zoo_seen) {
        // Add.flatten keeps zoo as the coefficient slot-0, filtering terms
        // that are finite with a known extended_real status.
        const detail::FactIds& f = detail::fact_ids();
        std::vector<ExprPtr> kept;
        for (std::size_t i = 0; i < terms.size(); ++i) {
            const bool finite =
                detail::ask_fact(*terms[i], f.finite) == Tri_True;
            const bool ext_real_known =
                detail::ask_fact(*terms[i], f.extended_real) != Tri_Unknown;
            if (finite && ext_real_known) continue;
            kept.push_back(terms[i]);
        }
        std::sort(kept.begin(), kept.end(), detail::BasicCompareLess());
        if (kept.empty()) {
            return zoo();
        }
        std::vector<ExprPtr> result;
        result.push_back(zoo());
        result.insert(result.end(), kept.begin(), kept.end());
        return Add::from_canonical_args(result);
    }

    if (terms.empty()) {
        return zero();
    }
    if (terms.size() == 1) {
        return terms[0];
    }
    std::sort(terms.begin(), terms.end(), detail::BasicCompareLess());
    return Add::from_canonical_args(terms);
}

}  // namespace

ExprPtr Add::make(const std::vector<ExprPtr>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) throw BaseCoreError("Add::make: null argument");
    }
    return detail::cached_expr(add_cache(), args,
                               [&args]() { return add_make_impl(args); });
}
ExprPtr add(const std::vector<ExprPtr>& args) {
    return Add::make(args);
}

ExprPtr add(const ExprPtr& a, const ExprPtr& b) {
    return Add::make(std::vector<ExprPtr>{a, b});
}

ExprPtr sub(const ExprPtr& a, const ExprPtr& b) {
    return Add::make(std::vector<ExprPtr>{a, mul(std::vector<ExprPtr>{negative_one(), b})});
}

}  // namespace symcpp