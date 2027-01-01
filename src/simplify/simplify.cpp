// SymC++ simplify/simplify.cpp
// Port of logcombine(), inversecombine(), signsimp() and clear_coefficients()
// from sympy/simplify/simplify.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice boundaries (recorded in docs/symcpp-mapping.md):
//  * logcombine implements the full bottom-up Add/Mul collector, including
//    force=True, multi-log collapse, coefficient exponentiation and
//    opposite-key division, over core nodes Symbol, exact Rational, Add, Mul,
//    Pow, exp and log.  The leading upstream Mul branch using _unevaluated_Mul
//    on a Rational*Add factor is unreachable for canonical (always evaluated)
//    Mul nodes and is not needed here.  Upstream passes evaluate=False to
//    log() inside the collector; the core has no evaluate flag, so evaluated
//    log::make() is used (possible difference is limited to arguments that
//    log's own eager rules rewrite).
//  * inversecombine implements the log/exp/E inverse pairs available in the
//    current core; trigonometric/hyperbolic inverse pairs do not exist yet.
//  * _bottom_up rebuilds Add/Mul/Pow/exp/log nodes; other function-like nodes
//    are kept as-is (their arguments are not traversed), matching the slice
//    boundary used by powsimp deep=True.
//  * signsimp implements default evaluate=True; evaluate=False needs an
//    unevaluated Mul(-1, Add) marker that is not part of the public core.
//    Mul/Pow sign choices use could_extract_minus_sign() over Number/Add/Mul;
//    traversal rebuilds Add/Mul/Pow/exp/log and the factorial/binomial family.
#include "symcpp/simplify/simplify.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/simplify/radsimp.hpp"
#include "core/internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {

