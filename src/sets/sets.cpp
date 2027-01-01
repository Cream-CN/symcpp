// SymC++ sets/sets.cpp
// Port slice of sympy/sets/sets.py (frozen upstream 0e98924aa6e5).
//
// Scope: FiniteSet (finite real numbers / symbols), Interval with finite real
// numeric endpoints, Union / Intersection / Complement simplification for
// those sets, and three-valued membership / subset / disjoint queries.
#include "symcpp/sets/sets.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/logic/boolalg.hpp"

namespace symcpp {
namespace {

Tri tri_and(Tri a, Tri b) {
    if (a == Tri_False || b == Tri_False) return Tri_False;
    if (a == Tri_True && b == Tri_True) return Tri_True;
    return Tri_Unknown;
}

Tri tri_or(Tri a, Tri b) {
    if (a == Tri_True || b == Tri_True) return Tri_True;
    if (a == Tri_False && b == Tri_False) return Tri_False;
    return Tri_Unknown;
}

bool is_number_expr(const ExprPtr& e) {
    return e && (e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational ||
                 e->kind() == NodeKind_Float);
}

bool is_set_expr(const ExprPtr& e) {
    return e && e->is_Set();
}

void require_set(const ExprPtr& e, const char* where) {
    if (!is_set_expr(e)) {
        throw SetError(std::string("sets: ") + where + " expects Set arguments");
    }
}

// Numeric comparison for the number kinds in this slice.
// Returns -1 / 0 / 1, or 2 when the comparison cannot be decided.
int num_cmp(const ExprPtr& a, const ExprPtr& b) {
    if (!is_number_expr(a) || !is_number_expr(b)) return 2;
    ExprPtr diff = sub(a, b);
    if (ask(diff, "zero") == Tri_True) return 0;
    if (ask(diff, "positive") == Tri_True) return 1;
    if (ask(diff, "negative") == Tri_True) return -1;
    // Float/Rational mixed subtraction can leave an unevaluated or float
    // difference; ask("zero"/"positive") normally resolves it.  Fall back to
    // a structural comparison only when the two representations are equal.
    if (eq(a, b)) return 0;
    return 2;
}

bool value_equal(const ExprPtr& a, const ExprPtr& b) {
    if (!a || !b) return false;
    if (a.get() == b.get()) return true;
    if (is_number_expr(a) && is_number_expr(b)) {
        int c = num_cmp(a, b);
        if (c != 2) return c == 0;
    }
    return eq(a, b);
}

bool contains_finite_set_deep(const ExprPtr& e) {
    if (!e) return false;
    if (e->is_FiniteSet()) return true;
    if (e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational ||
        e->kind() == NodeKind_Float || e->kind() == NodeKind_Symbol) {
        return false;
    }
    const std::vector<ExprPtr>& a = e->args();
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (contains_finite_set_deep(a[i])) return true;
    }
    return false;
}

// StrPrinter display order (default_sort_key): numbers numerically first,
// then the remaining objects in Basic.compare order.
bool display_element_less(const ExprPtr& a, const ExprPtr& b) {
    bool na = is_number_expr(a);
    bool nb = is_number_expr(b);
    if (na && nb) {
        int c = num_cmp(a, b);
        if (c != 2 && c != 0) return c < 0;
        return compare(a, b) < 0;
    }
    if (na != nb) return na;
    return compare(a, b) < 0;
}

// True infimum of a Set object, mirroring the `.inf` property used by
// Set._infimum_key.  Plain numbers are NOT Set objects and have no `.inf`
// attribute, so _infimum_key(number) returns oo; only Set objects (Interval,
// FiniteSet, Union, Intersection, ...) get a finite key here.
bool set_infimum_key(const ExprPtr& e, ExprPtr& key) {
    if (!e || !e->is_Set()) return false;
    if (e->is_Interval()) {
        key = static_cast<const Interval&>(*e).start();
        return true;
    }
    if (e->is_FiniteSet()) {
        // FiniteSet.inf = Min(*self); symbolic/unknown members make Min
        // non-comparable, which _infimum_key turns into oo.
        const std::vector<ExprPtr>& items = e->args();
        if (items.empty()) return false;
        bool found = false;
        ExprPtr best;
        for (std::size_t i = 0; i < items.size(); ++i) {
            ExprPtr k;
            bool ok = false;
            if (is_number_expr(items[i])) {
                k = items[i];
                ok = true;
            } else if (items[i]->is_Set()) {
                ok = set_infimum_key(items[i], k);
            }
            if (!ok) return false;
            if (!found) {
                best = k;
                found = true;
                continue;
            }
            int c = num_cmp(k, best);
            if (c == 2) return false;
            if (c < 0) best = k;
        }
        if (!found) return false;
        key = best;
        return true;
    }
    if (e->is_Union()) {
        // Union.inf = Min(*[set.inf for set in args]); any non-finite
        // component makes the property raise, so _infimum_key yields +oo.
        const std::vector<ExprPtr>& items = e->args();
        if (items.empty()) return false;
        bool found = false;
        ExprPtr best;
        for (std::size_t i = 0; i < items.size(); ++i) {
            ExprPtr k;
            if (!set_infimum_key(items[i], k)) return false;
            if (!found) {
                best = k;
                found = true;
                continue;
            }
            int c = num_cmp(k, best);
            if (c == 2) return false;
            if (c < 0) best = k;
        }
        if (!found) return false;
        key = best;
        return true;
    }
    // Intersection and Complement inherit Set._inf which raises
    // NotImplementedError; Set._infimum_key turns that into +oo.
    return false;
}

// Set._infimum_key applied to an object: Sets use their .inf; plain numbers
// and symbols have no .inf property and therefore sort at +oo.
bool object_infimum_key(const ExprPtr& e, ExprPtr& key) {
    if (!e || !e->is_Set()) return false;
    return set_infimum_key(e, key);
}

std::size_t expr_node_count(const ExprPtr& e) {
    if (!e) return 0;
    std::size_t n = 1;
    const std::vector<ExprPtr>& a = e->args();
    for (std::size_t i = 0; i < a.size(); ++i) n += expr_node_count(a[i]);
    return n;
}

bool infimum_less(const ExprPtr& a, const ExprPtr& b) {
    ExprPtr ka;
    ExprPtr kb;
    bool fa = object_infimum_key(a, ka);
    bool fb = object_infimum_key(b, kb);
    bool tie = false;
    if (fa && fb) {
        int c = num_cmp(ka, kb);
        if (c == 2) tie = true;
        else if (c == 0) tie = true;
        else return c < 0;
    } else if (fa != fb) {
        return fa;
    } else {
        tie = true;
    }
    if (tie) {
        // ordered(): after Set._infimum_key ties, compare node count before
        // default_sort_key (SymPy sorting._nodes).
        std::size_t na = expr_node_count(a);
        std::size_t nb = expr_node_count(b);
        if (na != nb) return na < nb;
    }
    // Remaining tie: deterministic default_sort_key order (numeric numbers
    // first, then Basic.compare).
    return display_element_less(a, b);
}

bool interval_start_less(const ExprPtr& a, const ExprPtr& b) {
    int c = num_cmp(static_cast<const Interval&>(*a).start(),
                    static_cast<const Interval&>(*b).start());
    if (c != 2 && c != 0) return c < 0;
    if (c == 0) {
        int ce = num_cmp(static_cast<const Interval&>(*a).end(),
                         static_cast<const Interval&>(*b).end());
        if (ce != 2 && ce != 0) return ce < 0;
    }
    return compare(a, b) < 0;
}


}  // namespace

