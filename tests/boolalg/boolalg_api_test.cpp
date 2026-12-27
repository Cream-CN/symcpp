// Direct API tests for the logic.boolalg slice: truth_table, Quine-McCluskey
// forms, ANF helpers, predicates, gateinputcount, error paths and assumptions.
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/singleton.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/printing/str.hpp"

using namespace symcpp;

namespace {

int g_failures = 0;
int g_checks = 0;

std::string show(const ExprPtr& e) { return printing::sstr(e); }

void check(bool ok, const std::string& what) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

void check_str(const ExprPtr& e, const std::string& want, const std::string& what) {
    const std::string got = show(e);
    check(got == want, what + " want [" + want + "] got [" + got + "]");
}

template <typename Fn>
void check_throws(Fn fn, const std::string& what,
                  const std::string& message_part = std::string()) {
    ++g_checks;
    try {
        fn();
        ++g_failures;
        std::cerr << "FAIL: expected throw: " << what << "\n";
    } catch (const BaseCoreError& ex) {
        if (!message_part.empty() &&
            std::string(ex.what()).find(message_part) == std::string::npos) {
            ++g_failures;
            std::cerr << "FAIL: message for " << what << " want substring ["
                      << message_part << "] got [" << ex.what() << "]\n";
        }
    } catch (const std::exception& ex) {
        ++g_failures;
        std::cerr << "FAIL: wrong exception for " << what << ": " << ex.what() << "\n";
    }
}

std::string ints_join(const std::vector<int>& v) {
    std::ostringstream oss;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) oss << ",";
        oss << v[i];
    }
    return oss.str();
}

std::string row_sig(const std::vector<TruthTableRow>& rows, bool with_inputs) {
    std::ostringstream oss;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (i) oss << ";";
        if (with_inputs) {
            for (std::size_t j = 0; j < rows[i].inputs.size(); ++j)
                oss << rows[i].inputs[j];
            oss << ":";
        }
        oss << show(rows[i].value);
    }
    return oss.str();
}

std::string set_repr(const std::vector<std::set<int> >& sets) {
    std::ostringstream oss;
    for (std::size_t i = 0; i < sets.size(); ++i) {
        if (i) oss << "|";
        oss << "{";
        for (std::set<int>::const_iterator it = sets[i].begin(); it != sets[i].end();
             ++it) {
            if (it != sets[i].begin()) oss << ",";
            oss << *it;
        }
        oss << "}";
    }
    return oss.str();
}

}  // namespace

