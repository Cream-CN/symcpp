// SymC++ simplify/simplify.cpp
// Port of logcombine(), inversecombine(), signsimp(), clear_coefficients(),
// count_ops() and the simplify() main pipeline from
// sympy/simplify/simplify.py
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

#include "core/cache_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/exprtools.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/polys/polytools.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/powsimp.hpp"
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
int simplify_count_ops(const ExprPtr& e) {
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
            return ops + simplify_count_ops(d);
        }
        if (!is_one_expr(d)) {
            if (d->kind() != NodeKind_Integer) {
                ops += simplify_count_ops(d);
            }
            ++ops;  // DIV
            return ops + simplify_count_ops(n);
        }
        if (a->is_Exp1()) return ops + 1;  // EXP
        if (a->is_Pow()) {
            ++ops;  // POW
            return ops + simplify_count_ops(a->args()[0]) +
                   simplify_count_ops(a->args()[1]);
        }
        if (a->is_Exp() || a->is_Log()) {
            ++ops;  // function operation
            return ops + simplify_count_ops(a->args()[0]);
        }
        if (a->is_Mul()) {
            ops += static_cast<int>(a->args().size()) - 1;  // MUL * (n-1)
            for (const ExprPtr& child : a->args()) {
                ops += simplify_count_ops(child);
            }
            return ops;
        }
        if (a->is_Atom() || a->is_Symbol()) return ops;
        for (const ExprPtr& child : a->args()) ops += simplify_count_ops(child);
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
                ops += simplify_count_ops(negate_expr(ai));
            } else {
                ops += simplify_count_ops(ai);
            }
        }
        return ops;
    }
    if (e->is_Pow()) {
        if (eq(e->args()[1], negative_one())) {
            return 1 + simplify_count_ops(e->args()[0]);  // DIV
        }
        if (e->args()[0]->is_Exp1()) {
            return 1 + simplify_count_ops(e->args()[1]);  // EXP
        }
        return 1 + simplify_count_ops(e->args()[0]) + simplify_count_ops(e->args()[1]);
    }
    if (e->is_Exp1()) return 1;
    if (e->is_Exp() || e->is_Log()) return 1 + simplify_count_ops(e->args()[0]);
    if (e->is_Atom()) return 0;
    int ops = 1;  // other function-like node: one operation + children
    for (const ExprPtr& child : e->args()) ops += simplify_count_ops(child);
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
            if (simplify_count_ops(numKey) > simplify_count_ops(denKey)) {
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

struct ExprBoolKey {
    ExprPtr expr;
    bool flag;
};

struct ExprBoolKeyHash {
    std::size_t operator()(const ExprBoolKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        return hash_combine(seed, static_cast<std::size_t>(key.flag ? 1 : 0));
    }
};

struct ExprBoolKeyEq {
    bool operator()(const ExprBoolKey& a, const ExprBoolKey& b) const {
        return a.expr.get() == b.expr.get() && a.flag == b.flag;
    }
};

typedef detail::MemoCache<ExprBoolKey, ExprPtr, ExprBoolKeyHash, ExprBoolKeyEq>
    ExprBoolCache;

ExprBoolCache& logcombine_cache() {
    static ExprBoolCache* cache = new ExprBoolCache("logcombine");
    return *cache;
}

detail::ExprCache& inversecombine_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("inversecombine");
    return *cache;
}

detail::ExprCache& signsimp_cache() {
    static detail::ExprCache* cache = new detail::ExprCache("signsimp");
    return *cache;
}

}  // namespace

ExprPtr logcombine(const ExprPtr& expr, bool force) {
    if (!expr) throw BaseCoreError("logcombine: null expression");
    ExprBoolKey key{expr, force};
    return detail::cached_expr(logcombine_cache(), key,
                               [&expr, force]() {
                                   return bottom_up(expr, logcombine_node, force);
                               });
}

ExprPtr inversecombine(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("inversecombine: null expression");
    return detail::cached_expr(inversecombine_cache(), expr, [&expr]() {
        return bottom_up(expr, inversecombine_node, false);
    });
}

ExprPtr signsimp(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("signsimp: null expression");
    if (expr->is_Atom()) return expr;
    return detail::cached_expr(signsimp_cache(), expr,
                               [&expr]() { return signsimp_node(expr); });
}

std::pair<ExprPtr, ExprPtr> clear_coefficients(const ExprPtr& expr) {
    return clear_coefficients(expr, zero());
}

