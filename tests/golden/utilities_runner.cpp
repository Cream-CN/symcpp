// Replay tests/golden/golden_utilities.tsv against symcpp/utilities.
#include <algorithm>
#include <cctype>
#include <cstring>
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
    enum Kind { INT, FLOAT, STRING, NONE, BOOL, LIST, TUPLE, SET } kind;
    long long i;
    double d;
    std::string s;
    bool b;
    std::vector<Val> items;
    Val() : kind(INT), i(0), d(0.0), s(), b(false) {}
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

    Val parse_sequence(char open_ch, char close_ch, Val::Kind kind) {
        ++p_;  // consume opener
        Val v;
        v.kind = kind;
        skip();
        if (p_ < s_.size() && s_[p_] == close_ch) {
            ++p_;
            return v;
        }
        while (true) {
            v.items.push_back(parse_value());
            skip();
            if (p_ >= s_.size()) throw std::runtime_error("missing close");
            if (s_[p_] == ',') {
                ++p_;
                skip();
                if (p_ < s_.size() && s_[p_] == close_ch) {
                    ++p_;  // allow Python singleton tuple repr (x,)
                    break;
                }
                continue;
            }
            if (s_[p_] == close_ch) {
                ++p_;
                break;
            }
            throw std::runtime_error("bad separator");
        }
        (void)open_ch;
        return v;
    }

    Val parse_string() {
        const char quote = s_[p_++];
        std::string out;
        while (p_ < s_.size()) {
            const char c = s_[p_++];
            if (c == quote) {
                Val v;
                v.kind = Val::STRING;
                v.s = out;
                return v;
            }
            if (c == '\\') {
                if (p_ >= s_.size()) throw std::runtime_error("bad escape");
                const char e = s_[p_++];
                switch (e) {
                    case '\\': out.push_back('\\'); break;
                    case '\'': out.push_back('\''); break;
                    case '"': out.push_back('"'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: throw std::runtime_error("unsupported escape");
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("unterminated string");
    }

    Val parse_value() {
        skip();
        if (p_ >= s_.size()) throw std::runtime_error("unexpected end");
        if (s_[p_] == '[') return parse_sequence('[', ']', Val::LIST);
        if (s_[p_] == '(') return parse_sequence('(', ')', Val::TUPLE);
        if (s_[p_] == '{') return parse_sequence('{', '}', Val::SET);
        if (s_[p_] == '\'' || s_[p_] == '"') return parse_string();
        if (s_.compare(p_, 4, "None") == 0) {
            p_ += 4;
            Val v;
            v.kind = Val::NONE;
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
        if (s_.compare(p_, 5, "set()") == 0) {
            p_ += 5;
            Val v;
            v.kind = Val::SET;
            return v;
        }
        const std::size_t start = p_;
        if (s_[p_] == '-' || s_[p_] == '+') ++p_;
        bool any_digit = false;
        while (p_ < s_.size() &&
               std::isdigit(static_cast<unsigned char>(s_[p_]))) {
            any_digit = true;
            ++p_;
        }
        bool is_float = false;
        if (p_ < s_.size() && s_[p_] == '.') {
            is_float = true;
            ++p_;
            while (p_ < s_.size() &&
                   std::isdigit(static_cast<unsigned char>(s_[p_]))) {
                any_digit = true;
                ++p_;
            }
        }
        if (p_ < s_.size() && (s_[p_] == 'e' || s_[p_] == 'E')) {
            is_float = true;
            ++p_;
            if (p_ < s_.size() && (s_[p_] == '+' || s_[p_] == '-')) ++p_;
            bool exp_digit = false;
            while (p_ < s_.size() &&
                   std::isdigit(static_cast<unsigned char>(s_[p_]))) {
                exp_digit = true;
                ++p_;
            }
            if (!exp_digit) throw std::runtime_error("bad exponent");
        }
        if (!any_digit) throw std::runtime_error("bad value at " + s_);
        const std::string token = s_.substr(start, p_ - start);
        Val v;
        if (is_float) {
            v.kind = Val::FLOAT;
            v.d = std::strtod(token.c_str(), NULL);
        } else {
            v.kind = Val::INT;
            v.i = std::strtoll(token.c_str(), NULL, 10);
        }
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

PyValue to_py_value(const Val& v) {
    switch (v.kind) {
        case Val::NONE: return PyValue::none();
        case Val::BOOL: return PyValue::boolean(v.b);
        case Val::INT: return PyValue::integer(v.i);
        case Val::FLOAT: return PyValue::real(v.d);
        case Val::STRING: return PyValue::string(v.s);
        case Val::LIST:
        case Val::TUPLE:
        case Val::SET: {
            std::vector<PyValue> kids;
            for (std::size_t i = 0; i < v.items.size(); ++i) {
                kids.push_back(to_py_value(v.items[i]));
            }
            if (v.kind == Val::LIST) return PyValue::list(kids);
            if (v.kind == Val::TUPLE) return PyValue::tuple(kids);
            return PyValue::set(kids);
        }
    }
    throw std::runtime_error("bad Val kind");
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

std::string fmt_vec3(const std::vector<std::vector<std::vector<int> > >& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += fmt_vec2(v[i]);
    }
    s += "]";
    return s;
}

inline std::string fmt_nested_value(int v) { return std::to_string(v); }

template <typename T>
std::string fmt_nested_value(const std::vector<T>& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += fmt_nested_value(v[i]);
    }
    s += "]";
    return s;
}

std::string fmt_map_parts(const std::map<int, std::size_t>& mp) {
    std::string s = "[";
    bool first = true;
    for (std::map<int, std::size_t>::const_iterator it = mp.begin();
         it != mp.end(); ++it) {
        if (!first) s += ", ";
        first = false;
        s += "[" + std::to_string(it->first) + ", " +
             std::to_string(it->second) + "]";
    }
    s += "]";
    return s;
}

std::string fmt_partition_list(
    const std::vector<std::map<int, std::size_t> >& parts) {
    std::string s = "[";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) s += ", ";
        s += fmt_map_parts(parts[i]);
    }
    s += "]";
    return s;
}

std::string fmt_partition_info_list(
    const std::vector<PartitionInfo>& infos) {
    std::string s = "[";
    for (std::size_t i = 0; i < infos.size(); ++i) {
        if (i) s += ", ";
        s += "[" + std::to_string(infos[i].count) + ", " +
             fmt_map_parts(infos[i].parts) + "]";
    }
    s += "]";
    return s;
}

ReshapeTemplate to_reshape_template(const Val& v) {
    if (v.kind == Val::INT) {
        return ReshapeTemplate::count_of(static_cast<int>(v.i));
    }
    std::vector<ReshapeTemplate> kids;
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        kids.push_back(to_reshape_template(v.items[i]));
    }
    if (v.kind == Val::LIST) return ReshapeTemplate::list_of(kids);
    if (v.kind == Val::TUPLE) return ReshapeTemplate::tuple_of(kids);
    if (v.kind == Val::SET) return ReshapeTemplate::set_of(kids);
    throw std::runtime_error("bad reshape template node");
}

std::string fmt_reshape_node(const ReshapedValue<int>& node) {
    if (node.kind == ReshapedValue<int>::LEAF) {
        return std::to_string(node.value());
    }
    char open = '[';
    char close = ']';
    if (node.kind == ReshapedValue<int>::TUPLE) {
        open = '(';
        close = ')';
    } else if (node.kind == ReshapedValue<int>::SET) {
        open = '{';
        close = '}';
    }
    std::string s;
    s += open;
    for (std::size_t i = 0; i < node.children.size(); ++i) {
        if (i) s += ", ";
        s += fmt_reshape_node(node.children[i]);
    }
    if (node.kind == ReshapedValue<int>::TUPLE &&
        node.children.size() == 1) {
        s += ",";
    }
    s += close;
    return s;
}

std::string fmt_reshape_output(
    const std::vector<ReshapedValue<int> >& out) {
    std::string s = "[";
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i) s += ", ";
        s += fmt_reshape_node(out[i]);
    }
    s += "]";
    return s;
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

int val_nested_depth(const Val& v) {
    if (v.kind == Val::INT) return 0;
    if (v.kind != Val::LIST) throw std::runtime_error("expected list nesting");
    int mx = 0;
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        mx = std::max(mx, val_nested_depth(v.items[i]));
    }
    return mx + 1;
}

