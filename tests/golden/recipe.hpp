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