std::pair<ExprPtr, ExprPtr> clear_coefficients(const ExprPtr& expr_in,
                                               const ExprPtr& rhs_in) {
    if (!expr_in || !rhs_in) {
        throw BaseCoreError("clear_coefficients: null expression");
    }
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


namespace {

// ---------------------------------------------------------------------------
// simplify() main pipeline slice.
// ---------------------------------------------------------------------------

bool contains_kind(const ExprPtr& e, NodeKind kind) {
    if (!e) return false;
    if (e->kind() == kind) return true;
    for (const ExprPtr& a : e->args()) {
        if (contains_kind(a, kind)) return true;
    }
    return false;
}

bool contains_function_like(const ExprPtr& e) {
    if (e->is_Exp() || e->is_Log() || e->kind() == NodeKind_Factorial ||
        e->kind() == NodeKind_Subfactorial ||
        e->kind() == NodeKind_Factorial2 ||
        e->kind() == NodeKind_RisingFactorial ||
        e->kind() == NodeKind_FallingFactorial ||
        e->kind() == NodeKind_Binomial) {
        return true;
    }
    for (const ExprPtr& a : e->args()) {
        if (contains_function_like(a)) return true;
    }
    return false;
}

ExprPtr rebuild_function_node(const ExprPtr& e,
                              const std::vector<ExprPtr>& args) {
    switch (e->kind()) {
        case NodeKind_Log:
            return log::make(args[0]);
        case NodeKind_Exp:
            return exp::make(args[0]);
        case NodeKind_Factorial:
            return factorial::make(args[0]);
        case NodeKind_Subfactorial:
            return subfactorial::make(args[0]);
        case NodeKind_Factorial2:
            return factorial2::make(args[0]);
        case NodeKind_RisingFactorial:
            return RisingFactorial::make(args[0], args[1]);
        case NodeKind_FallingFactorial:
            return FallingFactorial::make(args[0], args[1]);
        case NodeKind_Binomial:
            return binomial::make(args[0], args[1]);
        default:
            return e;
    }
}

ExprPtr simplify_impl(const ExprPtr& expr, const SimplifyOptions& options);

bool is_handled_node(const ExprPtr& e) {
    return e->is_Add() || e->is_Mul() || e->is_Pow() || e->is_Exp();
}

ExprPtr rebuild_handled(const ExprPtr& e, const std::vector<ExprPtr>& args) {
    if (e->is_Add()) return Add::make(args);
    if (e->is_Mul()) return Mul::make(args);
    if (e->is_Pow()) return pow(args[0], args[1]);
    if (e->is_Exp()) return exp::make(args[0]);
    return e;
}

// Upstream: expr.replace(lambda x: ... not in handled,
//                        lambda x: x.func(*[simplify(i) for i in x.args]))
ExprPtr deep_replace_nonhandled(const ExprPtr& e,
                                const SimplifyOptions& options) {
    if (e->is_Atom()) return e;
    if (is_handled_node(e)) {
        bool changed = false;
        std::vector<ExprPtr> args;
        args.reserve(e->args().size());
        for (const ExprPtr& a : e->args()) {
            ExprPtr na = deep_replace_nonhandled(a, options);
            if (!eq(na, a)) changed = true;
            args.push_back(na);
        }
        return changed ? rebuild_handled(e, args) : e;
    }
    if (e->args().empty()) return e;
    std::vector<ExprPtr> args;
    args.reserve(e->args().size());
    for (const ExprPtr& a : e->args()) {
        args.push_back(simplify_impl(a, options));
    }
    return rebuild_function_node(e, args);
}

std::pair<ExprPtr, ExprPtr> as_numer_denom_simple(const ExprPtr& e) {
    if (e->is_Add()) {
        struct Group {
            ExprPtr den;
            std::vector<ExprPtr> nums;
        };
        std::vector<Group> groups;
        const std::vector<ExprPtr>& args = e->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            std::pair<ExprPtr, ExprPtr> nd = as_numer_denom_simple(args[i]);
            bool found = false;
            for (std::size_t g = 0; g < groups.size(); ++g) {
                if (eq(groups[g].den, nd.second)) {
                    groups[g].nums.push_back(nd.first);
                    found = true;
                    break;
                }
            }
            if (!found) {
                Group gr;
                gr.den = nd.second;
                gr.nums.push_back(nd.first);
                groups.push_back(gr);
            }
        }
        if (groups.size() == 1) {
            ExprPtr num = groups[0].nums.size() == 1
                              ? groups[0].nums[0]
                              : Add::make(groups[0].nums);
            return std::make_pair(num, groups[0].den);
        }
        std::vector<ExprPtr> dens;
        std::vector<ExprPtr> sum_terms;
        for (std::size_t g = 0; g < groups.size(); ++g) {
            dens.push_back(groups[g].den);
            ExprPtr gn = groups[g].nums.size() == 1
                             ? groups[g].nums[0]
                             : Add::make(groups[g].nums);
            std::vector<ExprPtr> factors;
            factors.push_back(gn);
            for (std::size_t h = 0; h < groups.size(); ++h) {
                if (h != g) factors.push_back(groups[h].den);
            }
            sum_terms.push_back(mul_all(factors));
        }
        ExprPtr num = sum_terms.size() == 1 ? sum_terms[0]
                                            : Add::make(sum_terms);
        ExprPtr den = mul_all(dens);
        return std::make_pair(num, den);
    }
    if (e->is_Mul()) {
        std::vector<ExprPtr> nums;
        std::vector<ExprPtr> dens;
        for (const ExprPtr& f : e->args()) {
            std::pair<ExprPtr, ExprPtr> nd = as_numer_denom_simple(f);
            if (!eq(nd.first, one())) nums.push_back(nd.first);
            if (!eq(nd.second, one())) dens.push_back(nd.second);
        }
        return std::make_pair(mul_all(nums), mul_all(dens));
    }
    if (e->is_Pow()) {
        const ExprPtr& base = e->args()[0];
        const ExprPtr& ex = e->args()[1];
        std::pair<ExprPtr, ExprPtr> bp = as_numer_denom_simple(base);
        bool neg_exp = ask(ex, "negative") == Tri_True;
        if (!neg_exp && ex->is_Mul() && could_extract_minus_sign(ex)) {
            neg_exp = true;
        }
        const bool int_exp = ask(ex, "integer") == Tri_True;
        if (!eq(bp.second, one())) {
            bool d_nonpos = ask(bp.second, "nonpositive") == Tri_True;
            if (d_nonpos) {
                bp.first = negate_expr(bp.first);
                bp.second = negate_expr(bp.second);
            } else if (!int_exp) {
                bp.first = base;
                bp.second = one();
            }
        }
        ExprPtr n = bp.first;
        ExprPtr d = bp.second;
        ExprPtr ep = ex;
        if (neg_exp) {
            std::swap(n, d);
            ep = negate_expr(ex);
        }
        if (ask(ep, "infinite") == Tri_True) {
            if (eq(n, one()) && !eq(d, one())) {
                return std::make_pair(n, pow(d, ep));
            }
            if (!eq(n, one()) && eq(d, one())) {
                return std::make_pair(pow(n, ep), d);
            }
        }
        return std::make_pair(pow(n, ep), pow(d, ep));
    }
    if (e->is_Exp()) {
        const ExprPtr& arg = e->args()[0];
        bool neg_exp = ask(arg, "negative") == Tri_True;
        if (!neg_exp && arg->is_Mul() && could_extract_minus_sign(arg)) {
            neg_exp = true;
        }
        if (neg_exp) {
            return std::make_pair(one(), exp::make(negate_expr(arg)));
        }
        return std::make_pair(e, one());
    }
    if (e->is_Rational()) {
        boost::multiprecision::cpp_int p;
        boost::multiprecision::cpp_int q;
        detail::rat_parts(e, p, q);
        return std::make_pair(detail::make_int(p), detail::make_int(q));
    }
    return std::make_pair(e, one());
}

ExprPtr raw_mul_sorted(std::vector<ExprPtr> factors) {
    if (factors.empty()) return one();
    if (factors.size() == 1) return factors[0];
    std::sort(factors.begin(), factors.end(), detail::BasicCompareLess());
    return Mul::from_canonical_args(factors);
}

ExprPtr normal_node(const ExprPtr& e) {
    std::pair<ExprPtr, ExprPtr> nd = as_numer_denom_simple(e);
    if (eq(nd.second, one())) return nd.first;
    if (nd.second->is_Number()) {
        return raw_mul_sorted(
            std::vector<ExprPtr>{nd.first, pow(nd.second, negative_one())});
    }
    return mul(nd.first, pow(nd.second, negative_one()));
}

ExprPtr bottom_up_normal(const ExprPtr& expr) {
    if (expr->is_Atom()) return expr;
    std::vector<ExprPtr> args;
    args.reserve(expr->args().size());
    bool changed = false;
    for (const ExprPtr& a : expr->args()) {
        ExprPtr na = bottom_up_normal(a);
        if (!eq(na, a)) changed = true;
        args.push_back(na);
    }
    ExprPtr rebuilt = changed ? rebuild_handled(expr, args) : expr;
    if (rebuilt->is_Add() || rebuilt->is_Mul() || rebuilt->is_Pow()) {
        return normal_node(rebuilt);
    }
    return rebuilt;
}

ExprPtr hollow_mul_fix(const ExprPtr& e) {
    if (e->is_Atom()) return e;
    if (e->is_Mul() && e->args().size() == 2 &&
        e->args()[0]->is_Number() && e->args()[1]->is_Add()) {
        return Mul::make(e->args());
    }
    bool changed = false;
    std::vector<ExprPtr> args;
    args.reserve(e->args().size());
    for (const ExprPtr& a : e->args()) {
        ExprPtr na = hollow_mul_fix(a);
        if (!eq(na, a)) changed = true;
        args.push_back(na);
    }
    return changed ? rebuild_handled(e, args) : e;
}

void collect_symbol_names(const ExprPtr& e, std::vector<std::string>& out) {
    if (e->is_Symbol()) {
        out.push_back(dynamic_cast<const Symbol*>(e.get())->name());
        return;
    }
    for (const ExprPtr& a : e->args()) collect_symbol_names(a, out);
}

ExprPtr cancel_impl(const ExprPtr& expr) {
    if (expr->is_Atom() || expr->is_Number()) return expr;
    ExprPtr f = signsimp(expr);
    f = factor_terms(f, true, false, false, true);
    std::pair<ExprPtr, ExprPtr> nd = as_numer_denom_simple(f);
    std::vector<std::string> gens;
    collect_symbol_names(nd.first, gens);
    collect_symbol_names(nd.second, gens);
    std::sort(gens.begin(), gens.end());
    gens.erase(std::unique(gens.begin(), gens.end()), gens.end());
    if (gens.empty()) {
        ExprPtr r = div(nd.first, nd.second);
        return expand(r);
    }
    try {
        polys::Poly P = polys::Poly::from_expr(nd.first, gens);
        polys::Poly Q = polys::Poly::from_expr(nd.second, gens);
        if (gens.size() == 1) {
            if (Q.is_zero()) return expr;
            polys::Poly G = P.gcd(Q);
            polys::Poly Pq = P.exquo(G, true);
            polys::Poly Qq = Q.exquo(G, true);
            ExprPtr pe = Pq.as_expr();
            ExprPtr qe = Qq.as_expr();
            if (eq(qe, one())) return pe;
            return mul(pe, pow(qe, negative_one()));
        }
        // Multivariate: no multivariate polynomial gcd in this core slice;
        // still return the canonical expanded polynomial if denominator is a
        // constant.
        if (Q.is_ground()) {
            ExprPtr qe = Q.as_expr();
            ExprPtr pe = P.as_expr();
            if (eq(qe, one())) return pe;
            return div(pe, qe);
        }
        return f;
    } catch (const std::exception&) {
        return expr;
    }
}

ExprPtr together_impl(const ExprPtr& expr, bool deep) {
    if (expr->is_Atom()) return expr;
    if (expr->is_Add()) {
        std::vector<ExprPtr> terms;
        terms.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) {
            terms.push_back(together_impl(a, deep));
        }
        return gcd_terms(Add::make(terms), false, true, true);
    }
    if (expr->is_Pow()) {
        ExprPtr base = together_impl(expr->args()[0], deep);
        ExprPtr exp = deep ? together_impl(expr->args()[1], deep)
                           : expr->args()[1];
        return pow(base, exp);
    }
    if (!deep && (expr->is_Exp() || expr->is_Log() ||
                  expr->kind() == NodeKind_Factorial ||
                  expr->kind() == NodeKind_Subfactorial ||
                  expr->kind() == NodeKind_Factorial2 ||
                  expr->kind() == NodeKind_RisingFactorial ||
                  expr->kind() == NodeKind_FallingFactorial ||
                  expr->kind() == NodeKind_Binomial)) {
        return expr;
    }
    bool changed = false;
    std::vector<ExprPtr> args;
    args.reserve(expr->args().size());
    for (const ExprPtr& a : expr->args()) {
        ExprPtr na = together_impl(a, deep);
        if (!eq(na, a)) changed = true;
        args.push_back(na);
    }
    return changed ? rebuild_handled(expr, args) : expr;
}

