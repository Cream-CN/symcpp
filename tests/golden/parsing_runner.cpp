// SymC++ parsing golden runner: replays tests/golden/golden_parsing.tsv
// generated from the frozen SymPy checkout and compares str()/srepr().
#include <cstddef>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/repr.hpp"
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

std::map<std::string, symcpp::ExprPtr> make_locals() {
    std::map<std::string, symcpp::ExprPtr> locals;
    locals["x"] = symcpp::Integer::make(2);
    locals["y"] = symcpp::symbol("z");
    locals["pi"] = symcpp::symbol("pi");
    return locals;
}

symcpp::ExprPtr evaluate_case(const std::string& mode, const std::string& input) {
    using namespace symcpp::parsing;
    if (mode == "sympify") return sympify(input);
    if (mode == "sympify_rational") {
        SympifyOptions options;
        options.rational = true;
        return sympify(input, options);
    }
    if (mode == "sympify_noconvert") {
        SympifyOptions options;
        options.convert_xor = false;
        return sympify(input, options);
    }
    if (mode == "sympify_locals") {
        SympifyOptions options;
        options.local_dict = make_locals();
        return sympify(input, options);
    }
    if (mode == "parse") return parse_expr(input);

    ParseOptions options;
    if (mode == "parse_implicit") {
        options.transformations = implicit_transformations();
    } else if (mode == "parse_all") {
        options.transformations = all_transformations();
    } else if (mode == "parse_implicit_application") {
        options.transformations = standard_transformations();
        options.transformations.push_back(Transformation::ImplicitApplication);
    } else if (mode == "parse_implicit_multiplication") {
        options.transformations = standard_transformations();
        options.transformations.push_back(Transformation::ImplicitMultiplication);
    } else if (mode == "parse_function_exponentiation") {
        options.transformations = standard_transformations();
        options.transformations.push_back(Transformation::FunctionExponentiation);
    } else if (mode == "parse_implicit_application_function_exp") {
        options.transformations = standard_transformations();
        options.transformations.push_back(Transformation::ImplicitApplication);
        options.transformations.push_back(Transformation::FunctionExponentiation);
    } else if (mode == "parse_rationalize") {
        options.transformations = standard_transformations();
        options.transformations.push_back(Transformation::Rationalize);
    } else if (mode == "parse_convert_xor") {
        options.transformations = standard_transformations();
        options.transformations.push_back(Transformation::ConvertXor);
    } else {
        throw std::runtime_error("unknown parsing golden mode: " + mode);
    }
    return parse_expr(input, options);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: parsing_runner <golden_parsing.tsv>\n";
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
        if (fields.size() != 4) {
            std::cerr << "malformed golden line: " << line << "\n";
            ++failures;
            continue;
        }
        const std::string& mode = fields[0];
        const std::string& input = fields[1];
        const std::string& want_str = fields[2];
        const std::string& want_repr = fields[3];
        try {
            symcpp::ExprPtr expr = evaluate_case(mode, input);
            const std::string got_str = symcpp::printing::sstr(expr);
            const std::string got_repr = symcpp::printing::srepr(expr);
            if (got_str != want_str || got_repr != want_repr) {
                ++failures;
                if (failures <= 30) {
                    std::cerr << "MISMATCH [" << mode << "] " << input << "\n"
                              << "  str   want: [" << want_str << "]\n"
                              << "  str   got : [" << got_str << "]\n"
                              << "  srepr want: [" << want_repr << "]\n"
                              << "  srepr got : [" << got_repr << "]\n";
                }
            } else {
                ++passed;
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 30) {
                std::cerr << "ERROR [" << mode << "] " << input << ": " << ex.what() << "\n";
            }
        }
    }
    std::cout << "parsing golden: " << passed << "/" << total << " passed";
    if (failures != 0) std::cout << ", " << failures << " failed";
    std::cout << "\n";
    return failures == 0 ? 0 : 1;
}