// ---------------------------------------------------------------------------
// Singletons and basic classes
// ---------------------------------------------------------------------------

ExprPtr EmptySet::instance() {
    static const ExprPtr value(new EmptySet());
    return value;
}

ExprPtr UniversalSet::instance() {
    static const ExprPtr value(new UniversalSet());
    return value;
}

// ---------------------------------------------------------------------------
// FiniteSet
// ---------------------------------------------------------------------------

ExprPtr FiniteSet::make(const std::vector<ExprPtr>& items) {
    if (items.empty()) return empty_set();
    std::vector<ExprPtr> dedup;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (!items[i]) throw SetError("sets: FiniteSet element cannot be null");
        bool seen = false;
        for (std::size_t j = 0; j < dedup.size(); ++j) {
            if (value_equal(dedup[j], items[i])) {
                seen = true;
                break;
            }
        }
        if (!seen) dedup.push_back(items[i]);
    }
    std::stable_sort(dedup.begin(), dedup.end(), infimum_less);
    return ExprPtr(new FiniteSet(dedup));
}

ExprPtr FiniteSet::make(std::initializer_list<ExprPtr> items) {
    return make(std::vector<ExprPtr>(items));
}

ExprPtr finite_set(const std::vector<ExprPtr>& items) {
    return FiniteSet::make(items);
}

// ---------------------------------------------------------------------------
// Interval
// ---------------------------------------------------------------------------

bool Interval::left_open() const {
    return args().size() > 2 && args()[2] && args()[2]->is_BooleanTrue();
}

bool Interval::right_open() const {
    return args().size() > 3 && args()[3] && args()[3]->is_BooleanTrue();
}

ExprPtr Interval::measure() const {
    return sub(end(), start());
}

ExprPtr Interval::make(const ExprPtr& start, const ExprPtr& end, bool left_open_in,
                       bool right_open_in) {
    if (!start || !end) {
        throw SetError("sets: Interval endpoints cannot be null");
    }
    if (!is_number_expr(start) || !is_number_expr(end)) {
        throw SetError("sets: Non-real intervals are not supported in this slice");
    }
    int c = num_cmp(start, end);
    if (c == 2) {
        throw SetError("sets: Interval endpoints must be comparable in this slice");
    }
    if (c > 0) return empty_set();
    if (c == 0) {
        if (left_open_in || right_open_in) return empty_set();
        return FiniteSet::make(std::vector<ExprPtr>(1, start));
    }
    std::vector<ExprPtr> args;
    args.push_back(start);
    args.push_back(end);
    args.push_back(left_open_in ? boolean_true() : boolean_false());
    args.push_back(right_open_in ? boolean_true() : boolean_false());
    return ExprPtr(new Interval(args));
}

ExprPtr Interval::open(const ExprPtr& start, const ExprPtr& end) {
    return make(start, end, true, true);
}

ExprPtr Interval::Lopen(const ExprPtr& start, const ExprPtr& end) {
    return make(start, end, true, false);
}

ExprPtr Interval::Ropen(const ExprPtr& start, const ExprPtr& end) {
    return make(start, end, false, true);
}

ExprPtr interval(const ExprPtr& start, const ExprPtr& end, bool left_open,
                 bool right_open) {
    return Interval::make(start, end, left_open, right_open);
}

ExprPtr interval_open(const ExprPtr& start, const ExprPtr& end) {
    return Interval::open(start, end);
}

ExprPtr interval_lopen(const ExprPtr& start, const ExprPtr& end) {
    return Interval::Lopen(start, end);
}

ExprPtr interval_ropen(const ExprPtr& start, const ExprPtr& end) {
    return Interval::Ropen(start, end);
}

// ---------------------------------------------------------------------------
// Helpers for set operations
// ---------------------------------------------------------------------------