ExprPtr mexpand_impl(const ExprPtr& expr) {
    return expand_mul(expand_multinomial(expr, true), true);
}

bool contains_combinatorial(const ExprPtr& e) {
    if (e->kind() == NodeKind_Factorial ||
        e->kind() == NodeKind_Subfactorial ||
        e->kind() == NodeKind_Factorial2 ||
        e->kind() == NodeKind_RisingFactorial ||
        e->kind() == NodeKind_FallingFactorial ||
        e->kind() == NodeKind_Binomial) {
        return true;
    }
    for (const ExprPtr& a : e->args()) {
        if (contains_combinatorial(a)) return true;
    }
    return false;
}

bool integer_ll(const ExprPtr& e, long long* out) {
    if (!e || !e->is_Integer()) return false;
    boost::multiprecision::cpp_int p, q;
    detail::rat_parts(e, p, q);
    if (q != 1) return false;
    if (p > 1000000 || p < -1000000) return false;
    *out = p.convert_to<long long>();
    return true;
}

ExprPtr comb_rewrite_binomials(const ExprPtr& e, bool* any) {
    if (e->is_Atom()) return e;
    if (e->kind() == NodeKind_Binomial) {
        *any = true;
        const ExprPtr& a = e->args()[0];
        const ExprPtr& b = e->args()[1];
        return div(factorial::make(a),
                   mul(factorial::make(b),
                       factorial::make(sub(a, b))));
    }
    bool changed = false;
    std::vector<ExprPtr> args;
    args.reserve(e->args().size());
    for (const ExprPtr& a : e->args()) {
        bool sub_any = false;
        ExprPtr na = comb_rewrite_binomials(a, &sub_any);
        if (!eq(na, a)) changed = true;
        if (sub_any) *any = true;
        args.push_back(na);
    }
    return changed ? rebuild_handled(e, args) : e;
}

