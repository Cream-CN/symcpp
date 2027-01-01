// SymC++ sets/sets.hpp
// Port slice of sympy/sets/sets.py: finite sets, closed/open intervals,
// Union / Intersection / Complement and membership / subset queries.
#ifndef SYMCPP_SETS_SETS_HPP
#define SYMCPP_SETS_SETS_HPP

#include <cstddef>
#include <initializer_list>
#include <vector>

#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/basic.hpp"
#include "symcpp/core/coreerrors.hpp"

namespace symcpp {

class SetError : public BaseCoreError {
public:
    explicit SetError(const std::string& message) : BaseCoreError(message) {}
};

class Set : public Basic {
public:
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(6, 0, std::string(type_name()));
    }
protected:
    explicit Set(const std::vector<ExprPtr>& args) : Basic(args) {}
};

class EmptySet : public Set {
public:
    static ExprPtr instance();
    NodeKind kind() const override { return NodeKind_EmptySet; }
    const char* type_name() const override { return "EmptySet"; }

private:
    EmptySet() : Set({}) {}
};

class UniversalSet : public Set {
public:
    static ExprPtr instance();
    NodeKind kind() const override { return NodeKind_UniversalSet; }
    const char* type_name() const override { return "UniversalSet"; }

private:
    UniversalSet() : Set({}) {}
};

class FiniteSet : public Set {
public:
    // SymPy FiniteSet(*args): sympify, deduplicate (keep first occurrence
    // representation), sort with default_sort_key. Empty result -> EmptySet.
    static ExprPtr make(const std::vector<ExprPtr>& items);
    static ExprPtr make(std::initializer_list<ExprPtr> items);

    NodeKind kind() const override { return NodeKind_FiniteSet; }
    const char* type_name() const override { return "FiniteSet"; }
    const std::vector<ExprPtr>& elements() const { return args(); }
    std::size_t size() const { return args().size(); }

private:
    explicit FiniteSet(const std::vector<ExprPtr>& items) : Set(items) {}
};

class Interval : public Set {
public:
    // SymPy Interval(start, end, left_open=False, right_open=False).
    // Endpoints in this slice must be finite real numbers (Integer, Rational,
    // Float); Infinite endpoints are not represented yet.
    static ExprPtr make(const ExprPtr& start, const ExprPtr& end,
                        bool left_open = false, bool right_open = false);
    static ExprPtr open(const ExprPtr& start, const ExprPtr& end);
    static ExprPtr Lopen(const ExprPtr& start, const ExprPtr& end);
    static ExprPtr Ropen(const ExprPtr& start, const ExprPtr& end);

    NodeKind kind() const override { return NodeKind_Interval; }
    const char* type_name() const override { return "Interval"; }
    const ExprPtr& start() const { return args()[0]; }
    const ExprPtr& end() const { return args()[1]; }
    bool left_open() const;
    bool right_open() const;
    // SymPy Interval.measure = end - start (0 for a degenerate FiniteSet).
    ExprPtr measure() const;

private:
    explicit Interval(const std::vector<ExprPtr>& args) : Set(args) {}
};

class Union : public Set {
public:
    static ExprPtr make(const std::vector<ExprPtr>& sets);
    static ExprPtr make(const ExprPtr& a, const ExprPtr& b);
    // Internal: create a Union node with already canonical arguments.
    static ExprPtr make_raw(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_Union; }
    const char* type_name() const override { return "Union"; }
    const std::vector<ExprPtr>& sets() const { return args(); }

private:
    explicit Union(const std::vector<ExprPtr>& args) : Set(args) {}
};

class Intersection : public Set {
public:
    static ExprPtr make(const std::vector<ExprPtr>& sets);
    static ExprPtr make(const ExprPtr& a, const ExprPtr& b);
    // Internal: create an Intersection node with already canonical arguments.
    static ExprPtr make_raw(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_Intersection; }
    const char* type_name() const override { return "Intersection"; }
    const std::vector<ExprPtr>& sets() const { return args(); }

private:
    explicit Intersection(const std::vector<ExprPtr>& args) : Set(args) {}
};

class Complement : public Set {
public:
    // Complement(a, b) == a - b.
    static ExprPtr make(const ExprPtr& a, const ExprPtr& b);
    // Internal: create a Complement node without simplification.
    static ExprPtr make_raw(const ExprPtr& a, const ExprPtr& b);

    NodeKind kind() const override { return NodeKind_Complement; }
    const char* type_name() const override { return "Complement"; }
    const ExprPtr& base() const { return args()[0]; }
    const ExprPtr& subtracted() const { return args()[1]; }

private:
    explicit Complement(const std::vector<ExprPtr>& args) : Set(args) {}
};

// Free constructor functions matching SymPy names.
ExprPtr empty_set();
ExprPtr universal_set();
ExprPtr finite_set(const std::vector<ExprPtr>& items);
ExprPtr interval(const ExprPtr& start, const ExprPtr& end,
                 bool left_open = false, bool right_open = false);
ExprPtr interval_open(const ExprPtr& start, const ExprPtr& end);
ExprPtr interval_lopen(const ExprPtr& start, const ExprPtr& end);
ExprPtr interval_ropen(const ExprPtr& start, const ExprPtr& end);
ExprPtr set_union(const std::vector<ExprPtr>& sets);
ExprPtr set_union(const ExprPtr& a, const ExprPtr& b);
ExprPtr set_intersection(const std::vector<ExprPtr>& sets);
ExprPtr set_intersection(const ExprPtr& a, const ExprPtr& b);
ExprPtr set_complement(const ExprPtr& a, const ExprPtr& b);
ExprPtr symmetric_difference(const ExprPtr& a, const ExprPtr& b);

// Three-valued membership / subset relations. Tri_True / Tri_False are
// definite; Tri_Unknown means the query needs relational nodes that are not in
// this slice (e.g. FiniteSet(1, x).contains(y)).
Tri set_contains(const ExprPtr& set, const ExprPtr& element);
Tri set_is_subset(const ExprPtr& a, const ExprPtr& b);
Tri set_is_proper_subset(const ExprPtr& a, const ExprPtr& b);
Tri set_is_superset(const ExprPtr& a, const ExprPtr& b);
Tri set_is_proper_superset(const ExprPtr& a, const ExprPtr& b);
bool set_is_disjoint(const ExprPtr& a, const ExprPtr& b);
Tri set_is_empty(const ExprPtr& set);
Tri set_is_finite_set(const ExprPtr& set);
Tri set_is_number_like(const ExprPtr& set);

}  // namespace symcpp

#endif  // SYMCPP_SETS_SETS_HPP
