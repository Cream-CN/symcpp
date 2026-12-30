// SymC++ tests/sets/sets_api_test.cpp
// Direct API checks for the sympy.sets first slice.
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/core/numbers.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/sets/sets.hpp"

using namespace symcpp;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool cond, const std::string& what) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

template <typename Exception, typename Fn>
void check_throws(Fn fn, const std::string& label) {
    ++g_checks;
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (const std::exception& e) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw wrong exception: " << e.what()
                  << "\n";
        return;
    } catch (...) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

ExprPtr I(long long n) { return Integer::make(n); }
ExprPtr R(long long p, long long q) { return Rational::make(p, q); }
ExprPtr S(const std::string& name) { return symbol(name); }

std::vector<ExprPtr> V(std::initializer_list<ExprPtr> xs) {
    return std::vector<ExprPtr>(xs);
}

std::string SS(const ExprPtr& e) { return printing::sstr(e); }
std::string SR(const ExprPtr& e) { return printing::srepr(e); }

void test_finite_set() {
    check(empty_set()->is_EmptySet(), "EmptySet kind");
    check(empty_set().get() == empty_set().get(), "EmptySet singleton");
    check(universal_set().get() == universal_set().get(), "UniversalSet singleton");
    check(finite_set(V({}))->is_EmptySet(), "FiniteSet() -> EmptySet");
    check(finite_set({I(1), I(2), I(2)})->args().size() == 2, "FiniteSet dedup");
    check(SS(finite_set({I(2), I(1)})) == "{1, 2}", "FiniteSet numeric sort str");
    check(SR(finite_set({I(2), I(1)})) == "FiniteSet(Integer(1), Integer(2))",
          "FiniteSet srepr");
    check(SS(finite_set({R(3, 2), R(1, 2), I(1)})) == "{1/2, 1, 3/2}",
          "FiniteSet rational numeric display sort");
    // Symbolic infimum sorting puts the inner FiniteSet (inf 1) before 3.
    ExprPtr nested = finite_set({finite_set({I(1), I(2)}), I(3)});
    check(nested->args().size() == 2 && nested->args()[0]->is_FiniteSet(),
          "FiniteSet args sorted by infimum key");
    check(SS(nested) == "FiniteSet(3, {1, 2})", "nested FiniteSet str");
    check(SR(nested) ==
              "FiniteSet(FiniteSet(Integer(1), Integer(2)), Integer(3))",
          "nested FiniteSet srepr");
    // Interval (inf 0) before symbol (inf oo) in args, but display puts Symbol first.
    ExprPtr mix = finite_set({S("x"), interval(I(0), I(1))});
    check(mix->args()[0]->is_Interval(), "FiniteSet interval before symbol args");
    check(SS(mix) == "{x, Interval(0, 1)}", "FiniteSet interval/symbol str");
    check(SR(mix) ==
              "FiniteSet(Interval(Integer(0), Integer(1), false, false), Symbol('x'))",
          "FiniteSet interval/symbol srepr");
    check(SS(finite_set(V({S("x"), I(1)}))) == "{1, x}", "FiniteSet symbol display");
}

