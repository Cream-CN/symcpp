// SymC++ logic/boolalg.cpp
// Port of sympy/logic/boolalg.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/logic/boolalg.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/singleton.hpp"
#include "symcpp/printing/str.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"

namespace symcpp {
namespace {

bool is_boolean_atom_kind(NodeKind k) {
    return k == NodeKind_BooleanTrue || k == NodeKind_BooleanFalse;
}

bool is_boolean_function_kind(NodeKind k) {
    switch (k) {
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
            return true;
        default:
            return false;
    }
}

bool has_eq(const std::vector<ExprPtr>& items, const ExprPtr& needle) {
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (eq(items[i], needle)) return true;
    }
    return false;
}

void add_unique(std::vector<ExprPtr>& items, const ExprPtr& value) {
    if (!has_eq(items, value)) items.push_back(value);
}

bool remove_eq(std::vector<ExprPtr>& items, const ExprPtr& needle) {
    for (std::vector<ExprPtr>::iterator it = items.begin(); it != items.end(); ++it) {
        if (eq(*it, needle)) {
            items.erase(it);
            return true;
        }
    }
    return false;
}

// sympy.logic.boolalg._distribute / sorting._nodes: node count of a Basic tree.
std::size_t node_count(const ExprPtr& e) {
    if (!e) return 0;
    std::size_t n = 1;
    const std::vector<ExprPtr>& a = e->args();
    for (std::size_t i = 0; i < a.size(); ++i) n += node_count(a[i]);
    return n;
}

// sympy.core.sorting.ordered: _nodes first, then default_sort_key.
bool ordered_less(const ExprPtr& a, const ExprPtr& b) {
    const std::size_t na = node_count(a);
    const std::size_t nb = node_count(b);
    if (na != nb) return na < nb;
    return detail::sort_key_cmp(a, b) < 0;
}

void sort_ordered(std::vector<ExprPtr>& args) {
    std::sort(args.begin(), args.end(), ordered_less);
}

// Python truthiness for exact Numbers and Boolean atoms.  SymPy's
// `arg in (True, False)` tests structural equality only for these cases.
bool number_truthy(const ExprPtr& e) {
    switch (e->kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
            return !detail::numval_is_zero_expr(e);
        default:
            break;
    }
    return true;
}

bool truth_arg_truthy(const ExprPtr& e) {
    if (e->kind() == NodeKind_BooleanTrue) return true;
    if (e->kind() == NodeKind_BooleanFalse) return false;
    return number_truthy(e);
}

bool py_truthy(const ExprPtr& e) {
    if (e->kind() == NodeKind_BooleanTrue) return true;
    if (e->kind() == NodeKind_BooleanFalse) return false;
    if (e->is_Number()) return number_truthy(e);
    throw BaseCoreError("cannot determine truth value of " + printing::sstr(e));
}

ExprPtr make_by_kind(NodeKind kind, const std::vector<ExprPtr>& args,
                     bool remove_true = true) {
    switch (kind) {
        case NodeKind_And:
            return And::make(args);
        case NodeKind_Or:
            return Or::make(args);
        case NodeKind_Not:
            return Not::make(args[0]);
        case NodeKind_Xor:
            return Xor::make(args, remove_true);
        case NodeKind_Implies:
            return Implies::make(args[0], args[1]);
        case NodeKind_Equivalent:
            return Equivalent::make(args);
        case NodeKind_ITE:
            return ITE::make(args[0], args[1], args[2]);
        default:
            break;
    }
    throw BaseCoreError("boolalg: internal invalid Boolean node kind");
}

// ---- NNF / ANF / form helpers ---------------------------------------------

ExprPtr to_nnf_expr(const ExprPtr& expr, bool simplify, const std::string& form);

ExprPtr to_nnf_cls(const std::vector<ExprPtr>& args, NodeKind cls_kind,
                   bool simplify, const std::string& form) {
    std::vector<ExprPtr> argset;
    for (std::size_t i = 0; i < args.size(); ++i) {
        ExprPtr arg = args[i];
        if (!is_literal(arg)) {
            arg = to_nnf_expr(arg, simplify, form);
        }
        if (simplify) {
            std::vector<ExprPtr> items;
            if (arg->kind() == cls_kind) {
                items = arg->args();
            } else {
                items.push_back(arg);
            }
            for (std::size_t j = 0; j < items.size(); ++j) {
                const ExprPtr& a = items[j];
                if (has_eq(argset, Not::make(a))) {
                    return cls_kind == NodeKind_And ? boolean_false() : boolean_true();
                }
                add_unique(argset, a);
            }
        } else {
            add_unique(argset, arg);
        }
    }
    return cls_kind == NodeKind_And ? And::make(argset) : Or::make(argset);
}

std::vector<std::vector<int> > parity_terms(int n, bool odd) {
    std::vector<std::vector<int> > out;
    if (n < 0 || n >= 31) {
        throw BaseCoreError("boolalg: too many variables for parity expansion");
    }
    const int total = 1 << n;
    for (int mask = 0; mask < total; ++mask) {
        int bits = 0;
        for (int m = mask; m != 0; m >>= 1) bits += (m & 1);
        if ((bits % 2 == 1) != odd) continue;
        std::vector<int> term(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            term[static_cast<std::size_t>(i)] = (mask >> i) & 1;
        }
        out.push_back(term);
    }
    return out;
}

ExprPtr to_nnf_expr(const ExprPtr& expr, bool simplify, const std::string& form) {
    switch (expr->kind()) {
        case NodeKind_And:
        case NodeKind_Or:
            return to_nnf_cls(expr->args(), expr->kind(), simplify, form);
        case NodeKind_Not: {
            if (is_literal(expr)) return expr;
            const ExprPtr& inner = expr->args()[0];
            const std::vector<ExprPtr>& args = inner->args();
            switch (inner->kind()) {
                case NodeKind_And: {
                    std::vector<ExprPtr> negs;
                    for (std::size_t i = 0; i < args.size(); ++i)
                        negs.push_back(Not::make(args[i]));
                    return to_nnf_cls(negs, NodeKind_Or, simplify, form);
                }
                case NodeKind_Or: {
                    std::vector<ExprPtr> negs;
                    for (std::size_t i = 0; i < args.size(); ++i)
                        negs.push_back(Not::make(args[i]));
                    return to_nnf_cls(negs, NodeKind_And, simplify, form);
                }
                case NodeKind_Implies: {
                    const ExprPtr& a = args[0];
                    const ExprPtr& b = args[1];
                    return to_nnf_cls(std::vector<ExprPtr>{a, Not::make(b)},
                                      NodeKind_And, simplify, form);
                }
                case NodeKind_Equivalent: {
                    std::vector<ExprPtr> all(args.begin(), args.end());
                    std::vector<ExprPtr> neg;
                    for (std::size_t i = 0; i < args.size(); ++i)
                        neg.push_back(Not::make(args[i]));
                    std::vector<ExprPtr> pair;
                    pair.push_back(Or::make(all));
                    pair.push_back(Or::make(neg));
                    return to_nnf_cls(pair, NodeKind_And, simplify, form);
                }
                case NodeKind_Xor: {
                    std::vector<ExprPtr> result;
                    if (form == "dnf") {
                        const std::vector<std::vector<int> > masks =
                            parity_terms(static_cast<int>(args.size()), false);
                        for (std::size_t i = 0; i < masks.size(); ++i) {
                            std::vector<ExprPtr> clause;
                            for (std::size_t j = 0; j < args.size(); ++j) {
                                clause.push_back(masks[i][j] ? args[j]
                                                             : Not::make(args[j]));
                            }
                            result.push_back(And::make(clause));
                        }
                        return to_nnf_cls(result, NodeKind_Or, simplify, form);
                    }
                    const std::vector<std::vector<int> > masks =
                        parity_terms(static_cast<int>(args.size()), true);
                    for (std::size_t i = 0; i < masks.size(); ++i) {
                        std::vector<ExprPtr> clause;
                        for (std::size_t j = 0; j < args.size(); ++j) {
                            clause.push_back(masks[i][j] ? Not::make(args[j])
                                                         : args[j]);
                        }
                        result.push_back(Or::make(clause));
                    }
                    return to_nnf_cls(result, NodeKind_And, simplify, form);
                }
                case NodeKind_ITE: {
                    const ExprPtr& a = args[0];
                    const ExprPtr& b = args[1];
                    const ExprPtr& c = args[2];
                    std::vector<ExprPtr> pair;
                    pair.push_back(Or::make(std::vector<ExprPtr>{a, Not::make(c)}));
                    pair.push_back(Or::make(std::vector<ExprPtr>{Not::make(a), Not::make(b)}));
                    return to_nnf_cls(pair, NodeKind_And, simplify, form);
                }
                default:
                    throw BaseCoreError("Illegal operator in expression");
            }
        }
        case NodeKind_Xor: {
            const std::vector<ExprPtr>& args = expr->args();
            std::vector<ExprPtr> terms;
            if (form == "dnf") {
                const std::vector<std::vector<int> > masks =
                    parity_terms(static_cast<int>(args.size()), true);
                for (std::size_t i = 0; i < masks.size(); ++i) {
                    std::vector<ExprPtr> conj;
                    for (std::size_t j = 0; j < args.size(); ++j) {
                        conj.push_back(masks[i][j] ? args[j] : Not::make(args[j]));
                    }
                    terms.push_back(And::make(conj));
                }
                return to_nnf_cls(terms, NodeKind_Or, simplify, form);
            }
            const std::vector<std::vector<int> > masks =
                parity_terms(static_cast<int>(args.size()), false);
            for (std::size_t i = 0; i < masks.size(); ++i) {
                std::vector<ExprPtr> disj;
                for (std::size_t j = 0; j < args.size(); ++j) {
                    disj.push_back(masks[i][j] ? Not::make(args[j]) : args[j]);
                }
                terms.push_back(Or::make(disj));
            }
            return to_nnf_cls(terms, NodeKind_And, simplify, form);
        }
        case NodeKind_Implies: {
            const std::vector<ExprPtr>& a = expr->args();
            std::vector<ExprPtr> pair;
            pair.push_back(Not::make(a[0]));
            pair.push_back(a[1]);
            return to_nnf_cls(pair, NodeKind_Or, simplify, form);
        }
        case NodeKind_Equivalent: {
            const std::vector<ExprPtr>& a = expr->args();
            std::vector<ExprPtr> pair;
            for (std::size_t i = 0; i + 1 < a.size(); ++i) {
                pair.push_back(Or::make(std::vector<ExprPtr>{Not::make(a[i]), a[i + 1]}));
            }
            pair.push_back(Or::make(
                std::vector<ExprPtr>{Not::make(a[a.size() - 1]), a[0]}));
            return to_nnf_cls(pair, NodeKind_And, simplify, form);
        }
        case NodeKind_ITE: {
            const std::vector<ExprPtr>& a = expr->args();
            std::vector<ExprPtr> pair;
            pair.push_back(Or::make(std::vector<ExprPtr>{Not::make(a[0]), a[1]}));
            pair.push_back(Or::make(std::vector<ExprPtr>{a[0], a[2]}));
            return to_nnf_cls(pair, NodeKind_And, simplify, form);
        }
        default:
            return expr;
    }
}

ExprPtr to_anf_cls(const std::vector<ExprPtr>& args, NodeKind cls_kind, bool deep);

ExprPtr to_anf_expr(const ExprPtr& expr, bool deep) {
    switch (expr->kind()) {
        case NodeKind_Not: {
            std::vector<ExprPtr> args;
            args.push_back(boolean_true());
            args.push_back(expr->args()[0]);
            return to_anf_cls(args, NodeKind_Xor, deep);
        }
        case NodeKind_And: {
            if (!deep) return expr;
            const std::vector<ExprPtr> args = expr->args();
            std::vector<ExprPtr> out;
            for (std::size_t i = 0; i < args.size(); ++i) {
                ExprPtr a = args[i];
                if (!is_literal(a) || a->kind() == NodeKind_Not) {
                    a = to_anf(a, deep);
                }
                out.push_back(a);
            }
            return distribute_xor_over_and(And::make(out));
        }
        case NodeKind_Or: {
            const std::vector<ExprPtr>& args = expr->args();
            const int n = static_cast<int>(args.size());
            std::vector<ExprPtr> terms;
            // itertools.combinations(args, j) for j = 1..n, in lexicographic
            // index order.
            std::vector<int> idx;
            for (int j = 1; j <= n; ++j) {
                idx.assign(static_cast<std::size_t>(j), 0);
                for (int k = 0; k < j; ++k) idx[static_cast<std::size_t>(k)] = k;
                while (true) {
                    std::vector<ExprPtr> combo;
                    for (int k = 0; k < j; ++k)
                        combo.push_back(args[static_cast<std::size_t>(idx[static_cast<std::size_t>(k)])]);
                    ExprPtr term = And::make(combo);
                    if (deep) term = to_anf(term, deep);
                    terms.push_back(term);
                    int pos = j - 1;
                    while (pos >= 0 &&
                           idx[static_cast<std::size_t>(pos)] == n - j + pos) {
                        --pos;
                    }
                    if (pos < 0) break;
                    ++idx[static_cast<std::size_t>(pos)];
                    for (int k = pos + 1; k < j; ++k)
                        idx[static_cast<std::size_t>(k)] =
                            idx[static_cast<std::size_t>(k - 1)] + 1;
                }
            }
            return Xor::make(terms, false);
        }
        case NodeKind_Xor:
            return to_anf_cls(expr->args(), NodeKind_Xor, deep);
        case NodeKind_Implies: {
            const std::vector<ExprPtr>& a = expr->args();
            std::vector<ExprPtr> args;
            args.push_back(boolean_true());
            args.push_back(a[0]);
            args.push_back(And::make(std::vector<ExprPtr>{a[0], a[1]}));
            return to_anf_cls(args, NodeKind_Xor, deep);
        }
        case NodeKind_Equivalent: {
            const std::vector<ExprPtr>& a = expr->args();
            ExprPtr left = And::make(a);
            std::vector<ExprPtr> negs;
            for (std::size_t i = 0; i < a.size(); ++i) {
                negs.push_back(to_anf(Not::make(a[i]), false));
            }
            ExprPtr right = distribute_xor_over_and(And::make(negs));
            std::vector<ExprPtr> args;
            args.push_back(left);
            args.push_back(right);
            return to_anf_cls(args, NodeKind_Xor, deep);
        }
        case NodeKind_ITE: {
            const std::vector<ExprPtr>& a = expr->args();
            std::vector<ExprPtr> args;
            args.push_back(a[2]);
            args.push_back(And::make(std::vector<ExprPtr>{a[0], a[1]}));
            args.push_back(And::make(std::vector<ExprPtr>{a[0], a[2]}));
            return to_anf_cls(args, NodeKind_Xor, deep);
        }
        default:
            return expr;
    }
}

ExprPtr to_anf_cls(const std::vector<ExprPtr>& args, NodeKind cls_kind, bool deep) {
    std::vector<ExprPtr> out;
    for (std::size_t i = 0; i < args.size(); ++i) {
        ExprPtr a = args[i];
        if (deep && (!is_literal(a) || a->kind() == NodeKind_Not)) {
            a = to_anf(a, deep);
        }
        out.push_back(a);
    }
    if (cls_kind == NodeKind_Xor) return Xor::make(out, false);
    return And::make(out);
}

ExprPtr distribute_generic(const ExprPtr& expr, NodeKind result_kind,
                           NodeKind target_kind) {
    if (!expr) throw BaseCoreError("distribute: null expression");
    if (expr->kind() == target_kind) {
        ExprPtr conj;
        const std::vector<ExprPtr>& args = expr->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (args[i]->kind() == result_kind) {
                conj = args[i];
                break;
            }
        }
        if (!conj) return expr;
        std::vector<ExprPtr> rest_args;
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (args[i].get() != conj.get()) rest_args.push_back(args[i]);
        }
        ExprPtr rest = make_by_kind(target_kind, rest_args);
        std::vector<ExprPtr> results;
        const std::vector<ExprPtr>& cargs = conj->args();
        for (std::size_t i = 0; i < cargs.size(); ++i) {
            ExprPtr combined =
                make_by_kind(target_kind, std::vector<ExprPtr>{cargs[i], rest});
            results.push_back(distribute_generic(combined, result_kind, target_kind));
        }
        return make_by_kind(result_kind, results, false);
    }
    if (expr->kind() == result_kind) {
        const std::vector<ExprPtr>& args = expr->args();
        std::vector<ExprPtr> results;
        for (std::size_t i = 0; i < args.size(); ++i) {
            results.push_back(distribute_generic(args[i], result_kind, target_kind));
        }
        return make_by_kind(result_kind, results, false);
    }
    return expr;
}

