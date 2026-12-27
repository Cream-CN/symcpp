// SymC++ golden runner: replays tests/golden/golden.tsv generated from the
// frozen SymPy checkout and compares str()/srepr() byte for byte.
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

#ifndef SYMCPP_GOLDEN_FILE
#define SYMCPP_GOLDEN_FILE "tests/golden/golden.tsv"
#endif

namespace {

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

symcpp::ExprPtr eval(const Node& n) {
    if (!n.is_list) {
        throw std::runtime_error("expected (op ...) list, got atom '" + n.atom + "'");
    }
    if (n.kids[0].is_list) {
        throw std::runtime_error("operator must be an atom");
    }
    const std::string& op = n.kids[0].atom;
    std::size_t nargs = n.kids.size() - 1;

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

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        std::size_t tab = line.find('\t', start);
        if (tab == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

}  // namespace

int main(int argc, char** argv) {
    std::string path = SYMCPP_GOLDEN_FILE;
    if (argc > 1) {
        path = argv[1];
    }
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) {
        std::cerr << "cannot open golden file: " << path << "\n";
        return 2;
    }

    std::size_t total = 0;
    std::size_t passed = 0;
    std::size_t failures = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }
        ++total;
        std::vector<std::string> fields = split_tabs(line);
        if (fields.size() != 3) {
            std::cerr << "malformed golden line: " << line << "\n";
            ++failures;
            continue;
        }
        const std::string& recipe = fields[0];
        const std::string& want_str = fields[1];
        const std::string& want_repr = fields[2];
        try {
            Parser parser(recipe);
            Node root = parser.parse_all();
            symcpp::ExprPtr expr = eval(root);
            std::string got_str = symcpp::printing::sstr(expr);
            std::string got_repr = symcpp::printing::srepr(expr);
            if (got_str != want_str || got_repr != want_repr) {
                ++failures;
                if (failures <= 25) {
                    std::cerr << "MISMATCH " << recipe << "\n"
                              << "  str   want: [" << want_str << "]\n"
                              << "  str   got : [" << got_str << "]\n"
                              << "  srepr want: [" << want_repr << "]\n"
                              << "  srepr got : [" << got_repr << "]\n";
                }
            } else {
                ++passed;
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 25) {
                std::cerr << "ERROR " << recipe << ": " << ex.what() << "\n";
            }
        }
    }

    std::cout << "golden: " << passed << "/" << total << " passed";
    if (failures != 0) {
        std::cout << ", " << failures << " failed";
    }
    std::cout << "\n";
    return failures == 0 ? 0 : 1;
}