void test_interval() {
    ExprPtr a = interval(I(0), I(1));
    check(a->is_Interval(), "Interval kind");
    check(SS(a) == "Interval(0, 1)", "Interval closed str");
    check(SR(a) == "Interval(Integer(0), Integer(1), false, false)",
          "Interval closed srepr");
    check(!static_cast<const Interval&>(*a).left_open() &&
              !static_cast<const Interval&>(*a).right_open(),
          "Interval closed flags");
    ExprPtr lo = interval_lopen(I(0), I(1));
    check(SS(lo) == "Interval.Lopen(0, 1)", "Interval.Lopen str");
    check(static_cast<const Interval&>(*lo).left_open() &&
              !static_cast<const Interval&>(*lo).right_open(),
          "Interval.Lopen flags");
    ExprPtr ro = interval_ropen(I(0), I(1));
    check(SS(ro) == "Interval.Ropen(0, 1)", "Interval.Ropen str");
    check(!static_cast<const Interval&>(*ro).left_open() &&
              static_cast<const Interval&>(*ro).right_open(),
          "Interval.Ropen flags");
    ExprPtr op = interval_open(I(0), I(1));
    check(SS(op) == "Interval.open(0, 1)", "Interval.open str");
    check(SR(op) == "Interval(Integer(0), Integer(1), true, true)",
          "Interval.open srepr");
    check(interval(I(0), I(0))->is_FiniteSet(), "equal closed Interval -> FiniteSet");
    check(SS(interval(I(0), I(0))) == "{0}", "equal closed Interval content");
    check(interval(I(0), I(0), true, false)->is_EmptySet(),
          "equal left-open Interval -> EmptySet");
    check(interval(I(0), I(0), false, true)->is_EmptySet(),
          "equal right-open Interval -> EmptySet");
    check(interval(I(1), I(0))->is_EmptySet(), "reversed Interval -> EmptySet");
    check(eq(static_cast<const Interval&>(*a).measure(), I(1)),
          "Interval measure");
    check(eq(static_cast<const Interval&>(*op).measure(), I(1)),
          "open Interval measure");
    check_throws<SetError>([]() { Interval::make(symbol("x"), Integer::make(1)); },
                           "Interval symbolic endpoint rejected");
    check_throws<SetError>([]() { Interval::make(zoo(), Integer::make(1)); },
                           "Interval zoo endpoint rejected");
    check_throws<SetError>(
        []() { Interval::make(ExprPtr(), Integer::make(1)); },
        "Interval null endpoint rejected");
}

void test_union() {
    check(SS(set_union(V({}))) == "EmptySet", "Union() -> EmptySet");
    check(eq(set_union(empty_set(), finite_set({I(1)})), finite_set({I(1)})),
          "Union empty identity");
    check(set_union(universal_set(), finite_set({I(1)}))->is_UniversalSet(),
          "Union universal absorbs");
    check(SS(set_union(interval(I(0), I(2)), interval(I(1), I(3)))) ==
              "Interval(0, 3)",
          "overlapping intervals merge");
    check(SS(set_union(interval(I(0), I(1)), interval(I(1), I(2)))) ==
              "Interval(0, 2)",
          "touching closed intervals merge");
    check(SS(set_union(interval_open(I(0), I(1)), interval_open(I(1), I(2)))) ==
              "Union(Interval.open(0, 1), Interval.open(1, 2))",
          "touching open intervals do not merge");
    ExprPtr fill = set_union(interval_open(I(0), I(1)), finite_set({I(1)}));
    check(SS(fill) == "Interval.Lopen(0, 1)", "finite endpoint closes open interval");
    ExprPtr fill_both =
        set_union(interval_open(I(0), I(1)), finite_set({I(0), I(1)}));
    check(SS(fill_both) == "Interval(0, 1)", "finite endpoints close both bounds");
    ExprPtr bridge = set_union(
        V({interval_open(I(0), I(1)), finite_set({I(1)}), interval_open(I(1), I(2))}));
    check(SS(bridge) == "Interval.open(0, 2)", "finite point bridges open intervals");
    ExprPtr absorbed =
        set_union(finite_set({I(1), I(2)}), interval(I(0), I(1)));
    check(SS(absorbed) == "Union({2}, Interval(0, 1))",
          "finite element absorbed by interval");
    ExprPtr u = set_union(finite_set({S("x")}), interval(I(0), I(1)));
    check(u->args()[0]->is_Interval(), "Union internal args infimum order");
    check(SS(u) == "Union({x}, Interval(0, 1))", "Union display sort");
    check(SR(u) ==
              "Union(Interval(Integer(0), Integer(1), false, false), "
              "FiniteSet(Symbol('x')))",
          "Union srepr preserves infimum order");
    check_throws<SetError>([]() { set_union(I(1), finite_set({I(2)})); },
                           "Union non-set argument rejected");
}

