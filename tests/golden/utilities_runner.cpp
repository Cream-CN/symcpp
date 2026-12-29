// Replay tests/golden/golden_utilities.tsv against symcpp/utilities.
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/utilities/utilities.hpp"

using namespace symcpp::utilities;

namespace {

struct Val {
    enum Kind { INT, BOOL, LIST } kind;
    long long i;
    bool b;
    std::vector<Val> items;
    Val() : kind(INT), i(0), b(false) {}
};

class Parser {
public:
    explicit Parser(const std::string& text) : s_(text), p_(0) {}

    Val parse() {
        Val v = parse_value();
        skip();
        if (p_ != s_.size()) throw std::runtime_error("trailing input: " + s_);
        return v;
    }

private:
    void skip() {
        while (p_ < s_.size() &&
               std::isspace(static_cast<unsigned char>(s_[p_]))) {
            ++p_;
        }
    }

    Val parse_value() {
        skip();
        if (p_ >= s_.size()) throw std::runtime_error("unexpected end");
        if (s_[p_] == '[') {
            ++p_;
            Val v;
            v.kind = Val::LIST;
            skip();
            if (p_ < s_.size() && s_[p_] == ']') {
                ++p_;
                return v;
            }
            while (true) {
                v.items.push_back(parse_value());
                skip();
                if (p_ >= s_.size()) throw std::runtime_error("missing ]");
                if (s_[p_] == ',') {
                    ++p_;
                    continue;
                }
                if (s_[p_] == ']') {
                    ++p_;
                    break;
                }
                throw std::runtime_error("bad list separator");
            }
            return v;
        }
        if (s_.compare(p_, 4, "True") == 0) {
            p_ += 4;
            Val v;
            v.kind = Val::BOOL;
            v.b = true;
            return v;
        }
        if (s_.compare(p_, 5, "False") == 0) {
            p_ += 5;
            Val v;
            v.kind = Val::BOOL;
            v.b = false;
            return v;
        }
        std::size_t start = p_;
        if (s_[p_] == '-' || s_[p_] == '+') ++p_;
        std::size_t digits = p_;
        while (p_ < s_.size() &&
               std::isdigit(static_cast<unsigned char>(s_[p_]))) {
            ++p_;
        }
        if (digits == p_) throw std::runtime_error("bad value at " + s_);
        Val v;
        v.kind = Val::INT;
        v.i = std::strtoll(s_.substr(start, p_ - start).c_str(), NULL, 10);
        return v;
    }

    const std::string& s_;
    std::size_t p_;
};

long long as_int(const Val& v) {
    if (v.kind != Val::INT) throw std::runtime_error("expected int");
    return v.i;
}

std::vector<int> as_int_list(const Val& v) {
    if (v.kind != Val::LIST) throw std::runtime_error("expected list");
    std::vector<int> out;
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        out.push_back(static_cast<int>(as_int(v.items[i])));
    }
    return out;
}

std::vector<std::vector<int> > as_matrix(const Val& v) {
    if (v.kind != Val::LIST) throw std::runtime_error("expected matrix");
    std::vector<std::vector<int> > out;
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        out.push_back(as_int_list(v.items[i]));
    }
    return out;
}

std::vector<std::vector<std::vector<int> > > as_3d(const Val& v) {
    if (v.kind != Val::LIST) throw std::runtime_error("expected 3d list");
    std::vector<std::vector<std::vector<int> > > out;
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        out.push_back(as_matrix(v.items[i]));
    }
    return out;
}

std::vector<std::pair<int, int> > as_pairs(const Val& v) {
    if (v.kind != Val::LIST) throw std::runtime_error("expected pair list");
    std::vector<std::pair<int, int> > out;
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        const Val& pair = v.items[i];
        if (pair.kind != Val::LIST || pair.items.size() != 2) {
            throw std::runtime_error("expected 2-element pair");
        }
        out.push_back(std::make_pair(static_cast<int>(as_int(pair.items[0])),
                                     static_cast<int>(as_int(pair.items[1]))));
    }
    return out;
}

