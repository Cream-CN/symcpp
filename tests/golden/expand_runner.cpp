// Golden test runner for core.expand: replays tests/golden/golden_expand.tsv
// generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/expand.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"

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

std::vector<std::string> split_char(const std::string& text, char sep) {
    std::vector<std::string> parts;
    if (text.empty()) return parts;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = text.find(sep, start);
        if (pos == std::string::npos) {
            parts.push_back(text.substr(start));
            break;
        }
        parts.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

bool parse_bool(const std::string& raw) {
    if (raw == "true") return true;
    if (raw == "false") return false;
    throw std::runtime_error("bad bool option: " + raw);
}

std::string eval_op(const std::string& spec, const std::string& input) {
    using namespace symcpp;
    std::string op = spec;
    std::vector<std::pair<std::string, std::string> > opts;
    std::size_t bar = spec.find('|');
    if (bar != std::string::npos) {
        op = spec.substr(0, bar);
        std::vector<std::string> items = split_char(spec.substr(bar + 1), ',');
        for (std::size_t i = 0; i < items.size(); ++i) {
            std::size_t eqpos = items[i].find('=');
            if (eqpos == std::string::npos) {
                throw std::runtime_error("bad option: " + items[i]);
            }
            opts.push_back(std::make_pair(items[i].substr(0, eqpos),
                                          items[i].substr(eqpos + 1)));
        }
    }
    ExprPtr expr = parse_expr(input);
    ExprPtr result;
    if (op == "expand") {
        ExpandOptions o;
        for (std::size_t i = 0; i < opts.size(); ++i) {
            const std::string& k = opts[i].first;
            const std::string& v = opts[i].second;
            if (k == "modulus") {
                o.has_modulus = true;
                o.modulus = std::stoll(v);
            } else {
                const bool b = parse_bool(v);
                if (k == "deep") o.deep = b;
                else if (k == "power_base") o.power_base = b;
                else if (k == "power_exp") o.power_exp = b;
                else if (k == "mul") o.mul = b;
                else if (k == "log") o.log = b;
                else if (k == "multinomial") o.multinomial = b;
                else if (k == "basic") o.basic = b;
                else if (k == "func") o.func = b;
                else if (k == "force") o.force = b;
                else if (k == "factor") o.factor = b;
                else if (k == "exact") o.exact = b;
                else if (k == "frac") o.frac = b;
                else if (k == "numer") o.numer = b;
                else if (k == "denom") o.denom = b;
                else throw std::runtime_error("unknown expand option: " + k);
            }
        }
        result = expand(expr, o);
    } else {
        bool deep = true;
        bool force = false;
        bool factor = false;
        for (std::size_t i = 0; i < opts.size(); ++i) {
            const std::string& k = opts[i].first;
            const bool b = parse_bool(opts[i].second);
            if (k == "deep") deep = b;
            else if (k == "force") force = b;
            else if (k == "factor") factor = b;
            else throw std::runtime_error("unknown option for " + op + ": " + k);
        }
        if (op == "expand_mul") result = expand_mul(expr, deep);
        else if (op == "expand_multinomial") result = expand_multinomial(expr, deep);
        else if (op == "expand_log") result = expand_log(expr, deep, force, factor);
        else if (op == "expand_power_base") result = expand_power_base(expr, deep, force);
        else if (op == "expand_power_exp") result = expand_power_exp(expr, deep);
        else if (op == "expand_func") result = expand_func(expr, deep);
        else throw std::runtime_error("unknown op: " + op);
    }
    return printing::sstr(result);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: expand_runner <golden_expand.tsv>\n";
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) {
        std::cerr << "cannot open golden file: " << argv[1] << "\n";
        return 2;
    }
    std::size_t total = 0;
    std::size_t passed = 0;
    std::size_t failures = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        ++total;
        std::vector<std::string> fields = split_tabs(line);
        if (fields.size() != 3) {
            std::cerr << "malformed golden line: " << line << "\n";
            ++failures;
            continue;
        }
        const std::string& op = fields[0];
        const std::string& input = fields[1];
        const std::string& want = fields[2];
        try {
            std::string got = eval_op(op, input);
            if (got == want) {
                ++passed;
            } else {
                ++failures;
                if (failures <= 40) {
                    std::cerr << "FAIL " << op << " [" << input << "]: want ["
                              << want << "] got [" << got << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 40) {
                std::cerr << "FAIL " << op << " [" << input
                          << "]: exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << "expand golden: " << passed << "/" << total << " passed\n";
    if (failures != 0) {
        std::cerr << "expand golden failures: " << failures << "\n";
        return 1;
    }
    return 0;
}