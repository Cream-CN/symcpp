// SymC++ simplify golden runner: replays golden_simplify.tsv and
// golden_simplify_fraction.tsv generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/powsimp.hpp"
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

symcpp::ExprPtr apply_scalar(const std::string& op, const symcpp::ExprPtr& e,
                             bool* known) {
    using namespace symcpp;
    *known = true;
    PowsimpOptions o;
    if (op == "powsimp") return powsimp(e);
    if (op == "powsimp_exp") {
        o.combine = PowsimpCombine::Exp;
        return powsimp(e, o);
    }
    if (op == "powsimp_base") {
        o.combine = PowsimpCombine::Base;
        return powsimp(e, o);
    }
    if (op == "powsimp_all_force") {
        o.force = true;
        return powsimp(e, o);
    }
    if (op == "powsimp_exp_force") {
        o.combine = PowsimpCombine::Exp;
        o.force = true;
        return powsimp(e, o);
    }
    if (op == "powsimp_base_force") {
        o.combine = PowsimpCombine::Base;
        o.force = true;
        return powsimp(e, o);
    }
    if (op == "powsimp_deep") {
        o.deep = true;
        return powsimp(e, o);
    }
    if (op == "powsimp_base_deep") {
        o.combine = PowsimpCombine::Base;
        o.deep = true;
        return powsimp(e, o);
    }
    if (op == "powsimp_exp_deep") {
        o.combine = PowsimpCombine::Exp;
        o.deep = true;
        return powsimp(e, o);
    }
    if (op == "powdenest") return powdenest(e);
    if (op == "powdenest_force") return powdenest(e, true);
    if (op == "numer") return numer(e);
    if (op == "numer_exact") return numer(e, true);
    if (op == "denom") return denom(e);
    if (op == "denom_exact") return denom(e, true);
    *known = false;
    return e;
}

int run_scalar_file(const std::string& path) {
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
            symcpp::ExprPtr got = apply_scalar(f[0], e, &known);
            if (!known) {
                std::cerr << path << ":" << lineno << ": unknown op " << f[0]
                          << "\n";
                return 1;
            }
            std::string got_str = symcpp::printing::sstr(got);
            std::string got_repr = symcpp::printing::srepr(got);
            if (got_str != f[2] || got_repr != f[3]) {
                ++failures;
                if (failures <= 60) {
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
            if (failures <= 60) {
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

int run_fraction_file(const std::string& path) {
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
        if (f.size() != 6) {
            std::cerr << path << ":" << lineno << ": expected 6 fields\n";
            return 1;
        }
        ++total;
        try {
            symcpp::ExprPtr e = symcpp::parsing::parse_expr(f[1]);
            std::pair<symcpp::ExprPtr, symcpp::ExprPtr> got;
            if (f[0] == "fraction") {
                got = symcpp::fraction(e);
            } else if (f[0] == "fraction_exact") {
                got = symcpp::fraction(e, true);
            } else {
                std::cerr << path << ":" << lineno << ": unknown op " << f[0]
                          << "\n";
                return 1;
            }
            std::string nstr = symcpp::printing::sstr(got.first);
            std::string nrepr = symcpp::printing::srepr(got.first);
            std::string dstr = symcpp::printing::sstr(got.second);
            std::string drepr = symcpp::printing::srepr(got.second);
            if (nstr != f[2] || nrepr != f[3] || dstr != f[4] ||
                drepr != f[5]) {
                ++failures;
                if (failures <= 60) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " op=" << f[0] << " input=" << f[1]
                              << "\n  num  got: [" << nstr
                              << "] want [" << f[2] << "]"
                              << "\n  numr got: [" << nrepr
                              << "] want [" << f[3] << "]"
                              << "\n  den  got: [" << dstr
                              << "] want [" << f[4] << "]"
                              << "\n  denr got: [" << drepr
                              << "] want [" << f[5] << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 60) {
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
        std::cerr << "usage: simplify_runner golden_simplify.tsv "
                     "golden_simplify_fraction.tsv\n";
        return 2;
    }
    int r1 = run_scalar_file(argv[1]);
    int r2 = run_fraction_file(argv[2]);
    return (r1 == 0 && r2 == 0) ? 0 : 1;
}