bool is_form(const ExprPtr& expr, NodeKind function1, NodeKind function2) {
    if (!expr) return false;
    std::vector<ExprPtr> vals;
    if (expr->kind() == function1) {
        vals = expr->args();
    } else {
        vals.push_back(expr);
    }
    for (std::size_t i = 0; i < vals.size(); ++i) {
        const ExprPtr& lit = vals[i];
        if (lit->kind() == function2) {
            const std::vector<ExprPtr>& vals2 = lit->args();
            for (std::size_t j = 0; j < vals2.size(); ++j) {
                if (!is_literal(vals2[j])) return false;
            }
        } else if (!is_literal(lit)) {
            return false;
        }
    }
    return true;
}

void collect_predicates(const ExprPtr& expr, std::vector<ExprPtr>& out) {
    if (!is_boolean_function_kind(expr->kind())) {
        add_unique(out, expr);
        return;
    }
    const std::vector<ExprPtr>& args = expr->args();
    for (std::size_t i = 0; i < args.size(); ++i)
        collect_predicates(args[i], out);
}

std::size_t predicate_count(const ExprPtr& expr) {
    std::vector<ExprPtr> out;
    collect_predicates(expr, out);
    return out.size();
}

// Structural substitution plus reconstruction (sympy Basic.xreplace on the
// nodes in this slice).  Constructors evaluate after arguments are replaced.
ExprPtr replace_vars(const ExprPtr& e,
                     const std::vector<std::pair<ExprPtr, ExprPtr> >& mapping) {
    for (std::size_t i = 0; i < mapping.size(); ++i) {
        if (eq(e, mapping[i].first)) return mapping[i].second;
    }
    const std::vector<ExprPtr>& args = e->args();
    if (args.empty()) return e;
    switch (e->kind()) {
        case NodeKind_Add: {
            std::vector<ExprPtr> out;
            for (std::size_t i = 0; i < args.size(); ++i)
                out.push_back(replace_vars(args[i], mapping));
            return Add::make(out);
        }
        case NodeKind_Mul: {
            std::vector<ExprPtr> out;
            for (std::size_t i = 0; i < args.size(); ++i)
                out.push_back(replace_vars(args[i], mapping));
            return Mul::make(out);
        }
        case NodeKind_Pow: {
            return Pow::make(replace_vars(args[0], mapping),
                             replace_vars(args[1], mapping));
        }
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Xor:
        case NodeKind_Equivalent: {
            std::vector<ExprPtr> out;
            for (std::size_t i = 0; i < args.size(); ++i)
                out.push_back(replace_vars(args[i], mapping));
            return make_by_kind(e->kind(), out);
        }
        case NodeKind_Not: {
            return Not::make(replace_vars(args[0], mapping));
        }
        case NodeKind_Implies: {
            return Implies::make(replace_vars(args[0], mapping),
                                 replace_vars(args[1], mapping));
        }
        case NodeKind_ITE: {
            return ITE::make(replace_vars(args[0], mapping),
                             replace_vars(args[1], mapping),
                             replace_vars(args[2], mapping));
        }
        default:
            return e;
    }
}

