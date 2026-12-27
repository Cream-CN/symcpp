// Shared recipe language for the golden runners.
//
// A recipe is a small S-expression such as `(add (sym x) (int 1))`; it is
// evaluated into a SymC++ expression tree.  The same recipes are evaluated by
// tests/golden/gen_golden.py against the frozen SymPy checkout, so both sides
// must stay in sync when a new operator is added.
#ifndef SYMCPP_TESTS_GOLDEN_RECIPE_HPP
#define SYMCPP_TESTS_GOLDEN_RECIPE_HPP

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/logic/boolalg.hpp"

namespace golden {

struct Node {
    bool is_list;
    std::string atom;
    std::vector<Node> kids;
    Node() : is_list(false) {}
};

class Parser {
public:
    explicit Parser(const std::string& text) : text_(text), pos_(0) {}

    Node parse_all() {
        skip_ws();
        Node n = parse();
        skip_ws();
        if (pos_ != text_.size()) {
            throw std::runtime_error("trailing characters in recipe: " + text_);
        }
        return n;
    }

private:
    void skip_ws() {
        while (pos_ < text_.size() &&
               (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\n' ||
                text_[pos_] == '\r')) {
            ++pos_;
        }
    }

    Node parse() {
        skip_ws();
        if (pos_ >= text_.size()) {
            throw std::runtime_error("unexpected end of recipe");
        }
        if (text_[pos_] == '(') {
            ++pos_;
            Node list;
            list.is_list = true;
            while (true) {
                skip_ws();
                if (pos_ >= text_.size()) {
                    throw std::runtime_error("unclosed '(' in recipe");
                }
                if (text_[pos_] == ')') {
                    ++pos_;
                    break;
                }
                list.kids.push_back(parse());
            }
            if (list.kids.empty()) {
                throw std::runtime_error("empty list in recipe");
            }
            return list;
        }
        if (text_[pos_] == ')') {
            throw std::runtime_error("unexpected ')' in recipe");
        }
        std::size_t start = pos_;
        while (pos_ < text_.size() && text_[pos_] != '(' && text_[pos_] != ')' &&
               text_[pos_] != ' ' && text_[pos_] != '\t' && text_[pos_] != '\n' &&
               text_[pos_] != '\r') {
            ++pos_;
        }
        Node atom;
        atom.is_list = false;
        atom.atom = text_.substr(start, pos_ - start);
        return atom;
    }