namespace {

// Merge two intervals if their union is a single interval.  Returns true and
// stores the merged interval in `out`; returns false otherwise.
bool merge_two_intervals(const ExprPtr& a_in, const ExprPtr& b_in, ExprPtr& out) {
    ExprPtr a = a_in;
    ExprPtr b = b_in;
    int cs = num_cmp(static_cast<const Interval&>(*a).start(),
                     static_cast<const Interval&>(*b).start());
    if (cs == 2) return false;
    if (cs > 0) std::swap(a, b);

    const Interval& ia = static_cast<const Interval&>(*a);
    const Interval& ib = static_cast<const Interval&>(*b);
    int ce = num_cmp(ia.end(), ib.start());
    if (ce == 2) return false;
    bool overlap = ce > 0 || (ce == 0 && !(ia.right_open() && ib.left_open()));
    if (!overlap) return false;

    int cs2 = num_cmp(ia.start(), ib.start());
    ExprPtr start;
    bool left_open;
    if (cs2 == 0) {
        start = ia.start();
        left_open = ia.left_open() && ib.left_open();
    } else {
        start = ia.start();
        left_open = ia.left_open();
    }

    int cend = num_cmp(ia.end(), ib.end());
    ExprPtr end;
    bool right_open;
    if (cend > 0) {
        end = ia.end();
        right_open = ia.right_open();
    } else if (cend < 0) {
        end = ib.end();
        right_open = ib.right_open();
    } else {
        end = ia.end();
        right_open = ia.right_open() && ib.right_open();
    }
    out = Interval::make(start, end, left_open, right_open);
    return true;
}

// Intersect two Interval nodes.  Returns EmptySet, FiniteSet (a single shared
// endpoint) or Interval.
ExprPtr intersect_two_intervals(const ExprPtr& a, const ExprPtr& b) {
    const Interval& ia = static_cast<const Interval&>(*a);
    const Interval& ib = static_cast<const Interval&>(*b);

    int cs = num_cmp(ia.start(), ib.start());
    ExprPtr start;
    bool left_open;
    if (cs > 0) {
        start = ia.start();
        left_open = ia.left_open();
    } else if (cs < 0) {
        start = ib.start();
        left_open = ib.left_open();
    } else {
        start = ia.start();
        left_open = ia.left_open() || ib.left_open();
    }

    int ce = num_cmp(ia.end(), ib.end());
    ExprPtr end;
    bool right_open;
    if (ce < 0) {
        end = ia.end();
        right_open = ia.right_open();
    } else if (ce > 0) {
        end = ib.end();
        right_open = ib.right_open();
    } else {
        end = ia.end();
        right_open = ia.right_open() || ib.right_open();
    }

    int c = num_cmp(start, end);
    if (c == 2) {
        // Fall back to an unevaluated Intersection node.
        return Intersection::make_raw(std::vector<ExprPtr>{a, b});
    }
    return Interval::make(start, end, left_open, right_open);
}

bool interval_contains_number(const Interval& in, const ExprPtr& p) {
    int cs = num_cmp(p, in.start());
    if (cs == 2) return false;
    if (cs < 0) return false;
    if (cs == 0 && in.left_open()) return false;
    int ce = num_cmp(p, in.end());
    if (ce == 2) return false;
    if (ce > 0) return false;
    if (ce == 0 && in.right_open()) return false;
    return true;
}

// Interval minus Interval, mirroring the closed/open endpoint algebra in
// SymPy's Set._eval_complement for intervals.
ExprPtr subtract_interval(const ExprPtr& a_in, const ExprPtr& b_in) {
    const Interval& a = static_cast<const Interval&>(*a_in);
    const Interval& b = static_cast<const Interval&>(*b_in);

    // b lies entirely to the left or right of a (no overlap or touching).
    int cs = num_cmp(a.start(), b.start());
    int ce = num_cmp(a.end(), b.end());
    if (cs == 2 || ce == 2) {
        return Complement::make_raw(a_in, b_in);
    }
    int b_end_vs_a_start = num_cmp(b.end(), a.start());
    if (b_end_vs_a_start < 0 ||
        (b_end_vs_a_start == 0 && b.right_open())) {
        // b ends before a starts, or touches a.start without including it.
        return a_in;
    }
    int b_start_vs_a_end = num_cmp(b.start(), a.end());
    if (b_start_vs_a_end > 0 ||
        (b_start_vs_a_end == 0 && b.left_open())) {
        // b starts after a ends, or touches a.end without including it.
        return a_in;
    }

    std::vector<ExprPtr> pieces;

    // Left piece: points of a strictly before b.start, plus b.start itself
    // when b is left-open and a includes it.
    if (cs < 0) {
        if (num_cmp(b.start(), a.end()) > 0) return a_in;
        bool include_right = b.left_open() && interval_contains_number(a, b.start());
        ExprPtr left = Interval::make(a.start(), b.start(), a.left_open(), !include_right);
        if (!left->is_EmptySet()) pieces.push_back(left);
    } else if (cs == 0) {
        if (b.left_open() && !a.left_open()) {
            pieces.push_back(FiniteSet::make(std::vector<ExprPtr>(1, a.start())));
        }
    }

    // Right piece: points of a strictly after b.end, plus b.end itself when b
    // is right-open and a includes it.
    if (ce > 0) {
        if (num_cmp(b.end(), a.start()) < 0) return a_in;
        bool include_left = b.right_open() && interval_contains_number(a, b.end());
        ExprPtr right = Interval::make(b.end(), a.end(), !include_left, a.right_open());
        if (!right->is_EmptySet()) pieces.push_back(right);
    } else if (ce == 0) {
        if (b.right_open() && !a.right_open()) {
            pieces.push_back(FiniteSet::make(std::vector<ExprPtr>(1, a.end())));
        }
    }

    if (pieces.empty()) return empty_set();
    return set_union(pieces);
}

ExprPtr subtract_points_from_interval(const ExprPtr& a_in, std::vector<ExprPtr> points) {
    if (points.empty()) return a_in;
    std::stable_sort(points.begin(), points.end(), display_element_less);
    std::vector<ExprPtr> pieces;
    ExprPtr cur = a_in;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const ExprPtr& p = points[i];
        Tri inside = set_contains(cur, p);
        if (inside != Tri_True) continue;
        const Interval& ci = static_cast<const Interval&>(*cur);
        int c_start = num_cmp(p, ci.start());
        int c_end = num_cmp(p, ci.end());
        if (c_start == 0) {
            cur = Interval::make(ci.start(), ci.end(), true, ci.right_open());
        } else if (c_end == 0) {
            ExprPtr left = Interval::make(ci.start(), ci.end(), ci.left_open(), true);
            if (!left->is_EmptySet()) pieces.push_back(left);
            cur = empty_set();
            break;
        } else {
            ExprPtr left = Interval::make(ci.start(), p, ci.left_open(), true);
            if (!left->is_EmptySet()) pieces.push_back(left);
            cur = Interval::make(p, ci.end(), true, ci.right_open());
        }
    }
    if (!cur->is_EmptySet()) pieces.push_back(cur);
    if (pieces.empty()) return empty_set();
    return set_union(pieces);
}

}  // namespace

// ---------------------------------------------------------------------------
// Union
// ---------------------------------------------------------------------------

ExprPtr Union::make_raw(const std::vector<ExprPtr>& args) {
    return ExprPtr(new Union(args));
}

ExprPtr Union::make(const std::vector<ExprPtr>& sets) {
    return set_union(sets);
}

ExprPtr Union::make(const ExprPtr& a, const ExprPtr& b) {
    return set_union(std::vector<ExprPtr>{a, b});
}