// ---- Quine-McCluskey helpers ----------------------------------------------

int check_pair(const std::vector<int>& a, const std::vector<int>& b) {
    if (a.size() != b.size()) return -1;
    int index = -1;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            if (index == -1) {
                index = static_cast<int>(i);
            } else {
                return -1;
            }
        }
    }
    return index;
}

bool has_bits(const std::vector<std::vector<int> >& terms,
              const std::vector<int>& term) {
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (terms[i] == term) return true;
    }
    return false;
}

std::vector<std::vector<int> > simplified_pairs(
    const std::vector<std::vector<int> >& terms) {
    if (terms.empty()) return std::vector<std::vector<int> >();
    if (terms.size() > 16384) {
        throw BaseCoreError("boolean simplification term count exceeds slice limit");
    }

    std::vector<std::vector<int> > simplified_terms;
    std::vector<char> alive(terms.size(), 1);
    std::map<int, std::vector<std::size_t> > termdict;
    for (std::size_t n = 0; n < terms.size(); ++n) {
        int ones = 0;
        for (std::size_t i = 0; i < terms[n].size(); ++i) {
            if (terms[n][i] == 1) ++ones;
        }
        termdict[ones].push_back(n);
    }
    const int variables = static_cast<int>(terms[0].size());
    for (int k = 0; k < variables; ++k) {
        std::map<int, std::vector<std::size_t> >::iterator ik = termdict.find(k);
        std::map<int, std::vector<std::size_t> >::iterator ik1 =
            termdict.find(k + 1);
        if (ik == termdict.end() || ik1 == termdict.end()) continue;
        const std::vector<std::size_t>& left = ik->second;
        const std::vector<std::size_t>& right = ik1->second;
        for (std::size_t ii = 0; ii < left.size(); ++ii) {
            const std::size_t i = left[ii];
            for (std::size_t jj = 0; jj < right.size(); ++jj) {
                const std::size_t j = right[jj];
                const int index = check_pair(terms[i], terms[j]);
                if (index != -1) {
                    alive[i] = 0;
                    alive[j] = 0;
                    std::vector<int> newterm = terms[i];
                    newterm[static_cast<std::size_t>(index)] = 3;
                    if (!has_bits(simplified_terms, newterm)) {
                        simplified_terms.push_back(newterm);
                    }
                }
            }
        }
    }
    if (!simplified_terms.empty()) {
        simplified_terms = simplified_pairs(simplified_terms);
    }
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (alive[i]) simplified_terms.push_back(terms[i]);
    }
    return simplified_terms;
}

std::vector<std::vector<int> > rem_redundancy(
    const std::vector<std::vector<int> >& l1,
    const std::vector<std::vector<int> >& terms) {
    if (terms.empty()) return std::vector<std::vector<int> >();
    const std::size_t nterms = terms.size();
    const std::size_t nl1 = l1.size();
    if (nl1 != 0 && nterms > (16u * 1024u * 1024u) / nl1) {
        throw BaseCoreError("boolean dominance matrix exceeds slice size limit");
    }
    std::vector<std::vector<int> > dommatrix(
        nterms, std::vector<int>(nl1, 0));
    std::vector<int> colcount(nl1, 0);
    std::vector<int> rowcount(nterms, 0);
    for (std::size_t primei = 0; primei < nl1; ++primei) {
        for (std::size_t termi = 0; termi < nterms; ++termi) {
            if (l1[primei].size() != terms[termi].size()) continue;
            bool covers = true;
            for (std::size_t k = 0; k < l1[primei].size(); ++k) {
                if (!(l1[primei][k] == 3 || l1[primei][k] == terms[termi][k])) {
                    covers = false;
                    break;
                }
            }
            if (covers) {
                dommatrix[termi][primei] = 1;
                colcount[primei] += 1;
                rowcount[termi] += 1;
            }
        }
    }

    bool anythingchanged = true;
    while (anythingchanged) {
        anythingchanged = false;
        for (std::size_t rowi = 0; rowi < nterms; ++rowi) {
            if (rowcount[rowi]) {
                for (std::size_t row2i = 0; row2i < nterms; ++row2i) {
                    if (rowi != row2i && rowcount[rowi] &&
                        rowcount[rowi] <= rowcount[row2i]) {
                        bool dominates = true;
                        for (std::size_t n = 0; n < nl1; ++n) {
                            if (dommatrix[row2i][n] < dommatrix[rowi][n]) {
                                dominates = false;
                                break;
                            }
                        }
                        if (dominates) {
                            rowcount[row2i] = 0;
                            anythingchanged = true;
                            for (std::size_t primei = 0; primei < nl1; ++primei) {
                                if (dommatrix[row2i][primei]) {
                                    dommatrix[row2i][primei] = 0;
                                    colcount[primei] -= 1;
                                }
                            }
                        }
                    }
                }
            }
        }

        std::map<std::size_t, std::vector<int> > colcache;
        for (std::size_t coli = 0; coli < nl1; ++coli) {
            if (colcount[coli]) {
                std::map<std::size_t, std::vector<int> >::iterator itc =
                    colcache.find(coli);
                if (itc == colcache.end()) {
                    std::vector<int> col(nterms);
                    for (std::size_t i = 0; i < nterms; ++i)
                        col[i] = dommatrix[i][coli];
                    itc = colcache.insert(std::make_pair(coli, col)).first;
                }
                const std::vector<int> col = itc->second;
                for (std::size_t col2i = 0; col2i < nl1; ++col2i) {
                    if (coli != col2i && colcount[col2i] &&
                        colcount[coli] >= colcount[col2i]) {
                        std::map<std::size_t, std::vector<int> >::iterator it2 =
                            colcache.find(col2i);
                        if (it2 == colcache.end()) {
                            std::vector<int> col2(nterms);
                            for (std::size_t i = 0; i < nterms; ++i)
                                col2[i] = dommatrix[i][col2i];
                            it2 = colcache.insert(std::make_pair(col2i, col2)).first;
                        }
                        const std::vector<int> col2 = it2->second;
                        bool dominates = true;
                        for (std::size_t n = 0; n < nterms; ++n) {
                            if (col[n] < col2[n]) {
                                dominates = false;
                                break;
                            }
                        }
                        if (dominates) {
                            colcount[col2i] = 0;
                            anythingchanged = true;
                            for (std::size_t termi = 0; termi < nterms; ++termi) {
                                if (col2[termi] && dommatrix[termi][col2i]) {
                                    dommatrix[termi][col2i] = 0;
                                    rowcount[termi] -= 1;
                                }
                            }
                        }
                    }
                }
            }
        }

        if (!anythingchanged) {
            int maxterms = 0;
            long long bestcolidx = -1;
            for (std::size_t coli = 0; coli < nl1; ++coli) {
                int s = colcount[coli];
                if (s > maxterms) {
                    bestcolidx = static_cast<long long>(coli);
                    maxterms = s;
                }
            }
            if (bestcolidx != -1 && maxterms > 1) {
                const std::size_t best = static_cast<std::size_t>(bestcolidx);
                std::map<std::size_t, std::vector<int> >::iterator itb =
                    colcache.find(best);
                std::vector<int> bestcol;
                if (itb == colcache.end()) {
                    bestcol.assign(nterms, 0);
                    for (std::size_t i = 0; i < nterms; ++i)
                        bestcol[i] = dommatrix[i][best];
                } else {
                    bestcol = itb->second;
                }
                for (std::size_t primei = 0; primei < nl1; ++primei) {
                    if (primei != best) {
                        for (std::size_t termi = 0; termi < nterms; ++termi) {
                            if (bestcol[termi] && dommatrix[termi][primei]) {
                                dommatrix[termi][primei] = 0;
                                anythingchanged = true;
                                rowcount[termi] -= 1;
                                colcount[primei] -= 1;
                            }
                        }
                    }
                }
            }
        }
    }

    std::vector<std::vector<int> > out;
    for (std::size_t i = 0; i < nl1; ++i) {
        if (colcount[i]) out.push_back(l1[i]);
    }
    return out;
}

