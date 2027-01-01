// SymC++ sets golden runner: replays golden_sets.tsv and
// golden_sets_relations.tsv generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/sets/sets.hpp"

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

std::string tri_name(symcpp::Tri t) {
    if (t == symcpp::Tri_True) return "True";
    if (t == symcpp::Tri_False) return "False";
    return "None";
}

int run_expr_file(const std::string& path) {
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
        if (line.empty()) continue;
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 3) {
            std::cerr << path << ":" << lineno << ": expected 3 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[0]);
            std::string got_str = symcpp::printing::sstr(e);
            std::string got_repr = symcpp::printing::srepr(e);
            if (got_str != f[1] || got_repr != f[2]) {
                ++failures;
                std::cerr << "FAIL " << path << ":" << lineno << " input=" << f[0]
                          << "\n  str got:  " << got_str << "\n  str want: " << f[1]
                          << "\n  repr got: " << got_repr << "\n  repr want: " << f[2]
                          << "\n";
            }
        } catch (const std::exception& ex) {
            ++failures;
            std::cerr << "FAIL " << path << ":" << lineno << " input=" << f[0]
                      << "\n  exception: " << ex.what() << "\n";
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total << " passed\n";
    return failures == 0 ? 0 : 1;
}

int run_relation_file(const std::string& path) {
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
        if (line.empty()) continue;
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 4) {
            std::cerr << path << ":" << lineno << ": expected 4 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr a = symcpp::parsing::parse_expr(f[1]);
            symcpp::ExprPtr b;
            if (!f[2].empty()) b = symcpp::parsing::parse_expr(f[2]);
            symcpp::Tri got = symcpp::Tri_Unknown;
            if (f[0] == "contains") {
                got = symcpp::set_contains(a, b);
            } else if (f[0] == "issubset") {
                got = symcpp::set_is_subset(a, b);
            } else if (f[0] == "proper_subset") {
                got = symcpp::set_is_proper_subset(a, b);
            } else if (f[0] == "superset") {
                got = symcpp::set_is_superset(a, b);
            } else if (f[0] == "proper_superset") {
                got = symcpp::set_is_proper_superset(a, b);
            } else if (f[0] == "disjoint") {
                got = symcpp::set_is_disjoint(a, b) ? symcpp::Tri_True
                                                    : symcpp::Tri_False;
            } else if (f[0] == "is_empty") {
                got = symcpp::set_is_empty(a);
            } else if (f[0] == "is_finite_set") {
                got = symcpp::set_is_finite_set(a);
            } else {
                std::cerr << path << ":" << lineno << ": unknown op " << f[0] << "\n";
                return 1;
            }
            std::string got_name = tri_name(got);
            if (got_name != f[3]) {
                ++failures;
                std::cerr << "FAIL " << path << ":" << lineno << " op=" << f[0]
                          << " a=" << f[1] << " b=" << f[2] << ": got " << got_name
                          << " want " << f[3] << "\n";
            }
        } catch (const std::exception& ex) {
            ++failures;
            std::cerr << "FAIL " << path << ":" << lineno << " op=" << f[0]
                      << " a=" << f[1] << " b=" << f[2]
                      << "\n  exception: " << ex.what() << "\n";
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total << " passed\n";
    return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: sets_runner golden_sets.tsv golden_sets_relations.tsv\n";
        return 2;
    }
    int r1 = run_expr_file(argv[1]);
    int r2 = run_relation_file(argv[2]);
    return (r1 == 0 && r2 == 0) ? 0 : 1;
}
