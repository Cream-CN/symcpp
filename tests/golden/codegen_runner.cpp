#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "symcpp/codegen/codegen.hpp"
#include "symcpp/parsing/sympify.hpp"
using namespace symcpp;
static std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> out; std::size_t start = 0;
    while (true) { std::size_t p = line.find('\t', start); if (p == std::string::npos) { out.push_back(line.substr(start)); break; } out.push_back(line.substr(start, p - start)); start = p + 1; }
    return out;
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream in(argv[1]); int total = 0, failed = 0, lineno = 0; std::string line;
    while (std::getline(in, line)) {
        ++lineno; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        auto f = split_tabs(line); if (f.size() != 3) return 1; ++total;
        try {
            ExprPtr e = parsing::parse_expr(f[0]);
            std::string cg = codegen::ccode(e), pg = codegen::pycode(e);
            if (cg != f[1] || pg != f[2]) {
                ++failed; if (failed <= 20)
                    std::cerr << "FAIL " << lineno << " " << f[0] << "\n C got [" << cg << "] want [" << f[1] << "]\n PY got [" << pg << "] want [" << f[2] << "]\n";
            }
        } catch (const std::exception& ex) { ++failed; if (failed <= 20) std::cerr << "FAIL exception " << lineno << " " << f[0] << " " << ex.what() << "\n"; }
    }
    std::cout << argv[1] << ": " << (total - failed) << "/" << total << " passed\n";
    return failed == 0 ? 0 : 1;
}
