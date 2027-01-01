#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/series/series.hpp"
using namespace symcpp;
static std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> out; std::size_t start = 0;
    while (true) { std::size_t p = line.find('\t', start); if (p == std::string::npos) { out.push_back(line.substr(start)); break; } out.push_back(line.substr(start, p - start)); start = p + 1; }
    return out;
}
static std::string unescape(const std::string& t) {
    std::string o; for (std::size_t i = 0; i < t.size(); ++i) { if (t[i] == '\\' && i + 1 < t.size() && t[i+1] == 'n') { o.push_back('\n'); ++i; } else o.push_back(t[i]); } return o;
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream in(argv[1]); if (!in) { std::cerr << "cannot open\n"; return 1; }
    int total = 0, failed = 0; std::string line; int lineno = 0;
    while (std::getline(in, line)) {
        ++lineno; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = split_tabs(line); if (f.size() != 7) return 1;
        ++total;
        try {
            ExprPtr expr = parsing::parse_expr(f[1]);
            Series s = series(expr, Symbol::make("x"), std::stoi(f[3]));
            ExprPtr got = s.removeO();
            std::string gs = printing::sstr(got), gr = printing::srepr(got), gl = printing::latex(got);
            if (gs != unescape(f[4]) || gr != unescape(f[5]) || gl != unescape(f[6])) {
                ++failed;
                if (failed <= 20) std::cerr << "FAIL " << argv[1] << ":" << lineno << " " << f[1] << "\n str got [" << gs << "] want [" << unescape(f[4]) << "]\n";
            }
        } catch (const std::exception& e) { ++failed; if (failed <= 20) std::cerr << "FAIL " << lineno << " " << f[1] << " exception " << e.what() << "\n"; }
    }
    std::cout << argv[1] << ": " << (total - failed) << "/" << total << " passed\n";
    return failed == 0 ? 0 : 1;
}
