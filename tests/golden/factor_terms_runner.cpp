// SymC++ factor_terms golden runner.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/core/exprtools.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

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
        std::cerr << "usage: factor_terms_runner TSV\n";
        return 2;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::cerr << "cannot open " << argv[1] << "\n";
        return 1;
    }
    int total = 0, failures = 0, lineno = 0;
    std::string line;
    while (std::getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 7) {
            std::cerr << argv[1] << ":" << lineno << ": expected 7 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[0]);
            symcpp::ExprPtr got = symcpp::factor_terms(
                e, f[1] != "0", f[2] != "0", f[3] != "0", f[4] != "0");
            std::string got_str = symcpp::printing::sstr(got);
            std::string got_repr = symcpp::printing::srepr(got);
            if (got_str != f[5] || got_repr != f[6]) {
                ++failures;
                if (failures <= 100) {
                    std::cerr << "FAIL " << argv[1] << ":" << lineno
                              << " input=" << f[0] << " opts=" << f[1] << f[2] << f[3] << f[4]
                              << "\n  str  got [" << got_str << "] want [" << f[5] << "]"
                              << "\n  repr got [" << got_repr << "] want [" << f[6] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 100) {
                std::cerr << "FAIL " << argv[1] << ":" << lineno
                          << " input=" << f[0] << " opts=" << f[1] << f[2] << f[3] << f[4]
                          << " exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << argv[1] << ": " << (total - failures) << "/" << total << " passed\n";
    return failures == 0 ? 0 : 1;
}