ExprPtr set_union(const std::vector<ExprPtr>& sets) {
    std::vector<ExprPtr> finite_elements;
    std::vector<ExprPtr> intervals;
    std::vector<ExprPtr> others;

    for (std::size_t i = 0; i < sets.size(); ++i) {
        const ExprPtr& s = sets[i];
        require_set(s, "Union");
        if (s->is_EmptySet()) continue;
        if (s->is_UniversalSet()) return universal_set();
        if (s->is_Union()) {
            // Flatten nested unions via recursion into the same argument list.
            const std::vector<ExprPtr>& nested = s->args();
            for (std::size_t j = 0; j < nested.size(); ++j) {
                require_set(nested[j], "Union");
                if (nested[j]->is_EmptySet()) continue;
                if (nested[j]->is_UniversalSet()) return universal_set();
                if (nested[j]->is_FiniteSet()) {
                    const std::vector<ExprPtr>& fe = nested[j]->args();
                    finite_elements.insert(finite_elements.end(), fe.begin(), fe.end());
                } else if (nested[j]->is_Interval()) {
                    intervals.push_back(nested[j]);
                } else {
                    others.push_back(nested[j]);
                }
            }
            continue;
        }
        if (s->is_FiniteSet()) {
            const std::vector<ExprPtr>& fe = s->args();
            finite_elements.insert(finite_elements.end(), fe.begin(), fe.end());
        } else if (s->is_Interval()) {
            intervals.push_back(s);
        } else {
            others.push_back(s);
        }
    }

    // Finite endpoints can close an open interval boundary: e.g.
    // Union(Interval.open(0, 1), FiniteSet(1)) -> Interval.Lopen(0, 1).
    std::vector<bool> consumed_elements(finite_elements.size(), false);
    for (std::size_t i = 0; i < finite_elements.size(); ++i) {
        for (std::size_t j = 0; j < intervals.size(); ++j) {
            const Interval& in = static_cast<const Interval&>(*intervals[j]);
            int cs = num_cmp(finite_elements[i], in.start());
            int ce = num_cmp(finite_elements[i], in.end());
            if (cs == 0 && in.left_open()) {
                intervals[j] = Interval::make(in.start(), in.end(), false, in.right_open());
                consumed_elements[i] = true;
            } else if (ce == 0 && in.right_open()) {
                intervals[j] = Interval::make(in.start(), in.end(), in.left_open(), false);
                consumed_elements[i] = true;
            }
        }
    }

    // handlers/union.py union_sets(Interval, Set): an open finite endpoint
    // contained in any other union component gets filled in.
    for (std::size_t j = 0; j < intervals.size(); ++j) {
        for (std::size_t i = 0; i < others.size(); ++i) {
            const Interval& in = static_cast<const Interval&>(*intervals[j]);
            bool lo = in.left_open();
            bool ro = in.right_open();
            if (lo && is_number_expr(in.start()) &&
                set_contains(others[i], in.start()) == Tri_True) {
                lo = false;
            }
            if (ro && is_number_expr(in.end()) &&
                set_contains(others[i], in.end()) == Tri_True) {
                ro = false;
            }
            if (lo != in.left_open() || ro != in.right_open()) {
                intervals[j] = Interval::make(in.start(), in.end(), lo, ro);
            }
        }
    }

    // Canonicalize interval union: merge overlapping/touching intervals.
    std::stable_sort(intervals.begin(), intervals.end(), interval_start_less);
    std::vector<ExprPtr> merged;
    for (std::size_t i = 0; i < intervals.size(); ++i) {
        bool placed = false;
        for (std::size_t j = 0; j < merged.size(); ++j) {
            ExprPtr u;
            if (merge_two_intervals(merged[j], intervals[i], u)) {
                merged[j] = u;
                placed = true;
                break;
            }
        }
        if (!placed) merged.push_back(intervals[i]);
    }
    std::stable_sort(merged.begin(), merged.end(), interval_start_less);

    // Combine intervals and non-interval set terms.
    std::vector<ExprPtr> components = merged;
    for (std::size_t i = 0; i < others.size(); ++i) {
        bool dup = false;
        for (std::size_t j = 0; j < components.size(); ++j) {
            if (value_equal(components[j], others[i])) {
                dup = true;
                break;
            }
        }
        if (!dup) components.push_back(others[i]);
    }

    // Finite elements already contained in another union component vanish.
    std::vector<ExprPtr> kept_elements;
    for (std::size_t i = 0; i < finite_elements.size(); ++i) {
        if (consumed_elements[i]) continue;
        bool dup = false;
        for (std::size_t j = 0; j < kept_elements.size(); ++j) {
            if (value_equal(kept_elements[j], finite_elements[i])) {
                dup = true;
                break;
            }
        }
        if (dup) continue;
        bool absorbed = false;
        for (std::size_t j = 0; j < components.size(); ++j) {
            if (set_contains(components[j], finite_elements[i]) == Tri_True) {
                absorbed = true;
                break;
            }
        }
        if (!absorbed) kept_elements.push_back(finite_elements[i]);
    }

    if (!kept_elements.empty()) {
        components.push_back(finite_set(kept_elements));
    }
    if (components.empty()) return empty_set();
    if (components.size() == 1) return components[0];
    std::stable_sort(components.begin(), components.end(), infimum_less);
    return Union::make_raw(components);
}

ExprPtr set_union(const ExprPtr& a, const ExprPtr& b) {
    return set_union(std::vector<ExprPtr>{a, b});
}

// ---------------------------------------------------------------------------
// Intersection
// ---------------------------------------------------------------------------

ExprPtr Intersection::make_raw(const std::vector<ExprPtr>& args) {
    return ExprPtr(new Intersection(args));
}

ExprPtr Intersection::make(const std::vector<ExprPtr>& sets) {
    return set_intersection(sets);
}

ExprPtr Intersection::make(const ExprPtr& a, const ExprPtr& b) {
    return set_intersection(std::vector<ExprPtr>{a, b});
}