ExprPtr comb_reduce_mul(const ExprPtr& expr) {
    std::vector<ExprPtr> factors;
    if (expr->is_Mul()) {
        factors = expr->args();
    } else {
        factors.push_back(expr);
    }
    std::vector<ExprPtr> rest;
    std::vector<ExprPtr> num_facts;
    std::vector<ExprPtr> den_facts;
    std::vector<ExprPtr> num_dfacts;
    std::vector<ExprPtr> den_dfacts;
    for (const ExprPtr& f : factors) {
        long long p = 1;
        ExprPtr base = f;
        if (f->is_Pow() && integer_ll(f->args()[1], &p)) {
            base = f->args()[0];
        } else {
            p = 1;
        }
        if (base->kind() == NodeKind_Factorial && p != 0) {
            std::vector<ExprPtr>& target = p > 0 ? num_facts : den_facts;
            for (long long i = 0; i < (p > 0 ? p : -p); ++i) {
                target.push_back(base->args()[0]);
            }
            if (p > 1 || p < 0) {
                // consumed
            }
            continue;
        }
        if (base->kind() == NodeKind_Factorial2 && p != 0) {
            std::vector<ExprPtr>& target = p > 0 ? num_dfacts : den_dfacts;
            for (long long i = 0; i < (p > 0 ? p : -p); ++i) {
                target.push_back(base->args()[0]);
            }
            continue;
        }
        rest.push_back(f);
    }
    // factorial(n)/factorial(m) with constant integer difference.
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t i = 0; i < num_facts.size() && !changed; ++i) {
            for (std::size_t j = 0; j < den_facts.size(); ++j) {
                ExprPtr diff = sub(num_facts[i], den_facts[j]);
                long long k = 0;
                if (!integer_ll(diff, &k) || k == 0) continue;
                long long ak = k > 0 ? k : -k;
                if (ak > 200) {
                    // Keep very large explicit differences untouched.
                    break;
                }
                ExprPtr a = num_facts[i];
                num_facts.erase(num_facts.begin() + i);
                den_facts.erase(den_facts.begin() + j);
                if (k > 0) {
                    for (long long t = 0; t < ak; ++t) {
                        rest.push_back(sub(a, detail::make_int(t)));
                    }
                } else {
                    ExprPtr b_arg = sub(a, detail::make_int(k));
                    for (long long t = 0; t < ak; ++t) {
                        rest.push_back(pow(sub(b_arg, detail::make_int(t)), negative_one()));
                    }
                }
                changed = true;
                break;
            }
            if (changed) break;
        }
    }
    // factorial2(n)/factorial2(m): constant even difference.
    changed = true;
    while (changed) {
        changed = false;
        for (std::size_t i = 0; i < num_dfacts.size() && !changed; ++i) {
            for (std::size_t j = 0; j < den_dfacts.size(); ++j) {
                ExprPtr diff = sub(num_dfacts[i], den_dfacts[j]);
                long long k = 0;
                if (!integer_ll(diff, &k) || k == 0 || (k % 2) != 0) continue;
                long long ak = k > 0 ? k : -k;
                if (ak > 200) {
                    break;
                }
                ExprPtr a = num_dfacts[i];
                num_dfacts.erase(num_dfacts.begin() + i);
                den_dfacts.erase(den_dfacts.begin() + j);
                if (k > 0) {
                    for (long long t = 0; t < ak; t += 2) {
                        rest.push_back(sub(a, detail::make_int(t)));
                    }
                } else {
                    ExprPtr b_arg = sub(a, detail::make_int(k));
                    for (long long t = 0; t < ak; t += 2) {
                        rest.push_back(pow(sub(b_arg, detail::make_int(t)), negative_one()));
                    }
                }
                changed = true;
                break;
            }
            if (changed) break;
        }
    }
    for (const ExprPtr& a : num_facts) rest.push_back(factorial::make(a));
    for (const ExprPtr& a : den_facts) {
        rest.push_back(pow(factorial::make(a), negative_one()));
    }
    for (const ExprPtr& a : num_dfacts) rest.push_back(factorial2::make(a));
    for (const ExprPtr& a : den_dfacts) {
        rest.push_back(pow(factorial2::make(a), negative_one()));
    }
    return mul_all(rest);
}