int main() {
    ExprPtr x = Symbol::make("x");
    ExprPtr y = Symbol::make("y");
    ExprPtr z = Symbol::make("z");
    ExprPtr w = Symbol::make("w");

    // ---- atoms, singleton registry, assumptions ---------------------------
    check(eq(boolean_true(), BooleanTrue::instance()), "BooleanTrue singleton");
    check(eq(boolean_false(), BooleanFalse::instance()), "BooleanFalse singleton");
    check(eq(S().get("true"), boolean_true()), "S.true registry");
    check(eq(S().get("false"), boolean_false()), "S.false registry");
    check(boolean_true()->hash() == 1 && boolean_false()->hash() == 0,
          "Boolean atom hashes");
    check(ask(boolean_true(), "zero") == Tri_Unknown, "true.is_zero is None");
    check(ask(boolean_false(), "commutative") == Tri_Unknown,
          "false.is_commutative is None");
    check(ask(boolean_true(), "number") == Tri_False, "true.is_number False");
    check(ask(And::make({x, y}), "commutative") == Tri_True,
          "And.is_commutative True");
    check(ask(Or::make({x, y}), "commutative") == Tri_True,
          "Or.is_commutative True");
    check(ask(Not::make(x), "commutative") == Tri_Unknown,
          "Not.is_commutative None");
    check(ask(Xor::make({x, y}), "number") == Tri_False, "Xor.is_number False");

    // ---- truth_table ------------------------------------------------------
    check(row_sig(truth_table(x, {x, y}), true) == "00:0;01:0;10:1;11:1",
          "truth_table(x,[x,y])");
    check(row_sig(truth_table(Not::make(x), {x, y}), true) ==
              "00:True;01:True;10:False;11:False",
          "truth_table(~x,[x,y])");
    check(row_sig(truth_table(add({x, y}), {x, y}), true) == "00:0;01:1;10:1;11:2",
          "truth_table(x+y,[x,y])");
    check(row_sig(truth_table(And::make({x, y}), {x, y}), true) ==
              "00:False;01:False;10:False;11:True",
          "truth_table(x&y,[x,y])");
    check(row_sig(truth_table(Implies::make(x, y), {x, y}), true) ==
              "00:True;01:True;10:False;11:True",
          "truth_table(Implies(x,y),[x,y])");
    check(row_sig(truth_table(Implies::make(x, y), {x, y}, false), false) ==
              "True;True;False;True",
          "truth_table noinput");
    check(row_sig(truth_table(x, {}), true) == ":x", "truth_table literal no vars");
    check(row_sig(truth_table(add({x, y}), {}), true) == ":x + y",
          "truth_table add no vars");
    check(row_sig(truth_table(add({x, y}), {x}), true) == "0:y;1:y + 1",
          "truth_table add partial vars");

    // ---- SOPform / POSform ------------------------------------------------
    const std::vector<ExprPtr> vars = {w, x, y, z};
    check_str(SOPform(vars, {15, 11, 7, 3, 1}, {0, 2, 5}), "(y & z) | (~w & ~x)",
              "SOPform docs");
    check_str(POSform(vars, {15, 11, 7, 3, 1}, {0, 2, 5}), "z & (y | ~w)",
              "POSform docs");
    check_str(SOPform(vars, {1, 3, 7, 11, 15}, {0, 2, 5}), "(y & z) | (~w & ~x)",
              "SOPform ints");
    check_str(POSform(vars, {1, 3, 7, 11, 15}, {0, 2, 5}), "z & (y | ~w)",
              "POSform ints");
    BoolInput p1 = BoolInput::partial({{w, 0}, {x, 1}});
    BoolInput p2 = BoolInput::partial({{y, 1}, {z, 1}, {x, 0}});
    check_str(SOPform(vars, {p1, p2}), "(x & ~w) | (y & z & ~x)",
              "SOPform partial");
    check_str(POSform(vars, {p1, p2}), "(x | y) & (x | z) & (~w | ~x)",
              "POSform partial");
    std::vector<BoolInput> mixed = {BoolInput(4), BoolInput(7), BoolInput(11),
                                    BoolInput({1, 1, 1, 1})};
    check_str(SOPform(vars, mixed),
              "(w & y & z) | (x & y & z) | (x & ~w & ~y & ~z)", "SOPform mixed");
    check_str(POSform(vars, mixed),
              "(w | x) & (y | ~w) & (y | ~z) & (z | ~y)", "POSform mixed");
    check_str(SOPform(vars, {}), "False", "SOPform empty");
    check_str(POSform(vars, {}), "False", "POSform empty");
    std::vector<BoolInput> all16;
    for (int i = 0; i < 16; ++i) all16.push_back(BoolInput(i));
    check_str(SOPform(vars, all16), "True", "SOPform all");
    check_str(POSform(vars, all16), "True", "POSform all");
    check_str(SOPform(vars, {5}), "x & z & ~w & ~y", "SOPform one");
    check_str(POSform(vars, {5}), "x & z & ~w & ~y", "POSform one");

    check_throws([]() { SOPform({Symbol::make("x"), Symbol::make("y")}, {1}, {1}); },
                 "SOPform overlap", "[0, 1] in minterms is also in dontcares");
    check_throws([]() {
        POSform({Symbol::make("x"), Symbol::make("y")}, {1}, {1});
    }, "POSform overlap", "[0, 1] in minterms is also in dontcares");
    check_throws([]() {
        SOPform({Symbol::make("x"), Symbol::make("y")},
                {BoolInput({1, 0, 1})});
    }, "SOPform wrong bit count", "Each term must contain 2 bits as there are\n2 variables (or be an integer).");
    check_throws([]() {
        SOPform({Symbol::make("x"), Symbol::make("y")},
                {BoolInput::partial({{Symbol::make("z"), 1}})});
    }, "SOPform partial unknown key", "partial term key is not in variables");

    // ---- ANF --------------------------------------------------------------
    check_str(ANFform({x, y}, {0, 1, 1, 0}), "x ^ y", "ANFform xor");
    check_str(ANFform({x}, {1, 0}), "x ^ True", "ANFform not");
    check_str(ANFform({x}, {0, 0}), "False", "ANFform zero");
    check_str(ANFform({x}, {1, 1}), "True", "ANFform one");
    check_str(ANFform({}, {1}), "True", "ANFform empty vars 1");
    check_str(ANFform({}, {0}), "False", "ANFform empty vars 0");
    check(ints_join(anf_coeffs({0, 1, 1, 0, 0, 1, 0, 1})) ==
              "0,1,1,0,0,0,1,0",
          "anf_coeffs docs");
    check(ints_join(anf_coeffs({0, 1, 1, 0})) == "0,1,1,0", "anf_coeffs 2");
    check(ints_join(anf_coeffs({1, 1})) == "1,0", "anf_coeffs const");
    check(ints_join(anf_coeffs({1})) == "1", "anf_coeffs single");
    check_throws([]() { anf_coeffs({1, 0, 1}); }, "anf_coeffs non power",
                 "The number of truth values must be a power of two, got 3");
    check_throws([]() { ANFform({Symbol::make("x"), Symbol::make("y")}, {1, 0, 1}); },
                 "ANFform wrong size",
                 "The number of truth values must be equal to 2^2, got 3");

    check_str(bool_minterm(0, {x, y, z}), "~x & ~y & ~z", "bool_minterm 0");
    check_str(bool_maxterm(0, {x, y, z}), "x | y | z", "bool_maxterm 0");
    check_str(bool_monomial(0, {x, y, z}), "True", "bool_monomial 0");
    check_str(bool_minterm(6, {x, y, z}), "x & y & ~z", "bool_minterm 6");
    check_str(bool_maxterm(6, {x, y, z}), "z | ~x | ~y", "bool_maxterm 6");
    check_str(bool_monomial(6, {x, y, z}), "x & y", "bool_monomial 6");
    check_str(bool_minterm(std::vector<int>{1, 0, 1}, {x, y, z}), "x & z & ~y",
              "bool_minterm bits");
    check_str(bool_maxterm(std::vector<int>{1, 0, 1}, {x, y, z}), "y | ~x | ~z",
              "bool_maxterm bits");
    check_str(bool_monomial(std::vector<int>{1, 0, 1}, {x, y, z}), "x & z",
              "bool_monomial bits");

    // ---- int representations / predicates ---------------------------------
    check(set_repr(to_int_repr({Or::make({x, y}), y, Not::make(x)}, {x, y})) ==
              "{1,2}|{2}|{-1}",
          "to_int_repr docs");
    check_throws([&]() { to_int_repr({And::make({x, y})}, {x, y}); },
                 "to_int_repr non literal");
    check(term_to_integer("1010") == 10, "term_to_integer str");
    check(term_to_integer(std::vector<int>{1, 0, 0}) == 4, "term_to_integer bits");
    check_throws([]() { term_to_integer(""); }, "term_to_integer empty str");
    check_throws([]() { term_to_integer(std::vector<int>()); },
                 "term_to_integer empty bits");
    check(ints_join(integer_to_term(5, 4)) == "0,1,0,1", "integer_to_term 5/4");
    check(ints_join(integer_to_term(0, 4)) == "0,0,0,0", "integer_to_term 0/4");
    check(ints_join(integer_to_term(0, 0)) == "0", "integer_to_term 0/0");

    check(is_literal(x) && is_literal(boolean_true()) && is_literal(Not::make(x)) &&
              is_literal(add({x, one()})) && !is_literal(And::make({x, y})) &&
              !is_literal(Implies::make(x, y)),
          "is_literal table");
    check(is_nnf(And::make({x, y})) && is_nnf(Not::make(x)) &&
              !is_nnf(Xor::make({x, y})) && !is_nnf(Implies::make(x, y)),
          "is_nnf table");
    check(is_nnf(And::make({x, Or::make({y, Not::make(y)})}), true) == false,
          "is_nnf complement simplified");
    check(is_nnf(And::make({x, Or::make({y, Not::make(y)})}), false) == true,
          "is_nnf complement unsimplified");
    check(is_cnf(And::make({Or::make({x, y}), z})) && !is_dnf(And::make({Or::make({x, y}), z})),
          "is_cnf And(Or,z)");
    check(is_dnf(Or::make({And::make({x, y}), z})) && !is_cnf(Or::make({And::make({x, y}), z})),
          "is_dnf Or(And,z)");
    check(is_anf(And::make({x, y})) && !is_anf(Or::make({x, y})) &&
              is_anf(Xor::make({x, y})) &&
              is_anf(Xor::make({x, And::make({y, z})})) &&
              !is_anf(Not::make(x)),
          "is_anf table");

    std::vector<ExprPtr> cj = conjuncts(And::make({x, y, z}));
    check(cj.size() == 3, "conjuncts size");
    check(disjuncts(Or::make({x, y, z})).size() == 3, "disjuncts size");
    check(conjuncts(x).size() == 1 && disjuncts(Not::make(x)).size() == 1,
          "conjuncts/disjuncts singleton");

    // ---- gateinputcount ---------------------------------------------------
    check(gateinputcount(x) == 0, "gate x");
    check(gateinputcount(Not::make(x)) == 1, "gate ~x");
    check(gateinputcount(And::make({x, y})) == 2, "gate And");
    check(gateinputcount(Or::make({And::make({x, y}), z})) == 4, "gate Or(And,z)");
    check(gateinputcount(Xor::make({x, y, z})) == 3, "gate Xor");
    check(gateinputcount(Implies::make(x, y)) == 0, "gate Implies");
    check(gateinputcount(Equivalent::make({x, y})) == 0, "gate Equivalent");
    check(gateinputcount(ITE::make(x, y, z)) == 3, "gate ITE");
    check(gateinputcount(boolean_true()) == 0, "gate true");
    check(gateinputcount(And::make({x, Not::make(And::make({y, z}))})) == 5,
          "gate nested");
    check_throws([]() { gateinputcount(Integer::make(2)); }, "gate Integer",
                 "Expression must be Boolean");
    check_throws([]() {
        gateinputcount(add({Symbol::make("x"), Integer::make(1)}));
    }, "gate Add", "Expression must be Boolean");

    // ---- simplify_logic edge cases ---------------------------------------
    check_str(simplify_logic(ITE::make(x, boolean_true(), y)), "x | y",
              "simplify ITE(x,True,y)");
    check_str(simplify_logic(ITE::make(x, boolean_true(), y), "cnf"), "x | y",
              "simplify ITE(x,True,y) cnf");
    check_str(simplify_logic(ITE::make(x, boolean_true(), y), "dnf"), "x | y",
              "simplify ITE(x,True,y) dnf");
    check_str(simplify_logic(ITE::make(x, y, boolean_false())), "x & y",
              "simplify ITE(x,y,False)");
    check_str(simplify_logic(ITE::make(boolean_true(), x, y)), "x",
              "simplify ITE(True,x,y)");
    check(eq(simplify_logic(x), x), "simplify Symbol");
    check(eq(simplify_logic(boolean_true()), boolean_true()), "simplify True");
    check(eq(simplify_logic(add({x, one()})), add({x, one()})),
          "simplify Add unchanged");
    check_str(simplify_logic(And::make({Or::make({x, y}), Or::make({x, Not::make(y)})}),
                             "", false),
              "x", "simplify deep=False");
    std::vector<ExprPtr> nine;
    for (int i = 0; i < 9; ++i)
        nine.push_back(Symbol::make(std::string(1, static_cast<char>('a' + i))));
    check(eq(simplify_logic(And::make(nine)), And::make(nine)),
          "simplify >8 vars returns original");
    check_throws([&]() { to_cnf(And::make(nine), true); }, "to_cnf >8 simplify",
                 "To simplify a logical expression with more than 8 variables may take a\nlong time and requires the use of `force=True`.");
    check_throws([&]() { to_dnf(And::make(nine), true); }, "to_dnf >8 simplify",
                 "To simplify a logical expression with more than 8 variables may take a\nlong time and requires the use of `force=True`.");
    check_str(simplify_logic(And::make(nine), "", true, true), show(And::make(nine)),
              "simplify >8 force");
    std::vector<ExprPtr> eight(nine.begin(), nine.begin() + 8);
    check_str(simplify_logic(And::make(eight), "", true, false, x),
              show(And::make(eight)), "simplify dontcare drops when >8 total");
    check(eq(simplify_logic(And::make(nine), "", true, false, x), And::make(nine)),
          "simplify 9 vars + dontcare unchanged");

    // ---- coercion / errors ------------------------------------------------
    check(eq(as_Boolean(true), boolean_true()), "as_Boolean(bool true)");
    check(eq(as_Boolean(false), boolean_false()), "as_Boolean(bool false)");
    check(eq(as_Boolean(one()), boolean_true()), "as_Boolean(1)");
    check(eq(as_Boolean(zero()), boolean_false()), "as_Boolean(0)");
    check(eq(as_Boolean(x), x), "as_Boolean(symbol)");
    check_throws([]() { as_Boolean(Integer::make(2)); }, "as_Boolean(2)",
                 "expecting bool or Boolean, not `2`.");
    check_throws([]() { as_Boolean(Float::make_double(1.0)); }, "as_Boolean(Float 1.0)",
                 "expecting bool or Boolean, not `1.00000000000000`.");
    check(eq(Not::make(Integer::make(2)), boolean_false()), "Not(2) False");
    check(eq(Not::make(Rational::make(1, 2)), boolean_false()), "Not(1/2) False");
    check(eq(Not::make(Float::make_double(0.0)), boolean_true()), "Not(0.0) True");
    check_str(Not::make(imaginary_unit()), "~I", "Not(I)");
    check_str(Xor::make({Integer::make(2), x}), "~x", "Xor(2,x)");
    check_str(Equivalent::make({zero(), x}), "~x", "Equivalent(0,x)");
    check_str(Implies::make(Integer::make(2), x), "x", "Implies(2,x)");
    check(eq(ITE::make(zero(), x, y), y), "ITE(0,x,y)");
    check_throws([&]() { And::make({x, imaginary_unit()}); }, "And(I)",
                 "expecting bool or Boolean, not `I`.");
    check_throws([&]() { Or::make({x, Integer::make(2)}); }, "Or(2)",
                 "expecting bool or Boolean, not `2`.");
    check_throws([&]() { ITE::make(x, Integer::make(2), y); }, "ITE(2)",
                 "expecting bool or Boolean, not `2`.");
    check_throws([]() { simplify_logic(boolean_true(), "xxx"); }, "simplify bad form",
                 "form can be cnf or dnf only");
    check(eq(eliminate_implications(And::make({x, y}), "xxx"), And::make({x, y})),
          "eliminate_implications invalid form no-op when already nnf");

    if (g_failures == 0) {
        std::cout << "boolalg_api: " << g_checks << "/" << g_checks << " passed\n";
        return 0;
    }
    std::cout << "boolalg_api: " << (g_checks - g_failures) << "/" << g_checks
              << " passed, " << g_failures << " failed\n";
    return 1;
}