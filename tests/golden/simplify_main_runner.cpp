// SymC++ simplify()/radsimp() main golden runner: replays
// golden_simplify_main.tsv generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/radsimp.hpp"
#include "symcpp/simplify/simplify.hpp"

namespace {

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

int run_file(const std::string& path) {
    using namespace symcpp;
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    int total = 0;
    int failures = 0;
    std::string line;
    int lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 5) {
            std::cerr << path << ":" << lineno << ": expected 5 fields\n";
            return 1;
        }
        ++total;
        try {
            ExprPtr e = parsing::parse_expr(f[1]);
            ExprPtr got;
            const std::string& op = f[0];
            if (op == "simplify") {
                got = simplify(e);
            } else if (op == "simplify_inverse") {
                SimplifyOptions o;
                o.inverse = true;
                got = simplify(e, o);
            } else if (op == "simplify_ratio") {
                SimplifyOptions o;
                o.ratio = std::stod(f[2]);
                got = simplify(e, o);
            } else if (op == "simplify_rational_true") {
                SimplifyOptions o;
                o.rational = SimplifyRationalTrue;
                got = simplify(e, o);
            } else if (op == "simplify_rational_none") {
                SimplifyOptions o;
                o.rational = SimplifyRationalNone;
                got = simplify(e, o);
            } else if (op == "radsimp") {
                std::size_t colon = f[2].find(':');
                bool symbolic = std::stoi(f[2].substr(0, colon)) != 0;
                int max_terms = std::stoi(f[2].substr(colon + 1));
                got = radsimp(e, symbolic, max_terms);
            } else {
                std::cerr << path << ":" << lineno << ": unknown op " << op
                          << "\n";
                return 1;
            }
            std::string got_str = printing::sstr(got);
            std::string got_repr = printing::srepr(got);
            if (got_str != f[3] || got_repr != f[4]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " op=" << op << " input=" << f[1]
                              << " param=" << f[2]
                              << "\n  str  got: [" << got_str
                              << "]\n  str  want: [" << f[3]
                              << "]\n  repr got: [" << got_repr
                              << "]\n  repr want: [" << f[4] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " op=" << f[0] << " input=" << f[1]
                          << "\n  exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " GOLDEN_TSV\n";
        return 2;
    }
    return run_file(argv[1]);
}