ExprPtr comb_simplify_impl(const ExprPtr& expr) {
    if (expr->is_Atom()) return expr;
    if (expr->kind() == NodeKind_RisingFactorial ||
        expr->kind() == NodeKind_FallingFactorial) {
        long long k = 0;
        if (integer_ll(expr->args()[1], &k) && k >= 0 && k <= 200) {
            ExprPtr a = comb_simplify_impl(expr->args()[0]);
            std::vector<ExprPtr> factors;
            for (long long t = 0; t < k; ++t) {
                ExprPtr step = detail::make_int(t);
                if (expr->kind() == NodeKind_RisingFactorial) {
                    factors.push_back(add(a, step));
                } else {
                    factors.push_back(sub(a, step));
                }
            }
            return mul_all(factors);
        }
    }
    if (expr->kind() == NodeKind_Binomial) {
        // Plain binomial nodes are kept unless they participate in a
        // rational product (handled by the Mul branch below).
        return expr;
    }
    // Recurse into arguments for non-Mul nodes.
    if (!expr->is_Mul()) {
        bool changed = false;
        std::vector<ExprPtr> args;
        args.reserve(expr->args().size());
        for (const ExprPtr& a : expr->args()) {
            ExprPtr na = comb_simplify_impl(a);
            if (!eq(na, a)) changed = true;
            args.push_back(na);
        }
        return changed ? rebuild_handled(expr, args) : expr;
    }
    // Mul: first try direct factorial/factorial2 ratio reduction.
    ExprPtr direct = comb_reduce_mul(expr);
    if (!eq(direct, expr)) {
        // Re-run if new products exposed further cancellations.
        ExprPtr again = comb_simplify_impl(direct);
        return again;
    }
    if (contains_kind(expr, NodeKind_Binomial)) {
        bool any = false;
        ExprPtr rewritten = comb_rewrite_binomials(expr, &any);
        if (any) {
            ExprPtr reduced = comb_reduce_mul(rewritten);
            if (count_ops(reduced) < count_ops(expr)) {
                return comb_simplify_impl(reduced);
            }
        }
    }
    return expr;
}