template <int Levels>
std::string eval_flatten_levels(const Val& root, int depth) {
    if (depth <= 1) {
        return fmt_nested_value(flatten_levels<Levels>(as_int_list(root)));
    }
    if (depth == 2) {
        return fmt_nested_value(flatten_levels<Levels>(as_matrix(root)));
    }
    if (depth == 3) {
        return fmt_nested_value(flatten_levels<Levels>(as_3d(root)));
    }
    throw std::runtime_error("unsupported flatten_levels depth");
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

    if (op == "numbered_symbols") {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (true) {
            std::size_t bar = input.find('|', start);
            if (bar == std::string::npos) {
                parts.push_back(input.substr(start));
                break;
            }
            parts.push_back(input.substr(start, bar - start));
            start = bar + 1;
        }
        if (parts.size() != 4) throw std::runtime_error("bad numbered_symbols input");
        const std::string prefix = parts[0];
        const long long start_idx = std::strtoll(parts[1].c_str(), NULL, 10);
        std::vector<symcpp::ExprPtr> exclude;
        if (!parts[2].empty()) {
            std::size_t st = 0;
            while (true) {
                std::size_t comma = parts[2].find(',', st);
                const std::string name = parts[2].substr(
                    st, comma == std::string::npos ? std::string::npos
                                                   : comma - st);
                exclude.push_back(symcpp::symbol(name));
                if (comma == std::string::npos) break;
                st = comma + 1;
            }
        }
        const long long count = std::strtoll(parts[3].c_str(), NULL, 10);
        NumberedSymbols gen(prefix, start_idx, exclude);
        std::string out;
        for (long long k = 0; k < count; ++k) {
            symcpp::ExprPtr sym = gen.next();
            const symcpp::Symbol* sp =
                dynamic_cast<const symcpp::Symbol*>(sym.get());
            if (!sp) throw std::runtime_error("non-symbol generated");
            if (k) out += ",";
            out += sp->name();
        }
        return out;
    }

    Val root = Parser(input).parse();

    if (op == "flatten_py") {
        const PyValue value = to_py_value(root);
        if (opts.find("levels") != opts.end()) {
            return flatten(value, opt_int(opts, "levels", 0)).repr();
        }
        return flatten(value).repr();
    }
    if (op == "reshape_py") {
        if (root.kind != Val::LIST || root.items.size() != 2) {
            throw std::runtime_error("reshape_py expects [how, seq]");
        }
        const PyValue how = to_py_value(root.items[0]);
        const PyValue seq = to_py_value(root.items[1]);
        return reshape(seq, how).repr();
    }
    if (op == "unflatten_py") {
        return unflatten(to_py_value(root),
                         static_cast<int>(opt_int(opts, "n", 2))).repr();
    }
    if (op == "is_palindromic_py") {
        const long long i = opt_int(opts, "i", 0);
        const bool has_j = opts.find("j") != opts.end();
        const long long j = has_j ? opt_int(opts, "j", 0) : LLONG_MAX;
        return fmt_bool(is_palindromic(to_py_value(root), i, j));
    }
    if (op == "flatten_levels") {
        const int levels = static_cast<int>(opt_int(opts, "levels", 0));
        const int depth = val_nested_depth(root);
        switch (levels) {
            case 0: return eval_flatten_levels<0>(root, depth);
            case 1: return eval_flatten_levels<1>(root, depth);
            case 2: return eval_flatten_levels<2>(root, depth);
            case 3: return eval_flatten_levels<3>(root, depth);
            default: throw std::runtime_error("unsupported levels");
        }
    }
    if (op == "reshape") {
        if (root.kind != Val::LIST || root.items.size() != 2) {
            throw std::runtime_error("reshape expects [how, seq]");
        }
        ReshapeTemplate how = to_reshape_template(root.items[0]);
        std::vector<int> seq = as_int_list(root.items[1]);
        return fmt_reshape_output(reshape(seq, how));
    }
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
    if (op == "strongly_connected_components" ||
        op == "connected_components") {
        if (root.kind != Val::LIST || root.items.size() != 2) {
            throw std::runtime_error("expected graph [V,E]");
        }
        std::vector<int> verts = as_int_list(root.items[0]);
        std::vector<std::pair<int, int> > edges = as_pairs(root.items[1]);
        if (op == "strongly_connected_components") {
            return fmt_vec2(strongly_connected_components(verts, edges));
        }
        return fmt_vec2(connected_components(verts, edges));
    }
    if (op == "multiset") {
        return fmt_counts(multiset(as_int_list(root)));
    }
    if (op == "roundrobin") {
        return fmt_vec(roundrobin(as_matrix(root)));
    }
    if (op == "sequence_partitions" ||
        op == "sequence_partitions_empty") {
        const int n = static_cast<int>(opt_int(opts, "n", 0));
        if (op == "sequence_partitions") {
            return fmt_vec3(sequence_partitions(as_int_list(root), n));
        }
        return fmt_vec3(sequence_partitions_empty(as_int_list(root), n));
    }
    if (op == "partitions" || op == "partitions_with_size") {
        const int n = static_cast<int>(as_int(root));
        const bool has_m = opts.find("m") != opts.end();
        const bool has_k = opts.find("k") != opts.end();
        const int m = static_cast<int>(opt_int(opts, "m", 0));
        const int k = static_cast<int>(opt_int(opts, "k", 0));
        if (op == "partitions") {
            if (has_m && has_k) return fmt_partition_list(partitions(n, m, k));
            if (has_m) return fmt_partition_list(partitions(n, m));
            return fmt_partition_list(partitions(n));
        }
        if (has_m && has_k) return fmt_partition_info_list(
            partitions_with_size(n, m, k));
        if (has_m) return fmt_partition_info_list(partitions_with_size(n, m));
        return fmt_partition_info_list(partitions_with_size(n));
    }
    if (op == "ordered_partitions") {
        const int n = static_cast<int>(as_int(root));
        const bool has_m = opts.find("m") != opts.end();
        const int m = static_cast<int>(opt_int(opts, "m", -1));
        const bool sort_flag = opt_bool(opts, "sort", true);
        if (has_m) {
            return fmt_vec2(ordered_partitions(n, m, sort_flag));
        }
        return fmt_vec2(ordered_partitions(n, -1, sort_flag));
    }
    if (op == "binary_partitions") {
        return fmt_vec2(binary_partitions(static_cast<int>(as_int(root))));
    }
    if (op == "multiset_combinations") {
        return fmt_vec2(multiset_combinations(
            as_int_list(root), static_cast<int>(opt_int(opts, "n", 0))));
    }
    if (op == "multiset_permutations") {
        std::vector<int> seq = as_int_list(root);
        if (opts.find("size") != opts.end()) {
            return fmt_vec2(multiset_permutations(
                seq, static_cast<int>(opt_int(opts, "size", 0))));
        }
        return fmt_vec2(multiset_permutations(seq));
    }
    if (op == "permute_signs") {
        return fmt_vec2(permute_signs(as_int_list(root)));
    }
    if (op == "signed_permutations") {
        return fmt_vec2(signed_permutations(as_int_list(root)));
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