std::vector<int> ibin(long long n, int bits) {
    if (n < 0) throw BaseCoreError("negative numbers are not allowed");
    unsigned long long v = static_cast<unsigned long long>(n);
    std::vector<int> raw;
    if (v == 0) {
        // Python ibin(0, 0): f'{0:b}'.rjust(0, '0') == '0' -> [0].
        if (bits == 0) return std::vector<int>(1, 0);
        raw.push_back(0);
    } else {
        while (v > 0) {
            raw.push_back(static_cast<int>(v & 1ULL));
            v >>= 1;
        }
        std::reverse(raw.begin(), raw.end());
    }
    if (static_cast<int>(raw.size()) > bits) {
        std::ostringstream oss;
        oss << "`bits` must be >= " << raw.size();
        throw BaseCoreError(oss.str());
    }
    std::vector<int> out(static_cast<std::size_t>(bits - static_cast<int>(raw.size())), 0);
    out.insert(out.end(), raw.begin(), raw.end());
    return out;
}

void product_bits_rec(int pos, int n, std::vector<int>& cur,
                      std::vector<std::vector<int> >& out) {
    if (pos == n) {
        out.push_back(cur);
        return;
    }
    cur[static_cast<std::size_t>(pos)] = 0;
    product_bits_rec(pos + 1, n, cur, out);
    cur[static_cast<std::size_t>(pos)] = 1;
    product_bits_rec(pos + 1, n, cur, out);
}

std::vector<std::vector<int> > all_product_bits(int n) {
    if (n < 0 || static_cast<std::size_t>(n) > 16) {
        throw BaseCoreError("boolean combination count exceeds slice variable limit");
    }
    std::vector<std::vector<int> > out;
    std::vector<int> cur(static_cast<std::size_t>(n), 0);
    product_bits_rec(0, n, cur, out);
    return out;
}

std::vector<std::vector<int> > input_to_binlist(
    const std::vector<BoolInput>& inputlist,
    const std::vector<ExprPtr>& variables) {
    std::vector<std::vector<int> > binlist;
    if (!inputlist.empty() && variables.size() > 65536) {
        throw BaseCoreError("boolean variable count exceeds slice bit-width limit");
    }
    if (inputlist.size() > 4096) {
        throw BaseCoreError("boolean input list exceeds slice term limit");
    }
    for (std::size_t vi = 0; vi < variables.size(); ++vi) {
        if (!variables[vi]) throw BaseCoreError("null variable in boolean term");
    }
    const int bits = static_cast<int>(variables.size());
    for (std::size_t idx = 0; idx < inputlist.size(); ++idx) {
        const BoolInput& val = inputlist[idx];
        if (val.kind() == BoolInput::kInteger) {
            binlist.push_back(ibin(val.index(), bits));
        } else if (val.kind() == BoolInput::kBits) {
            if (static_cast<int>(val.bits().size()) != bits) {
                std::ostringstream oss;
                oss << "Each term must contain " << bits << " bits as there are\n"
                    << bits << " variables (or be an integer).";
                throw BaseCoreError(oss.str());
            }
            binlist.push_back(val.bits());
        } else {
            std::vector<std::size_t> nonspec;
            for (std::size_t k = 0; k < val.partial_values().size(); ++k) {
                if (!val.partial_values()[k].first) {
                    throw BaseCoreError("null key in partial boolean term");
                }
            }
            for (std::size_t i = 0; i < variables.size(); ++i) {
                bool specified = false;
                for (std::size_t k = 0; k < val.partial_values().size(); ++k) {
                    if (eq(val.partial_values()[k].first, variables[i])) {
                        specified = true;
                        break;
                    }
                }
                if (!specified) nonspec.push_back(i);
            }
            for (std::size_t k = 0; k < val.partial_values().size(); ++k) {
                bool found = false;
                for (std::size_t i = 0; i < variables.size(); ++i) {
                    if (eq(val.partial_values()[k].first, variables[i])) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    throw BaseCoreError("partial term key is not in variables");
                }
            }
            const std::vector<std::vector<int> > combos =
                all_product_bits(static_cast<int>(nonspec.size()));
            for (std::size_t c = 0; c < combos.size(); ++c) {
                std::vector<int> row(static_cast<std::size_t>(bits), 0);
                for (std::size_t k = 0; k < nonspec.size(); ++k) {
                    row[nonspec[k]] = combos[c][k];
                }
                for (std::size_t k = 0; k < val.partial_values().size(); ++k) {
                    for (std::size_t i = 0; i < variables.size(); ++i) {
                        if (eq(val.partial_values()[k].first, variables[i])) {
                            row[i] = val.partial_values()[k].second;
                            break;
                        }
                    }
                }
                binlist.push_back(row);
            }
        }
    }
    return binlist;
}

ExprPtr convert_to_vars_sop(const std::vector<int>& minterm,
                            const std::vector<ExprPtr>& variables) {
    if (minterm.size() > variables.size()) {
        throw BaseCoreError("tuple index out of range");
    }
    std::vector<ExprPtr> temp;
    for (std::size_t n = 0; n < minterm.size(); ++n) {
        if (minterm[n] == 3) continue;
        if (!variables[n]) throw BaseCoreError("null variable in boolean term");
        if (minterm[n] == 1) {
            temp.push_back(variables[n]);
        } else {
            temp.push_back(Not::make(variables[n]));
        }
    }
    return And::make(temp);
}

ExprPtr convert_to_vars_pos(const std::vector<int>& maxterm,
                            const std::vector<ExprPtr>& variables) {
    if (maxterm.size() > variables.size()) {
        throw BaseCoreError("tuple index out of range");
    }
    std::vector<ExprPtr> temp;
    for (std::size_t n = 0; n < maxterm.size(); ++n) {
        if (maxterm[n] == 3) continue;
        if (!variables[n]) throw BaseCoreError("null variable in boolean term");
        if (maxterm[n] == 0) {
            temp.push_back(variables[n]);
        } else {
            temp.push_back(Not::make(variables[n]));
        }
    }
    return Or::make(temp);
}