namespace {

bool is_one_expr(const ExprPtr& e) {
    return detail::is_rational_expr(e) && detail::rat_is_one(e);
}

ExprPtr negate_expr(const ExprPtr& e) { return mul(negative_one(), e); }

ExprPtr mul_all(const std::vector<ExprPtr>& factors) {
    if (factors.empty()) return one();
    if (factors.size() == 1) return factors[0];
    return Mul::make(factors);
}

// sympy.core.sorting._node_count / _nodes.
double node_count(const ExprPtr& e) {
    if (e->kind() == NodeKind_Float) return 0.5;
    double n = 1.0;
    for (const ExprPtr& a : e->args()) n += node_count(a);
    return n;
}

// sympy.core.sorting.ordered: node count first, then default_sort_key.
struct OrderedLess {
    bool operator()(const ExprPtr& a, const ExprPtr& b) const {
        double na = node_count(a);
        double nb = node_count(b);
        if (na != nb) return na < nb;
        return detail::sort_key_cmp(a, b) < 0;
    }
};

// sympy.core.function._coeff_isneg.
bool coeff_is_neg(const ExprPtr& e) {
    ExprPtr lead = e;
    if (e->is_Mul()) {
        if (e->args().empty()) return false;
        lead = e->args()[0];
    }
    if (!lead->is_Number()) return false;
    return ask(lead, "extended_negative") == Tri_True;
}

// sympy.core.function.count_ops(expr) (visual=False) restricted to the node
// kinds available in this slice.  Used by logcombine to pick which of two
// opposite coefficient keys goes into the numerator of a combined log.
int count_ops(const ExprPtr& e) {
    if (!e) return 0;
    if (detail::is_rational_expr(e)) {
        if (is_one_expr(e)) return 0;
        const detail::RatData& d = detail::rat_data(e);
        int ops = 0;
        if (d.p < 0) ++ops;
        if (d.q != 1) ++ops;
        return ops;
    }
    if (e->is_Mul()) {
        ExprPtr a = e;
        int ops = 0;
        if (coeff_is_neg(a)) {
            ++ops;
            if (eq(a->args()[0], negative_one())) {
                std::vector<ExprPtr> rest(a->args().begin() + 1,
                                          a->args().end());
                a = mul_all(rest);
            } else {
                a = negate_expr(a);
            }
        }
        std::pair<ExprPtr, ExprPtr> nd = fraction(a, true);
        const ExprPtr& n = nd.first;
        const ExprPtr& d = nd.second;
        if (n->kind() == NodeKind_Integer) {
            ++ops;  // DIV
            if (detail::rat_sign(n) < 0) ++ops;  // NEG
            return ops + count_ops(d);
        }
        if (!is_one_expr(d)) {
            if (d->kind() != NodeKind_Integer) {
                ops += count_ops(d);
            }
            ++ops;  // DIV
            return ops + count_ops(n);
        }
        if (a->is_Exp1()) return ops + 1;  // EXP
        if (a->is_Pow()) {
            ++ops;  // POW
            return ops + count_ops(a->args()[0]) +
                   count_ops(a->args()[1]);
        }
        if (a->is_Exp() || a->is_Log()) {
            ++ops;  // function operation
            return ops + count_ops(a->args()[0]);
        }
        if (a->is_Mul()) {
            ops += static_cast<int>(a->args().size()) - 1;  // MUL * (n-1)
            for (const ExprPtr& child : a->args()) {
                ops += count_ops(child);
            }
            return ops;
        }
        if (a->is_Atom() || a->is_Symbol()) return ops;
        for (const ExprPtr& child : a->args()) ops += count_ops(child);
        return ops;
    }
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        if (args.empty()) return 0;
        std::size_t n = args.size();
        bool all_neg = true;
        for (const ExprPtr& ai : args) {
            bool neg = coeff_is_neg(ai);
            if (!neg) all_neg = false;
        }
        // Python records one op per separator (n-1), adds NEG when every
        // term is negative, and the special `SUB - ADD` correction for a
        // leading negative term has zero net coefficient sum.
        int ops = all_neg ? static_cast<int>(n) : static_cast<int>(n) - 1;
        for (const ExprPtr& ai : args) {
            if (coeff_is_neg(ai)) {
                ops += count_ops(negate_expr(ai));
            } else {
                ops += count_ops(ai);
            }
        }
        return ops;
    }
    if (e->is_Pow()) {
        if (eq(e->args()[1], negative_one())) {
            return 1 + count_ops(e->args()[0]);  // DIV
        }
        if (e->args()[0]->is_Exp1()) {
            return 1 + count_ops(e->args()[1]);  // EXP
        }
        return 1 + count_ops(e->args()[0]) + count_ops(e->args()[1]);
    }
    if (e->is_Exp1()) return 1;
    if (e->is_Exp() || e->is_Log()) return 1 + count_ops(e->args()[0]);
    if (e->is_Atom()) return 0;
    int ops = 1;  // other function-like node: one operation + children
    for (const ExprPtr& child : e->args()) ops += count_ops(child);
    return ops;
}

// logcombine's gooda() and goodlog() predicates.
bool gooda(const ExprPtr& a, bool force) {
    if (eq(a, negative_one())) return false;
    Tri er = ask(a, "extended_real");
    if (er == Tri_True) return true;
    return force && er != Tri_False;
}

bool goodlog(const ExprPtr& l, bool force) {
    const ExprPtr& a = l->args()[0];
    if (ask(a, "positive") == Tri_True) return true;
    return force && ask(a, "nonpositive") != Tri_False;
}

bool has_log_factor(const ExprPtr& term) {
    for (const ExprPtr& ai : term->args()) {
        if (ai->is_Log()) return true;
    }
    return false;
}

struct LogTerm {
    std::vector<ExprPtr> co;
    ExprPtr lg;
};

struct LogEntry {
    ExprPtr key;
    std::vector<LogTerm> terms;
};

struct MultiLog {
    std::vector<ExprPtr> ot;
    std::vector<ExprPtr> co;
    std::vector<ExprPtr> lo;
};

void append_log_entry(std::vector<LogEntry>& entries, const ExprPtr& key,
                      const LogTerm& term) {
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (eq(entries[i].key, key)) {
            entries[i].terms.push_back(term);
            return;
        }
    }
    LogEntry entry;
    entry.key = key;
    entry.terms.push_back(term);
    entries.push_back(entry);
}

