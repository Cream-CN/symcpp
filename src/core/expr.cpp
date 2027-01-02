// SymC++ core/expr.cpp
// Ordered terms/factors and default_sort_key, following sympy/core/expr.py
// and sympy/core/sorting.py.
#include "symcpp/core/expr.hpp"

#include <algorithm>
#include <map>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {

Expr::Expr(std::vector<ExprPtr> args) : Basic(std::move(args)) {}
Expr::~Expr() {}

namespace detail {

std::pair<ExprPtr, ExprPtr> as_coeff_mul(const ExprPtr& e) {
    if (e->is_Mul()) {
        const std::vector<ExprPtr>& a = e->args();
        if (!a.empty() && a[0]->is_Number()) {
            if (a.size() == 2) {
                return std::make_pair(a[0], a[1]);
            }
            std::vector<ExprPtr> rest(a.begin() + 1, a.end());
            return std::make_pair(a[0], Mul::from_canonical_args(rest));
        }
    }
    return std::make_pair(one(), e);
}

namespace {

std::string number_str(const ExprPtr& e) {
    if (e->is_Float()) {
        // str(Float) == sstr(Float) at print level 1: full precision digits,
        // strip_zeros=False, with sympy's leading ".0" / "+" fixups.
        const detail::FloatData& d = detail::float_data(e);
        const long long dps = d.prec < 5 ? 0 : detail::prec_to_dps(d.prec);
        std::string rv = detail::to_str(d.mpf, dps, false);
        if (rv.compare(0, 3, "-.0") == 0) {
            rv = "-0." + rv.substr(3);
        } else if (rv.compare(0, 2, ".0") == 0) {
            rv = "0." + rv.substr(2);
        }
        if (!rv.empty() && rv[0] == '+') rv = rv.substr(1);
        return rv;
    }
    const Rational& r = static_cast<const Rational&>(*e);
    if (r.q_str() == "1") {
        return r.p_str();
    }
    return r.p_str() + "/" + r.q_str();
}

// The four components of sympy Expr.sort_key():
// (class_key, (len(args), args_keys), exp.sort_key(), coeff).
struct KeyInfo {
    int ck0;
    int ck1;
    std::string ckname;
    bool atom_args;
    std::vector<std::string> str_args;
    std::vector<ExprPtr> expr_args;
    ExprPtr exp;
    ExprPtr coeff;
};

KeyInfo make_key_info(const ExprPtr& e) {
    KeyInfo k;
    k.atom_args = false;
    k.exp = one();
    k.coeff = one();

    if (e->is_Number()) {
        k.ck0 = 1;
        k.ck1 = 0;
        k.ckname = "Number";
        k.coeff = e;
        return k;
    }

    ExprPtr core = e;
    if (e->is_Mul()) {
        const std::vector<ExprPtr>& a = e->args();
        if (!a.empty() && a[0]->is_Number()) {
            k.coeff = a[0];
            if (a.size() == 2) {
                core = a[1];
            } else {
                std::vector<ExprPtr> rest(a.begin() + 1, a.end());
                core = Mul::from_canonical_args(rest);
            }
        }
    }

    if (core->is_Pow()) {
        const Pow& p = static_cast<const Pow&>(*core);
        k.exp = p.exp();
        core = p.base();
    }

    if (core->is_Number()) {
        k.ck0 = 1;
        k.ck1 = 0;
        k.ckname = "Number";
        k.atom_args = true;
        k.str_args.push_back(number_str(core));
        return k;
    }
    if (core->is_Symbol()) {
        k.ck0 = 2;
        k.ck1 = 0;
        k.ckname = "Symbol";
        k.atom_args = true;
        k.str_args.push_back(static_cast<const Symbol&>(*core).name());
        return k;
    }
    if (core->is_ImaginaryUnit()) {
        k.ck0 = 2;
        k.ck1 = 0;
        k.ckname = "ImaginaryUnit";
        k.atom_args = true;
        k.str_args.push_back("I");
        return k;
    }

    std::tuple<int, int, std::string> ck = core->class_key();
    k.ck0 = std::get<0>(ck);
    k.ck1 = std::get<1>(ck);
    k.ckname = std::get<2>(ck);
    if (core->is_Add()) {
        k.expr_args = as_ordered_terms(core);
    } else if (core->is_Mul()) {
        k.expr_args = as_ordered_factors(core);
    } else {
        k.expr_args = core->args();
    }
    return k;
}

int cmp_str(const std::string& a, const std::string& b) {
    if (a == b) return 0;
    return a < b ? -1 : 1;
}

int cmp_int(int a, int b) { return (a > b) - (a < b); }

}  // namespace

int sort_key_cmp(const ExprPtr& a, const ExprPtr& b) {
    if (eq(a, b)) {
        return 0;
    }
    KeyInfo ka = make_key_info(a);
    KeyInfo kb = make_key_info(b);

    int c = cmp_int(ka.ck0, kb.ck0);
    if (c != 0) return c;
    c = cmp_int(ka.ck1, kb.ck1);
    if (c != 0) return c;
    c = cmp_str(ka.ckname, kb.ckname);
    if (c != 0) return c;

    // args tuple: (len, tuple(keys))
    if (ka.atom_args != kb.atom_args) {
        return ka.atom_args ? 1 : -1;
    }
    if (ka.atom_args) {
        c = cmp_int(static_cast<int>(ka.str_args.size()), static_cast<int>(kb.str_args.size()));
        if (c != 0) return c;
        for (std::size_t i = 0; i < ka.str_args.size(); ++i) {
            c = cmp_str(ka.str_args[i], kb.str_args[i]);
            if (c != 0) return c;
        }
    } else {
        c = cmp_int(static_cast<int>(ka.expr_args.size()),
                    static_cast<int>(kb.expr_args.size()));
        if (c != 0) return c;
        for (std::size_t i = 0; i < ka.expr_args.size(); ++i) {
            c = sort_key_cmp(ka.expr_args[i], kb.expr_args[i]);
            if (c != 0) return c;
        }
    }

    // exponent key
    c = sort_key_cmp(ka.exp, kb.exp);
    if (c != 0) return c;

    // coefficient (a Number: Integer/Rational/Float; sympy compares the
    // coeff sort-key entries numerically, e.g. Float(1.0) and Integer(1)
    // compare equal here even though == is False)
    int rc = numval_cmp_expr(ka.coeff, kb.coeff);
    if (rc != 0) return rc;
    return 0;
}

}  // namespace detail