void test_intersection() {
    check(set_intersection(V({}))->is_UniversalSet(), "Intersection() -> UniversalSet");
    check(eq(set_intersection(universal_set(), finite_set({I(1)})),
             finite_set({I(1)})),
          "Intersection universal identity");
    check(set_intersection(empty_set(), finite_set({I(1)}))->is_EmptySet(),
          "Intersection empty absorbs");
    check(SS(set_intersection(interval(I(0), I(2)), interval(I(1), I(3)))) ==
              "Interval(1, 2)",
          "interval intersection");
    check(set_intersection(interval(I(0), I(1)), interval(I(2), I(3)))->is_EmptySet(),
          "disjoint interval intersection");
    check(SS(set_intersection(interval(I(0), I(1)), interval(I(1), I(2)))) == "{1}",
          "touching intervals intersection point");
    check(SS(set_intersection(finite_set({I(1), I(2), I(3)}),
                              interval(I(0), I(2)))) == "{1, 2}",
          "finite set interval filter");
    check(SS(set_intersection(interval(I(0), I(3)),
                              set_union(interval(I(0), I(1)), interval(I(2), I(3))))) ==
              "Union(Interval(0, 1), Interval(2, 3))",
          "intersection distributes over union");
    check(SS(set_intersection(interval(R(1, 2), R(5, 2)),
                              set_union(interval(I(0), I(1)), interval(I(2), I(3))))) ==
              "Union(Interval(1/2, 1), Interval(2, 5/2))",
          "partial interval intersection distributes over union");
    ExprPtr symbolic = set_intersection(finite_set({I(1), S("x")}), interval(I(0), I(2)));
    check(SS(symbolic) == "Intersection({1, x}, Interval(0, 2))",
          "symbolic finite/interval intersection left unevaluated");
    check(SR(symbolic) ==
              "Intersection(Interval(Integer(0), Integer(2), false, false), "
              "FiniteSet(Integer(1), Symbol('x')))",
          "symbolic intersection srepr internal order");
}

void test_complement() {
    check(eq(set_complement(finite_set({I(1), I(2), I(3)}), finite_set({I(2)})),
             finite_set({I(1), I(3)})),
          "finite difference");
    check(SS(set_complement(interval(I(0), I(2)), interval(I(0), I(1)))) ==
              "Interval.Lopen(1, 2)",
          "interval difference left piece");
    check(SS(set_complement(interval(I(0), I(2)), interval(I(1), I(2)))) ==
              "Interval.Ropen(0, 1)",
          "interval difference right piece");
    check(SS(set_complement(interval(I(0), I(1)), finite_set({I(0), I(1)}))) ==
              "Interval.open(0, 1)",
          "interval minus both endpoints");
    check(SS(set_complement(interval(I(0), I(1)), finite_set({R(1, 2)}))) ==
              "Union(Interval.Ropen(0, 1/2), Interval.Lopen(1/2, 1))",
          "interval minus middle point");
    check(SS(set_complement(interval(I(0), I(3)),
                            set_union(interval(I(0), I(1)), interval(I(2), I(3))))) ==
              "Interval.open(1, 2)",
          "interval minus union");
    check(set_complement(interval(I(0), I(1)), interval(I(0), I(1)))->is_EmptySet(),
          "interval self difference");
    check(set_complement(finite_set({I(1)}), universal_set())->is_EmptySet(),
          "minus universal");
    ExprPtr raw = set_complement(universal_set(), finite_set({I(1), I(2)}));
    check(raw->is_Complement(), "UniversalSet - finite stays Complement");
    check(SS(raw) == "Complement(UniversalSet, {1, 2})", "Complement str");
    check(SS(symmetric_difference(finite_set({I(1), I(2)}),
                                  finite_set({I(2), I(3)}))) == "{1, 3}",
          "finite symmetric difference");
    check(SS(symmetric_difference(interval(I(0), I(2)), interval(I(1), I(3)))) ==
              "Union(Interval.Ropen(0, 1), Interval.Lopen(2, 3))",
          "interval symmetric difference");
    check_throws<SetError>(
        []() { set_complement(finite_set({I(1)}), Integer::make(2)); },
        "Complement non-set argument rejected");
}