// The inner f(rv) of logcombine.
ExprPtr logcombine_node(const ExprPtr& rv, bool force) {
    if (!rv->is_Add() && !rv->is_Mul()) return rv;

    std::vector<ExprPtr> terms;
    if (rv->is_Add()) {
        terms = rv->args();
    } else {
        terms.push_back(rv);
    }

    std::vector<ExprPtr> other;
    std::vector<LogEntry> log1;
    std::vector<MultiLog> logs;

    for (const ExprPtr& a : terms) {
        if (a->is_Log() && goodlog(a, force)) {
            LogTerm lt;
            lt.lg = a;
            append_log_entry(log1, one(), lt);
        } else if (!a->is_Mul() || !has_log_factor(a)) {
            other.push_back(a);
        } else {
            std::vector<ExprPtr> ot;
            std::vector<ExprPtr> co;
            std::vector<ExprPtr> lo;
            for (const ExprPtr& ai : a->args()) {
                if (detail::is_rational_expr(ai) && detail::rat_sign(ai) < 0) {
                    ot.push_back(negative_one());
                    co.push_back(negate_expr(ai));
                } else if (ai->is_Log() && goodlog(ai, force)) {
                    lo.push_back(ai);
                } else if (gooda(ai, force)) {
                    co.push_back(ai);
                } else {
                    ot.push_back(ai);
                }
            }
            if (lo.size() > 1) {
                MultiLog ml;
                ml.ot = ot;
                ml.co = co;
                ml.lo = lo;
                logs.push_back(ml);
            } else if (!lo.empty()) {
                LogTerm lt;
                lt.co = co;
                lt.lg = lo[0];
                append_log_entry(log1, mul_all(ot), lt);
            } else {
                other.push_back(a);
            }
        }
    }

    // If there is only one log in other, put it with the good logs.
    if (other.size() == 1 && other[0]->is_Log()) {
        ExprPtr single = other[0];
        other.clear();
        LogTerm lt;
        lt.lg = single;
        append_log_entry(log1, one(), lt);
    }
    // Upstream's early-return test is effectively true only when both
    // containers are empty (its `log1[k][0] == []` clause never matches a
    // (co, log) pair), so mirror that effective behaviour.
    if (logs.empty() && log1.empty()) return rv;

    // Collapse multi-logs as far as possible in a canonical order.
    for (const MultiLog& ml : logs) {
        std::vector<ExprPtr> l = ml.lo;
        std::sort(l.begin(), l.end(), OrderedLess());
        ExprPtr e = log::make(pow(l[0]->args()[0], mul_all(ml.co)));
        for (std::size_t i = 1; i < l.size(); ++i) {
            e = log::make(pow(l[i]->args()[0], e));
        }
        ExprPtr c = mul_all(ml.ot);
        if (e->is_Log()) {
            LogTerm lt;
            lt.lg = e;
            append_log_entry(log1, c, lt);
        } else {
            other.push_back(mul_all({c, e}));
        }
    }

    // Logs that have the same coefficient can multiply.
    for (std::size_t i = 0; i < log1.size(); ++i) {
        std::vector<ExprPtr> factors;
        factors.reserve(log1[i].terms.size());
        for (const LogTerm& lt : log1[i].terms) {
            const ExprPtr& base = lt.lg->args()[0];
            factors.push_back(pow(base, mul_all(lt.co)));
        }
        ExprPtr product = mul_all(factors);
        ExprPtr combined = logcombine(product, force);
        ExprPtr newlog = log::make(combined);
        log1[i].terms.clear();
        LogTerm lt;
        lt.lg = newlog;
        log1[i].terms.push_back(lt);
    }

    // Logs that have oppositely signed coefficients can divide.
    std::vector<bool> alive(log1.size(), true);
    std::vector<std::size_t> order(log1.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(),
              [&log1](std::size_t ia, std::size_t ib) {
                  return OrderedLess()(log1[ia].key, log1[ib].key);
              });
    for (std::size_t pos = 0; pos < order.size(); ++pos) {
        std::size_t idx = order[pos];
        if (!alive[idx]) continue;
        const ExprPtr k = log1[idx].key;
        const ExprPtr negk = negate_expr(k);
        int idxneg = -1;
        for (std::size_t j = 0; j < log1.size(); ++j) {
            if (alive[j] && eq(log1[j].key, negk)) {
                idxneg = static_cast<int>(j);
                break;
            }
        }
        if (idxneg >= 0) {
            std::size_t in = idx;
            std::size_t idn = static_cast<std::size_t>(idxneg);
            ExprPtr numKey = k;
            ExprPtr denKey = negk;
            if (count_ops(numKey) > count_ops(denKey)) {
                std::swap(in, idn);
                std::swap(numKey, denKey);
            }
            ExprPtr numLog = log1[in].terms[0].lg;
            ExprPtr denLog = log1[idn].terms[0].lg;
            alive[in] = false;
            alive[idn] = false;
            ExprPtr ratio =
                div(numLog->args()[0], denLog->args()[0]);
            ExprPtr lg = log::make(ratio);
            other.push_back(mul_all({numKey, lg}));
        } else {
            alive[idx] = false;
            ExprPtr lg = log1[idx].terms[0].lg;
            other.push_back(mul_all({k, lg}));
        }
    }

    return Add::make(other);
}