namespace {

std::vector<ExprPtr> flatten_intersection_args(const std::vector<ExprPtr>& input) {
    std::vector<ExprPtr> args;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const ExprPtr& s = input[i];
        require_set(s, "Intersection");
        if (s->is_Intersection()) {
            const std::vector<ExprPtr>& nested = s->args();
            for (std::size_t j = 0; j < nested.size(); ++j) {
                require_set(nested[j], "Intersection");
                if (!nested[j]->is_UniversalSet() && !nested[j]->is_EmptySet()) {
                    args.push_back(nested[j]);
                }
            }
        } else if (!s->is_UniversalSet() && !s->is_EmptySet()) {
            args.push_back(s);
        }
    }
    return args;
}

ExprPtr canonical_intersection_args(std::vector<ExprPtr> args) {
    if (args.empty()) return universal_set();
    std::stable_sort(args.begin(), args.end(), infimum_less);
    std::vector<ExprPtr> out;
    for (std::size_t i = 0; i < args.size(); ++i) {
        bool dup = false;
        for (std::size_t j = 0; j < out.size(); ++j) {
            if (value_equal(out[j], args[i])) {
                dup = true;
                break;
            }
        }
        if (!dup) out.push_back(args[i]);
    }
    if (out.empty()) return universal_set();
    if (out.size() == 1) return out[0];
    return Intersection::make_raw(out);
}

}  // namespace

ExprPtr set_intersection(const std::vector<ExprPtr>& input) {
    for (std::size_t i = 0; i < input.size(); ++i) {
        require_set(input[i], "Intersection");
        if (input[i]->is_EmptySet()) return empty_set();
    }
    std::vector<ExprPtr> args = flatten_intersection_args(input);
    if (args.empty()) return universal_set();
    if (args.size() == 1) return args[0];

    // Deduplicate identical arguments before simplification.
    {
        std::vector<ExprPtr> dedup;
        for (std::size_t i = 0; i < args.size(); ++i) {
            bool dup = false;
            for (std::size_t j = 0; j < dedup.size(); ++j) {
                if (value_equal(dedup[j], args[i])) {
                    dup = true;
                    break;
                }
            }
            if (!dup) dedup.push_back(args[i]);
        }
        args = dedup;
    }
    if (args.size() == 1) return args[0];

    auto has_element = [](const std::vector<ExprPtr>& v, const ExprPtr& e) {
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (value_equal(v[i], e)) return true;
        }
        return false;
    };
    auto add_element = [&](std::vector<ExprPtr>& v, const ExprPtr& e) {
        if (!has_element(v, e)) v.push_back(e);
    };

    // FiniteSet intersection first, mirroring Intersection._handle_finite_sets:
    // keep possibly-matching elements, discard definite misses, and only keep
    // an "other" set when it is not redundant over the remaining elements.
    bool has_finite = false;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_FiniteSet()) {
            has_finite = true;
            break;
        }
    }
    if (has_finite) {
        std::vector<std::vector<ExprPtr>> fs_sets;
        std::vector<ExprPtr> all_elements;
        std::vector<ExprPtr> others;
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (args[i]->is_FiniteSet()) {
                fs_sets.push_back(args[i]->args());
                const std::vector<ExprPtr>& fe = args[i]->args();
                for (std::size_t j = 0; j < fe.size(); ++j) {
                    add_element(all_elements, fe[j]);
                }
            } else {
                others.push_back(args[i]);
            }
        }
        std::vector<ExprPtr> definite;
        for (std::size_t i = 0; i < all_elements.size(); ++i) {
            Tri inall = Tri_True;
            for (std::size_t j = 0; j < args.size(); ++j) {
                inall = tri_and(inall, set_contains(args[j], all_elements[i]));
                if (inall == Tri_False) break;
            }
            if (inall == Tri_True) add_element(definite, all_elements[i]);
            if (inall != Tri_Unknown) {
                for (std::size_t j = 0; j < fs_sets.size(); ++j) {
                    std::vector<ExprPtr> next;
                    for (std::size_t k = 0; k < fs_sets[j].size(); ++k) {
                        if (!value_equal(fs_sets[j][k], all_elements[i])) {
                            next.push_back(fs_sets[j][k]);
                        }
                    }
                    fs_sets[j] = next;
                }
            }
        }

        // Iteratively strip elements ruled out by another remaining finite set.
        bool changed = true;
        while (changed) {
            changed = false;
            std::vector<ExprPtr> fs_elements;
            for (std::size_t i = 0; i < fs_sets.size(); ++i) {
                for (std::size_t j = 0; j < fs_sets[i].size(); ++j) {
                    add_element(fs_elements, fs_sets[i][j]);
                }
            }
            for (std::size_t i = 0; i < fs_elements.size(); ++i) {
                Tri infs = Tri_True;
                for (std::size_t j = 0; j < fs_sets.size(); ++j) {
                    ExprPtr fsj = finite_set(fs_sets[j]);
                    infs = tri_and(infs, set_contains(fsj, fs_elements[i]));
                    if (infs == Tri_False) break;
                }
                if (infs == Tri_True) add_element(definite, fs_elements[i]);
                if (infs != Tri_Unknown) {
                    for (std::size_t j = 0; j < fs_sets.size(); ++j) {
                        std::vector<ExprPtr> next;
                        for (std::size_t k = 0; k < fs_sets[j].size(); ++k) {
                            if (!value_equal(fs_sets[j][k], fs_elements[i])) {
                                next.push_back(fs_sets[j][k]);
                            }
                        }
                        fs_sets[j] = next;
                    }
                    changed = true;
                    break;
                }
            }
        }

        bool any_empty = false;
        for (std::size_t i = 0; i < fs_sets.size(); ++i) {
            if (fs_sets[i].empty()) any_empty = true;
        }
        // SymPy collapses to a single empty set here, then folds definite
        // elements back in; only a still-empty result means EmptySet.
        if (any_empty) fs_sets.assign(1, std::vector<ExprPtr>());
        if (!definite.empty()) {
            for (std::size_t i = 0; i < fs_sets.size(); ++i) {
                for (std::size_t j = 0; j < definite.size(); ++j) {
                    add_element(fs_sets[i], definite[j]);
                }
            }
        }
        if (fs_sets.size() == 1 && fs_sets[0].empty()) return empty_set();

        std::vector<ExprPtr> remaining_elements;
        for (std::size_t i = 0; i < fs_sets.size(); ++i) {
            for (std::size_t j = 0; j < fs_sets[i].size(); ++j) {
                add_element(remaining_elements, fs_sets[i][j]);
            }
        }
        std::vector<ExprPtr> kept_others;
        for (std::size_t i = 0; i < others.size(); ++i) {
            bool redundant = true;
            for (std::size_t j = 0; j < remaining_elements.size(); ++j) {
                if (set_contains(others[i], remaining_elements[j]) != Tri_True) {
                    redundant = false;
                    break;
                }
            }
            if (!redundant) kept_others.push_back(others[i]);
        }

        std::vector<ExprPtr> sets;
        for (std::size_t i = 0; i < fs_sets.size(); ++i) {
            sets.push_back(finite_set(fs_sets[i]));
        }
        if (!kept_others.empty()) {
            ExprPtr rest = set_intersection(kept_others);
            if (rest->is_EmptySet()) return empty_set();
            if (rest->is_Intersection()) {
                const std::vector<ExprPtr>& ra = rest->args();
                sets.insert(sets.end(), ra.begin(), ra.end());
            } else {
                sets.push_back(rest);
            }
        }
        if (sets.empty()) return universal_set();
        if (sets.size() == 1) return sets[0];
        std::stable_sort(sets.begin(), sets.end(), infimum_less);
        return Intersection::make_raw(sets);
    }

    // Distributive law over Union: Intersection(U, rest) -> Union over u in U.
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_Union()) {
            std::vector<ExprPtr> rest;
            for (std::size_t j = 0; j < args.size(); ++j) {
                if (j != i) rest.push_back(args[j]);
            }
            const std::vector<ExprPtr>& items = args[i]->args();
            std::vector<ExprPtr> terms;
            for (std::size_t j = 0; j < items.size(); ++j) {
                std::vector<ExprPtr> term_args = rest;
                term_args.push_back(items[j]);
                terms.push_back(set_intersection(term_args));
            }
            return set_union(terms);
        }
    }

    // Complement extraction: Intersection(A - B, rest)
    // -> Complement(Intersection(A, rest), B).
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_Complement()) {
            const Complement& comp = static_cast<const Complement&>(*args[i]);
            std::vector<ExprPtr> rest;
            for (std::size_t j = 0; j < args.size(); ++j) {
                if (j != i) rest.push_back(args[j]);
            }
            rest.push_back(comp.base());
            ExprPtr inner = set_intersection(rest);
            return set_complement(inner, comp.subtracted());
        }
    }

    // Pairwise interval intersection, restarting on a FiniteSet result so
    // the finite-set path above handles shared endpoints.
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!args[i]->is_Interval()) continue;
        for (std::size_t j = i + 1; j < args.size(); ++j) {
            if (!args[j]->is_Interval()) continue;
            ExprPtr res = intersect_two_intervals(args[i], args[j]);
            if (res->is_EmptySet()) return empty_set();
            std::vector<ExprPtr> next;
            for (std::size_t k = 0; k < args.size(); ++k) {
                if (k != i && k != j) next.push_back(args[k]);
            }
            next.push_back(res);
            return set_intersection(next);
        }
    }

    return canonical_intersection_args(args);
}