ExprPtr convert_to_vars_anf(const std::vector<int>& term,
                            const std::vector<ExprPtr>& variables) {
    if (term.size() > variables.size()) {
        throw BaseCoreError("tuple index out of range");
    }
    std::vector<ExprPtr> temp;
    for (std::size_t n = 0; n < term.size(); ++n) {
        if (!variables[n]) throw BaseCoreError("null variable in boolean term");
        if (term[n] == 1) temp.push_back(variables[n]);
    }
    if (temp.empty()) return boolean_true();
    return And::make(temp);
}

std::string bits_to_pylist(const std::vector<int>& bits) {
    std::string out = "[";
    for (std::size_t i = 0; i < bits.size(); ++i) {
        if (i != 0) out += ", ";
        out += bits[i] ? "1" : "0";
    }
    out += "]";
    return out;
}

bool has_row(const std::vector<std::vector<int> >& rows,
             const std::vector<int>& row) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i] == row) return true;
    }
    return false;
}

// _get_truthtable: rows of [const bits..., variable bits...] that are True.
std::vector<std::vector<int> > get_truthtable(
    const std::vector<ExprPtr>& variables, const ExprPtr& expr,
    const std::vector<int>& const_bits) {
    if (variables.size() > 16) {
        throw BaseCoreError("truth table variable count exceeds slice limit");
    }
    std::vector<std::pair<ExprPtr, std::vector<int> > > states;
    states.push_back(std::make_pair(expr, std::vector<int>()));
    for (int idx = static_cast<int>(variables.size()) - 1; idx >= 0; --idx) {
        std::vector<std::pair<ExprPtr, std::vector<int> > > next;
        const ExprPtr& v = variables[static_cast<std::size_t>(idx)];
        for (int pass = 0; pass < 2; ++pass) {
            const ExprPtr substitute = pass == 0 ? boolean_false() : boolean_true();
            for (std::size_t i = 0; i < states.size(); ++i) {
                if (states[i].first->kind() == NodeKind_BooleanFalse) continue;
                std::vector<std::pair<ExprPtr, ExprPtr> > mapping;
                mapping.push_back(std::make_pair(v, substitute));
                ExprPtr new_expr = replace_vars(states[i].first, mapping);
                std::vector<int> newbits(1, pass);
                newbits.insert(newbits.end(), states[i].second.begin(),
                               states[i].second.end());
                next.push_back(std::make_pair(new_expr, newbits));
            }
        }
        states.swap(next);
    }
    std::vector<std::vector<int> > rows;
    for (std::size_t i = 0; i < states.size(); ++i) {
        if (!py_truthy(states[i].first)) continue;
        std::vector<int> row = const_bits;
        row.insert(row.end(), states[i].second.begin(), states[i].second.end());
        rows.push_back(row);
    }
    if (rows.size() == 1 && rows[0].empty()) return std::vector<std::vector<int> >();
    return rows;
}

ExprPtr sop_form(const std::vector<ExprPtr>& variables,
                 const std::vector<std::vector<int> >& minterms,
                 const std::vector<std::vector<int> >& dontcares) {
    std::vector<std::vector<int> > combined = minterms;
    combined.insert(combined.end(), dontcares.begin(), dontcares.end());
    const std::vector<std::vector<int> > new_terms = simplified_pairs(combined);
    const std::vector<std::vector<int> > essential =
        rem_redundancy(new_terms, minterms);
    std::vector<ExprPtr> out;
    for (std::size_t i = 0; i < essential.size(); ++i)
        out.push_back(convert_to_vars_sop(essential[i], variables));
    return Or::make(out);
}

}  // namespace

// ---- Boolean atoms ---------------------------------------------------------

ExprPtr BooleanTrue::instance() {
    static ExprPtr value = ExprPtr(new BooleanTrue());
    return value;
}

ExprPtr BooleanFalse::instance() {
    static ExprPtr value = ExprPtr(new BooleanFalse());
    return value;
}

ExprPtr boolean_true() { return BooleanTrue::instance(); }
ExprPtr boolean_false() { return BooleanFalse::instance(); }

namespace {

struct BooleanSingletonRegistrar {
    BooleanSingletonRegistrar() {
        SingletonRegistry& reg = S();
        reg.register_factory("true", &boolean_true);
        reg.register_factory("false", &boolean_false);
    }
};

BooleanSingletonRegistrar g_boolean_singleton_registrar;

}  // namespace

// ---- Constructors ----------------------------------------------------------

ExprPtr as_Boolean(const ExprPtr& e) {
    if (!e) throw BaseCoreError("expecting bool or Boolean, not `None`.");
    if (e->is_Boolean()) return e;
    if (e->is_Symbol()) {
        const Tri z = ask(e, "zero");
        if (z == Tri_Unknown) return e;
        return z == Tri_True ? boolean_false() : boolean_true();
    }
    if (e->kind() == NodeKind_Integer) {
        const detail::RatData& d = detail::rat_data(e);
        if (d.p == 0) return boolean_false();
        if (d.p == 1) return boolean_true();
    }
    throw BaseCoreError("expecting bool or Boolean, not `" + printing::sstr(e) + "`.");
}

ExprPtr as_Boolean(bool b) { return b ? boolean_true() : boolean_false(); }

ExprPtr And::make(const std::vector<ExprPtr>& args) {
    std::vector<ExprPtr> norm;
    norm.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) norm.push_back(as_Boolean(args[i]));
    std::vector<ExprPtr> filtered;
    for (std::size_t i = 0; i < norm.size(); ++i) {
        const ExprPtr& a = norm[i];
        if (a->kind() == NodeKind_BooleanFalse) return boolean_false();
        if (a->kind() == NodeKind_BooleanTrue) continue;
        if (a->kind() == NodeKind_And) {
            const std::vector<ExprPtr>& sub = a->args();
            for (std::size_t j = 0; j < sub.size(); ++j) filtered.push_back(sub[j]);
        } else {
            filtered.push_back(a);
        }
    }
    std::vector<ExprPtr> uniq;
    for (std::size_t i = 0; i < filtered.size(); ++i)
        add_unique(uniq, filtered[i]);
    if (uniq.empty()) return boolean_true();
    if (uniq.size() == 1) return uniq[0];
    sort_ordered(uniq);
    return ExprPtr(new And(uniq));
}

ExprPtr Or::make(const std::vector<ExprPtr>& args) {
    std::vector<ExprPtr> norm;
    norm.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) norm.push_back(as_Boolean(args[i]));
    std::vector<ExprPtr> filtered;
    for (std::size_t i = 0; i < norm.size(); ++i) {
        const ExprPtr& a = norm[i];
        if (a->kind() == NodeKind_BooleanTrue) return boolean_true();
        if (a->kind() == NodeKind_BooleanFalse) continue;
        if (a->kind() == NodeKind_Or) {
            const std::vector<ExprPtr>& sub = a->args();
            for (std::size_t j = 0; j < sub.size(); ++j) filtered.push_back(sub[j]);
        } else {
            filtered.push_back(a);
        }
    }
    std::vector<ExprPtr> uniq;
    for (std::size_t i = 0; i < filtered.size(); ++i)
        add_unique(uniq, filtered[i]);
    if (uniq.empty()) return boolean_false();
    if (uniq.size() == 1) return uniq[0];
    sort_ordered(uniq);
    return ExprPtr(new Or(uniq));
}

ExprPtr Not::make(const ExprPtr& arg) {
    if (!arg) throw BaseCoreError("Not: null argument");
    if (arg->is_Number()) {
        return number_truthy(arg) ? boolean_false() : boolean_true();
    }
    if (arg->kind() == NodeKind_BooleanTrue) return boolean_false();
    if (arg->kind() == NodeKind_BooleanFalse) return boolean_true();
    if (arg->kind() == NodeKind_Not) return arg->args()[0];
    return ExprPtr(new Not(arg));
}

namespace {

void xor_toggle(std::vector<ExprPtr>& argset, const ExprPtr& value) {
    if (!remove_eq(argset, value)) argset.push_back(value);
}

}  // namespace

