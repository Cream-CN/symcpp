// SymC++ golden runner: replays tests/golden/golden.tsv generated from the
// frozen SymPy checkout and compares str()/srepr() byte for byte.
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"
#include "recipe.hpp"

#ifndef SYMCPP_GOLDEN_FILE
#define SYMCPP_GOLDEN_FILE "tests/golden/golden.tsv"
#endif

int main(int argc, char** argv) {
    std::string path = SYMCPP_GOLDEN_FILE;
    if (argc > 1) {
        path = argv[1];
    }
    // Optional second argument: a file that receives the recipes whose tree
    // matches, so the assumptions differential only compares facts for inputs
    // whose canonical form already agrees with upstream.
    std::ofstream ok_out;
    if (argc > 2) {
        ok_out.open(argv[2], std::ios::binary | std::ios::trunc);
    }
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
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }
        ++total;
        std::vector<std::string> fields = golden::split_tabs(line);
        if (fields.size() != 3) {
            std::cerr << "malformed golden line: " << line << "\n";
            ++failures;
            continue;
        }
        const std::string& recipe = fields[0];
        const std::string& want_str = fields[1];
        const std::string& want_repr = fields[2];
        try {
            golden::Parser parser(recipe);
            golden::Node root = parser.parse_all();
            symcpp::ExprPtr expr = golden::eval(root);
            std::string got_str = symcpp::printing::sstr(expr);
            std::string got_repr = symcpp::printing::srepr(expr);
            if (got_str != want_str || got_repr != want_repr) {
                ++failures;
                if (failures <= 25) {
                    std::cerr << "MISMATCH " << recipe << "\n"
                              << "  str   want: [" << want_str << "]\n"
                              << "  str   got : [" << got_str << "]\n"
                              << "  srepr want: [" << want_repr << "]\n"
                              << "  srepr got : [" << got_repr << "]\n";
                }
            } else {
                ++passed;
                if (ok_out.is_open()) {
                    ok_out << recipe << "\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 25) {
                std::cerr << "ERROR " << recipe << ": " << ex.what() << "\n";
            }
        }
    }

    std::cout << "golden: " << passed << "/" << total << " passed";
    if (failures != 0) {
        std::cout << ", " << failures << " failed";
    }
    std::cout << "\n";
    return failures == 0 ? 0 : 1;
}
