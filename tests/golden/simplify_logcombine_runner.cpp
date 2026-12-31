// SymC++ simplify logcombine golden runner: replays
// golden_simplify_logcombine.tsv and golden_simplify_inversecombine.tsv
// generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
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

symcpp::ExprPtr apply_op(const std::string& op, const symcpp::ExprPtr& e,
                         bool* known) {
    using namespace symcpp;
    *known = true;
    if (op == "logcombine") return logcombine(e);
    if (op == "logcombine_force") return logcombine(e, true);
    if (op == "inversecombine") return inversecombine(e);
    *known = false;
    return e;
}

int run_file(const std::string& path) {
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
        if (f.size() != 4) {
            std::cerr << path << ":" << lineno << ": expected 4 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            bool known = false;
            symcpp::ExprPtr got = apply_op(f[0], e, &known);
            if (!known) {
                std::cerr << path << ":" << lineno << ": unknown op " << f[0]
                          << "\n";
                return 1;
            }
            std::string got_str = symcpp::printing::sstr(got);
            std::string got_repr = symcpp::printing::srepr(got);
            if (got_str != f[2] || got_repr != f[3]) {
                ++failures;
                if (failures <= 80) {
                    std::cerr << "FAIL " << path << ":" << lineno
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
    if (argc != 3) {
        std::cerr << "usage: simplify_logcombine_runner "
                     "golden_simplify_logcombine.tsv "
                     "golden_simplify_inversecombine.tsv\n";
        return 2;
    }
    int r1 = run_file(argv[1]);
    int r2 = run_file(argv[2]);
    return (r1 == 0 && r2 == 0) ? 0 : 1;
}
