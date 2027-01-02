// SymC++ logic/boolalg.hpp
// Port of sympy/logic/boolalg.py (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice: propositional Boolean expressions (BooleanTrue/False, And, Or, Not,
// Xor, Nand, Nor, Xnor, Implies, Equivalent, ITE, Exclusive), NNF/CNF/DNF/ANF
// conversion, truth tables, Quine-McCluskey SOP/POS forms and simplify_logic.
// Relationals, sets, `evaluate=False`, bool_map and simplify_univariate are
// not part of this slice yet; see docs/symcpp-mapping.md.
#ifndef SYMCPP_LOGIC_BOOLALG_HPP
#define SYMCPP_LOGIC_BOOLALG_HPP

#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

// Base class of Boolean objects (sympy.logic.boolalg.Boolean).
class Boolean : public Basic {
public:
    bool is_Boolean() const override { return true; }
    std::tuple<int, int, std::string> class_key() const override {
        return std::make_tuple(5, 0, std::string(type_name()));
    }

protected:
    explicit Boolean(std::vector<ExprPtr> args = std::vector<ExprPtr>())
        : Basic(std::move(args)) {}
};

// Atom base of BooleanTrue / BooleanFalse (sympy.logic.boolalg.BooleanAtom).
class BooleanAtom : public Boolean {
public:
    bool is_Atom() const override { return true; }

protected:
    BooleanAtom() : Boolean() {}
};

// SymPy's S.true (sympy.logic.boolalg.BooleanTrue).
class BooleanTrue : public BooleanAtom {
public:
    static ExprPtr instance();

    NodeKind kind() const override { return NodeKind_BooleanTrue; }
    const char* type_name() const override { return "BooleanTrue"; }
    std::size_t compute_hash() const override { return 1; }
    bool equals(const Basic& other) const override {
        return other.kind() == NodeKind_BooleanTrue;
    }

private:
    BooleanTrue() : BooleanAtom() {}
};

// SymPy's S.false (sympy.logic.boolalg.BooleanFalse).
class BooleanFalse : public BooleanAtom {
public:
    static ExprPtr instance();

    NodeKind kind() const override { return NodeKind_BooleanFalse; }
    const char* type_name() const override { return "BooleanFalse"; }
    std::size_t compute_hash() const override { return 0; }
    bool equals(const Basic& other) const override {
        return other.kind() == NodeKind_BooleanFalse;
    }

private:
    BooleanFalse() : BooleanAtom() {}
};

// Base class of Boolean functions (sympy.logic.boolalg.BooleanFunction).
class BooleanFunction : public Boolean {
protected:
    explicit BooleanFunction(std::vector<ExprPtr> args) : Boolean(std::move(args)) {}
};

// Logical AND (sympy.logic.boolalg.And).
class And : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_And; }
    const char* type_name() const override { return "And"; }

private:
    explicit And(const std::vector<ExprPtr>& args) : BooleanFunction(args) {}
};

// Logical OR (sympy.logic.boolalg.Or).
class Or : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_Or; }
    const char* type_name() const override { return "Or"; }

private:
    explicit Or(const std::vector<ExprPtr>& args) : BooleanFunction(args) {}
};

// Logical NOT (sympy.logic.boolalg.Not).
class Not : public BooleanFunction {
public:
    static ExprPtr make(const ExprPtr& arg);

    NodeKind kind() const override { return NodeKind_Not; }
    const char* type_name() const override { return "Not"; }

private:
    explicit Not(const ExprPtr& arg) : BooleanFunction(std::vector<ExprPtr>(1, arg)) {}
};

// Logical XOR (sympy.logic.boolalg.Xor).  `remove_true=false` mirrors the
// upstream keyword used while building ANF forms.
class Xor : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args, bool remove_true = true);

    NodeKind kind() const override { return NodeKind_Xor; }
    const char* type_name() const override { return "Xor"; }

private:
    explicit Xor(const std::vector<ExprPtr>& args) : BooleanFunction(args) {}
};

// Logical NAND / NOR / XNOR / Exclusive.  Like upstream these classes have no
// surviving node form: their constructors evaluate to Not(And(...)), etc.
class Nand : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);
};

class Nor : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);
};

class Xnor : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);
};

class Exclusive : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);
};

// Logical implication (sympy.logic.boolalg.Implies).
class Implies : public BooleanFunction {
public:
    static ExprPtr make(const ExprPtr& a, const ExprPtr& b);

    NodeKind kind() const override { return NodeKind_Implies; }
    const char* type_name() const override { return "Implies"; }

private:
    Implies(const ExprPtr& a, const ExprPtr& b)
        : BooleanFunction(std::vector<ExprPtr>{a, b}) {}
};

// Logical equivalence of N arguments (sympy.logic.boolalg.Equivalent).
class Equivalent : public BooleanFunction {
public:
    static ExprPtr make(const std::vector<ExprPtr>& args);

    NodeKind kind() const override { return NodeKind_Equivalent; }
    const char* type_name() const override { return "Equivalent"; }

private:
    explicit Equivalent(const std::vector<ExprPtr>& args) : BooleanFunction(args) {}
};

// If-then-else (sympy.logic.boolalg.ITE).
class ITE : public BooleanFunction {
public:
    static ExprPtr make(const ExprPtr& a, const ExprPtr& b, const ExprPtr& c);

