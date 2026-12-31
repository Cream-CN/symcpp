// SymC++ simplify/simplify.cpp
// Port of logcombine() and inversecombine() from sympy/simplify/simplify.py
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
#include "symcpp/simplify/simplify.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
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

}  // namespace symcpp
