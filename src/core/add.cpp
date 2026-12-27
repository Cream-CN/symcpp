// SymC++ core/add.cpp
// Follows sympy/core/add.py Add.__new__ for the first slice.
#include "symcpp/core/add.hpp"

#include <algorithm>
#include <functional>
#include <map>

#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "core/internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {

Add::Add(const std::vector<ExprPtr>& args) : Expr(args) {}

ExprPtr Add::from_canonical_args(const std::vector<ExprPtr>& args) {
    return ExprPtr(new Add(args));
}

namespace {

struct Rat {
    detail::cpp_int p;
    detail::cpp_int q;
};

void rat_add_inplace(Rat& a, const Rat& b) {
    // a += b, reduced after every step to keep growth bounded.
    detail::cpp_int p = a.p * b.q + b.p * a.q;
    detail::cpp_int q = a.q * b.q;
    if (p == 0) {
        a.p = 0;
        a.q = 1;
        return;
    }
    detail::cpp_int g = detail::gcd_int(p, q);
    a.p = p / g;
    a.q = q / g;
}

}  // namespace

ExprPtr Add::make(const std::vector<ExprPtr>& args) {
    Rat constant;
    constant.p = 0;
    constant.q = 1;

    std::map<ExprPtr, Rat, detail::SortKeyLess> like;

    std::function<void(const ExprPtr&)> visit = [&](const ExprPtr& f) {
        if (f->is_Add()) {
            const std::vector<ExprPtr>& nested = f->args();
            for (std::size_t i = 0; i < nested.size(); ++i) {
                visit(nested[i]);
            }
            return;
        }
        if (f->is_Number()) {
            Rat b;
            b.p = detail::rat_data(f).p;
            b.q = detail::rat_data(f).q;
            rat_add_inplace(constant, b);
            return;
        }
        ExprPtr coeff = one();
        ExprPtr rest = f;
        if (f->is_Mul()) {
            std::pair<ExprPtr, ExprPtr> cm = detail::as_coeff_mul(f);
            coeff = cm.first;
            rest = cm.second;
        }
        Rat b;
        b.p = detail::rat_data(coeff).p;
        b.q = detail::rat_data(coeff).q;
        std::map<ExprPtr, Rat, detail::SortKeyLess>::iterator it = like.find(rest);
        if (it == like.end()) {
            like[rest] = b;
        } else {
            rat_add_inplace(it->second, b);
        }
    };

    for (std::size_t i = 0; i < args.size(); ++i) {
        visit(args[i]);
    }

    std::vector<ExprPtr> terms;
    for (std::map<ExprPtr, Rat, detail::SortKeyLess>::const_iterator it = like.begin();
         it != like.end(); ++it) {
        if (it->second.p == 0) {
            continue;
        }
        ExprPtr c = detail::make_rat(it->second.p, it->second.q);
        if (detail::rat_is_one(c)) {
            terms.push_back(it->first);
        } else {
            terms.push_back(mul(std::vector<ExprPtr>{c, it->first}));
        }
    }

    if (constant.p != 0) {
        terms.push_back(detail::make_rat(constant.p, constant.q));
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