ExprPtr float_to_rational_basic(const ExprPtr& e) {
    std::string s = printing::sstr(e);
    if (s.empty()) return e;
    bool neg = false;
    std::size_t i = 0;
    if (s[i] == '-') {
        neg = true;
        ++i;
    } else if (s[i] == '+') {
        ++i;
    }
    std::string digits;
    long long frac_digits = 0;
    bool seen_dot = false;
    long long exp10 = 0;
    for (; i < s.size(); ++i) {
        char c = s[i];
        if (c == '.') {
            seen_dot = true;
            continue;
        }
        if (c == 'e' || c == 'E') {
            ++i;
            bool eneg = false;
            if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
                eneg = s[i] == '-';
                ++i;
            }
            long long ev = 0;
            for (; i < s.size(); ++i) {
                if (s[i] >= '0' && s[i] <= '9') ev = ev * 10 + (s[i] - '0');
            }
            exp10 = eneg ? -ev : ev;
            break;
        }
        if (c >= '0' && c <= '9') {
            digits.push_back(c);
            if (seen_dot) ++frac_digits;
        }
    }
    if (digits.empty()) return e;
    boost::multiprecision::cpp_int num = 0;
    for (std::size_t k = 0; k < digits.size(); ++k) {
        num *= 10;
        num += digits[k] - '0';
    }
    boost::multiprecision::cpp_int den = 1;
    long long scale = frac_digits - exp10;
    if (scale > 0) {
        for (long long k = 0; k < scale; ++k) den *= 10;
    } else if (scale < 0) {
        for (long long k = 0; k < -scale; ++k) num *= 10;
    }
    // Continued-fraction convergent search with tolerance 1e-15 (the
    // default nsimplify precision for a 53-bit Float).
    boost::multiprecision::cpp_int p0 = 0, p1 = 1, q0 = 1, q1 = 0;
    boost::multiprecision::cpp_int n = num, d = den;
    boost::multiprecision::cpp_int tol_scale = 1;
    for (int k = 0; k < 15; ++k) tol_scale *= 10;
    boost::multiprecision::cpp_int use_p = num;
    boost::multiprecision::cpp_int use_q = den;
    while (d != 0) {
        boost::multiprecision::cpp_int a = n / d;
        boost::multiprecision::cpp_int r = n - a * d;
        boost::multiprecision::cpp_int p2 = a * p1 + p0;
        boost::multiprecision::cpp_int q2 = a * q1 + q0;
        boost::multiprecision::cpp_int diff = num * q2 - den * p2;
        if (diff < 0) diff = -diff;
        if (diff * tol_scale <= den * q2) {
            use_p = p2;
            use_q = q2;
            break;
        }
        p0 = p1;
        p1 = p2;
        q0 = q1;
        q1 = q2;
        n = d;
        d = r;
    }
    if (neg) use_p = -use_p;
    return detail::make_rat(use_p, use_q);
}

