// SymC++ assumptions runner: replays tests/golden/golden_assumptions.tsv, which
// pins every three-valued fact answer of the frozen SymPy for the same recipe.
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/assumptions.hpp"
#include "recipe.hpp"

#ifndef SYMCPP_ASSUMPTIONS_GOLDEN_FILE
#define SYMCPP_ASSUMPTIONS_GOLDEN_FILE "tests/golden/golden_assumptions.tsv"
#endif

int main(int argc, char** argv) {
    std::string path = SYMCPP_ASSUMPTIONS_GOLDEN_FILE;
    if (argc > 1) {
        path = argv[1];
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
        const std::string& fact = fields[1];
        const std::string& want = fields[2];
        try {
            golden::Parser parser(recipe);
            golden::Node root = parser.parse_all();
            symcpp::ExprPtr expr = golden::eval(root);
            const std::string got = symcpp::tri_str(symcpp::ask(expr, fact));
            if (got != want) {
                ++failures;
                if (failures <= 40) {
                    std::cerr << "MISMATCH " << recipe << " is_" << fact << "\n"
                              << "  want: " << want << "\n"
                              << "  got : " << got << "\n";
                }
            } else {
                ++passed;
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 40) {
                std::cerr << "ERROR " << recipe << " is_" << fact << ": " << ex.what()
                          << "\n";
            }
        }
    }

    std::cout << "assumptions: " << passed << "/" << total << " passed";
    if (failures != 0) {
        std::cout << ", " << failures << " failed";
    }
    std::cout << "\n";
    return failures == 0 ? 0 : 1;
}