// The inner f(rv) of inversecombine.
ExprPtr inversecombine_node(const ExprPtr& rv, bool) {
    ExprPtr result = rv;
    if (result->is_Log()) {
        const ExprPtr& arg = result->args()[0];
        if (arg->is_Exp()) {
            return arg->args()[0];
        }
        if (arg->is_Pow() && arg->args()[0]->is_Exp1()) {
            return arg->args()[1];
        }
    } else if (result->is_Exp()) {
        // exp is a Function with inverse log.
        const ExprPtr& arg = result->args()[0];
        if (arg->args().size() == 1 && arg->is_Log()) {
            return arg->args()[0];
        }
    }
    if (result->is_Pow() && result->args()[0]->is_Exp1() &&
        result->args()[1]->is_Log()) {
        return result->args()[1]->args()[0];
    }
    return result;
}

bool could_extract_minus_sign(const ExprPtr& e);

// sympy.core.expr.Expr.could_extract_minus_sign for the ported node kinds
// (Number, Mul, Add; all other expressions default to False).
bool could_extract_minus_sign(const ExprPtr& e) {
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        std::size_t negative_args = 0;
        for (const ExprPtr& a : args) {
            if (could_extract_minus_sign(a)) ++negative_args;
        }
        std::size_t positive_args = args.size() - negative_args;
        if (positive_args > negative_args) return false;
        if (positive_args < negative_args) return true;
        if (args.size() == 2) {
            const ExprPtr& a = args[0];
            const ExprPtr& b = args[1];
            bool a_num = expr_is_number(*a);
            bool b_num = expr_is_number(*b);
            if (a_num != b_num) {
                return could_extract_minus_sign(a_num ? b : a);
            }
        }
        return detail::sort_key_cmp(e, negate_expr(e)) < 0;
    }
    if (e->is_Mul()) {
        ExprPtr neg = negate_expr(e);
        if (eq(e, neg)) return false;  // e.g. zoo*x == -zoo*x
        if (e->args().empty()) return false;
        const ExprPtr& c = e->args()[0];
        return c->is_Number() &&
               ask(c, "extended_negative") == Tri_True;
    }
    if (e->is_Number()) {
        return ask(e, "extended_negative") == Tri_True;
    }
    return false;
}

