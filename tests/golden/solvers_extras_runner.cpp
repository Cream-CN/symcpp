// SymC++ solvers extras golden runner: replays golden_solvers_systems.tsv,
// golden_solvers_inequalities.tsv and golden_solvers_ode.tsv.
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

std::vector<std::string> split(const std::string& text, char delim) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = text.find(delim, start);
        if (pos == std::string::npos) {
            out.push_back(text.substr(start));
            break;
        }
        out.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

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
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n') {
            out.push_back('\n');
            i += 2;
        } else {
            out.push_back(text[i]);
            ++i;
        }
    }
    return out;
}

std::string join_exprs(const std::vector<ExprPtr>& values,
                       std::string (*renderer)(const ExprPtr&)) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) out += " @@ ";
        out += renderer(values[i]);
    }
    return out;
}

symcpp::RelationalOp parse_op(const std::string& s) {
    if (s == "<") return symcpp::RelationalOp::Less;
    if (s == "<=") return symcpp::RelationalOp::LessEqual;
    if (s == ">") return symcpp::RelationalOp::Greater;
    if (s == ">=") return symcpp::RelationalOp::GreaterEqual;
    if (s == "==") return symcpp::RelationalOp::Equal;
    if (s == "!=") return symcpp::RelationalOp::NotEqual;
    throw std::runtime_error("bad relational op");
}

std::string render_system(const std::vector<symcpp::SolutionMap>& solutions,
                          const std::vector<ExprPtr>& syms,
                          std::string (*renderer)(const ExprPtr&)) {
    if (solutions.empty()) return "";
    std::string outer;
    for (std::size_t si = 0; si < solutions.size(); ++si) {
        if (si != 0) outer += " @@ ";
        const symcpp::SolutionMap& sol = solutions[si];
        for (std::size_t i = 0; i < syms.size(); ++i) {
            if (i != 0) outer += "##";
            std::string name =
                static_cast<const symcpp::Symbol*>(syms[i].get())->name();
            outer += name + "=";
            symcpp::SolutionMap::const_iterator it = sol.find(name);
            if (it != sol.end()) outer += renderer(it->second);
        }
    }
    return outer;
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
            std::string got_str, got_repr, got_latex;
            if (f[0] == "solve_system") {
                std::vector<ExprPtr> eqs;
                std::vector<ExprPtr> syms;
                std::vector<std::string> eq_parts = split(f[1], '|');
                for (std::size_t i = 0; i < eq_parts.size(); ++i)
                    eqs.push_back(symcpp::parsing::parse_expr(eq_parts[i]));
                std::vector<std::string> sym_parts = split(f[2], '|');
                for (std::size_t i = 0; i < sym_parts.size(); ++i)
                    syms.push_back(symcpp::parsing::parse_expr(sym_parts[i]));
                std::vector<symcpp::SolutionMap> sols = symcpp::solve(eqs, syms);
                got_str = render_system(sols, syms, &symcpp::printing::sstr);
                got_repr = render_system(sols, syms, &symcpp::printing::srepr);
                got_latex = render_system(sols, syms, &symcpp::printing::latex);
            } else if (f[0] == "solve_inequality") {
                ExprPtr expr = symcpp::parsing::parse_expr(f[1]);
                ExprPtr sym = symcpp::Symbol::make("x");
                ExprPtr set = symcpp::solve_univariate_inequality(
                    expr, sym, parse_op(f[3]));
                got_str = symcpp::printing::sstr(set);
                got_repr = symcpp::printing::srepr(set);
                got_latex = symcpp::printing::latex(set);
            } else if (f[0] == "dsolve") {
                ExprPtr rhs = symcpp::parsing::parse_expr(f[1]);
                ExprPtr x = symcpp::Symbol::make("x");
                ExprPtr y = symcpp::Symbol::make("y");
                std::vector<ExprPtr> sols = symcpp::dsolve(rhs, x, y);
                got_str = join_exprs(sols, &symcpp::printing::sstr);
                got_repr = join_exprs(sols, &symcpp::printing::srepr);
                got_latex = join_exprs(sols, &symcpp::printing::latex);
            } else {
                std::cerr << path << ":" << lineno << ": unknown op " << f[0]
                          << "\n";
                return 1;
            }
            std::string want_str = unescape(f[4]);
            std::string want_repr = unescape(f[5]);
            std::string want_latex = unescape(f[6]);
            if (got_str != want_str || got_repr != want_repr ||
                got_latex != want_latex) {
                ++failures;
                if (failures <= 30) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " op=" << f[0] << " a=" << f[1]
                              << " param=" << f[3] << "\n";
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
                          << " op=" << f[0] << " a=" << f[1]
                          << " exception: " << ex.what() << "\n";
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
