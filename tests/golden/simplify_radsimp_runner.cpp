// SymC++ simplify/radsimp golden runner: replays the collect_sqrt,
// split_surds and rad_rationalize TSV files generated from frozen SymPy.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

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

std::string join_exprs(const std::vector<symcpp::ExprPtr>& xs, bool repr) {
    std::string out;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (i != 0) out += " || ";
        out += repr ? symcpp::printing::srepr(xs[i])
                    : symcpp::printing::sstr(xs[i]);
    }
    return out;
}

bool read_line(std::ifstream& in, std::string* line, int* lineno) {
    while (std::getline(in, *line)) {
        ++*lineno;
        if (!line->empty() && line->back() == '\r') line->pop_back();
        if (line->empty() || (*line)[0] == '#') continue;
        return true;
    }
    return false;
}

int run_collect_sqrt(const std::string& path) {
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    int total = 0, failures = 0, lineno = 0;
    std::string line;
    while (read_line(in, &line, &lineno)) {
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 4) {
            std::cerr << path << ":" << lineno << ": expected 4 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            symcpp::ExprPtr got = symcpp::collect_sqrt(e);
            std::string gs = symcpp::printing::sstr(got);
            std::string gr = symcpp::printing::srepr(got);
            if (gs != f[2] || gr != f[3]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " input=" << f[1]
                              << "\n  str  got: [" << gs
                              << "]\n  str  want: [" << f[2]
                              << "]\n  repr got: [" << gr
                              << "]\n  repr want: [" << f[3] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " input=" << f[1]
                          << "\n  exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}

int run_collect_sqrt_terms(const std::string& path) {
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    int total = 0, failures = 0, lineno = 0;
    std::string line;
    while (read_line(in, &line, &lineno)) {
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 5) {
            std::cerr << path << ":" << lineno << ": expected 5 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            symcpp::CollectSqrtResult got = symcpp::collect_sqrt_unevaluated(e);
            std::ostringstream nrad;
            nrad << got.nrad;
            std::string gs = join_exprs(got.args, false);
            std::string gr = join_exprs(got.args, true);
            if (nrad.str() != f[2] || gs != f[3] || gr != f[4]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " input=" << f[1]
                              << "\n  nrad got: [" << nrad.str()
                              << "] want [" << f[2]
                              << "]\n  str  got: [" << gs
                              << "]\n  str  want: [" << f[3]
                              << "]\n  repr got: [" << gr
                              << "]\n  repr want: [" << f[4] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " input=" << f[1]
                          << "\n  exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}

int run_split_surds(const std::string& path) {
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    int total = 0, failures = 0, lineno = 0;
    std::string line;
    while (read_line(in, &line, &lineno)) {
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 8) {
            std::cerr << path << ":" << lineno << ": expected 8 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            symcpp::SplitSurdsResult got = symcpp::split_surds(e);
            std::string gs = symcpp::printing::sstr(got.g);
            std::string gr = symcpp::printing::srepr(got.g);
            std::string as = symcpp::printing::sstr(got.a);
            std::string ar = symcpp::printing::srepr(got.a);
            std::string bs = symcpp::printing::sstr(got.b);
            std::string br = symcpp::printing::srepr(got.b);
            if (gs != f[2] || gr != f[3] || as != f[4] || ar != f[5] ||
                bs != f[6] || br != f[7]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " input=" << f[1]
                              << "\n  g got: [" << gs << "] want [" << f[2]
                              << "]\n  gr got: [" << gr << "] want [" << f[3]
                              << "]\n  a got: [" << as << "] want [" << f[4]
                              << "]\n  ar got: [" << ar << "] want [" << f[5]
                              << "]\n  b got: [" << bs << "] want [" << f[6]
                              << "]\n  br got: [" << br << "] want [" << f[7]
                              << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " input=" << f[1]
                          << "\n  exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}

int run_rad_rationalize(const std::string& path) {
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    int total = 0, failures = 0, lineno = 0;
    std::string line;
    while (read_line(in, &line, &lineno)) {
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 7) {
            std::cerr << path << ":" << lineno << ": expected 7 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr n = symcpp::parsing::parse_expr(f[1]);
            symcpp::ExprPtr d = symcpp::parsing::parse_expr(f[2]);
            std::pair<symcpp::ExprPtr, symcpp::ExprPtr> got =
                symcpp::rad_rationalize(n, d);
            std::string ns = symcpp::printing::sstr(got.first);
            std::string nr = symcpp::printing::srepr(got.first);
            std::string ds = symcpp::printing::sstr(got.second);
            std::string dr = symcpp::printing::srepr(got.second);
            if (ns != f[3] || nr != f[4] || ds != f[5] || dr != f[6]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " num=" << f[1] << " den=" << f[2]
                              << "\n  num got: [" << ns << "] want [" << f[3]
                              << "]\n  numr got: [" << nr << "] want [" << f[4]
                              << "]\n  den got: [" << ds << "] want [" << f[5]
                              << "]\n  denr got: [" << dr << "] want [" << f[6]
                              << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " num=" << f[1] << " den=" << f[2]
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
    if (argc != 5) {
        std::cerr << "usage: simplify_radsimp_runner "
                     "golden_simplify_collect_sqrt.tsv "
                     "golden_simplify_collect_sqrt_terms.tsv "
                     "golden_simplify_split_surds.tsv "
                     "golden_simplify_rad_rationalize.tsv\n";
        return 2;
    }
    int r1 = run_collect_sqrt(argv[1]);
    int r2 = run_collect_sqrt_terms(argv[2]);
    int r3 = run_split_surds(argv[3]);
    int r4 = run_rad_rationalize(argv[4]);
    return (r1 == 0 && r2 == 0 && r3 == 0 && r4 == 0) ? 0 : 1;
}
