// SymC++ collect_const golden runner.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/radsimp.hpp"

namespace {
std::vector<std::string> split_char(const std::string& s, char sep) {
    std::vector<std::string> out;
    if (s.empty()) return out;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = s.find(sep, start);
        if (pos == std::string::npos) {
            out.push_back(s.substr(start));
            break;
        }
        out.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: simplify_collect_const_runner TSV\n";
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
        std::vector<std::string> f = split_char(line, '\t');
        if (f.size() != 6) {
            std::cerr << argv[1] << ":" << lineno << ": expected 6 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            std::vector<symcpp::ExprPtr> vars;
            std::vector<std::string> vs = split_char(f[2], '|');
            for (const std::string& v : vs) {
                vars.push_back(symcpp::parsing::parse_expr(v));
            }
            bool numbers = f[3] != "0";
            symcpp::ExprPtr got;
            if (f[0] == "auto" && numbers) {
                got = symcpp::collect_const(e);
            } else if (f[0] == "auto" || f[0] == "auto_nonumbers") {
                got = symcpp::collect_const(e, std::vector<symcpp::ExprPtr>(), numbers);
            } else if (f[0] == "vars" || f[0] == "vars_nonumbers") {
                got = symcpp::collect_const(e, vars, numbers);
            } else {
                std::cerr << argv[1] << ":" << lineno << ": unknown mode " << f[0] << "\n";
                return 1;
            }
            std::string got_str = symcpp::printing::sstr(got);
            std::string got_repr = symcpp::printing::srepr(got);
            if (got_str != f[4] || got_repr != f[5]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << argv[1] << ":" << lineno
                              << " mode=" << f[0] << " input=" << f[1]
                              << " vars=" << f[2] << " numbers=" << f[3]
                              << "\n  str  got [" << got_str << "] want [" << f[4] << "]"
                              << "\n  repr got [" << got_repr << "] want [" << f[5] << "]\n";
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
