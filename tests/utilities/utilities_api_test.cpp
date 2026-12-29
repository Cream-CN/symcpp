// SymC++ tests/utilities/utilities_api_test.cpp
// Direct API checks for the sympy.utilities first slice.
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/utilities/utilities.hpp"

using namespace symcpp::utilities;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool cond, const std::string& what) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

template <typename Exception, typename Fn>
void check_throws(Fn fn, const std::string& label) {
    ++g_checks;
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (const std::exception& e) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw wrong exception: "
                  << e.what() << "\n";
        return;
    } catch (...) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

void test_iterables_edges() {
    check(flatten(std::vector<int>{1, 2}).size() == 2, "flatten flat");
    check(flatten(std::vector<std::vector<int> >()).empty(), "flatten empty");
    check(is_palindromic(std::vector<int>{1, 2, 1}), "palindrome default");
    check(is_palindromic(std::vector<int>{1, 2, 1}, 0, 3), "palindrome slice");
    check(is_palindromic(std::vector<int>{1, 2, 3}, 1, -2),
          "palindrome empty slice");
    check(is_palindromic(std::vector<int>{1, 2, 3}, -2, 0),
          "palindrome empty negative slice");

    check(unflatten(std::vector<int>{1, 2}, 2).size() == 1, "unflatten basic");
    check_throws<UtilitiesError>([]() {
        std::vector<int> v{1, 2, 3};
        unflatten(v, 2);
    }, "unflatten length mismatch");
    check_throws<UtilitiesError>([]() {
        std::vector<int> v{1, 2};
        unflatten(v, 0);
    }, "unflatten zero width");

    check(group(std::vector<int>()).empty(), "group empty");
    check(group_counts(std::vector<int>()).empty(), "group_counts empty");
    check(subsets(std::vector<int>{1, 2}, 3).empty(), "subsets too large");
    check(variations(std::vector<int>{1, 2}, 3).empty(), "variations too large");
    check(variations(std::vector<int>{1, 2}, 0).size() == 1,
          "variations empty permutation");
    check_throws<UtilitiesError>([]() {
        variations(std::vector<int>{1, 2}, -1);
    }, "variations negative");
    check(cartes(std::vector<std::vector<int> >()).size() == 1,
          "cartes empty input has one empty tuple");

    check(common_prefix(std::vector<std::vector<int> >()).empty(),
          "common_prefix no seqs");
    check(common_suffix(std::vector<std::vector<int> >()).empty(),
          "common_suffix no seqs");
    check(common_prefix(std::vector<std::vector<int> >{
              std::vector<int>{1, 2, 3}}).size() == 3,
          "common_prefix single seq");
    check(common_suffix(std::vector<std::vector<int> >{
              std::vector<int>{1, 2, 3}}).size() == 3,
          "common_suffix single seq");
    check(common_suffix(std::vector<std::vector<int> >{
              std::vector<int>{1, 2, 3}, std::vector<int>{9, 2, 3}}).size() == 2,
          "common_suffix shared");

    std::vector<int> empty;
    check(least_rotation(empty) == 0, "least_rotation empty");
    check(rotate_left(empty, 3).empty(), "rotate_left empty");
    check(rotate_right(empty, 3).empty(), "rotate_right empty");
    check(minlex(empty).empty(), "minlex empty");
    check(runs(empty).empty(), "runs empty");
    check(rotations(empty, 1).empty(), "rotations empty");
    check(take(std::vector<int>{1, 2}, 5).size() == 2, "take short");
    check(take(std::vector<int>{1, 2}, -3).empty(), "take negative");

    check(uniq(std::vector<int>{3, 1, 3, 2, 1}).size() == 3, "uniq");
    check(!has_dups(std::vector<int>{1, 2}), "has_dups false");
    check(!has_variety(std::vector<int>{}), "has_variety empty");
    check(has_variety(std::vector<int>{1, 1, 2}), "has_variety true");

    std::vector<std::vector<std::string> > words{
        std::vector<std::string>{"a", "b"}, std::vector<std::string>{"c"}};
    std::vector<std::string> flat_words = flatten(words);
    check(flat_words.size() == 3, "flatten strings");
    std::vector<std::string> seq{"b", "a", "b"};
    check(least_rotation(seq) == 1, "least_rotation strings");
    check(rotations(seq, 1).size() == 3, "rotations strings");
    check(group(seq).size() == 3, "group strings");
    check(runs(seq, std::less<std::string>()).size() == 2,
          "runs custom comparator");
}