    NodeKind kind() const override { return NodeKind_ITE; }
    const char* type_name() const override { return "ITE"; }

private:
    ITE(const ExprPtr& a, const ExprPtr& b, const ExprPtr& c)
        : BooleanFunction(std::vector<ExprPtr>{a, b, c}) {}
};

// SymPy `true` / `false` (the C++ spelling avoids the reserved keywords).
ExprPtr boolean_true();
ExprPtr boolean_false();

// sympy.logic.boolalg.as_Boolean: accepts Boolean, plain Symbols and the exact
// integers 0/1 (C++ bool overload included).
ExprPtr as_Boolean(const ExprPtr& e);
ExprPtr as_Boolean(bool b);

// conjuncts / disjuncts (SymPy returns frozensets; the C++ API returns the
// canonical argument order as a vector).
std::vector<ExprPtr> conjuncts(const ExprPtr& expr);
std::vector<ExprPtr> disjuncts(const ExprPtr& expr);

ExprPtr distribute_and_over_or(const ExprPtr& expr);
ExprPtr distribute_or_over_and(const ExprPtr& expr);
ExprPtr distribute_xor_over_and(const ExprPtr& expr);

ExprPtr to_anf(const ExprPtr& expr, bool deep = true);
// `form` is "" (None), "cnf" or "dnf".
ExprPtr to_nnf(const ExprPtr& expr, bool simplify = true,
               const std::string& form = std::string());
ExprPtr to_cnf(const ExprPtr& expr, bool simplify = false, bool force = false);
ExprPtr to_dnf(const ExprPtr& expr, bool simplify = false, bool force = false);

bool is_anf(const ExprPtr& expr);
bool is_nnf(const ExprPtr& expr, bool simplified = true);
bool is_cnf(const ExprPtr& expr);
bool is_dnf(const ExprPtr& expr);
ExprPtr eliminate_implications(const ExprPtr& expr,
                               const std::string& form = std::string());
bool is_literal(const ExprPtr& expr);

// Set representations from sympy.logic.boolalg.
std::vector<std::set<int> > to_int_repr(const std::vector<ExprPtr>& clauses,
                                        const std::vector<ExprPtr>& symbols);
long long term_to_integer(const std::string& term);
long long term_to_integer(const std::vector<int>& term);
std::vector<int> integer_to_term(long long value, int bits);

// One row of truth_table(); `inputs` is empty when input=false was requested.
// `value` is the xreplace result (usually BooleanTrue/BooleanFalse, or an
// Integer when the expression is a plain arithmetic literal such as x + y).
struct TruthTableRow {
    std::vector<int> inputs;
    ExprPtr value;
};

std::vector<TruthTableRow> truth_table(const ExprPtr& expr,
                                       const std::vector<ExprPtr>& variables,
                                       bool input = true);

// Input entries accepted by SOPform/POSform: an integer index, a bit list, or
// a partial {variable: bit} dict (sympy.logic.boolalg._input_to_binlist).
class BoolInput {
public:
    enum Kind { kInteger, kBits, kPartial };

    BoolInput(long long index);
    BoolInput(const std::vector<int>& bits);
    BoolInput(std::initializer_list<int> bits);
    static BoolInput partial(const std::vector<std::pair<ExprPtr, int> >& values);

    Kind kind() const { return kind_; }
    long long index() const { return index_; }
    const std::vector<int>& bits() const { return bits_; }
    const std::vector<std::pair<ExprPtr, int> >& partial_values() const {
        return partial_;
    }

private:
    Kind kind_;
    long long index_;
    std::vector<int> bits_;
    std::vector<std::pair<ExprPtr, int> > partial_;
};

ExprPtr SOPform(const std::vector<ExprPtr>& variables,
                const std::vector<BoolInput>& minterms,
                const std::vector<BoolInput>& dontcares = std::vector<BoolInput>());
ExprPtr POSform(const std::vector<ExprPtr>& variables,
                const std::vector<BoolInput>& minterms,
                const std::vector<BoolInput>& dontcares = std::vector<BoolInput>());

ExprPtr ANFform(const std::vector<ExprPtr>& variables,
                const std::vector<int>& truthvalues);
std::vector<int> anf_coeffs(const std::vector<int>& truthvalues);
ExprPtr bool_minterm(long long k, const std::vector<ExprPtr>& variables);
ExprPtr bool_minterm(const std::vector<int>& k, const std::vector<ExprPtr>& variables);
ExprPtr bool_maxterm(long long k, const std::vector<ExprPtr>& variables);
ExprPtr bool_maxterm(const std::vector<int>& k, const std::vector<ExprPtr>& variables);
ExprPtr bool_monomial(long long k, const std::vector<ExprPtr>& variables);
ExprPtr bool_monomial(const std::vector<int>& k,
                      const std::vector<ExprPtr>& variables);

// `form` is "" (None), "cnf" or "dnf".  `deep` is accepted for API parity;
// relational subexpressions (the only thing deep affects upstream) are not in
// this slice yet.
ExprPtr simplify_logic(const ExprPtr& expr, const std::string& form = std::string(),
                       bool deep = true, bool force = false,
                       const ExprPtr& dontcare = ExprPtr());

int gateinputcount(const ExprPtr& expr);

}  // namespace symcpp

#endif  // SYMCPP_LOGIC_BOOLALG_HPP