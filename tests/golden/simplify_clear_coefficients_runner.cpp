// SymC++ clear_coefficients golden runner.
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
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: simplify_clear_coefficients_runner TSV\n";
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
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            std::pair<symcpp::ExprPtr, symcpp::ExprPtr> got;
            if (f[0] == "clear") {
                got = symcpp::clear_coefficients(e);
            } else if (f[0] == "clear_rhs") {
                got = symcpp::clear_coefficients(
                    e, symcpp::parsing::parse_expr(f[2]));
            } else {
                std::cerr << argv[1] << ":" << lineno << ": unknown op " << f[0] << "\n";
                return 1;
            }
            std::string pstr = symcpp::printing::sstr(got.first);
            std::string prepr = symcpp::printing::srepr(got.first);
            std::string rstr = symcpp::printing::sstr(got.second);
            std::string rrepr = symcpp::printing::srepr(got.second);
            if (pstr != f[3] || prepr != f[4] || rstr != f[5] || rrepr != f[6]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << argv[1] << ":" << lineno
                              << " input=" << f[1] << " rhs=" << f[2]
                              << "\n  expr str got [" << pstr << "] want [" << f[3] << "]"
                              << "\n  expr rep got [" << prepr << "] want [" << f[4] << "]"
                              << "\n  rhs  str got [" << rstr << "] want [" << f[5] << "]"
                              << "\n  rhs  rep got [" << rrepr << "] want [" << f[6] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
                std::cerr << "FAIL " << argv[1] << ":" << lineno
                          << " input=" << f[1] << " exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << argv[1] << ": " << (total - failures) << "/" << total << " passed\n";
    return failures == 0 ? 0 : 1;
}