std::vector<ExprPtr> as_ordered_factors(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("as_ordered_factors: null expression");
    if (!expr->is_Mul()) {
        return std::vector<ExprPtr>(1, expr);
    }
    std::vector<ExprPtr> factors = expr->args();
    std::stable_sort(factors.begin(), factors.end(),
                     [](const ExprPtr& a, const ExprPtr& b) {
                         return detail::sort_key_cmp(a, b) < 0;
                     });
    return factors;
}

namespace {

struct RawTerm {
    ExprPtr term;
    ExprPtr re;
    ExprPtr im;
    std::map<ExprPtr, detail::cpp_int, detail::SortKeyLess> exps;
};

struct TermInfo {
    ExprPtr term;
    ExprPtr re;
    ExprPtr im;
    std::vector<detail::cpp_int> monom;
};

}  // namespace

std::vector<ExprPtr> as_ordered_terms(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("as_ordered_terms: null expression");
    if (!expr->is_Add()) {
        return std::vector<ExprPtr>(1, expr);
    }

    std::vector<RawTerm> raws;
    std::map<ExprPtr, bool, detail::SortKeyLess> gens_set;

    const std::vector<ExprPtr>& terms = expr->args();
    for (std::size_t ti = 0; ti < terms.size(); ++ti) {
        const ExprPtr& term = terms[ti];
        RawTerm raw;
        raw.term = term;
        ExprPtr coeff = one();

        std::vector<ExprPtr> factors;
        if (term->is_Number()) {
            coeff = term;
        } else if (term->is_Mul()) {
            const std::vector<ExprPtr>& ma = term->args();
            if (!ma.empty() && ma[0]->is_Number()) {
                coeff = ma[0];
                factors.assign(ma.begin() + 1, ma.end());
            } else {
                factors = ma;
            }
        } else {
            factors.push_back(term);
        }

        int nI = 0;
        for (std::size_t fi = 0; fi < factors.size(); ++fi) {
            const ExprPtr& f = factors[fi];
            if (f->is_ImaginaryUnit()) {
                ++nI;
                continue;
            }
            ExprPtr base = f;
            detail::cpp_int e = 1;
            if (f->is_Exp() && f->args()[0]->is_Integer()) {
                // ExpBase.as_base_exp: exp(n) -> (E, n) for integer n;
                // non-integer exponents stay as the generator exp(...).
                base = exp1();
                e = detail::rat_data(f->args()[0]).p;
            } else if (f->is_Pow() && f->args()[1]->is_Integer()) {
                base = f->args()[0];
                e = detail::rat_data(f->args()[1]).p;
            }
            raw.exps[base] += e;
            gens_set[base] = true;
        }
        if (nI > 1) {
            raw.exps[imaginary_unit()] += nI;
            gens_set[imaginary_unit()] = true;
        }
        if (nI == 1) {
            raw.re = zero();
            raw.im = coeff;
        } else {
            raw.re = coeff;
            raw.im = zero();
        }
        raws.push_back(raw);
    }

    // Generators: symbols first (by default_sort_key), then everything else.
    std::vector<ExprPtr> gens;
    for (std::map<ExprPtr, bool, detail::SortKeyLess>::const_iterator it = gens_set.begin();
         it != gens_set.end(); ++it) {
        gens.push_back(it->first);
    }
    std::stable_sort(gens.begin(), gens.end(),
                     [](const ExprPtr& a, const ExprPtr& b) {
                         bool sa = a->is_Symbol();
                         bool sb = b->is_Symbol();
                         if (sa != sb) return sa;
                         return detail::sort_key_cmp(a, b) < 0;
                     });

    std::map<ExprPtr, std::size_t, detail::SortKeyLess> index;
    for (std::size_t i = 0; i < gens.size(); ++i) {
        index[gens[i]] = i;
    }

    std::vector<TermInfo> infos;
    infos.reserve(raws.size());
    for (std::size_t i = 0; i < raws.size(); ++i) {
        TermInfo info;
        info.term = raws[i].term;
        info.re = raws[i].re;
        info.im = raws[i].im;
        info.monom.assign(gens.size(), detail::cpp_int(0));
        for (std::map<ExprPtr, detail::cpp_int, detail::SortKeyLess>::const_iterator it =
                 raws[i].exps.begin();
             it != raws[i].exps.end(); ++it) {
            info.monom[index[it->first]] += it->second;
        }
        infos.push_back(info);
    }

    // sympy Expr.as_terms() + _parse_order(): monomial order (lex) descending,
// then coefficient key ((bool(im), im), (re, im)).
    std::stable_sort(infos.begin(), infos.end(), [](const TermInfo& a, const TermInfo& b) {
        for (std::size_t i = 0; i < a.monom.size(); ++i) {
            if (a.monom[i] != b.monom[i]) {
                return a.monom[i] > b.monom[i];
            }
        }
        bool aim = !detail::numval_is_zero_expr(a.im);
        bool bim = !detail::numval_is_zero_expr(b.im);
        if (aim != bim) return !aim;
        if (aim) {
            int c = detail::numval_cmp_expr(a.im, b.im);
            if (c != 0) return c < 0;
        }
        int c = detail::numval_cmp_expr(a.re, b.re);
        if (c != 0) return c < 0;
        return detail::numval_cmp_expr(a.im, b.im) < 0;
    });

    std::vector<ExprPtr> result;
    result.reserve(infos.size());
    for (std::size_t i = 0; i < infos.size(); ++i) {
        result.push_back(infos[i].term);
    }
    return result;
}

}  // namespace symcpp