ExprPtr set_intersection(const ExprPtr& a, const ExprPtr& b) {
    return set_intersection(std::vector<ExprPtr>{a, b});
}

// ---------------------------------------------------------------------------
// Complement
// ---------------------------------------------------------------------------

ExprPtr Complement::make_raw(const ExprPtr& a, const ExprPtr& b) {
    std::vector<ExprPtr> args;
    args.push_back(a);
    args.push_back(b);
    return ExprPtr(new Complement(args));
}

ExprPtr Complement::make(const ExprPtr& a, const ExprPtr& b) {
    return set_complement(a, b);
}

ExprPtr set_complement(const ExprPtr& a, const ExprPtr& b) {
    require_set(a, "Complement");
    require_set(b, "Complement");

    if (a->is_EmptySet()) return empty_set();
    if (b->is_EmptySet()) return a;
    if (b->is_UniversalSet()) return empty_set();
    if (value_equal(a, b)) return empty_set();
    if (a->is_UniversalSet()) return Complement::make_raw(a, b);
    if (set_is_subset(a, b) == Tri_True) return empty_set();

    if (a->is_Union()) {
        std::vector<ExprPtr> terms;
        const std::vector<ExprPtr>& items = a->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            terms.push_back(set_complement(items[i], b));
        }
        return set_union(terms);
    }
    if (b->is_Union()) {
        std::vector<ExprPtr> factors;
        const std::vector<ExprPtr>& items = b->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            factors.push_back(set_complement(a, items[i]));
        }
        return set_intersection(factors);
    }
    if (a->is_Complement()) {
        // sympy Set._complement: Complement(other.args[0],
        //     Union(other.args[1], self), evaluate=False)
        const Complement& comp = static_cast<const Complement&>(*a);
        return Complement::make_raw(comp.base(), set_union(comp.subtracted(), b));
    }

    if (a->is_FiniteSet() && b->is_FiniteSet()) {
        // sympy FiniteSet._complement(other FiniteSet)
        std::vector<ExprPtr> unk;
        const std::vector<ExprPtr>& bitems = b->args();
        for (std::size_t i = 0; i < bitems.size(); ++i) {
            Tri c = set_contains(a, bitems[i]);
            if (c == Tri_Unknown) unk.push_back(bitems[i]);
        }
        if (unk.size() == bitems.size()) {
            return Complement::make_raw(a, b);
        }
        std::vector<ExprPtr> not_true;
        const std::vector<ExprPtr>& aitems = a->args();
        for (std::size_t i = 0; i < aitems.size(); ++i) {
            if (set_contains(b, aitems[i]) != Tri_True) {
                not_true.push_back(aitems[i]);
            }
        }
        ExprPtr new_a = finite_set(not_true);
        ExprPtr new_b = finite_set(unk);
        if (new_b->is_EmptySet()) return new_a;
        return set_complement(new_a, new_b);
    }

    if (a->is_FiniteSet()) {
        // sift the finite minuend into definitely-kept and unknown members
        std::vector<ExprPtr> kept;
        std::vector<ExprPtr> unknown;
        const std::vector<ExprPtr>& items = a->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            Tri t = set_contains(b, items[i]);
            if (t == Tri_True) continue;
            if (t == Tri_Unknown) {
                unknown.push_back(items[i]);
            } else {
                kept.push_back(items[i]);
            }
        }
        if (unknown.empty()) return finite_set(kept);
        ExprPtr comp = Complement::make_raw(finite_set(unknown), b);
        if (kept.empty()) return comp;
        return set_union(finite_set(kept), comp);
    }

    if (a->is_Interval() && b->is_Interval()) {
        return subtract_interval(a, b);
    }

    if (a->is_Interval() && b->is_FiniteSet()) {
        std::vector<ExprPtr> points;
        std::vector<ExprPtr> unknown;
        const std::vector<ExprPtr>& items = b->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            Tri t = set_contains(a, items[i]);
            if (t == Tri_True) {
                points.push_back(items[i]);
            } else if (t == Tri_Unknown) {
                unknown.push_back(items[i]);
            }
        }
        if (!unknown.empty()) {
            if (points.empty()) {
                return Complement::make_raw(a, finite_set(unknown));
            }
            ExprPtr base = subtract_points_from_interval(a, points);
            if (base->is_EmptySet()) return empty_set();
            if (value_equal(base, a)) {
                return Complement::make_raw(a, finite_set(unknown));
            }
            return set_complement(base, finite_set(unknown));
        }
        return subtract_points_from_interval(a, points);
    }

    return Complement::make_raw(a, b);
}