ExprPtr replace_floats_rational(const ExprPtr& e) {
    if (e->is_Float()) return float_to_rational_basic(e);
    if (e->is_Atom()) return e;
    bool changed = false;
    std::vector<ExprPtr> args;
    args.reserve(e->args().size());
    for (const ExprPtr& a : e->args()) {
        ExprPtr na = replace_floats_rational(a);
        if (!eq(na, a)) changed = true;
        args.push_back(na);
    }
    if (!changed) return e;
    if (is_handled_node(e)) return rebuild_handled(e, args);
    return rebuild_function_node(e, args);
}

ExprPtr nfloat_basic(const ExprPtr& e) {
    if (e->is_Float()) return e;
    if (e->is_Rational()) return Float::make_from(e);
    if (e->is_Atom()) return e;
    if (e->is_Pow()) {
        ExprPtr b = nfloat_basic(e->args()[0]);
        return pow(b, e->args()[1]);
    }
    bool changed = false;
    std::vector<ExprPtr> args;
    args.reserve(e->args().size());
    for (const ExprPtr& a : e->args()) {
        ExprPtr na = nfloat_basic(a);
        if (!eq(na, a)) changed = true;
        args.push_back(na);
    }
    if (!changed) return e;
    if (is_handled_node(e)) return rebuild_handled(e, args);
    return rebuild_function_node(e, args);
}

