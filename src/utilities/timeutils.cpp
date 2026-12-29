// SymC++ utilities/timeutils.cpp
// Follows sympy/utilities/timeutils.py::timed and timethis.
#include "symcpp/utilities/timeutils.hpp"

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace symcpp {
namespace utilities {

namespace {

const double kScales[4] = {1e0, 1e3, 1e6, 1e9};
const char* const kUnits[4] = {"s", "ms", "\xce\xbcs", "ns"};

double default_clock() {
    return std::chrono::duration_cast<std::chrono::duration<double> >(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::size_t scale_index(double time) {
    int order = 3;
    if (time > 0.0) {
        const double l = std::floor(std::log10(time));
        const double q = std::floor(l / 3.0);
        order = -static_cast<int>(q);
        if (order > 3) order = 3;
    }
    // Python's negative list indexing is reproduced for very slow (>1000 s)
    // functions: order -1 selects the last element, -2 the one before, etc.
    int idx = order;
    if (idx < 0) idx += 4;
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    return static_cast<std::size_t>(idx);
}

}  // namespace

TimeScaleInfo time_scale_for(double time) {
    const std::size_t idx = scale_index(time);
    TimeScaleInfo info;
    info.scale = kScales[idx];
    info.unit = kUnits[idx];
    return info;
}

TimedResult timed_with_clock(const std::function<void()>& func,
                             const std::function<double()>& clock,
                             long long limit) {
    auto measure = [&](long long number) -> double {
        const double t0 = clock();
        for (long long i = 0; i < number; ++i) func();
        const double t1 = clock();
        return t1 - t0;
    };

    long long number = 1;
    for (int i = 1; i < 10; ++i) {
        const double elapsed = measure(number);
        if (elapsed >= 0.2) {
            break;
        } else if (limit >= 0 && number >= limit) {
            break;
        } else {
            number *= 10;
        }
    }

    double best = 0.0;
    for (int r = 0; r < 3; ++r) {
        const double elapsed = measure(number);
        if (r == 0 || elapsed < best) best = elapsed;
    }

    TimedResult out;
    out.number = number;
    out.time = best / static_cast<double>(number);
    const TimeScaleInfo info = time_scale_for(out.time);
    out.scaled_time = out.time * info.scale;
    out.unit = info.unit;
    return out;
}

TimedResult timed(const std::function<void()>& func, long long limit) {
    return timed_with_clock(func, default_clock, limit);
}

namespace detail {

namespace {

struct TimingNode {
    std::string name;
    double start;
    double elapsed;
    std::vector<std::size_t> children;
};

struct TimingArena {
    std::vector<TimingNode> nodes;
    std::vector<std::size_t> stack;
};

TimingArena& timing_arena() {
    static thread_local TimingArena arena;
    return arena;
}

std::string trim_timing_token(const std::string& token) {
    std::size_t first = 0;
    while (first < token.size() &&
           std::isspace(static_cast<unsigned char>(token[first]))) {
        ++first;
    }
    std::size_t last = token.size();
    while (last > first &&
           std::isspace(static_cast<unsigned char>(token[last - 1]))) {
        --last;
    }
    return token.substr(first, last - first);
}

void print_timing_tree(std::size_t root) {
    const TimingArena& arena = timing_arena();
    if (root >= arena.nodes.size()) return;
    const std::ios::fmtflags old_flags = std::cout.flags();
    const std::streamsize old_precision = std::cout.precision();
    std::cout << std::fixed << std::setprecision(2);
    std::vector<std::pair<std::size_t, int> > todo;
    todo.push_back(std::make_pair(root, 1));
    while (!todo.empty()) {
        const std::size_t idx = todo.back().first;
        const int level = todo.back().second;
        todo.pop_back();
        if (idx >= arena.nodes.size()) continue;
        const TimingNode& node = arena.nodes[idx];
        std::cout << std::string(static_cast<std::size_t>(level), '-')
                  << ' ' << node.elapsed << ' ' << node.name << '\n';
        for (std::size_t i = node.children.size(); i > 0; --i) {
            todo.push_back(std::make_pair(node.children[i - 1], level + 1));
        }
    }
    std::cout.flags(old_flags);
    std::cout.precision(old_precision);
}

}  // namespace

bool timing_enabled(const std::string& name) {
    const char* raw = std::getenv("SYMPY_TIMINGS");
    const std::string env = raw ? std::string(raw) : std::string();
    std::size_t begin = 0;
    while (true) {
        const std::size_t comma = env.find(',', begin);
        const std::size_t end =
            comma == std::string::npos ? env.size() : comma;
        const std::string token = trim_timing_token(
            env.substr(begin, end - begin));
        if (token == name) return true;
        if (comma == std::string::npos) break;
        begin = comma + 1;
    }
    return false;
}

TimingScope::TimingScope(const std::string& name)
    : node_index_(0), finished_(false) {
    TimingArena& arena = timing_arena();
    const std::size_t idx = arena.nodes.size();
    TimingNode node;
    node.name = name;
    node.start = default_clock();
    node.elapsed = 0.0;
    arena.nodes.push_back(node);
    if (!arena.stack.empty()) {
        arena.nodes[arena.stack.back()].children.push_back(idx);
    }
    arena.stack.push_back(idx);
    node_index_ = idx;
}

TimingScope::~TimingScope() {
    if (!finished_) finish();
}

void TimingScope::finish() {
    if (finished_) return;
    finished_ = true;
    TimingArena& arena = timing_arena();
    if (node_index_ >= arena.nodes.size()) return;
    TimingNode& node = arena.nodes[node_index_];
    const double elapsed = default_clock() - node.start;
    node.elapsed = elapsed > 0.0 ? elapsed : 0.0;
    if (!arena.stack.empty() && arena.stack.back() == node_index_) {
        arena.stack.pop_back();
    }
    if (arena.stack.empty()) {
        print_timing_tree(node_index_);
        arena.nodes.clear();
        arena.stack.clear();
    }
}

}  // namespace detail

}  // namespace utilities
}  // namespace symcpp
