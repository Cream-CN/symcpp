// SymC++ utilities/timeutils.cpp
// Follows sympy/utilities/timeutils.py::timed.
#include "symcpp/utilities/timeutils.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>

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

}  // namespace utilities
}  // namespace symcpp