    const std::string& text_;
    std::size_t pos_;
};

inline symcpp::ExprPtr eval(const Node& n) {
    if (!n.is_list) {
        throw std::runtime_error("expected (op ...) list, got atom '" + n.atom + "'");
    }
    if (n.kids[0].is_list) {
        throw std::runtime_error("operator must be an atom");
    }
    const std::string& op = n.kids[0].atom;
    const std::size_t nargs = n.kids.size() - 1;

    if (op == "sym") {
        if (nargs != 1 || n.kids[1].is_list) throw std::runtime_error("(sym NAME) expects 1 atom");
        return symcpp::symbol(n.kids[1].atom);
    }
    if (op == "int") {
        if (nargs != 1 || n.kids[1].is_list) throw std::runtime_error("(int N) expects 1 atom");
        return symcpp::Integer::make_str(n.kids[1].atom);
    }
    if (op == "rat") {
        if (nargs != 2 || n.kids[1].is_list || n.kids[2].is_list)
            throw std::runtime_error("(rat P Q) expects 2 atoms");
        return symcpp::Rational::make_str(n.kids[1].atom, n.kids[2].atom);
    }
    if (op == "float") {
        if ((nargs != 1 && nargs != 2) || n.kids[1].is_list ||
            (nargs == 2 && n.kids[2].is_list))
            throw std::runtime_error("(float STR [DPS]) expects 1 or 2 atoms");
        if (nargs == 1) return symcpp::Float::make(n.kids[1].atom);
        return symcpp::Float::make(n.kids[1].atom, std::stoll(n.kids[2].atom));
    }
    if (op == "floatp") {
        if (nargs != 2 || n.kids[1].is_list || n.kids[2].is_list)
            throw std::runtime_error("(floatp STR PREC) expects 2 atoms");
        return symcpp::Float::make_prec(n.kids[1].atom, std::stoll(n.kids[2].atom));
    }
    if (op == "I") {
        if (nargs != 0) throw std::runtime_error("(I) expects no args");
        return symcpp::imaginary_unit();
    }
    if (op == "E") {
        if (nargs != 0) throw std::runtime_error("(E) expects no args");
        return symcpp::exp1();
    }
    if (op == "pi") {
        if (nargs != 0) throw std::runtime_error("(pi) expects no args");
        return symcpp::pi();
    }
    if (op == "zoo") {
        if (nargs != 0) throw std::runtime_error("(zoo) expects no args");
        return symcpp::zoo();
    }
    if (op == "evalf" || op == "evalf-chop" || op == "evalf-strict") {
        if (nargs < 1 || nargs > 3 || !n.kids[1].is_list)
            throw std::runtime_error("(evalf EXPR [N [MAXN]]) expects an expression");
        symcpp::ExprPtr e = eval(n.kids[1]);
        int digits = 15;
        int maxn = 100;
        if (nargs >= 2) {
            if (n.kids[2].is_list) throw std::runtime_error("(evalf ... N) expects an atom");
            digits = std::stoi(n.kids[2].atom);
        }
        if (nargs >= 3) {
            if (n.kids[3].is_list) throw std::runtime_error("(evalf ... MAXN) expects an atom");
            maxn = std::stoi(n.kids[3].atom);
        }
        if (op == "evalf") return symcpp::evalf(e, digits, maxn, false, false);
        if (op == "evalf-chop") return symcpp::evalf(e, digits, maxn, true, false);
        return symcpp::evalf(e, digits, maxn, false, true);
    }
    std::vector<symcpp::ExprPtr> args;
    for (std::size_t i = 0; i < nargs; ++i) {
        args.push_back(eval(n.kids[i + 1]));
    }
    if (op == "add") return symcpp::add(args);
    if (op == "mul") return symcpp::mul(args);
    if (op == "pow") {
        if (args.size() != 2) throw std::runtime_error("(pow B E) expects 2 args");
        return symcpp::pow(args[0], args[1]);
    }
    if (op == "sub") {
        if (args.size() != 2) throw std::runtime_error("(sub A B) expects 2 args");
        return symcpp::sub(args[0], args[1]);
    }
    if (op == "exp") {
        if (args.size() != 1) throw std::runtime_error("(exp A) expects 1 arg");
        return symcpp::exp::make(args[0]);
    }
    if (op == "log") {
        if (args.size() != 1) throw std::runtime_error("(log A) expects 1 arg");
        return symcpp::log::make(args[0]);
    }
    if (op == "factorial") {
        if (args.size() != 1) throw std::runtime_error("(factorial N) expects 1 arg");
        return symcpp::factorial::make(args[0]);
    }
    if (op == "subfactorial") {
        if (args.size() != 1) throw std::runtime_error("(subfactorial N) expects 1 arg");
        return symcpp::subfactorial::make(args[0]);
    }
    if (op == "factorial2") {
        if (args.size() != 1) throw std::runtime_error("(factorial2 N) expects 1 arg");
        return symcpp::factorial2::make(args[0]);
    }
    if (op == "rf") {
        if (args.size() != 2) throw std::runtime_error("(rf X K) expects 2 args");
        return symcpp::RisingFactorial::make(args[0], args[1]);
    }
    if (op == "ff") {
        if (args.size() != 2) throw std::runtime_error("(ff X K) expects 2 args");
        return symcpp::FallingFactorial::make(args[0], args[1]);
    }
    if (op == "binomial") {
        if (args.size() != 2) throw std::runtime_error("(binomial N K) expects 2 args");
        return symcpp::binomial::make(args[0], args[1]);
    }
    if (op == "true") {
        if (!args.empty()) throw std::runtime_error("(true) expects no args");
        return symcpp::boolean_true();
    }
    if (op == "false") {
        if (!args.empty()) throw std::runtime_error("(false) expects no args");
        return symcpp::boolean_false();
    }
    if (op == "not") {
        if (args.size() != 1) throw std::runtime_error("(not A) expects 1 arg");
        return symcpp::Not::make(args[0]);
    }
    if (op == "and") return symcpp::And::make(args);
    if (op == "or") return symcpp::Or::make(args);
    if (op == "xor") return symcpp::Xor::make(args);
    if (op == "xor-keep") return symcpp::Xor::make(args, false);
    if (op == "equiv") return symcpp::Equivalent::make(args);
    if (op == "nand") return symcpp::Nand::make(args);
    if (op == "nor") return symcpp::Nor::make(args);
    if (op == "xnor") return symcpp::Xnor::make(args);
    if (op == "exclusive") return symcpp::Exclusive::make(args);
    if (op == "implies") {
        if (args.size() != 2) throw std::runtime_error("(implies A B) expects 2 args");
        return symcpp::Implies::make(args[0], args[1]);
    }
    if (op == "ite") {
        if (args.size() != 3) throw std::runtime_error("(ite A B C) expects 3 args");
        return symcpp::ITE::make(args[0], args[1], args[2]);
    }
    if (op == "to-nnf") {
        if (args.size() != 1) throw std::runtime_error("(to-nnf E) expects 1 arg");
        return symcpp::to_nnf(args[0]);
    }
    if (op == "to-nnf-nosimp") {
        if (args.size() != 1) throw std::runtime_error("(to-nnf-nosimp E) expects 1 arg");
        return symcpp::to_nnf(args[0], false);
    }
    if (op == "to-nnf-dnf") {
        if (args.size() != 1) throw std::runtime_error("(to-nnf-dnf E) expects 1 arg");
        return symcpp::to_nnf(args[0], true, "dnf");
    }
    if (op == "to-nnf-cnf") {
        if (args.size() != 1) throw std::runtime_error("(to-nnf-cnf E) expects 1 arg");
        return symcpp::to_nnf(args[0], true, "cnf");
    }
    if (op == "to-nnf-nosimp-dnf") {
        if (args.size() != 1) throw std::runtime_error("(to-nnf-nosimp-dnf E) expects 1 arg");
        return symcpp::to_nnf(args[0], false, "dnf");
    }
    if (op == "to-nnf-nosimp-cnf") {
        if (args.size() != 1) throw std::runtime_error("(to-nnf-nosimp-cnf E) expects 1 arg");
        return symcpp::to_nnf(args[0], false, "cnf");
    }
    if (op == "to-cnf") {
        if (args.size() != 1) throw std::runtime_error("(to-cnf E) expects 1 arg");
        return symcpp::to_cnf(args[0]);
    }
    if (op == "to-cnf-simp") {
        if (args.size() != 1) throw std::runtime_error("(to-cnf-simp E) expects 1 arg");
        return symcpp::to_cnf(args[0], true);
    }
    if (op == "to-dnf") {
        if (args.size() != 1) throw std::runtime_error("(to-dnf E) expects 1 arg");
        return symcpp::to_dnf(args[0]);
    }
    if (op == "to-dnf-simp") {
        if (args.size() != 1) throw std::runtime_error("(to-dnf-simp E) expects 1 arg");
        return symcpp::to_dnf(args[0], true);
    }
    if (op == "to-anf") {
        if (args.size() != 1) throw std::runtime_error("(to-anf E) expects 1 arg");
        return symcpp::to_anf(args[0]);
    }
    if (op == "to-anf-shallow") {
        if (args.size() != 1) throw std::runtime_error("(to-anf-shallow E) expects 1 arg");
        return symcpp::to_anf(args[0], false);
    }
    if (op == "elim-impl") {
        if (args.size() != 1) throw std::runtime_error("(elim-impl E) expects 1 arg");
        return symcpp::eliminate_implications(args[0]);
    }
    if (op == "elim-impl-dnf") {
        if (args.size() != 1) throw std::runtime_error("(elim-impl-dnf E) expects 1 arg");
        return symcpp::eliminate_implications(args[0], "dnf");
    }
    if (op == "elim-impl-cnf") {
        if (args.size() != 1) throw std::runtime_error("(elim-impl-cnf E) expects 1 arg");
        return symcpp::eliminate_implications(args[0], "cnf");
    }
    if (op == "distribute-and-over-or") {
        if (args.size() != 1) throw std::runtime_error("(distribute-and-over-or E) expects 1 arg");
        return symcpp::distribute_and_over_or(args[0]);
    }
    if (op == "distribute-or-over-and") {
        if (args.size() != 1) throw std::runtime_error("(distribute-or-over-and E) expects 1 arg");
        return symcpp::distribute_or_over_and(args[0]);
    }
    if (op == "distribute-xor-over-and") {
        if (args.size() != 1) throw std::runtime_error("(distribute-xor-over-and E) expects 1 arg");
        return symcpp::distribute_xor_over_and(args[0]);
    }
    if (op == "simplify-logic") {
        if (args.size() != 1) throw std::runtime_error("(simplify-logic E) expects 1 arg");
        return symcpp::simplify_logic(args[0]);
    }
    if (op == "simplify-logic-cnf") {
        if (args.size() != 1) throw std::runtime_error("(simplify-logic-cnf E) expects 1 arg");
        return symcpp::simplify_logic(args[0], "cnf");
    }
    if (op == "simplify-logic-dnf") {
        if (args.size() != 1) throw std::runtime_error("(simplify-logic-dnf E) expects 1 arg");
        return symcpp::simplify_logic(args[0], "dnf");
    }
    if (op == "simplify-logic-dc") {
        if (args.size() != 2) throw std::runtime_error("(simplify-logic-dc E DC) expects 2 args");
        return symcpp::simplify_logic(args[0], "", true, false, args[1]);
    }
    if (op == "simplify-logic-dc-cnf") {
        if (args.size() != 2) throw std::runtime_error("(simplify-logic-dc-cnf E DC) expects 2 args");
        return symcpp::simplify_logic(args[0], "cnf", true, false, args[1]);
    }
    if (op == "simplify-logic-dc-dnf") {
        if (args.size() != 2) throw std::runtime_error("(simplify-logic-dc-dnf E DC) expects 2 args");
        return symcpp::simplify_logic(args[0], "dnf", true, false, args[1]);
    }
    throw std::runtime_error("unknown recipe operator '" + op + "'");
}

inline std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        const std::size_t tab = line.find('\t', start);
        if (tab == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

}  // namespace golden

#endif  // SYMCPP_TESTS_GOLDEN_RECIPE_HPP