// Default-evaluate signsimp: rewrite Add factors of Mul and Add bases of
// integer/rational Pow through their canonical sign choice, recursively.
ExprPtr signsimp_node(const ExprPtr& e) {
    if (e->is_Atom()) return e;
    if (e->is_Add()) {
        std::vector<ExprPtr> args;
        args.reserve(e->args().size());
        for (const ExprPtr& a : e->args()) {
            args.push_back(signsimp_node(a));
        }
        return Add::make(args);
    }
    if (e->is_Mul()) {
        std::vector<ExprPtr> factors;
        factors.reserve(e->args().size() + 1);
        bool flip = false;
        bool changed = false;
        for (const ExprPtr& a : e->args()) {
            ExprPtr f = signsimp_node(a);
            if (f->is_Add() && could_extract_minus_sign(f)) {
                f = negate_expr(f);
                flip = !flip;
            }
            if (!changed && !eq(f, a)) changed = true;
            factors.push_back(f);
        }
        if (!changed && !flip) return e;
        if (flip) factors.push_back(negative_one());
        return Mul::make(factors);
    }
    if (e->is_Pow()) {
        ExprPtr b = signsimp_node(e->args()[0]);
        ExprPtr ex = signsimp_node(e->args()[1]);
        if (b->is_Add() && could_extract_minus_sign(b) &&
            (ex->is_Integer() || ex->is_Rational())) {
            ExprPtr nb = negate_expr(b);
            // Unevaluated Mul(-1, nb) marker (canonical args order), letting
            // Pow dispatch extract the sign exactly as upstream's
            // Mul._from_args([-1, -a]) marker does.
            ExprPtr marker = Mul::from_canonical_args(
                std::vector<ExprPtr>{negative_one(), nb});
            return pow(marker, ex);
        }
        return pow(b, ex);
    }
    if (e->is_Exp()) {
        return exp::make(signsimp_node(e->args()[0]));
    }
    if (e->is_Log()) {
        return log::make(signsimp_node(e->args()[0]));
    }
    switch (e->kind()) {
        case NodeKind_Factorial:
            return factorial::make(signsimp_node(e->args()[0]));
        case NodeKind_Subfactorial:
            return subfactorial::make(signsimp_node(e->args()[0]));
        case NodeKind_Factorial2:
            return factorial2::make(signsimp_node(e->args()[0]));
        case NodeKind_RisingFactorial:
            return RisingFactorial::make(signsimp_node(e->args()[0]),
                                         signsimp_node(e->args()[1]));
        case NodeKind_FallingFactorial:
            return FallingFactorial::make(signsimp_node(e->args()[0]),
                                          signsimp_node(e->args()[1]));
        case NodeKind_Binomial:
            return binomial::make(signsimp_node(e->args()[0]),
                                  signsimp_node(e->args()[1]));
        default:
            return e;
    }
}

// ---------------------------------------------------------------------------
// clear_coefficients() helpers: default (radical=False, clear=True)
// Expr.as_content_primitive() over the ported core nodes, Add.primitive(),
// and as_coeff_Add(rational=True).
// ---------------------------------------------------------------------------

typedef boost::multiprecision::cpp_int simplify_cpp_int;

bool clear_expr_has_symbol(const ExprPtr& e) {
    if (e->is_Symbol()) return true;
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (clear_expr_has_symbol(args[i])) return true;
    }
    return false;
}

// sympy.core.mul._keep_coeff(coeff, factors, clear=True, sign=False) for the
// core node kinds.  An Add factor keeps the coefficient unevaluated as a
// canonical-argument Mul, matching SymPy's `Mul(coeff, factors,
// evaluate=False)`.
ExprPtr clear_keep_coeff(const ExprPtr& coeff, const ExprPtr& factors,
                         bool clear = true, bool sign = false) {
    if (!coeff->is_Number()) {
        if (factors->is_Number()) {
            return clear_keep_coeff(factors, coeff, clear, sign);
        }
        return mul(coeff, factors);
    }
    if (eq(factors, one())) return coeff;
    if (eq(coeff, one())) return factors;
    if (eq(coeff, negative_one()) && !sign) return negate_expr(factors);
    if (factors->is_Add()) {
        (void)clear;
        return Mul::from_canonical_args(
            std::vector<ExprPtr>{coeff, factors});
    }
    if (factors->is_Mul()) {
        std::vector<ExprPtr> margs = factors->args();
        if (!margs.empty() && margs[0]->is_Number()) {
            ExprPtr new_coeff = mul(margs[0], coeff);
            if (eq(new_coeff, one())) {
                margs.erase(margs.begin());
            } else {
                margs[0] = new_coeff;
            }
        } else {
            margs.insert(margs.begin(), coeff);
        }
        return Mul::from_canonical_args(margs);
    }
    return mul(coeff, factors);
}

