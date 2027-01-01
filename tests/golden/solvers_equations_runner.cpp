// SymC++ solvers equations golden runner: replays golden_solvers_equations.tsv.
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/solvers/solvers.hpp"

namespace {

using symcpp::ExprPtr;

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

std::string unescape(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n') {
            out.push_back('\n');
            ++i;
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

std::string join(const std::vector<ExprPtr>& values,
                 std::string (*renderer)(const ExprPtr&)) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) out += " @@ ";
        out += renderer(values[i]);
    }
    return out;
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
        if (f.size() != 7) {
            std::cerr << path << ":" << lineno << ": expected 7 fields\n";
            return 1;
        }
        ++total;
        try {
            ExprPtr expr = symcpp::parsing::parse_expr(f[1]);
            std::vector<ExprPtr> got_vec;
            if (f[0] == "solve") {
                got_vec = symcpp::solve(expr, symcpp::parsing::parse_expr(f[2]));
            } else if (f[0] == "solve_inferred") {
                got_vec = symcpp::solve(expr);
            } else {
                std::cerr << path << ":" << lineno << ": unknown op " << f[0]
                          << "\n";
                return 1;
            }
            std::string got_str = join(got_vec, &symcpp::printing::sstr);
            std::string got_repr = join(got_vec, &symcpp::printing::srepr);
            std::string got_latex = join(got_vec, &symcpp::printing::latex);
            std::string want_str = unescape(f[4]);
            std::string want_repr = unescape(f[5]);
            std::string want_latex = unescape(f[6]);
            if (got_str != want_str || got_repr != want_repr ||
                got_latex != want_latex) {
                ++failures;
                if (failures <= 30) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " expr=" << f[1] << " sym=" << f[2] << "\n";
                    if (got_str != want_str)
                        std::cerr << "  str got: [" << got_str
                                  << "]\n  str want: [" << want_str << "]\n";
                    if (got_repr != want_repr)
                        std::cerr << "  repr got: [" << got_repr
                                  << "]\n  repr want: [" << want_repr << "]\n";
                    if (got_latex != want_latex)
                        std::cerr << "  latex got: [" << got_latex
                                  << "]\n  latex want: [" << want_latex << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 30) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " expr=" << f[1] << " exception: " << ex.what()
                          << "\n";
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