ExprPtr simplify_impl(const ExprPtr& expr_in, const SimplifyOptions& options) {
    ExprPtr expr = expr_in;
    auto measure = [&options](const ExprPtr& e) -> double {
        if (options.measure) return options.measure(e);
        return static_cast<double>(simplify_count_ops(e));
    };
    auto shorter = [&measure](std::initializer_list<ExprPtr> choices) -> ExprPtr {
        if (choices.size() == 0) return ExprPtr();
        auto it = choices.begin();
        ExprPtr best = *it;
        double best_m = measure(best);
        ++it;
        for (; it != choices.end(); ++it) {
            double m = measure(*it);
            if (m < best_m) {
                best = *it;
                best_m = m;
            }
        }
        return best;
    };
    auto done = [](const ExprPtr& e) { return e; };

    if (expr->is_Rational() && detail::rat_is_zero(expr)) return expr;
    ExprPtr original_expr = expr;
    expr = signsimp(expr);
    if (expr->args().empty()) return expr;

    if (options.inverse && contains_function_like(expr)) {
        expr = inversecombine(expr);
        if (expr->args().empty()) return expr;
    }

    expr = deep_replace_nonhandled(expr, options);
    if (!is_handled_node(expr)) return done(expr);

    // Core has only commutative expressions: nc_simplify is not needed.
    bool floats = false;
    if (options.rational != SimplifyRationalFalse &&
        contains_kind(expr, NodeKind_Float)) {
        floats = true;
        expr = replace_floats_rational(expr);
    }
    expr = bottom_up_normal(expr);

    // safe_ratsimp() depends on ratsimp(); currently an identity guard.
    expr = powsimp(expr);
    // Mul(*powsimp(expr).as_content_primitive()) is value-preserving for the
    // core canonical nodes except for unevaluated coefficient structure.
    ExprPtr e_cancel = cancel_impl(expr);
    ExprPtr expr1 = shorter({e_cancel, cancel_impl(mexpand_impl(e_cancel))});
    ExprPtr expr2 = shorter({together_impl(expr, true),
                             together_impl(expr1, true)});
    expr = shorter({expr2, expr1, expr});

    expr = factor_terms(expr, false, false, false, false);

    if (contains_kind(expr, NodeKind_Log)) {
        ExprPtr expanded = expand_log(expr, true);
        ExprPtr combined = logcombine(expr);
        expr = shorter({expanded, combined});
    }
    if (contains_combinatorial(expr)) {
        expr = comb_simplify_impl(expr);
    }

    ExprPtr short_expr =
        shorter({powsimp(expr, "exp", true), powsimp(expr), expr});
    short_expr = shorter({short_expr, cancel_impl(short_expr)});
    short_expr = shorter({short_expr,
                          factor_terms(short_expr, false, false, false, false),
                          expand_power_exp(expand_mul(short_expr))});
    expr = short_expr;

    expr = hollow_mul_fix(expr);

    std::pair<ExprPtr, ExprPtr> nd = as_numer_denom_simple(expr);
    if (nd.second->is_Add()) {
        ExprPtr invden = div(one(), nd.second);
        ExprPtr rs = radsimp(invden, false, 1);
        std::pair<ExprPtr, ExprPtr> nd2 = fraction(rs);
        if (!eq(nd2.first, one())) {
            expr = div(expand(mul(nd.first, nd2.first)), nd2.second);
        }
    }

    if (could_extract_minus_sign(expr)) {
        std::pair<ExprPtr, ExprPtr> fr = fraction(expr);
        if (!eq(fr.second, zero())) {
            expr = signsimp(div(negate_expr(fr.first),
                                negate_expr(fr.second)));
        }
    }

    if (measure(expr) > options.ratio * measure(original_expr)) {
        expr = original_expr;
    }
    if (floats && options.rational == SimplifyRationalNone) {
        expr = nfloat_basic(expr);
    }
    return done(expr);
}

}  // namespace

int count_ops(const ExprPtr& expr) { return simplify_count_ops(expr); }

SimplifyOptions::SimplifyOptions()
    : ratio(1.7),
      rational(SimplifyRationalFalse),
      inverse(false),
      doit(true),
      measure() {}

namespace {

struct SimplifyKey {
    ExprPtr expr;
    double ratio;
    int rational;
    bool inverse;
    bool doit;
};

struct SimplifyKeyHash {
    std::size_t operator()(const SimplifyKey& key) const {
        std::size_t seed = std::hash<const void*>()(key.expr.get());
        seed = hash_combine(seed, std::hash<double>()(key.ratio));
        seed = hash_combine(seed, static_cast<std::size_t>(key.rational));
        seed = hash_combine(seed, static_cast<std::size_t>(key.inverse ? 1 : 0));
        seed = hash_combine(seed, static_cast<std::size_t>(key.doit ? 1 : 0));
        return seed;
    }
};

struct SimplifyKeyEq {
    bool operator()(const SimplifyKey& a, const SimplifyKey& b) const {
        return a.expr.get() == b.expr.get() && a.ratio == b.ratio &&
               a.rational == b.rational && a.inverse == b.inverse &&
               a.doit == b.doit;
    }
};

typedef detail::MemoCache<SimplifyKey, ExprPtr, SimplifyKeyHash, SimplifyKeyEq>
    SimplifyCache;

SimplifyCache& simplify_cache() {
    static SimplifyCache* cache = new SimplifyCache("simplify");
    return *cache;
}

}  // namespace

ExprPtr simplify(const ExprPtr& expr) {
    return simplify(expr, SimplifyOptions());
}

ExprPtr simplify(const ExprPtr& expr, const SimplifyOptions& options) {
    if (!expr) throw BaseCoreError("simplify: null expression");
    if (options.measure) {
        return simplify_impl(expr, options);
    }
    SimplifyKey key{expr, options.ratio, static_cast<int>(options.rational),
                    options.inverse, options.doit};
    return detail::cached_expr(simplify_cache(), key,
                               [&expr, &options]() {
                                   return simplify_impl(expr, options);
                               });
}

}  // namespace symcpp