std::pair<ExprPtr, ExprPtr> clear_as_coeff_mul(const ExprPtr& e) {
    if (e->is_Number()) return std::make_pair(e, one());
    if (e->is_Mul() && !e->args().empty() && e->args()[0]->is_Number()) {
        const std::vector<ExprPtr>& args = e->args();
        if (args.size() == 2) return std::make_pair(args[0], args[1]);
        std::vector<ExprPtr> rest(args.begin() + 1, args.end());
        return std::make_pair(args[0], Mul::from_canonical_args(rest));
    }
    return std::make_pair(one(), e);
}

std::pair<ExprPtr, ExprPtr> clear_as_coeff_add_default(const ExprPtr& e) {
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

std::pair<ExprPtr, ExprPtr> clear_as_coeff_add_rational(const ExprPtr& e) {
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        if (!args.empty() && args[0]->is_Number() &&
            args[0]->is_Rational()) {
            if (args.size() == 1) return std::make_pair(args[0], zero());
            std::vector<ExprPtr> rest(args.begin() + 1, args.end());
            return std::make_pair(args[0], Add::make(rest));
        }
        return std::make_pair(zero(), e);
    }
    if (e->is_Rational()) return std::make_pair(e, zero());
    return std::make_pair(zero(), e);
}

// sympy.core.add.Add.primitive() over exact rational coefficients.
std::pair<ExprPtr, ExprPtr> clear_add_primitive(const ExprPtr& e) {
    if (!e->is_Add()) return std::make_pair(one(), e);
    const std::vector<ExprPtr>& args = e->args();
    struct TermData {
        simplify_cpp_int p;
        simplify_cpp_int q;
        ExprPtr m;
    };
    std::vector<TermData> terms;
    terms.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& a = args[i];
        ExprPtr coeff;
        ExprPtr m;
        if (a->is_Number()) {
            if (a->is_Rational()) {
                coeff = a;
                m = one();
            } else {
                coeff = one();
                m = a;
            }
        } else if (a->is_Mul() && !a->args().empty() &&
                   a->args()[0]->is_Number() &&
                   a->args()[0]->is_Rational()) {
            const std::vector<ExprPtr>& fa = a->args();
            coeff = fa[0];
            if (fa.size() == 2) {
                m = fa[1];
            } else {
                std::vector<ExprPtr> rest(fa.begin() + 1, fa.end());
                m = Mul::from_canonical_args(rest);
            }
        } else {
            coeff = one();
            m = a;
        }
        simplify_cpp_int p = 0, q = 1;
        detail::rat_parts(coeff, p, q);
        TermData td;
        td.p = p;
        td.q = q;
        td.m = m;
        terms.push_back(td);
    }
    simplify_cpp_int ngcd = 0;
    simplify_cpp_int dlcm = 1;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        simplify_cpp_int pabs = terms[i].p < 0 ? -terms[i].p : terms[i].p;
        ngcd = detail::gcd_int(ngcd, pabs);
        simplify_cpp_int g = detail::gcd_int(dlcm, terms[i].q);
        dlcm = (dlcm / g) * terms[i].q;
    }
    if (ngcd == 0) ngcd = 1;
    if (ngcd == 1 && dlcm == 1) return std::make_pair(one(), e);
    std::vector<ExprPtr> prim_terms;
    prim_terms.reserve(terms.size());
    for (std::size_t i = 0; i < terms.size(); ++i) {
        simplify_cpp_int scale = (terms[i].p / ngcd) * (dlcm / terms[i].q);
        prim_terms.push_back(
            clear_keep_coeff(detail::make_int(scale), terms[i].m, true, false));
    }
    return std::make_pair(detail::make_rat(ngcd, dlcm),
                          Add::make(prim_terms));
}