std::string fmt_bool(bool b) { return b ? "True" : "False"; }

template <typename T>
std::string fmt_vec_any(const std::vector<T>& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        if (std::is_same<T, bool>::value) {
            // not used for vector<bool>
        }
        s += std::to_string(v[i]);
    }
    s += "]";
    return s;
}

std::string fmt_vec(const std::vector<int>& v) { return fmt_vec_any(v); }

std::string fmt_vec2(const std::vector<std::vector<int> >& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += fmt_vec(v[i]);
    }
    s += "]";
    return s;
}

std::string fmt_vec2_ll(const std::vector<std::vector<long long> >& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += fmt_vec_any(v[i]);
    }
    s += "]";
    return s;
}

std::string fmt_counts(const std::vector<std::pair<int, std::size_t> >& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += "[" + std::to_string(v[i].first) + ", " +
             std::to_string(v[i].second) + "]";
    }
    s += "]";
    return s;
}

std::string fmt_sift(
    const std::vector<std::pair<int, std::vector<int> > >& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += "[" + std::to_string(v[i].first) + ", " +
             fmt_vec(v[i].second) + "]";
    }
    s += "]";
    return s;
}

std::string fmt_pair_vec(const std::vector<std::pair<int, int> >& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += "[" + std::to_string(v[i].first) + ", " +
             std::to_string(v[i].second) + "]";
    }
    s += "]";
    return s;
}

std::string fmt_binary_pair(const std::pair<std::vector<int>,
                                            std::vector<int> >& v) {
    return "[" + fmt_vec(v.first) + ", " + fmt_vec(v.second) + "]";
}

std::string fmt_g(double x) {
    std::ostringstream oss;
    oss << std::setprecision(6) << x;
    return oss.str();
}

std::map<std::string, std::string> parse_opts(const std::string& text) {
    std::map<std::string, std::string> opts;
    if (text.empty()) return opts;
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t comma = text.find(',', start);
        std::string item = text.substr(
            start, comma == std::string::npos ? std::string::npos
                                              : comma - start);
        std::size_t eq = item.find('=');
        if (eq != std::string::npos) {
            opts[item.substr(0, eq)] = item.substr(eq + 1);
        }
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return opts;
}

long long opt_int(const std::map<std::string, std::string>& opts,
                  const std::string& key, long long def) {
    std::map<std::string, std::string>::const_iterator it = opts.find(key);
    if (it == opts.end()) return def;
    return std::strtoll(it->second.c_str(), NULL, 10);
}

bool opt_bool(const std::map<std::string, std::string>& opts,
              const std::string& key, bool def) {
    std::map<std::string, std::string>::const_iterator it = opts.find(key);
    if (it == opts.end()) return def;
    return it->second == "true";
}

long long py_mod(long long a, long long m) {
    long long r = a % m;
    if (r != 0 && ((r < 0) != (m < 0))) r += m;
    return r;
}