ExprPtr Xor::make(const std::vector<ExprPtr>& args, bool remove_true) {
    std::vector<ExprPtr> argset;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) throw BaseCoreError("Xor: null argument");
        ExprPtr arg = args[i];
        if (arg->is_Number() || is_boolean_atom_kind(arg->kind())) {
            if (truth_arg_truthy(arg)) {
                arg = boolean_true();
            } else {
                continue;
            }
        }
        if (arg->kind() == NodeKind_Xor) {
            const std::vector<ExprPtr>& sub = arg->args();
            for (std::size_t j = 0; j < sub.size(); ++j) xor_toggle(argset, sub[j]);
        } else {
            xor_toggle(argset, arg);
        }
    }
    if (argset.empty()) return boolean_false();
    if (argset.size() == 1) return argset[0];
    if (remove_true && has_eq(argset, boolean_true())) {
        remove_eq(argset, boolean_true());
        ExprPtr inner = Xor::make(argset, true);
        return Not::make(inner);
    }
    sort_ordered(argset);
    return ExprPtr(new Xor(argset));
}

ExprPtr Implies::make(const ExprPtr& aa, const ExprPtr& bb) {
    if (!aa || !bb) throw BaseCoreError("Implies: null argument");
    ExprPtr A = (aa->is_Number() || is_boolean_atom_kind(aa->kind()))
                    ? as_Boolean(truth_arg_truthy(aa) ? boolean_true() : boolean_false())
                    : aa;
    ExprPtr B = (bb->is_Number() || is_boolean_atom_kind(bb->kind()))
                    ? as_Boolean(truth_arg_truthy(bb) ? boolean_true() : boolean_false())
                    : bb;
    if (is_boolean_atom_kind(A->kind()) || is_boolean_atom_kind(B->kind())) {
        return Or::make(std::vector<ExprPtr>{Not::make(A), B});
    }
    if (eq(A, B)) return boolean_true();
    return ExprPtr(new Implies(aa, bb));
}

ExprPtr Equivalent::make(const std::vector<ExprPtr>& args) {
    std::vector<ExprPtr> argset;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) throw BaseCoreError("Equivalent: null argument");
        ExprPtr x = args[i];
        if (x->is_Number() || is_boolean_atom_kind(x->kind())) {
            x = truth_arg_truthy(x) ? boolean_true() : boolean_false();
        }
        add_unique(argset, x);
    }
    if (argset.size() <= 1) return boolean_true();
    if (has_eq(argset, boolean_true())) {
        remove_eq(argset, boolean_true());
        return And::make(argset);
    }
    if (has_eq(argset, boolean_false())) {
        remove_eq(argset, boolean_false());
        std::vector<ExprPtr> out;
        for (std::size_t i = 0; i < argset.size(); ++i)
            out.push_back(Not::make(argset[i]));
        return And::make(out);
    }
    sort_ordered(argset);
    return ExprPtr(new Equivalent(argset));
}

ExprPtr ITE::make(const ExprPtr& a, const ExprPtr& b, const ExprPtr& c) {
    ExprPtr A = as_Boolean(a);
    ExprPtr B = as_Boolean(b);
    ExprPtr C = as_Boolean(c);
    if (A->kind() == NodeKind_BooleanTrue) return B;
    if (A->kind() == NodeKind_BooleanFalse) return C;
    if (eq(B, C)) return B;
    if (B->kind() == NodeKind_BooleanTrue && C->kind() == NodeKind_BooleanFalse) {
        return A;
    }
    if (B->kind() == NodeKind_BooleanFalse && C->kind() == NodeKind_BooleanTrue) {
        return Not::make(A);
    }
    return ExprPtr(new ITE(A, B, C));
}

ExprPtr Nand::make(const std::vector<ExprPtr>& args) {
    return Not::make(And::make(args));
}
ExprPtr Nor::make(const std::vector<ExprPtr>& args) {
    return Not::make(Or::make(args));
}
ExprPtr Xnor::make(const std::vector<ExprPtr>& args) {
    return Not::make(Xor::make(args));
}
ExprPtr Exclusive::make(const std::vector<ExprPtr>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]) throw BaseCoreError("Exclusive::make: null argument");
    }
    std::vector<ExprPtr> and_args;
    for (std::size_t i = 0; i < args.size(); ++i) {
        for (std::size_t j = i + 1; j < args.size(); ++j) {
            and_args.push_back(Not::make(And::make(std::vector<ExprPtr>{args[i], args[j]})));
        }
    }
    return And::make(and_args);
}

// ---- Boolean predicates ----------------------------------------------------

bool is_literal(const ExprPtr& expr) {
    if (!expr) return false;
    if (expr->kind() == NodeKind_Not) return is_literal(expr->args()[0]);
    if (is_boolean_atom_kind(expr->kind())) return true;
    if (expr->is_Atom()) return true;
    if (!is_boolean_function_kind(expr->kind())) {
        const std::vector<ExprPtr>& args = expr->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!args[i]->is_Atom()) return false;
        }
        return true;
    }
    return false;
}

std::vector<ExprPtr> conjuncts(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("conjuncts: null expression");
    if (expr->kind() == NodeKind_And) return expr->args();
    return std::vector<ExprPtr>(1, expr);
}

std::vector<ExprPtr> disjuncts(const ExprPtr& expr) {
    if (!expr) throw BaseCoreError("disjuncts: null expression");
    if (expr->kind() == NodeKind_Or) return expr->args();
    return std::vector<ExprPtr>(1, expr);
}

bool is_anf(const ExprPtr& expr) {
    if (!expr) return false;
    if (is_literal(expr) && expr->kind() != NodeKind_Not) return true;
    if (expr->kind() == NodeKind_And) {
        const std::vector<ExprPtr>& args = expr->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!args[i]->is_Symbol()) return false;
        }
        return true;
    }
    if (expr->kind() == NodeKind_Xor) {
        const std::vector<ExprPtr>& args = expr->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            const ExprPtr& arg = args[i];
            if (arg->kind() == NodeKind_And) {
                const std::vector<ExprPtr>& sub = arg->args();
                for (std::size_t j = 0; j < sub.size(); ++j) {
                    if (!sub[j]->is_Symbol()) return false;
                }
            } else if (is_literal(arg)) {
                if (arg->kind() == NodeKind_Not) return false;
            } else {
                return false;
            }
        }
        return true;
    }
    return false;
}

bool is_nnf(const ExprPtr& expr, bool simplified) {
    if (!expr) return false;
    if (is_literal(expr)) return true;
    std::vector<ExprPtr> stack(1, expr);
    while (!stack.empty()) {
        ExprPtr cur = stack.back();
        stack.pop_back();
        if (cur->kind() == NodeKind_And || cur->kind() == NodeKind_Or) {
            const std::vector<ExprPtr>& args = cur->args();
            if (simplified) {
                for (std::size_t i = 0; i < args.size(); ++i) {
                    if (has_eq(args, Not::make(args[i]))) return false;
                }
            }
            for (std::size_t i = 0; i < args.size(); ++i) stack.push_back(args[i]);
        } else if (!is_literal(cur)) {
            return false;
        }
    }
    return true;
}

bool is_cnf(const ExprPtr& expr) {
    if (!expr) return false;
    return is_form(expr, NodeKind_And, NodeKind_Or);
}
bool is_dnf(const ExprPtr& expr) {
    if (!expr) return false;
    return is_form(expr, NodeKind_Or, NodeKind_And);
}

// ---- NNF / CNF / DNF / ANF -------------------------------------------------

ExprPtr to_nnf(const ExprPtr& expr, bool simplify, const std::string& form) {
    if (!expr) throw BaseCoreError("to_nnf: null expression");
    if (is_nnf(expr, simplify)) return expr;
    return to_nnf_expr(expr, simplify, form);
}

ExprPtr eliminate_implications(const ExprPtr& expr, const std::string& form) {
    return to_nnf(expr, false, form);
}

ExprPtr to_cnf(const ExprPtr& expr, bool simplify, bool force) {
    if (!expr) throw BaseCoreError("to_cnf: null expression");
    if (!is_boolean_function_kind(expr->kind())) return expr;
    if (simplify) {
        if (!force && predicate_count(expr) > 8) {
            throw BaseCoreError(
                "To simplify a logical expression with more than 8 variables may take a\n"
                "long time and requires the use of `force=True`.");
        }
        return simplify_logic(expr, "cnf", true, force);
    }
    if (is_cnf(expr)) return expr;
    ExprPtr e = eliminate_implications(expr, "cnf");
    return distribute_and_over_or(e);
}