void test_sift_dict_graph() {
    const std::vector<int> seq{1, 2, 3, 4, 5};
    auto groups = sift(seq, [](int v) { return v % 2; });
    check(groups.size() == 2, "sift group count");
    check(groups[0].first == 1 && groups[0].second.size() == 3,
          "sift insertion order first key");
    check(groups[1].first == 0 && groups[1].second.size() == 2,
          "sift second key");
    auto binary = sift_binary(seq, [](int v) { return v % 2 == 0; });
    check(binary.first.size() == 2 && binary.second.size() == 3,
          "sift_binary counts");

    std::vector<std::vector<std::pair<std::string, int> > > dicts;
    dicts.push_back({{"a", 1}, {"b", 2}});
    dicts.push_back({{"b", 3}, {"c", 4}});
    auto merged = dict_merge(dicts);
    check(merged.size() == 3, "dict_merge size");
    check(merged[0].first == "a" && merged[0].second == 1,
          "dict_merge order first");
    check(merged[1].first == "b" && merged[1].second == 3,
          "dict_merge overwrite in place");
    check(merged[2].first == "c" && merged[2].second == 4,
          "dict_merge append new");

    const std::vector<int> verts{1, 2, 3, 4};
    const std::vector<std::pair<int, int> > edges{
        {1, 2}, {1, 3}, {2, 4}, {3, 4}};
    auto order = topological_sort(verts, edges);
    check(order.size() == 4 && order.front() == 1 && order.back() == 4,
          "topological_sort endpoints");
    check_throws<UtilitiesError>([&]() {
        std::vector<std::pair<int, int> > cyclic{{1, 2}, {2, 1}};
        topological_sort(std::vector<int>{1, 2}, cyclic);
    }, "topological_sort cycle");
    check_throws<UtilitiesError>([&]() {
        std::vector<std::pair<int, int> > self_loop{{1, 1}};
        topological_sort(std::vector<int>{1}, self_loop);
    }, "topological_sort self loop");
    check(topological_sort(std::vector<int>(), std::vector<std::pair<int, int> >())
              .empty(),
          "topological_sort empty");
}

void test_memoization() {
    auto memo = recurrence_memo<long long>(
        std::vector<long long>{1},
        [](std::size_t n, const std::vector<long long>& prev) -> long long {
            return static_cast<long long>(n) * prev.back();
        });
    check(memo.cache_length() == 1, "recurrence initial cache length");
    check(memo(6) == 720, "recurrence factorial 6");
    check(memo.cache_length() == 7, "recurrence cache grows");
    check(memo.fetch_item(3) == 6, "recurrence fetch item");
    check(memo.fetch_range(2, 5).size() == 3, "recurrence fetch range");
    check(memo.fetch_range(5, 2).empty(), "recurrence reversed range");
    check_throws<std::out_of_range>([&memo]() {
        memo.fetch_item(99);
    }, "recurrence out of range");

    auto assoc = assoc_recurrence_memo<long long>(
        [](std::size_t) -> long long { return 1; },
        [](std::size_t i, std::size_t j,
           const std::vector<std::vector<long long> >& cache) -> long long {
            return cache[i][j - 1] * static_cast<long long>(i - j + 1) /
                   static_cast<long long>(j);
        });
    check(assoc(4, 4) == 1, "assoc binomial edge");
    check(assoc(4, 2) == 6, "assoc binomial center");
    check(assoc.cache_length() == 5, "assoc cache length");
    check(assoc.fetch_row(3).size() == 4, "assoc fetch row");
    check_throws<std::out_of_range>([&assoc]() {
        assoc(2, 5);
    }, "assoc column out of range");
    check_throws<std::out_of_range>([&assoc]() {
        assoc.fetch_row(99);
    }, "assoc row out of range");
}

void test_timing() {
    TimeScaleInfo s0 = time_scale_for(0.0);
    check(s0.unit == "ns" && s0.scale == 1e9, "time scale zero");
    TimeScaleInfo sms = time_scale_for(0.01);
    check(sms.unit == "ms" && sms.scale == 1e3, "time scale ms");
    TimeScaleInfo sus = time_scale_for(1e-5);
    check(sus.unit == "\xce\xbcs" && sus.scale == 1e6, "time scale us");
    TimeScaleInfo ssec = time_scale_for(2.5);
    check(ssec.unit == "s" && ssec.scale == 1.0, "time scale s");

    double now = 0.0;
    auto clock = [&now]() { return now; };
    auto work = [&now]() { now += 0.01; };
    TimedResult tr = timed_with_clock(work, clock);
    check(tr.number == 100, "timed adaptive number");
    check(std::fabs(tr.time - 0.01) < 1e-12, "timed per-call time");
    check(tr.unit == "ms", "timed unit");
    check(std::fabs(tr.scaled_time - 10.0) < 1e-9, "timed scaled time");

    double now2 = 0.0;
    auto clock2 = [&now2]() { return now2; };
    auto work2 = [&now2]() { now2 += 0.001; };
    TimedResult limited = timed_with_clock(work2, clock2, 10);
    check(limited.number == 10, "timed limit stops growth");
    check(std::fabs(limited.time - 0.001) < 1e-12, "timed limit per-call");
    check(limited.unit == "ms", "timed limit unit");

    TimedResult live = timed([]() {}, 10);
    check(live.number == 10, "timed live limit number");
    check(live.time >= 0.0 && live.scaled_time >= 0.0, "timed live nonnegative");
    check(!live.unit.empty(), "timed live unit set");
}

}  // namespace

int main() {
    test_iterables_edges();
    test_sift_dict_graph();
    test_memoization();
    test_timing();
    std::cout << "utilities_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    if (g_failures != 0) {
        std::cerr << "utilities_api failures: " << g_failures << "\n";
        return 1;
    }
    return 0;
}