std::string eval_op(const std::string& op_full, const std::string& input) {
    const std::size_t bar = op_full.find('|');
    const std::string op = op_full.substr(0, bar);
    const std::string opt_text =
        bar == std::string::npos ? std::string() : op_full.substr(bar + 1);
    const std::map<std::string, std::string> opts = parse_opts(opt_text);

    if (op == "time_scale") {
        const double t = std::strtod(input.c_str(), NULL);
        const TimeScaleInfo info = time_scale_for(t);
        return fmt_g(info.scale) + "|" + info.unit;
    }
    if (op == "recurrence_factorial") {
        const long long n = std::strtoll(input.c_str(), NULL, 10);
        RecurrenceMemo<long long, std::function<long long(
            std::size_t, const std::vector<long long>&)> > memo(
            std::vector<long long>(1, 1),
            std::function<long long(std::size_t,
                                    const std::vector<long long>&)>(
                [](std::size_t idx,
                   const std::vector<long long>& prev) -> long long {
                    return static_cast<long long>(idx) * prev.back();
                }));
        memo(static_cast<std::size_t>(n));
        std::vector<long long> values;
        for (std::size_t i = 0; i < memo.cache_length(); ++i) {
            values.push_back(memo.fetch_item(i));
        }
        return fmt_vec_any(values);
    }
    if (op == "recurrence_other") {
        const long long n = std::strtoll(input.c_str(), NULL, 10);
        RecurrenceMemo<long long, std::function<long long(
            std::size_t, const std::vector<long long>&)> > memo(
            std::vector<long long>{1, 2},
            std::function<long long(std::size_t,
                                    const std::vector<long long>&)>(
                [](std::size_t idx,
                   const std::vector<long long>& prev) -> long long {
                    return prev.back() + prev[prev.size() - 2] +
                           static_cast<long long>(idx);
                }));
        memo(static_cast<std::size_t>(n));
        std::vector<long long> values;
        for (std::size_t i = 0; i < memo.cache_length(); ++i) {
            values.push_back(memo.fetch_item(i));
        }
        return fmt_vec_any(values);
    }
    if (op == "assoc_binomial") {
        const long long n = std::strtoll(input.c_str(), NULL, 10);
        AssocRecurrenceMemo<
            long long, std::function<long long(std::size_t)>,
            std::function<long long(std::size_t, std::size_t,
                                    const std::vector<std::vector<long long> >&)> >
            memo(std::function<long long(std::size_t)>(
                     [](std::size_t) -> long long { return 1; }),
                 std::function<long long(
                     std::size_t, std::size_t,
                     const std::vector<std::vector<long long> >&)>(
                     [](std::size_t i, std::size_t j,
                        const std::vector<std::vector<long long> >& cache)
                         -> long long {
                         return cache[i][j - 1] *
                                    static_cast<long long>(i - j + 1) /
                                static_cast<long long>(j);
                     }));
        std::vector<std::vector<long long> > rows;
        for (long long i = 0; i <= n; ++i) {
            std::vector<long long> row;
            for (long long j = 0; j <= i; ++j) {
                row.push_back(
                    memo(static_cast<std::size_t>(i), static_cast<std::size_t>(j)));
            }
            rows.push_back(row);
        }
        return fmt_vec2_ll(rows);
    }

    Val root = Parser(input).parse();

    if (op == "flatten1") {
        return fmt_vec(flatten(as_int_list(root)));
    }
    if (op == "flatten2") {
        return fmt_vec(flatten(as_matrix(root)));
    }
    if (op == "flatten3") {
        return fmt_vec(flatten(as_3d(root)));
    }
    if (op == "group") {
        return fmt_vec2(group(as_int_list(root)));
    }
    if (op == "group_counts") {
        return fmt_counts(group_counts(as_int_list(root)));
    }
    if (op == "prefixes") {
        return fmt_vec2(prefixes(as_int_list(root)));
    }
    if (op == "postfixes") {
        return fmt_vec2(postfixes(as_int_list(root)));
    }
    if (op == "uniq") {
        return fmt_vec(uniq(as_int_list(root)));
    }
    if (op == "has_dups") {
        return fmt_bool(has_dups(as_int_list(root)));
    }
    if (op == "has_variety") {
        return fmt_bool(has_variety(as_int_list(root)));
    }
    if (op == "rotate_left") {
        return fmt_vec(rotate_left(as_int_list(root), opt_int(opts, "k", 0)));
    }
    if (op == "rotate_right") {
        return fmt_vec(rotate_right(as_int_list(root), opt_int(opts, "k", 0)));
    }
    if (op == "least_rotation") {
        return std::to_string(least_rotation(as_int_list(root)));
    }
    if (op == "minlex") {
        return fmt_vec(minlex(as_int_list(root),
                              opt_bool(opts, "directed", true)));
    }
    if (op == "rotations") {
        return fmt_vec2(rotations(as_int_list(root),
                                  static_cast<int>(opt_int(opts, "dir", 1))));
    }
    if (op == "runs") {
        std::vector<int> seq = as_int_list(root);
        if (opt_bool(opts, "ge", false)) {
            return fmt_vec2(runs(seq, std::greater_equal<int>()));
        }
        return fmt_vec2(runs(seq));
    }
    if (op == "is_palindromic") {
        const long long i = opt_int(opts, "i", 0);
        const bool has_j = opts.find("j") != opts.end();
        const long long j = has_j ? opt_int(opts, "j", 0) : LLONG_MAX;
        return fmt_bool(is_palindromic(as_int_list(root), i, j));
    }
    if (op == "take") {
        return fmt_vec(take(as_int_list(root), opt_int(opts, "n", 0)));
    }
    if (op == "unflatten") {
        return fmt_vec2(
            unflatten(as_int_list(root), static_cast<int>(opt_int(opts, "n", 2))));
    }
    if (op == "variations") {
        return fmt_vec2(variations(as_int_list(root),
                                   static_cast<int>(opt_int(opts, "n", 0)),
                                   opt_bool(opts, "rep", false)));
    }
    if (op == "subsets") {
        return fmt_vec2(subsets(as_int_list(root),
                                static_cast<int>(opt_int(opts, "k", 0)),
                                opt_bool(opts, "rep", false)));
    }
    if (op == "subsets_all") {
        std::vector<int> seq = as_int_list(root);
        if (opt_bool(opts, "rep", false)) {
            return fmt_vec2(subsets(seq, true));
        }
        return fmt_vec2(subsets(seq, false));
    }
    if (op == "cartes") {
        return fmt_vec2(cartes(as_matrix(root)));
    }
    if (op == "common_prefix") {
        return fmt_vec(common_prefix(as_matrix(root)));
    }
    if (op == "common_suffix") {
        return fmt_vec(common_suffix(as_matrix(root)));
    }
    if (op == "sift" || op == "sift_binary") {
        const long long mod = opt_int(opts, "mod", 2);
        std::vector<int> seq = as_int_list(root);
        if (op == "sift") {
            return fmt_sift(sift(seq, [mod](int v) -> int {
                return static_cast<int>(py_mod(v, mod));
            }));
        }
        return fmt_binary_pair(sift_binary(seq, [mod](int v) -> bool {
            return py_mod(v, mod) == 0;
        }));
    }
    if (op == "dict_merge") {
        if (root.kind != Val::LIST) throw std::runtime_error("expected dict list");
        std::vector<std::vector<std::pair<int, int> > > dicts;
        for (std::size_t i = 0; i < root.items.size(); ++i) {
            dicts.push_back(as_pairs(root.items[i]));
        }
        return fmt_pair_vec(dict_merge(dicts));
    }
    if (op == "topological_sort" || op == "topological_sort_neg") {
        if (root.kind != Val::LIST || root.items.size() != 2) {
            throw std::runtime_error("expected graph [V,E]");
        }
        std::vector<int> verts = as_int_list(root.items[0]);
        std::vector<std::pair<int, int> > edges = as_pairs(root.items[1]);
        if (op == "topological_sort_neg") {
            return fmt_vec(topological_sort(
                verts, edges, [](int v) -> int { return -v; }));
        }
        return fmt_vec(topological_sort(verts, edges));
    }
    throw std::runtime_error("unknown op: " + op);
}

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = line.find('\t', start);
        if (pos == std::string::npos) {
            out.push_back(line.substr(start));
            break;
        }
        out.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: utilities_runner golden_utilities.tsv\n";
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
        try {
            std::string got = eval_op(fields[0], fields[1]);
            if (got == fields[2]) {
                ++passed;
            } else {
                ++failures;
                if (failures <= 40) {
                    std::cerr << "FAIL " << fields[0] << " [" << fields[1]
                              << "]: want [" << fields[2] << "] got [" << got
                              << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 40) {
                std::cerr << "FAIL " << fields[0] << " [" << fields[1]
                          << "]: exception: " << ex.what() << "\n";
            }
        }
    }
    std::cout << "utilities golden: " << passed << "/" << total << " passed\n";
    if (failures != 0) {
        std::cerr << "utilities golden failures: " << failures << "\n";
        return 1;
    }
    return 0;
}
