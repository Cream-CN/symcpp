// SymC++ simplify fraction_expand golden runner: replays
// golden_simplify_fraction_expand.tsv generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/core/expand.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/radsimp.hpp"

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

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: simplify_fraction_expand_runner "
                     "golden_simplify_fraction_expand.tsv\n";
        return 2;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::cerr << "cannot open " << argv[1] << "\n";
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
        if (f.size() != 4) {
            std::cerr << argv[1] << ":" << lineno << ": expected 4 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            symcpp::ExpandOptions opts;
            symcpp::ExprPtr got;
            if (f[0] == "fraction_expand") {
                got = symcpp::fraction_expand(e);
            } else if (f[0] == "fraction_expand_exact") {
                opts.exact = true;
                got = symcpp::fraction_expand(e, opts);
            } else if (f[0] == "numer_expand") {
                got = symcpp::numer_expand(e);
            } else if (f[0] == "numer_expand_exact") {
                opts.exact = true;
                got = symcpp::numer_expand(e, opts);
            } else if (f[0] == "denom_expand") {
                got = symcpp::denom_expand(e);
            } else if (f[0] == "denom_expand_exact") {
                opts.exact = true;
                got = symcpp::denom_expand(e, opts);
            } else {
                std::cerr << argv[1] << ":" << lineno << ": unknown op "
                          << f[0] << "\n";
                return 1;
            }
            std::string got_str = symcpp::printing::sstr(got);
            std::string got_repr = symcpp::printing::srepr(got);
            if (got_str != f[2] || got_repr != f[3]) {
                ++failures;
                if (failures <= 80) {
                    std::cerr << "FAIL " << argv[1] << ":" << lineno
                              << " op=" << f[0] << " input=" << f[1]
                              << "\n  str  got: [" << got_str
                              << "]\n  str  want: [" << f[2]
                              << "]\n  repr got: [" << got_repr
                              << "]\n  repr want: [" << f[3] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 80) {
                std::cerr << "FAIL " << argv[1] << ":" << lineno
                          << " op=" << f[0] << " input=" << f[1]
                          << "\n  exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << argv[1] << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}