ExprPtr to_dnf(const ExprPtr& expr, bool simplify, bool force) {
    if (!expr) throw BaseCoreError("to_dnf: null expression");
    if (!is_boolean_function_kind(expr->kind())) return expr;
    if (simplify) {
        if (!force && predicate_count(expr) > 8) {
            throw BaseCoreError(
                "To simplify a logical expression with more than 8 variables may take a\n"
                "long time and requires the use of `force=True`.");
        }
        return simplify_logic(expr, "dnf", true, force);
    }
    if (is_dnf(expr)) return expr;
    ExprPtr e = eliminate_implications(expr, "dnf");
    if (is_dnf(e)) return e;
    return distribute_or_over_and(e);
}

ExprPtr to_anf(const ExprPtr& expr, bool deep) {
    if (!expr) throw BaseCoreError("to_anf: null expression");
    if (is_anf(expr)) return expr;
    return to_anf_expr(expr, deep);
}

ExprPtr distribute_and_over_or(const ExprPtr& expr) {
    return distribute_generic(expr, NodeKind_And, NodeKind_Or);
}
ExprPtr distribute_or_over_and(const ExprPtr& expr) {
    return distribute_generic(expr, NodeKind_Or, NodeKind_And);
}
ExprPtr distribute_xor_over_and(const ExprPtr& expr) {
    return distribute_generic(expr, NodeKind_Xor, NodeKind_And);
}

// ---- int representations ---------------------------------------------------

std::vector<std::set<int> > to_int_repr(const std::vector<ExprPtr>& clauses,
                                        const std::vector<ExprPtr>& symbols) {
    std::vector<ExprPtr> vars;
    for (std::vector<ExprPtr>::const_iterator it = symbols.begin();
         it != symbols.end(); ++it) {
        if (!*it) throw BaseCoreError("to_int_repr: null symbol");
        vars.push_back(*it);
    }
    std::vector<std::set<int> > out;
    for (std::size_t i = 0; i < clauses.size(); ++i) {
        const ExprPtr& c = clauses[i];
        if (!c) throw BaseCoreError("to_int_repr: null clause");
        std::vector<ExprPtr> parts =
            c->kind() == NodeKind_Or ? c->args() : std::vector<ExprPtr>(1, c);
        std::set<int> row;
        for (std::size_t j = 0; j < parts.size(); ++j) {
            if (!parts[j]) throw BaseCoreError("to_int_repr: null literal");
            bool neg = parts[j]->kind() == NodeKind_Not;
            const ExprPtr& target = neg ? parts[j]->args()[0] : parts[j];
            int index = -1;
            for (std::size_t k = 0; k < vars.size(); ++k) {
                if (eq(vars[k], target)) {
                    index = static_cast<int>(k) + 1;
                    break;
                }
            }
            if (index < 0) throw BaseCoreError("to_int_repr: unknown symbol");
            row.insert(neg ? -index : index);
        }
        out.push_back(row);
    }
    return out;
}

long long term_to_integer(const std::string& term) {
    long long v = 0;
    if (term.empty()) throw BaseCoreError("invalid literal for int() with base 2: ''");
    for (std::size_t i = 0; i < term.size(); ++i) {
        if (term[i] != '0' && term[i] != '1') {
            throw BaseCoreError("invalid literal for int() with base 2: '" + term + "'");
        }
        const long long bit = term[i] - '0';
        if (v > (std::numeric_limits<long long>::max() - bit) / 2) {
            throw BaseCoreError("term_to_integer: result does not fit in long long");
        }
        v = v * 2 + bit;
    }
    return v;
}

long long term_to_integer(const std::vector<int>& term) {
    std::string s;
    for (std::size_t i = 0; i < term.size(); ++i)
        s.push_back(term[i] ? '1' : '0');
    return term_to_integer(s);
}

std::vector<int> integer_to_term(long long value, int bits) {
    if (bits > 1000000) {
        throw BaseCoreError("integer_to_term: bits exceeds slice limit");
    }
    return ibin(value, bits);
}

// ---- truth_table -----------------------------------------------------------

std::vector<TruthTableRow> truth_table(const ExprPtr& expr,
                                       const std::vector<ExprPtr>& variables,
                                       bool input) {
    if (!expr) throw BaseCoreError("truth_table: null expression");
    std::vector<TruthTableRow> out;
    if (!is_boolean_function_kind(expr->kind()) && !is_literal(expr)) return out;
    for (std::size_t i = 0; i < variables.size(); ++i) {
        if (!variables[i]) throw BaseCoreError("truth_table: null variable");
    }
    const int n = static_cast<int>(variables.size());
    const std::vector<std::vector<int> > combos = all_product_bits(n);
    for (std::size_t r = 0; r < combos.size(); ++r) {
        std::vector<std::pair<ExprPtr, ExprPtr> > mapping;
        for (int i = 0; i < n; ++i) {
            mapping.push_back(std::make_pair(
                variables[static_cast<std::size_t>(i)],
                Integer::make(combos[r][static_cast<std::size_t>(i)])));
        }
        TruthTableRow row;
        if (input) row.inputs = combos[r];
        row.value = replace_vars(expr, mapping);
        out.push_back(row);
    }
    return out;
}

// ---- SOP / POS / ANF forms -------------------------------------------------

BoolInput::BoolInput(long long index)
    : kind_(kInteger), index_(index) {}
BoolInput::BoolInput(const std::vector<int>& bits)
    : kind_(kBits), index_(0), bits_(bits) {}
BoolInput::BoolInput(std::initializer_list<int> bits)
    : kind_(kBits), index_(0), bits_(bits) {}
BoolInput BoolInput::partial(
    const std::vector<std::pair<ExprPtr, int> >& values) {
    BoolInput out(0);
    out.kind_ = kPartial;
    out.partial_ = values;
    return out;
}

ExprPtr SOPform(const std::vector<ExprPtr>& variables,
                const std::vector<BoolInput>& minterms,
                const std::vector<BoolInput>& dontcares) {
    if (minterms.empty()) return boolean_false();
    const std::vector<std::vector<int> > mt =
        input_to_binlist(minterms, variables);
    const std::vector<std::vector<int> > dc =
        input_to_binlist(dontcares, variables);
    for (std::size_t i = 0; i < dc.size(); ++i) {
        if (has_row(mt, dc[i])) {
            throw BaseCoreError(bits_to_pylist(dc[i]) +
                                " in minterms is also in dontcares");
        }
    }
    return sop_form(variables, mt, dc);
}

ExprPtr POSform(const std::vector<ExprPtr>& variables,
                const std::vector<BoolInput>& minterms,
                const std::vector<BoolInput>& dontcares) {
    if (minterms.empty()) return boolean_false();
    const std::vector<std::vector<int> > mt =
        input_to_binlist(minterms, variables);
    const std::vector<std::vector<int> > dc =
        input_to_binlist(dontcares, variables);
    for (std::size_t i = 0; i < dc.size(); ++i) {
        if (has_row(mt, dc[i])) {
            throw BaseCoreError(bits_to_pylist(dc[i]) +
                                " in minterms is also in dontcares");
        }
    }
    std::vector<std::vector<int> > maxterms;
    const std::vector<std::vector<int> > all =
        all_product_bits(static_cast<int>(variables.size()));
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!has_row(mt, all[i]) && !has_row(dc, all[i])) maxterms.push_back(all[i]);
    }
    std::vector<std::vector<int> > combined = maxterms;
    combined.insert(combined.end(), dc.begin(), dc.end());
    const std::vector<std::vector<int> > new_terms = simplified_pairs(combined);
    const std::vector<std::vector<int> > essential =
        rem_redundancy(new_terms, maxterms);
    std::vector<ExprPtr> out;
    for (std::size_t i = 0; i < essential.size(); ++i)
        out.push_back(convert_to_vars_pos(essential[i], variables));
    return And::make(out);
}