ExprPtr symmetric_difference(const ExprPtr& a, const ExprPtr& b) {
    require_set(a, "SymmetricDifference");
    require_set(b, "SymmetricDifference");
    // SymmetricDifference.reduce calls B._symmetric_difference(A).  Both
    // EmptySet and UniversalSet override it to return `other` (the first
    // argument), so keep that upstream directionality.
    if (b->is_EmptySet() || b->is_UniversalSet()) return a;
    return set_union(set_complement(b, a), set_complement(a, b));
}

// ---------------------------------------------------------------------------
// Membership and subset relations
// ---------------------------------------------------------------------------

Tri set_contains(const ExprPtr& set, const ExprPtr& element) {
    if (!is_set_expr(set)) {
        throw SetError("sets: contains expects a Set");
    }
    if (!element) throw SetError("sets: contains element cannot be null");
    switch (set->kind()) {
        case NodeKind_EmptySet:
            return Tri_False;
        case NodeKind_UniversalSet:
            return Tri_True;
        case NodeKind_FiniteSet: {
            const std::vector<ExprPtr>& items = set->args();
            bool all_numbers = true;
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (value_equal(items[i], element)) return Tri_True;
                if (!is_number_expr(items[i])) all_numbers = false;
            }
            if (is_number_expr(element) && all_numbers) return Tri_False;
            return Tri_Unknown;
        }
        case NodeKind_Interval: {
            if (!is_number_expr(element)) return Tri_Unknown;
            const Interval& in = static_cast<const Interval&>(*set);
            int cs = num_cmp(element, in.start());
            if (cs == 2) return Tri_Unknown;
            if (cs < 0) return Tri_False;
            if (cs == 0 && in.left_open()) return Tri_False;
            int ce = num_cmp(element, in.end());
            if (ce == 2) return Tri_Unknown;
            if (ce > 0) return Tri_False;
            if (ce == 0 && in.right_open()) return Tri_False;
            return Tri_True;
        }
        case NodeKind_Union: {
            Tri acc = Tri_False;
            const std::vector<ExprPtr>& items = set->args();
            for (std::size_t i = 0; i < items.size(); ++i) {
                acc = tri_or(acc, set_contains(items[i], element));
                if (acc == Tri_True) return Tri_True;
            }
            return acc;
        }
        case NodeKind_Intersection: {
            Tri acc = Tri_True;
            const std::vector<ExprPtr>& items = set->args();
            for (std::size_t i = 0; i < items.size(); ++i) {
                acc = tri_and(acc, set_contains(items[i], element));
                if (acc == Tri_False) return Tri_False;
            }
            return acc;
        }
        case NodeKind_Complement: {
            const Complement& comp = static_cast<const Complement&>(*set);
            return tri_and(set_contains(comp.base(), element),
                           tri_not(set_contains(comp.subtracted(), element)));
        }
        default:
            return Tri_Unknown;
    }
}