std::pair<ExprPtr, ExprPtr> clear_content_primitive(const ExprPtr& e);

std::pair<ExprPtr, ExprPtr> clear_pow_content_primitive(const ExprPtr& e) {
    const ExprPtr& base = e->args()[0];
    const ExprPtr& exp = e->args()[1];
    std::pair<ExprPtr, ExprPtr> bcp = clear_content_primitive(base);
    ExprPtr b = clear_keep_coeff(bcp.first, bcp.second, true, false);
    std::pair<ExprPtr, ExprPtr> ecp = clear_content_primitive(exp);
    ExprPtr ce = ecp.first;
    ExprPtr pe = ecp.second;
    if (b->is_Rational()) {
        std::pair<ExprPtr, ExprPtr> ht = clear_as_coeff_add_default(pe);
        if (ht.first->is_Rational() && !eq(b, zero())) {
            ExprPtr ceh = mul(ce, ht.first);
            ExprPtr c = Pow::make(b, ceh);
            simplify_cpp_int r = 0;
            if (!c->is_Rational()) {
                simplify_cpp_int p = 0, q = 1;
                detail::rat_parts(ceh, p, q);
                simplify_cpp_int quotient = p / q;
                simplify_cpp_int rem = p % q;
                if (rem != 0 && ((rem < 0) != (q < 0))) {
                    rem += q;
                    quotient -= 1;
                }
                r = rem;
                c = Pow::make(b, detail::make_int(quotient));
            }
            ExprPtr inner = ht.second;
            if (r != 0) {
                simplify_cpp_int ce_p = 1, ce_q = 1;
                detail::rat_parts(ce, ce_p, ce_q);
                simplify_cpp_int ceh_p = 1, ceh_q = 1;
                detail::rat_parts(ceh, ceh_p, ceh_q);
                ExprPtr frac = detail::make_rat(r * ce_q, ce_p * ceh_q);
                inner = add(ht.second, frac);
            }
            ExprPtr new_exp = clear_keep_coeff(ce, inner, true, false);
            return std::make_pair(c, Pow::make(b, new_exp));
        }
    }
    ExprPtr combined_e = clear_keep_coeff(ce, pe, true, false);
    if (combined_e->is_Rational() && b->is_Mul()) {
        std::pair<ExprPtr, ExprPtr> bcp2 = clear_content_primitive(b);
        ExprPtr h = bcp2.first;
        ExprPtr t = bcp2.second;
        ExprPtr p = Pow::make(h, combined_e);
        std::pair<ExprPtr, ExprPtr> cm = clear_as_coeff_mul(p);
        ExprPtr c = cm.first;
        ExprPtr m = cm.second;
        ExprPtr m_base = m;
        ExprPtr m_exp = one();
        if (m->is_Pow()) {
            m_base = m->args()[0];
            m_exp = m->args()[1];
        } else if (m->is_Exp()) {
            m_base = exp1();
            m_exp = m->args()[0];
        }
        if (eq(m, one()) || eq(m_exp, combined_e)) {
            ExprPtr bt = clear_keep_coeff(m_base, t, true, false);
            return std::make_pair(c, Pow::make(bt, combined_e));
        }
    }
    return std::make_pair(one(), Pow::make(b, combined_e));
}