void test_relations() {
    ExprPtr fs = finite_set({I(1), I(2)});
    ExprPtr iv = interval(I(0), I(1));
    check(set_contains(fs, I(1)) == Tri_True, "finite contains");
    check(set_contains(fs, I(3)) == Tri_False, "finite not contains");
    check(set_contains(iv, R(1, 2)) == Tri_True, "interval contains rational");
    check(set_contains(interval_open(I(0), I(1)), I(0)) == Tri_False,
          "open interval excludes start");
    check(set_contains(finite_set({I(1), S("x")}), S("y")) == Tri_Unknown,
          "symbolic finite contains is unknown");
    check(set_contains(fs, S("y")) == Tri_Unknown, "finite symbolic contains unknown");
    check(set_is_subset(fs, interval(I(0), I(3))) == Tri_True, "finite subset interval");
    check(set_is_subset(finite_set({I(1), I(4)}), interval(I(0), I(3))) == Tri_False,
          "finite not subset interval");
    check(set_is_subset(interval(I(0), I(1)), interval_open(I(0), I(1))) == Tri_False,
          "closed interval not subset open interval");
    check(set_is_subset(interval_open(I(0), I(1)), interval(I(0), I(1))) == Tri_True,
          "open interval subset closed interval");
    check(set_is_subset(finite_set({I(1), S("x")}), interval(I(0), I(2))) ==
              Tri_Unknown,
          "symbolic subset unknown");
    check(set_is_subset(interval(I(0), I(2)),
                        set_union(interval(I(0), I(1)), interval(I(2), I(3)))) ==
              Tri_Unknown,
          "touching union subset unknown matches SymPy None");
    check(set_is_subset(interval(I(0), I(2)),
                        set_union(interval(I(0), I(1)), interval(I(1), I(3)))) ==
              Tri_True,
          "covered interval subset union");
    check(set_is_proper_subset(fs, finite_set({I(1), I(2), I(3)})) == Tri_True,
          "proper subset true");
    check(set_is_proper_subset(fs, fs) == Tri_False, "proper subset self false");
    check(set_is_superset(interval(I(0), I(3)), fs) == Tri_True, "superset");
    check(set_is_proper_superset(finite_set({I(1), I(2), I(3)}), fs) == Tri_True,
          "proper superset");
    check(set_is_disjoint(interval(I(0), I(1)), interval(I(2), I(3))),
          "disjoint intervals");
    check(!set_is_disjoint(interval(I(0), I(1)), interval(I(1), I(2))),
          "touching closed intervals overlap");
    check(set_is_disjoint(interval_open(I(0), I(1)), interval_open(I(1), I(2))),
          "touching open intervals disjoint");
    check(set_is_empty(empty_set()) == Tri_True, "EmptySet is empty");
    check(set_is_empty(fs) == Tri_False, "FiniteSet not empty");
    check(set_is_finite_set(fs) == Tri_True, "FiniteSet finite");
    check(set_is_finite_set(iv) == Tri_False, "Interval infinite");
    check(set_is_finite_set(universal_set()) == Tri_False, "UniversalSet infinite");
    check(set_is_number_like(empty_set()) == Tri_True, "EmptySet number-like");
    check(set_is_number_like(fs) == Tri_False, "FiniteSet not number-like");
    check_throws<SetError>([]() { set_contains(Integer::make(1), Integer::make(1)); },
                           "contains non-set rejected");
    check_throws<SetError>([]() { set_is_subset(Integer::make(1), empty_set()); },
                           "is_subset non-set rejected");
}

void test_parser_integration() {
    check(SS(parsing::parse_expr("FiniteSet(1, 2, 2)")) == "{1, 2}",
          "parser FiniteSet");
    check(SS(parsing::parse_expr("Interval(0, 1, True, True)")) ==
              "Interval.open(0, 1)",
          "parser Interval flags");
    check(SS(parsing::parse_expr("Union(FiniteSet(1), Interval(3, 4))")) ==
              "Union({1}, Interval(3, 4))",
          "parser Union");
    check(SS(parsing::parse_expr(
              "Complement(Interval(0, 2), Interval(0, 1))")) ==
              "Interval.Lopen(1, 2)",
          "parser Complement");
    check(parsing::parse_expr("EmptySet")->is_EmptySet(), "parser EmptySet");
    check(parsing::parse_expr("UniversalSet")->is_UniversalSet(),
          "parser UniversalSet");
    check(SS(parsing::parse_expr(
              "SymmetricDifference(FiniteSet(1, 2), FiniteSet(2, 3))")) ==
              "{1, 3}",
          "parser SymmetricDifference");
    check_throws<parsing::ParseError>(
        []() { parsing::parse_expr("Interval(0, 1, 2)"); },
        "parser Interval non-boolean flag rejected");
}

}  // namespace

int main() {
    test_finite_set();
    test_interval();
    test_union();
    test_intersection();
    test_complement();
    test_relations();
    test_parser_integration();
    std::cout << "sets API checks: " << (g_checks - g_failures) << "/" << g_checks
              << " passed\n";
    return g_failures == 0 ? 0 : 1;
}