Tri set_is_subset(const ExprPtr& a, const ExprPtr& b) {
    require_set(a, "is_subset");
    require_set(b, "is_subset");

    if (value_equal(a, b)) return Tri_True;
    if (a->is_EmptySet()) return Tri_True;
    if (b->is_EmptySet()) return Tri_False;
    if (b->is_UniversalSet()) return Tri_True;
    if (a->is_UniversalSet()) return Tri_False;

    if (a->is_FiniteSet()) {
        Tri acc = Tri_True;
        const std::vector<ExprPtr>& items = a->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            acc = tri_and(acc, set_contains(b, items[i]));
            if (acc == Tri_False) return Tri_False;
        }
        return acc;
    }

    if (a->is_Interval()) {
        const Interval& ia = static_cast<const Interval&>(*a);
        if (b->is_Interval()) {
            // sympy/sets/handlers/issubset.py: Interval, Interval
            const Interval& ib = static_cast<const Interval&>(*b);
            Tri left_in;
            if (ib.left_open() && !ia.left_open()) {
                int c = num_cmp(ia.start(), ib.start());
                if (c == 2) return Tri_Unknown;
                left_in = c > 0 ? Tri_True : Tri_False;
            } else {
                int c = num_cmp(ia.start(), ib.start());
                if (c == 2) return Tri_Unknown;
                left_in = c >= 0 ? Tri_True : Tri_False;
            }
            if (left_in == Tri_False) return Tri_False;
            Tri right_in;
            if (ib.right_open() && !ia.right_open()) {
                int c = num_cmp(ia.end(), ib.end());
                if (c == 2) return Tri_Unknown;
                right_in = c < 0 ? Tri_True : Tri_False;
            } else {
                int c = num_cmp(ia.end(), ib.end());
                if (c == 2) return Tri_Unknown;
                right_in = c <= 0 ? Tri_True : Tri_False;
            }
            return tri_and(left_in, right_in);
        }
        if (b->is_FiniteSet()) return Tri_False;
        if (b->is_Union()) {
            // sympy/sets/handlers/issubset.py: Interval, Union
            const std::vector<ExprPtr>& items = b->args();
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (set_is_subset(a, items[i]) == Tri_True) return Tri_True;
            }
            bool all_interval_or_finite = true;
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (!items[i]->is_Interval() && !items[i]->is_FiniteSet()) {
                    all_interval_or_finite = false;
                    break;
                }
            }
            if (all_interval_or_finite) {
                std::vector<const Interval*> intervals;
                for (std::size_t i = 0; i < items.size(); ++i) {
                    if (items[i]->is_Interval()) {
                        intervals.push_back(&static_cast<const Interval&>(*items[i]));
                    }
                }
                bool all_start_less = true;
                bool all_end_greater = true;
                for (std::size_t i = 0; i < intervals.size(); ++i) {
                    int cs = num_cmp(ia.start(), intervals[i]->start());
                    if (cs == 2) return Tri_Unknown;
                    if (cs >= 0) all_start_less = false;
                    int ce = num_cmp(ia.end(), intervals[i]->end());
                    if (ce == 2) return Tri_Unknown;
                    if (ce <= 0) all_end_greater = false;
                }
                if (all_start_less) return Tri_False;
                if (all_end_greater) return Tri_False;
                bool no_overlap_all = true;
                for (std::size_t i = 0; i < intervals.size(); ++i) {
                    int c1 = num_cmp(intervals[i]->end(), ia.start());
                    int c2 = num_cmp(intervals[i]->start(), ia.end());
                    if (c1 == 2 || c2 == 2) return Tri_Unknown;
                    bool no_overlap = c1 <= 0 || c2 >= 0;
                    if (!no_overlap) no_overlap_all = false;
                }
                if (no_overlap_all) return Tri_False;
            }
            return Tri_Unknown;
        }
        if (b->is_Complement()) {
            const Complement& cb = static_cast<const Complement&>(*b);
            Tri sub = set_is_subset(a, cb.base());
            if (sub == Tri_False) return Tri_False;
            if (sub == Tri_Unknown) return Tri_Unknown;
            return set_is_disjoint(a, cb.subtracted()) ? Tri_True : Tri_Unknown;
        }
        return Tri_Unknown;
    }

    if (a->is_Union()) {
        Tri acc = Tri_True;
        const std::vector<ExprPtr>& items = a->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            acc = tri_and(acc, set_is_subset(items[i], b));
            if (acc == Tri_False) return Tri_False;
        }
        return acc;
    }
    if (a->is_Intersection()) {
        // An intersection is a subset of any factor that is itself a subset.
        const std::vector<ExprPtr>& items = a->args();
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (set_is_subset(items[i], b) == Tri_True) return Tri_True;
        }
        return Tri_Unknown;
    }
    if (a->is_Complement()) {
        const Complement& ca = static_cast<const Complement&>(*a);
        return set_is_subset(ca.base(), b);
    }
    return Tri_Unknown;
}

Tri set_is_superset(const ExprPtr& a, const ExprPtr& b) {
    return set_is_subset(b, a);
}

Tri set_is_proper_subset(const ExprPtr& a, const ExprPtr& b) {
    Tri sub = set_is_subset(a, b);
    if (sub != Tri_True) return sub;
    Tri reverse = set_is_subset(b, a);
    if (reverse == Tri_True) return Tri_False;
    if (reverse == Tri_False) return Tri_True;
    return Tri_Unknown;
}

Tri set_is_proper_superset(const ExprPtr& a, const ExprPtr& b) {
    return set_is_proper_subset(b, a);
}

bool set_is_disjoint(const ExprPtr& a, const ExprPtr& b) {
    require_set(a, "is_disjoint");
    require_set(b, "is_disjoint");
    if (a->is_EmptySet() || b->is_EmptySet()) return true;
    ExprPtr inter = set_intersection(a, b);
    return inter->is_EmptySet();
}

Tri set_is_empty(const ExprPtr& set) {
    require_set(set, "is_empty");
    switch (set->kind()) {
        case NodeKind_EmptySet:
            return Tri_True;
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_UniversalSet:
            return Tri_False;
        case NodeKind_Union: {
            Tri acc = Tri_True;
            const std::vector<ExprPtr>& items = set->args();
            for (std::size_t i = 0; i < items.size(); ++i) {
                acc = tri_and(acc, set_is_empty(items[i]));
            }
            return acc;
        }
        case NodeKind_Intersection: {
            // Canonical intersections with empty result are EmptySet nodes;
            // an unevaluated Intersection is conservatively unknown.
            return Tri_Unknown;
        }
        case NodeKind_Complement: {
            const Complement& comp = static_cast<const Complement&>(*set);
            Tri base_empty = set_is_empty(comp.base());
            if (base_empty == Tri_True) return Tri_True;
            if (comp.subtracted()->is_UniversalSet()) return Tri_True;
            return Tri_Unknown;
        }
        default:
            return Tri_Unknown;
    }
}

Tri set_is_finite_set(const ExprPtr& set) {
    require_set(set, "is_finite_set");
    switch (set->kind()) {
        case NodeKind_EmptySet:
        case NodeKind_FiniteSet:
            return Tri_True;
        case NodeKind_Interval:
        case NodeKind_UniversalSet:
            return Tri_False;
        case NodeKind_Union: {
            bool all_true = true;
            const std::vector<ExprPtr>& items = set->args();
            for (std::size_t i = 0; i < items.size(); ++i) {
                Tri t = set_is_finite_set(items[i]);
                if (t == Tri_False) return Tri_False;
                if (t != Tri_True) all_true = false;
            }
            return all_true ? Tri_True : Tri_Unknown;
        }
        case NodeKind_Intersection: {
            // A subset of a finite set is finite.
            const std::vector<ExprPtr>& items = set->args();
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (set_is_finite_set(items[i]) == Tri_True) return Tri_True;
            }
            return Tri_Unknown;
        }
        case NodeKind_Complement: {
            const Complement& comp = static_cast<const Complement&>(*set);
            if (set_is_finite_set(comp.base()) == Tri_True) return Tri_True;
            return Tri_False;
        }
        default:
            return Tri_Unknown;
    }
}

Tri set_is_number_like(const ExprPtr& set) {
    require_set(set, "is_number_like");
    if (set->is_EmptySet()) return Tri_True;
    return Tri_False;
}

// ---------------------------------------------------------------------------
// Free singleton constructors
// ---------------------------------------------------------------------------

ExprPtr empty_set() { return EmptySet::instance(); }
ExprPtr universal_set() { return UniversalSet::instance(); }

}  // namespace symcpp
