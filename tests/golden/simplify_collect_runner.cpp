// SymC++ simplify collect/rcollect golden runner.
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

std::vector<std::string> split_char(const std::string& line, char sep) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = line.find(sep, start);
        if (pos == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return fields;
}

std::vector<symcpp::ExprPtr> parse_syms(const std::string& text) {
    std::vector<symcpp::ExprPtr> out;
    if (text.empty()) return out;
    std::vector<std::string> parts = split_char(text, ';');
    for (std::size_t i = 0; i < parts.size(); ++i) {
        out.push_back(symcpp::parsing::parse_expr(parts[i]));
    }
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: simplify_collect_runner golden_simplify_collect.tsv\n";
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
        std::vector<std::string> f = split_char(line, '\t');
        if (f.size() != 5) {
            std::cerr << argv[1] << ":" << lineno << ": expected 5 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            std::vector<symcpp::ExprPtr> syms = parse_syms(f[2]);
            symcpp::ExprPtr got;
            if (f[0] == "collect" || f[0] == "collect_exact" ||
                f[0] == "collect_none") {
                symcpp::CollectOptions opts;
                if (f[0] == "collect_exact") {
                    opts.exact = symcpp::CollectExactTrue;
                } else if (f[0] == "collect_none") {
                    opts.exact = symcpp::CollectExactNone;
                }
                if (syms.size() == 1) {
                    got = symcpp::collect(e, syms[0], opts);
                } else {
                    got = symcpp::collect(e, syms, opts);
                }
            } else if (f[0] == "rcollect") {
                if (syms.size() == 1) {
                    got = symcpp::rcollect(e, syms[0]);
                } else {
                    got = symcpp::rcollect(e, syms);
                }
            } else {
                std::cerr << argv[1] << ":" << lineno << ": unknown op "
                          << f[0] << "\n";
                return 1;
            }
            std::string got_str = symcpp::printing::sstr(got);
            std::string got_repr = symcpp::printing::srepr(got);
            if (got_str != f[3] || got_repr != f[4]) {
                ++failures;
                if (failures <= 80) {
                    std::cerr << "FAIL " << argv[1] << ":" << lineno
                              << " op=" << f[0] << " input=" << f[1]
                              << " syms=" << f[2]
                              << "\n  str  got: [" << got_str
                              << "]\n  str  want: [" << f[3]
                              << "]\n  repr got: [" << got_repr
                              << "]\n  repr want: [" << f[4] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 80) {
                std::cerr << "FAIL " << argv[1] << ":" << lineno
                          << " op=" << f[0] << " input=" << f[1]
                          << " syms=" << f[2]
                          << "\n  exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << argv[1] << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}