std::vector<int> anf_coeffs(const std::vector<int>& truthvalues) {
    const std::size_t len = truthvalues.size();
    if (len == 0 || (len & (len - 1)) != 0) {
        std::ostringstream oss;
        oss << "The number of truth values must be a power of two, got " << len;
        throw BaseCoreError(oss.str());
    }
    int n = 0;
    while ((static_cast<std::size_t>(1) << n) < len) ++n;
    std::vector<std::vector<int> > coeffs;
    for (std::size_t i = 0; i < truthvalues.size(); ++i)
        coeffs.push_back(std::vector<int>(1, truthvalues[i]));
    for (int i = 0; i < n; ++i) {
        std::vector<std::vector<int> > tmp;
        const std::size_t count =
            static_cast<std::size_t>(1) << (n - i - 1);
        for (std::size_t j = 0; j < count; ++j) {
            const std::vector<int>& left = coeffs[2 * j];
            const std::vector<int>& right = coeffs[2 * j + 1];
            std::vector<int> row = left;
            for (std::size_t k = 0; k < right.size(); ++k) row.push_back(left[k] ^ right[k]);
            tmp.push_back(row);
        }
        coeffs.swap(tmp);
    }
    return coeffs[0];
}

ExprPtr ANFform(const std::vector<ExprPtr>& variables,
                const std::vector<int>& truthvalues) {
    const std::size_t n_vars = variables.size();
    const std::size_t n_values = truthvalues.size();
    if (n_vars >= 63) {
        std::ostringstream oss;
        oss << "The number of truth values must be equal to 2^" << n_vars
            << ", got " << n_values;
        throw BaseCoreError(oss.str());
    }
    const std::size_t expected = static_cast<std::size_t>(1) << n_vars;
    if (n_values != expected) {
        std::ostringstream oss;
        oss << "The number of truth values must be equal to 2^" << n_vars
            << ", got " << n_values;
        throw BaseCoreError(oss.str());
    }
    if (n_vars > 16) {
        throw BaseCoreError("boolean ANF variable count exceeds slice limit");
    }
    const std::vector<int> coeffs = anf_coeffs(truthvalues);
    const std::vector<std::vector<int> > combos =
        all_product_bits(static_cast<int>(n_vars));
    std::vector<ExprPtr> terms;
    for (std::size_t i = 0; i < combos.size(); ++i) {
        if (coeffs[i] == 1) terms.push_back(convert_to_vars_anf(combos[i], variables));
    }
    return Xor::make(terms, false);
}

ExprPtr bool_minterm(long long k, const std::vector<ExprPtr>& variables) {
    return convert_to_vars_sop(ibin(k, static_cast<int>(variables.size())), variables);
}
ExprPtr bool_minterm(const std::vector<int>& k,
                     const std::vector<ExprPtr>& variables) {
    return convert_to_vars_sop(k, variables);
}
ExprPtr bool_maxterm(long long k, const std::vector<ExprPtr>& variables) {
    return convert_to_vars_pos(ibin(k, static_cast<int>(variables.size())), variables);
}
ExprPtr bool_maxterm(const std::vector<int>& k,
                     const std::vector<ExprPtr>& variables) {
    return convert_to_vars_pos(k, variables);
}
ExprPtr bool_monomial(long long k, const std::vector<ExprPtr>& variables) {
    return convert_to_vars_anf(ibin(k, static_cast<int>(variables.size())), variables);
}
ExprPtr bool_monomial(const std::vector<int>& k,
                      const std::vector<ExprPtr>& variables) {
    return convert_to_vars_anf(k, variables);
}

// ---- simplify_logic --------------------------------------------------------

ExprPtr simplify_logic(const ExprPtr& expr_in, const std::string& form,
                       bool deep, bool force, const ExprPtr& dontcare_in) {
    (void)deep;
    if (!(form.empty() || form == "cnf" || form == "dnf")) {
        throw BaseCoreError("form can be cnf or dnf only");
    }
    if (!expr_in) throw BaseCoreError("simplify_logic: null expression");
    ExprPtr expr = expr_in;
    if (!form.empty()) {
        bool form_ok = form == "cnf" ? is_cnf(expr) : is_dnf(expr);
        if (form_ok && !dontcare_in) {
            bool all_lit = true;
            const std::vector<ExprPtr>& a = expr->args();
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (!is_literal(a[i])) {
                    all_lit = false;
                    break;
                }
            }
            if (all_lit) return expr;
        }
    }
    if (!is_boolean_function_kind(expr->kind()) && !dontcare_in) return expr;

    ExprPtr dontcare = dontcare_in;
    std::vector<ExprPtr> variables;
    collect_predicates(expr, variables);
    if (dontcare) {
        std::vector<ExprPtr> preds = variables;
        collect_predicates(dontcare, variables);
        if (!force && variables.size() > 8) {
            variables = preds;
            dontcare = ExprPtr();
        }
    }
    if (!force && variables.size() > 8) return expr;

    sort_ordered(variables);
    std::vector<int> const_vals;
    std::vector<ExprPtr> var_vals;
    for (std::size_t i = 0; i < variables.size(); ++i) {
        const NodeKind k = variables[i]->kind();
        if (k == NodeKind_BooleanTrue) {
            const_vals.push_back(1);
        } else if (k == NodeKind_BooleanFalse) {
            const_vals.push_back(0);
        } else if (variables[i]->is_Number() && variables[i]->kind() == NodeKind_Integer &&
                   (detail::rat_data(variables[i]).p == 0 ||
                    detail::rat_data(variables[i]).p == 1)) {
            // SymPy's `x in (True, False)` treats Integer 0/1 as constants in
            // the sift step.
            const_vals.push_back(detail::rat_data(variables[i]).p == 1 ? 1 : 0);
        } else {
            var_vals.push_back(variables[i]);
        }
    }

    std::vector<ExprPtr> table_vars;
    for (std::size_t i = 0; i < const_vals.size(); ++i)
        table_vars.push_back(Integer::make(const_vals[i]));
    table_vars.insert(table_vars.end(), var_vals.begin(), var_vals.end());

    std::vector<std::vector<int> > truthtable =
        get_truthtable(var_vals, expr, const_vals);
    std::vector<std::vector<int> > dctruthtable;
    if (dontcare) {
        dctruthtable = get_truthtable(var_vals, dontcare, const_vals);
        std::vector<std::vector<int> > filtered;
        for (std::size_t i = 0; i < truthtable.size(); ++i) {
            if (!has_row(dctruthtable, truthtable[i])) filtered.push_back(truthtable[i]);
        }
        truthtable.swap(filtered);
    }

    const std::size_t vars = table_vars.size();
    if (vars > 16) {
        throw BaseCoreError("simplify_logic variable count exceeds slice limit");
    }
    const std::size_t threshold =
        vars == 0 ? 1 : (static_cast<std::size_t>(1) << (vars - 1));
    const bool big = truthtable.size() >= threshold;
    if (form == "dnf" || (form.empty() && big)) {
        return sop_form(table_vars, truthtable, dctruthtable);
    }
    // POS path: reuse POSform on the table variables, but note that when
    // constants were prepended the minterms carry the constant prefix bits.
    // POSform computes maxterms over all combinations of table_vars; rows in
    // truthtable/dctruthtable always have the constant prefix, so this matches
    // upstream simplify_logic's direct call to POSform.
    std::vector<std::vector<int> > maxterms;
    const std::vector<std::vector<int> > all =
        all_product_bits(static_cast<int>(vars));
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!has_row(truthtable, all[i]) && !has_row(dctruthtable, all[i])) {
            maxterms.push_back(all[i]);
        }
    }
    std::vector<std::vector<int> > combined = maxterms;
    combined.insert(combined.end(), dctruthtable.begin(), dctruthtable.end());
    const std::vector<std::vector<int> > new_terms = simplified_pairs(combined);
    const std::vector<std::vector<int> > essential =
        rem_redundancy(new_terms, maxterms);
    std::vector<ExprPtr> out;
    for (std::size_t i = 0; i < essential.size(); ++i)
        out.push_back(convert_to_vars_pos(essential[i], table_vars));
    return And::make(out);
}

int gateinputcount(const ExprPtr& expr) {
    // SymPy's Boolean ABC treats plain Symbols as Boolean instances (they can
    // be used as Boolean expressions), so both Boolean nodes and Symbols are
    // accepted here; Numbers/Add/Mul/Pow stay rejected with TypeError.
    if (!expr || !(expr->is_Boolean() || expr->is_Symbol())) {
        throw BaseCoreError("Expression must be Boolean");
    }
    switch (expr->kind()) {
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Xor:
        case NodeKind_Not:
        case NodeKind_ITE: {
            int total = static_cast<int>(expr->args().size());
            for (std::size_t i = 0; i < expr->args().size(); ++i)
                total += gateinputcount(expr->args()[i]);
            return total;
        }
        default:
            return 0;
    }
}

}  // namespace symcpp