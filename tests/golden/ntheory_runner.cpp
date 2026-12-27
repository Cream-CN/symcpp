// SymC++ ntheory golden runner: replays tests/golden/golden_ntheory.tsv
// generated from the frozen SymPy checkout.
#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/ntheory/ntheory.hpp"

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

std::vector<long long> parse_ints(const std::string& text) {
    std::vector<long long> values;
    std::istringstream in(text);
    long long value = 0;
    while (in >> value) values.push_back(value);
    return values;
}

std::vector<long long> parse_csv(const std::string& text) {
    std::vector<long long> values;
    if (text.empty()) return values;
    std::size_t start = 0;
    while (true) {
        std::size_t comma = text.find(',', start);
        std::string piece = comma == std::string::npos
                                ? text.substr(start)
                                : text.substr(start, comma - start);
        values.push_back(std::stoll(piece));
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return values;
}

std::vector<std::string> split_char(const std::string& text, char sep) {
    std::vector<std::string> parts;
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

std::string fmt_list(const std::vector<long long>& values) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) out += ",";
        out += std::to_string(values[i]);
    }
    return out;
}

std::string fmt_bool(bool value) { return value ? "true" : "false"; }

std::string eval_op(const std::string& op, const std::string& input) {
    using namespace symcpp;
    if (op == "mr") {
        std::istringstream in(input);
        long long n = 0;
        std::string bases_text;
        in >> n >> bases_text;
        return fmt_bool(mr(n, parse_csv(bases_text)));
    }
    if (op == "crt") {
        std::vector<std::string> parts = split_char(input, '|');
        std::vector<long long> moduli = parse_csv(parts[0]);
        std::vector<long long> residues = parse_csv(parts[1]);
        bool symmetric = std::stoi(parts[2]) != 0;
        bool check = std::stoi(parts[3]) != 0;
        Congruence result;
        if (!crt(moduli, residues, result, symmetric, check)) return "None";
        return std::to_string(result.first) + "," +
               std::to_string(result.second);
    }
    if (op == "solve_congruence") {
        std::vector<std::string> parts = split_char(input, '|');
        std::vector<std::string> items = split_char(parts[0], ';');
        std::vector<Congruence> congruences;
        for (std::size_t i = 0; i < items.size(); ++i) {
            std::vector<std::string> pair = split_char(items[i], ',');
            congruences.push_back(
                Congruence(std::stoll(pair[0]), std::stoll(pair[1])));
        }
        bool symmetric = std::stoi(parts[1]) != 0;
        Congruence result;
        if (!solve_congruence(congruences, result, symmetric)) return "None";
        return std::to_string(result.first) + "," +
               std::to_string(result.second);
    }
    std::vector<long long> toks =
        input.empty() ? std::vector<long long>() : parse_ints(input);
    if (op == "isprime") return fmt_bool(isprime(toks[0]));
    if (op == "is_square") return fmt_bool(is_square(toks[0]));
    if (op == "is_mersenne_prime") return fmt_bool(is_mersenne_prime(toks[0]));
    if (op == "prime") return std::to_string(prime(toks[0]));
    if (op == "primepi") return std::to_string(primepi(toks[0]));
    if (op == "nextprime") {
        return std::to_string(toks.size() > 1 ? nextprime(toks[0], toks[1])
                                              : nextprime(toks[0]));
    }
    if (op == "prevprime") return std::to_string(prevprime(toks[0]));
    if (op == "primerange") return fmt_list(primerange(toks[0], toks[1]));
    if (op == "primorial") {
        bool nth = toks.size() > 1 ? (toks[1] != 0) : true;
        return std::to_string(primorial(toks[0], nth));
    }
    if (op == "composite") return std::to_string(composite(toks[0]));
    if (op == "compositepi") return std::to_string(compositepi(toks[0]));
    if (op == "factorint") {
        Factorization f = factorint(toks[0]);
        std::string out;
        bool first = true;
        for (Factorization::const_iterator it = f.begin(); it != f.end(); ++it) {
            if (!first) out += ",";
            first = false;
            out += std::to_string(it->first) + ":" + std::to_string(it->second);
        }
        return out;
    }
    if (op == "primefactors") return fmt_list(primefactors(toks[0]));
    if (op == "divisors") return fmt_list(divisors(toks[0]));
    if (op == "proper_divisors") return fmt_list(proper_divisors(toks[0]));
    if (op == "divisor_count") {
        long long modulus = toks.size() > 1 ? toks[1] : 1;
        bool proper = toks.size() > 2 ? (toks[2] != 0) : false;
        return std::to_string(divisor_count(toks[0], modulus, proper));
    }
    if (op == "proper_divisor_count") {
        long long modulus = toks.size() > 1 ? toks[1] : 1;
        return std::to_string(proper_divisor_count(toks[0], modulus));
    }
    if (op == "divisor_sigma") {
        long long k = toks.size() > 1 ? toks[1] : 1;
        return std::to_string(divisor_sigma(toks[0], k));
    }
    if (op == "multiplicity") {
        return std::to_string(multiplicity(toks[0], toks[1]));
    }
    if (op == "multiplicity_in_factorial") {
        return std::to_string(multiplicity_in_factorial(toks[0], toks[1]));
    }
    if (op == "totient") return std::to_string(totient(toks[0]));
    if (op == "reduced_totient") {
        return std::to_string(reduced_totient(toks[0]));
    }
    if (op == "primenu") return std::to_string(primenu(toks[0]));
    if (op == "primeomega") return std::to_string(primeomega(toks[0]));
    if (op == "mobius") return std::to_string(mobius(toks[0]));
    if (op == "core") {
        long long t = toks.size() > 1 ? toks[1] : 2;
        return std::to_string(core(toks[0], t));
    }
    if (op == "is_perfect") return fmt_bool(is_perfect(toks[0]));
    if (op == "is_abundant") return fmt_bool(is_abundant(toks[0]));
    if (op == "is_deficient") return fmt_bool(is_deficient(toks[0]));
    if (op == "is_amicable") {
        return fmt_bool(is_amicable(toks[0], toks[1]));
    }
    if (op == "is_carmichael") return fmt_bool(is_carmichael(toks[0]));
    if (op == "abundance") return std::to_string(abundance(toks[0]));
    if (op == "dra") return std::to_string(dra(toks[0], toks[1]));
    if (op == "drm") return std::to_string(drm(toks[0], toks[1]));
    if (op == "symmetric_residue") {
        return std::to_string(symmetric_residue(toks[0], toks[1]));
    }
    if (op == "n_order") return std::to_string(n_order(toks[0], toks[1]));
    if (op == "primitive_root") {
        long long root = 0;
        if (!primitive_root(toks[0], root)) return "None";
        return std::to_string(root);
    }
    if (op == "is_primitive_root") {
        return fmt_bool(is_primitive_root(toks[0], toks[1]));
    }
    if (op == "legendre_symbol") {
        return std::to_string(legendre_symbol(toks[0], toks[1]));
    }
    if (op == "jacobi_symbol") {
        return std::to_string(jacobi_symbol(toks[0], toks[1]));
    }
    if (op == "quadratic_residues") {
        return fmt_list(quadratic_residues(toks[0]));
    }
    if (op == "is_quad_residue") {
        return fmt_bool(is_quad_residue(toks[0], toks[1]));
    }
    if (op == "sqrt_mod") {
        long long root = 0;
        if (!sqrt_mod(toks[0], toks[1], root)) return "None";
        return std::to_string(root);
    }
    if (op == "sqrt_mod_iter") {
        return fmt_list(sqrt_mod_iter(toks[0], toks[1]));
    }
    if (op == "digits") {
        if (toks.size() == 2) return fmt_list(digits(toks[0], toks[1]));
        return fmt_list(digits(toks[0], toks[1], toks[2]));
    }
    if (op == "count_digits") {
        DigitCounts counts = count_digits(toks[0], toks[1]);
        std::string out;
        for (std::size_t i = 0; i < counts.size(); ++i) {
            if (i != 0) out += ",";
            out += std::to_string(counts[i].first) + ":" +
                   std::to_string(counts[i].second);
        }
        return out;
    }
    if (op == "is_palindromic") {
        return fmt_bool(is_palindromic(toks[0], toks[1]));
    }
    throw std::runtime_error("unknown ntheory golden op: " + op);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: ntheory_runner <golden_ntheory.tsv>\n";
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
                if (failures <= 50) {
                    std::cerr << "FAIL " << op << " [" << input << "]: want ["
                              << want << "] got [" << got << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 50) {
                std::cerr << "FAIL " << op << " [" << input
                          << "]: exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << "ntheory golden: " << passed << "/" << total << " passed\n";
    if (failures != 0) {
        std::cerr << "ntheory golden failures: " << failures << "\n";
        return 1;
    }
    return 0;
}