std::pair<ExprPtr, ExprPtr> clear_content_primitive(const ExprPtr& e) {
    if (e->is_Rational()) {
        if (detail::rat_is_zero(e)) {
            return std::make_pair(one(), zero());
        }
        if (detail::rat_sign(e) > 0) {
            return std::make_pair(e, one());
        }
        return std::make_pair(negate_expr(e), negative_one());
    }
    if (e->is_Number()) return std::make_pair(one(), e);
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        std::vector<ExprPtr> terms;
        terms.reserve(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            std::pair<ExprPtr, ExprPtr> cp = clear_content_primitive(args[i]);
            terms.push_back(
                clear_keep_coeff(cp.first, cp.second, true, false));
        }
        return clear_add_primitive(Add::make(terms));
    }
    if (e->is_Mul()) {
        ExprPtr coef = one();
        std::vector<ExprPtr> factors;
        const std::vector<ExprPtr>& args = e->args();
        factors.reserve(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            std::pair<ExprPtr, ExprPtr> cp = clear_content_primitive(args[i]);
            coef = mul(coef, cp.first);
            if (!eq(cp.second, one())) factors.push_back(cp.second);
        }
        ExprPtr prim = factors.empty()
                           ? one()
                           : (factors.size() == 1 ? factors[0]
                                                  : Mul::make(factors));
        return std::make_pair(coef, prim);
    }
    if (e->is_Pow()) return clear_pow_content_primitive(e);
    return std::make_pair(one(), e);
}

typedef ExprPtr (*NodeTransform)(const ExprPtr&, bool);

// Recursive post-order rebuild matching sympy's bottom_up().
ExprPtr bottom_up(const ExprPtr& expr, NodeTransform transform, bool flag) {
    if (expr->is_Atom()) return transform(expr, flag);
    std::vector<ExprPtr> args;
    args.reserve(expr->args().size());
    for (const ExprPtr& a : expr->args()) {
        args.push_back(bottom_up(a, transform, flag));
    }
    ExprPtr rebuilt;
    switch (expr->kind()) {
        case NodeKind_Add:
            rebuilt = Add::make(args);
            break;
        case NodeKind_Mul:
            rebuilt = Mul::make(args);
            break;
        case NodeKind_Pow:
            rebuilt = pow(args[0], args[1]);
            break;
        case NodeKind_Exp:
            rebuilt = exp::make(args[0]);
            break;
        case NodeKind_Log:
            rebuilt = log::make(args[0]);
            break;
        default:
            return expr;
    }
    return transform(rebuilt, flag);
}

}  // namespace

ExprPtr logcombine(const ExprPtr& expr, bool force) {
    return bottom_up(expr, logcombine_node, force);
}

ExprPtr inversecombine(const ExprPtr& expr) {
    return bottom_up(expr, inversecombine_node, false);
}

ExprPtr signsimp(const ExprPtr& expr) {
    if (expr->is_Atom()) return expr;
    return signsimp_node(expr);
}

std::pair<ExprPtr, ExprPtr> clear_coefficients(const ExprPtr& expr) {
    return clear_coefficients(expr, zero());
}

std::pair<ExprPtr, ExprPtr> clear_coefficients(const ExprPtr& expr_in,
                                               const ExprPtr& rhs_in) {
    ExprPtr expr = expr_in;
    ExprPtr rhs = rhs_in;
    if (expr->is_Rational()) {
        return std::make_pair(zero(), sub(rhs, expr));
    }
    // Both branches use the same content/primitive decomposition here; see
    // the header boundary note about symbol-free factor_terms().
    (void)clear_expr_has_symbol(expr);
    ExprPtr was;
    bool have_was = false;
    while (!(expr->is_Number() && eq(expr, zero())) &&
           (!have_was || !eq(was, expr))) {
        was = expr;
        have_was = true;
        std::pair<ExprPtr, ExprPtr> cp = clear_content_primitive(expr);
        ExprPtr m = cp.first;
        ExprPtr next = cp.second;
        if (!eq(m, one())) rhs = div(rhs, m);
        std::pair<ExprPtr, ExprPtr> ca = clear_as_coeff_add_rational(next);
        if (!eq(ca.first, zero())) rhs = sub(rhs, ca.first);
        expr = ca.second;
    }
    if (!expr->is_Atom()) expr = signsimp_node(expr);
    if (could_extract_minus_sign(expr)) {
        expr = negate_expr(expr);
        rhs = negate_expr(rhs);
    }
    return std::make_pair(expr, rhs);
}

}  // namespace symcpp
