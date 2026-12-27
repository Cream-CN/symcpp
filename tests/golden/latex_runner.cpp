// SymC++ LaTeX golden runner: replays tests/golden/golden_latex*.tsv
// against upstream SymPy's latex() output byte for byte.
//
// TSV formats:
//   recipe<TAB>expected
//   recipe<TAB>settings<TAB>expected
// where settings is a semicolon separated list of key=value items matching
// LatexSettings fields (booleans use 1/0).
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/printing/latex.hpp"
#include "recipe.hpp"

namespace {

bool parse_bool(const std::string& v) {
    if (v == "1" || v == "true" || v == "True") return true;
    if (v == "0" || v == "false" || v == "False") return false;
    throw std::runtime_error("invalid bool setting value '" + v + "'");
}

symcpp::printing::LatexSettings parse_settings(const std::string& text) {
    symcpp::printing::LatexSettings s;
    if (text.empty()) return s;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t sep = text.find(';', start);
        const std::string part = text.substr(
            start, sep == std::string::npos ? std::string::npos : sep - start);
        if (!part.empty()) {
            const std::size_t eq = part.find('=');
            if (eq == std::string::npos) {
                throw std::runtime_error("malformed setting '" + part + "'");
            }
            const std::string key = part.substr(0, eq);
            const std::string val = part.substr(eq + 1);
            if (key == "full_prec") {
                s.full_prec = parse_bool(val);
            } else if (key == "fold_frac_powers") {
                s.fold_frac_powers = parse_bool(val);
            } else if (key == "fold_func_brackets") {
                s.fold_func_brackets = parse_bool(val);
            } else if (key == "fold_short_frac") {
                s.fold_short_frac = parse_bool(val) ? 1 : 0;
            } else if (key == "inv_trig_style") {
                s.inv_trig_style = val;
            } else if (key == "itex") {
                s.itex = parse_bool(val);
            } else if (key == "ln_notation") {
                s.ln_notation = parse_bool(val);
            } else if (key == "long_frac_ratio") {
                s.has_long_frac_ratio = true;
                s.long_frac_ratio = std::stod(val);
            } else if (key == "mode") {
                s.mode = val;
            } else if (key == "mul_symbol") {
                s.has_mul_symbol = true;
                s.mul_symbol = val;
            } else if (key == "order") {
                s.order = val;
            } else if (key == "root_notation") {
                s.root_notation = parse_bool(val);
            } else if (key == "imaginary_unit") {
                s.imaginary_unit = val;
            } else if (key == "decimal_separator") {
                s.decimal_separator = val;
            } else if (key == "parenthesize_super") {
                s.parenthesize_super = parse_bool(val);
            } else if (key == "min") {
                s.has_min = true;
                s.min_fixed = std::stod(val);
            } else if (key == "max") {
                s.has_max = true;
                s.max_fixed = std::stod(val);
            } else if (key == "diff_operator") {
                s.diff_operator = val;
            } else if (key == "disable_split_super_sub") {
                s.disable_split_super_sub = parse_bool(val);
            } else {
                throw std::runtime_error("unknown setting key '" + key + "'");
            }
        }
        if (sep == std::string::npos) break;
        start = sep + 1;
    }
    return s;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: latex_runner GOLDEN_TSV\n";
        return 2;
    }
    const std::string path = argv[1];
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) {
        std::cerr << "cannot open golden file: " << path << "\n";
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
        std::vector<std::string> fields = golden::split_tabs(line);
        if (fields.size() != 2 && fields.size() != 3) {
            std::cerr << "malformed golden line: " << line << "\n";
            ++failures;
            continue;
        }
        const std::string& recipe = fields[0];
        const std::string settings_text = fields.size() == 3 ? fields[1] : "";
        const std::string& want = fields.size() == 3 ? fields[2] : fields[1];
        try {
            golden::Parser parser(recipe);
            golden::Node root = parser.parse_all();
            symcpp::ExprPtr expr = golden::eval(root);
            const symcpp::printing::LatexSettings settings =
                parse_settings(settings_text);
            const std::string got = symcpp::printing::latex(expr, settings);
            if (got != want) {
                ++failures;
                if (failures <= 40) {
                    std::cerr << "MISMATCH " << recipe;
                    if (!settings_text.empty()) {
                        std::cerr << "  settings=[" << settings_text << "]";
                    }
                    std::cerr << "\n  want: [" << want << "]\n"
                              << "  got : [" << got << "]\n";
                }
            } else {
                ++passed;
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 40) {
                std::cerr << "ERROR " << recipe << ": " << ex.what() << "\n";
            }
        }
    }

    std::cout << "latex golden (" << path << "): " << passed << "/" << total
              << " passed";
    if (failures != 0) std::cout << ", " << failures << " failed";
    std::cout << "\n";
    return failures == 0 ? 0 : 1;
}