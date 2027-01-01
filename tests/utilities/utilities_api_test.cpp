// SymC++ tests/utilities/utilities_api_test.cpp
// Direct API checks for the sympy.utilities first slice.
#include <climits>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/utilities/utilities.hpp"

using namespace symcpp;
using namespace symcpp::utilities;

namespace {

int g_checks = 0;
int g_failures = 0;

// setenv/unsetenv are POSIX-only; MinGW/UCRT spells them _putenv_s.
void set_env_var(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

void unset_env_var(const char* name) {
#ifdef _WIN32
    _putenv_s(name, "");
#else
    unsetenv(name);
#endif
}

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


std::string symbol_name(const ExprPtr& e) {
    const Symbol* s = dynamic_cast<const Symbol*>(e.get());
    if (!s) throw std::runtime_error("expected Symbol");
    return s->name();
}

void test_timethis() {
    const char* old_env = std::getenv("SYMPY_TIMINGS");
    const bool had_env = old_env != nullptr;
    const std::string saved_env = had_env ? std::string(old_env) : "";
    unset_env_var("SYMPY_TIMINGS");
    int calls = 0;
    int value = timethis("demo", [&calls]() {
        ++calls;
        return 7;
    });
    check(value == 7 && calls == 1, "timethis disabled returns result");
    std::string silent = capture([&calls]() {
        timethis("void_demo", [&calls]() { ++calls; });
    });
    check(silent.empty() && calls == 2, "timethis disabled void silent");

    set_env_var("SYMPY_TIMINGS", " alpha , beta ");
    int alpha_value = 0;
    std::string out = capture([&alpha_value]() {
        alpha_value = timethis("alpha", []() { return 5; });
    });
    check(alpha_value == 5, "timethis enabled returns result");
    check(out.compare(0, 2, "- ") == 0 && out.find("alpha") != std::string::npos,
          "timethis enabled prints dash and name");
    std::string void_out = capture([&calls]() {
        timethis("alpha", [&calls]() { ++calls; });
    });
    check(calls == 3 && void_out.find("alpha") != std::string::npos,
          "timethis enabled void overload");
    std::string beta_only = capture([]() {
        timethis("beta", []() { return 1; });
    });
    check(beta_only.find("beta") != std::string::npos &&
              beta_only.compare(0, 1, "-") == 0,
          "timethis trimmed env matches beta");
    std::string disabled = capture([]() {
        timethis("gamma", []() { return 1; });
    });
    check(disabled.empty(), "timethis unlisted name silent");

    int nested_value = 0;
    std::string nested = capture([&nested_value]() {
        nested_value = timethis("alpha", []() {
            return timethis("beta", []() { return 2; }) + 1;
        });
    });
    const std::size_t pos_alpha = nested.find("alpha");
    const std::size_t pos_beta = nested.find("\n-- ");
    check(nested_value == 3 && pos_alpha != std::string::npos &&
              pos_beta != std::string::npos && pos_alpha < pos_beta &&
              nested.find("beta", pos_beta) != std::string::npos,
          "timethis nested indent and order");

    bool threw = false;
    try {
        capture([]() {
            timethis("alpha", []() -> int {
                throw std::runtime_error("boom");
            });
        });
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw, "timethis propagates exception");
    std::string after_throw = capture([]() {
        timethis("alpha", []() { return 4; });
    });
    check(after_throw.find("alpha") != std::string::npos &&
              after_throw.find("--") == std::string::npos,
          "timethis restores stack after exception");

    if (had_env) {
        set_env_var("SYMPY_TIMINGS", saved_env.c_str());
    } else {
        unset_env_var("SYMPY_TIMINGS");
    }
}

void test_boundary_flatten_reshape_capture() {
    typedef std::vector<std::vector<std::vector<int> > > V3;
    V3 v3{{{1, 2}, {3}}, {{4}}};
    auto l0 = flatten_levels<0>(v3);
    auto l1 = flatten_levels<1>(v3);
    auto l2 = flatten_levels<2>(v3);
    auto l3 = flatten_levels<3>(v3);
    check(l0.size() == 2 && l0[0].size() == 2, "flatten_levels<0> shape");
    check(l1.size() == 3 && l1[0] == std::vector<int>({1, 2}),
          "flatten_levels<1> shape");
    check(l2 == std::vector<int>({1, 2, 3, 4}), "flatten_levels<2> flat");
    check(l3 == std::vector<int>({1, 2, 3, 4}),
          "flatten_levels<3> stays flat");
    std::vector<std::vector<int> > m{{1, 2}, {3}};
    check(flatten_levels<1>(m) == std::vector<int>({1, 2, 3}),
          "flatten_levels matrix one level");
    check(flatten_levels<0>(std::vector<int>({5, 6})) ==
              std::vector<int>({5, 6}),
          "flatten_levels<0> flat copy");

    ReshapeTemplate how = ReshapeTemplate::tuple_of(
        {ReshapeTemplate::count_of(1),
         ReshapeTemplate::list_of({2}),
         ReshapeTemplate::count_of(1)});
    auto reshaped = reshape(std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8}, how);
    check(reshaped.size() == 2, "reshape group count");
    check(reshaped[0].kind == ReshapedValue<int>::TUPLE,
          "reshape root kind tuple");
    check(reshaped[0].children.size() == 3, "reshape tuple children");
    check(reshaped[0].children[0].is_leaf() &&
              reshaped[0].children[0].value() == 1,
          "reshape leaf value first");
    check(reshaped[0].children[1].kind == ReshapedValue<int>::LIST &&
              reshaped[0].children[1].children.size() == 2 &&
              reshaped[0].children[1].children[0].value() == 2 &&
              reshaped[0].children[1].children[1].value() == 3,
          "reshape nested list");
    check(reshaped[0].children[2].value() == 4, "reshape leaf value last");
    check(reshaped[1].children[0].value() == 5, "reshape second group");

    ReshapeTemplate zero_template = ReshapeTemplate::tuple_of(
        {ReshapeTemplate::list_of({0}), 4});
    auto zero_out = reshape(std::vector<int>{1, 2, 3, 4}, zero_template);
    check(zero_out.size() == 1 && zero_out[0].children.size() == 5 &&
              zero_out[0].children[0].kind == ReshapedValue<int>::LIST &&
              zero_out[0].children[0].children.empty(),
          "reshape nested zero counts");
    ReshapeTemplate set_template = ReshapeTemplate::set_of(
        {2, ReshapeTemplate::list_of({1})});
    auto set_out = reshape(std::vector<int>{7, 8, 9}, set_template);
    check(set_out.size() == 1 &&
              set_out[0].kind == ReshapedValue<int>::SET &&
              set_out[0].children.size() == 3 &&
              set_out[0].children[2].kind == ReshapedValue<int>::LIST,
          "reshape set template kind");
    check(reshape(std::vector<int>(), ReshapeTemplate::list_of({4})).empty(),
          "reshape empty seq with positive template");
    check_throws<UtilitiesError>([]() {
        reshape(std::vector<int>{1, 2}, ReshapeTemplate::list_of({-1}));
    }, "reshape negative count");
    check_throws<UtilitiesError>([]() {
        reshape(std::vector<int>{1, 2}, ReshapeTemplate::list_of({0}));
    }, "reshape zero total");
    check_throws<UtilitiesError>([]() {
        reshape(std::vector<int>{1, 2}, ReshapeTemplate::list_of({3}));
    }, "reshape non-divisible");
    check_throws<UtilitiesError>([]() {
        reshape(std::vector<int>{1, 2}, ReshapeTemplate(2));
    }, "reshape root count template");
    ReshapeTemplate deep = ReshapeTemplate::list_of({1});
    for (int i = 0; i < 520; ++i) {
        deep = ReshapeTemplate::list_of(
            std::vector<ReshapeTemplate>{deep});
    }
    check_throws<UtilitiesError>([&deep]() {
        reshape(std::vector<int>{1}, deep);
    }, "reshape recursion depth bound");
    check_throws<UtilitiesError>([]() {
        ReshapedValue<int> leaf = ReshapedValue<int>::leaf(3);
        ReshapedValue<int> node = ReshapedValue<int>::container(
            ReshapedValue<int>::LIST, std::vector<ReshapedValue<int> >());
        (void)leaf;
        node.value();
    }, "reshape non-leaf value access");

    std::string out = capture([]() {
        std::cout << "hello";
        std::cout << 42;
    });
    check(out == "hello42", "capture basic");
    std::streambuf* original = std::cout.rdbuf();
    bool threw = false;
    try {
        capture([]() {
            std::cout << "partial";
            throw std::runtime_error("boom");
        });
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw, "capture propagates exception");
    check(std::cout.rdbuf() == original, "capture restores cout buffer");
    check(capture([]() { std::cout << "after"; }) == "after",
          "capture works after exception");
}

void test_boundary_numbered_symbols() {
    std::vector<ExprPtr> exclude;
    exclude.push_back(symbol("x1"));
    exclude.push_back(symbol("x3"));
    NumberedSymbols gen("x", 1, exclude);
    std::vector<ExprPtr> syms = gen.take(4);
    check(syms.size() == 4, "numbered_symbols take size");
    check(symbol_name(syms[0]) == "x2" && symbol_name(syms[1]) == "x4" &&
              symbol_name(syms[2]) == "x5" && symbol_name(syms[3]) == "x6",
          "numbered_symbols exclude order");
    check(gen.prefix() == "x" && gen.next_index() == 7,
          "numbered_symbols state");
    check(symbol_name(numbered_symbols("y", -1).next()) == "y-1",
          "numbered_symbols negative start");
    check(symbol_name(numbered_symbols("").next()) == "0",
          "numbered_symbols empty prefix");

    NumberedSymbols max_gen("q", LLONG_MAX);
    check(symbol_name(max_gen.next()) == "q9223372036854775807",
          "numbered_symbols max index");
    check_throws<UtilitiesError>([&max_gen]() {
        max_gen.next();
    }, "numbered_symbols overflow after max");

    std::vector<ExprPtr> max_exclude;
    max_exclude.push_back(symbol("q9223372036854775807"));
    NumberedSymbols excluded_max("q", LLONG_MAX, max_exclude);
    check_throws<UtilitiesError>([&excluded_max]() {
        excluded_max.next();
    }, "numbered_symbols excluded max overflows");
}

void test_boundary_graphs_partitions() {
    const std::vector<int> verts{1, 2, 3, 4};
    const std::vector<std::pair<int, int> > edges{
        {1, 2}, {2, 1}, {2, 3}, {3, 4}};
    auto scc = strongly_connected_components(verts, edges);
    check(scc.size() == 3 && scc[0] == std::vector<int>({4}) &&
              scc[1] == std::vector<int>({3}) &&
              scc[2] == std::vector<int>({1, 2}),
          "strongly_connected_components order");
    const std::vector<std::pair<int, int> > chain{{1, 2}, {2, 3}};
    auto cc = connected_components(verts, chain);
    check(cc.size() == 2 && cc[0] == std::vector<int>({1, 2, 3}) &&
              cc[1] == std::vector<int>({4}),
          "connected_components undirected");
    check(strongly_connected_components(std::vector<int>(),
                                        std::vector<std::pair<int, int> >())
              .empty(),
          "scc empty graph");
    check_throws<UtilitiesError>([]() {
        strongly_connected_components(
            std::vector<int>{1}, std::vector<std::pair<int, int> >{{1, 2}});
    }, "scc unknown edge endpoint");
    check_throws<UtilitiesError>([]() {
        connected_components(
            std::vector<int>{1}, std::vector<std::pair<int, int> >{{2, 2}});
    }, "cc unknown edge endpoint");

    // Iterative Tarjan must handle a long chain without recursive overflow.
    std::vector<int> chain_verts;
    std::vector<std::pair<int, int> > chain_edges;
    for (int i = 1; i <= 600; ++i) {
        chain_verts.push_back(i);
        if (i > 1) chain_edges.push_back(std::make_pair(i - 1, i));
    }
    auto chain_scc =
        strongly_connected_components(chain_verts, chain_edges);
    check(chain_scc.size() == 600 && chain_scc.front() ==
                                          std::vector<int>({600}) &&
              chain_scc.back() == std::vector<int>({1}),
          "scc long chain iterative");

    auto ms = multiset(std::vector<int>{2, 1, 2, 3, 1});
    check(ms.size() == 3 && ms[0].first == 2 && ms[0].second == 2 &&
              ms[1].first == 1 && ms[1].second == 2 &&
              ms[2].first == 3 && ms[2].second == 1,
          "multiset first occurrence order");
    check(roundrobin(std::vector<std::vector<int> >{
              {1, 2}, {3}, {4, 5, 6}}) ==
              std::vector<int>({1, 3, 4, 2, 5, 6}),
          "roundrobin order");
    check(roundrobin(std::vector<std::vector<int> >()).empty(),
          "roundrobin empty input");

    auto seqp = sequence_partitions(std::vector<int>{1, 2, 3}, 2);
    check(seqp.size() == 2 && seqp[0][0] == std::vector<int>({1}) &&
              seqp[0][1] == std::vector<int>({2, 3}) &&
              seqp[1][0] == std::vector<int>({1, 2}) &&
              seqp[1][1] == std::vector<int>({3}),
          "sequence_partitions order");
    check(sequence_partitions(std::vector<int>{1, 2, 3}, 1).size() == 1,
          "sequence_partitions n=1");
    check(sequence_partitions(std::vector<int>(), 1).empty(),
          "sequence_partitions empty seq n=1");
    auto seqpe = sequence_partitions_empty(std::vector<int>{1, 2}, 2);
    check(seqpe.size() == 3 && seqpe[0][0].empty() &&
              seqpe[2][1].empty(),
          "sequence_partitions_empty edges");
    auto seqpe_empty = sequence_partitions_empty(std::vector<int>(), 2);
    check(seqpe_empty.size() == 1 && seqpe_empty[0].size() == 2 &&
              seqpe_empty[0][0].empty() && seqpe_empty[0][1].empty(),
          "sequence_partitions_empty empty seq");

    check(partitions(0).size() == 1 && partitions(0)[0].empty(),
          "partitions invalid n");
    check(partitions(4).size() == 5, "partitions 4 count");
    check(partitions(4)[0].size() == 1 && partitions(4)[0].at(4) == 1,
          "partitions 4 first");
    check(partitions(4, 0).size() == 1 && partitions(4, 0)[0].empty(),
          "partitions invalid m");
    check(partitions(5, 2, 2).size() == 1 &&
              partitions(5, 2, 2)[0].empty(),
          "partitions m*k<n invalid");
    check(partitions(6, 3, 2).size() == 1 &&
              partitions(6, 3, 2)[0].at(2) == 3,
          "partitions constraints");
    auto pinfo = partitions_with_size(4);
    check(pinfo.size() == 5, "partitions_with_size count");
    check(pinfo[0].count == 1 && pinfo[0].parts.at(4) == 1,
          "partitions_with_size field");
    check(ordered_partitions(0).size() == 1 &&
              ordered_partitions(0)[0].empty(),
          "ordered_partitions n=0");
    auto op42 = ordered_partitions(4, 2);
    check(op42.size() == 2 && op42[0] == std::vector<int>({1, 3}) &&
              op42[1] == std::vector<int>({2, 2}),
          "ordered_partitions m=2");
    auto op42u = ordered_partitions(4, 2, false);
    check(op42u.size() == 2 && op42u[0] == std::vector<int>({2, 2}) &&
              op42u[1] == std::vector<int>({1, 3}),
          "ordered_partitions sort=false");
    auto bp5 = binary_partitions(5);
    check(bp5.size() == 4 && bp5[0] == std::vector<int>({4, 1}) &&
              bp5[3] == std::vector<int>({1, 1, 1, 1, 1}),
          "binary_partitions snapshots");
    check(binary_partitions(0).empty(), "binary_partitions n=0");
    check_throws<UtilitiesError>([]() {
        multiset_combinations(std::vector<int>{1, 2}, -1);
    }, "multiset_combinations negative n");
    auto mc = multiset_combinations(std::vector<int>{1, 1, 2, 2, 3}, 2);
    check(mc.size() == 5, "multiset_combinations count");
    check(mc.front() == std::vector<int>({1, 1}) &&
              mc.back() == std::vector<int>({2, 3}),
          "multiset_combinations endpoints");
    check(multiset_combinations(std::vector<int>{1, 2}, 0).size() == 1 &&
              multiset_combinations(std::vector<int>{1, 2}, 0)[0].empty(),
          "multiset_combinations n=0");
    auto mp = multiset_permutations(std::vector<int>{1, 1, 2});
    check(mp.size() == 3 && mp[0] == std::vector<int>({1, 1, 2}) &&
              mp[2] == std::vector<int>({2, 1, 1}),
          "multiset_permutations full");
    check(multiset_permutations(std::vector<int>{1, 1, 2}, 2).size() == 3,
          "multiset_permutations size=2");
    check(multiset_permutations(std::vector<int>{1, 1, 2}, 0).size() == 1 &&
              multiset_permutations(std::vector<int>{1, 1, 2}, 0)[0].empty(),
          "multiset_permutations size=0");
    check(multiset_permutations(std::vector<int>{1, 1, 2}, 4).empty(),
          "multiset_permutations size>sum");
    check(multiset_permutations(std::vector<int>()).size() == 1 &&
              multiset_permutations(std::vector<int>())[0].empty(),
          "multiset_permutations empty");
    auto signs = permute_signs(std::vector<int>{0, 1, 2});
    check(signs.size() == 4 &&
              signs[0] == std::vector<int>({0, 1, 2}) &&
              signs[1] == std::vector<int>({0, -1, 2}) &&
              signs[2] == std::vector<int>({0, 1, -2}) &&
              signs[3] == std::vector<int>({0, -1, -2}),
          "permute_signs pop order");
    auto sp = signed_permutations(std::vector<int>{0, 1});
    check(sp.size() == 4 && sp[0] == std::vector<int>({0, 1}) &&
              sp[3] == std::vector<int>({-1, 0}),
          "signed_permutations");

    // Recursion guard prevents stack overflow on adversarial deep requests.
    std::vector<int> big(513);
    for (std::size_t i = 0; i < big.size(); ++i) big[i] = static_cast<int>(i);
    check_throws<UtilitiesError>([&big]() {
        subsets(big, 513);
    }, "subsets recursion depth bound");
    auto one_partition = sequence_partitions(big, 513);
    check(one_partition.size() == 1 && one_partition[0].size() == 513,
          "sequence_partitions infeasible branches pruned");
    std::vector<int> bigger(600);
    for (std::size_t i = 0; i < bigger.size(); ++i) {
        bigger[i] = static_cast<int>(i);
    }
    check_throws<UtilitiesError>([&bigger]() {
        sequence_partitions(bigger, 600);
    }, "sequence_partitions recursion depth bound");
    check_throws<UtilitiesError>([&big]() {
        sequence_partitions_empty(big, 514);
    }, "sequence_partitions_empty recursion depth bound");
    check_throws<UtilitiesError>([&big]() {
        variations(big, 513);
    }, "variations recursion depth bound");
    std::vector<std::vector<int> > many(513, std::vector<int>(1, 1));
    check_throws<UtilitiesError>([&many]() {
        cartes(many);
    }, "cartes recursion depth bound");
}

void test_py_container_basics() {
    PyValue none;
    check(none.is_none() && none.repr() == "None" && none.str() == "None",
          "pyvalue default none");
    PyValue from_null(nullptr);
    check(from_null == none, "pyvalue nullptr is none");
    PyValue bool_true(true);
    check(bool_true.is_bool() && bool_true.as_bool() && bool_true.repr() == "True",
          "pyvalue bool true");
    PyValue bool_false = PyValue::boolean(false);
    check(bool_false.is_bool() && !bool_false.as_bool() &&
              bool_false.repr() == "False",
          "pyvalue bool false");
    PyValue integer(42);
    check(integer.is_int() && integer.as_int() == 42 && integer.repr() == "42",
          "pyvalue int");
    check(PyValue::integer(LLONG_MAX).as_int() == LLONG_MAX,
          "pyvalue int64 max");
    PyValue real(1.5);
    check(real.is_float() && real.as_float() == 1.5 && real.repr() == "1.5",
          "pyvalue float");
    PyValue whole(2.0);
    check(whole.repr() == "2.0", "pyvalue float integral repr");
    PyValue text("hello");
    check(text.is_string() && text.as_string() == "hello" &&
              text.str() == "hello" && text.repr() == "'hello'",
          "pyvalue string");
    PyValue quoted = PyValue::string("a'b\\c\n\t");
    check(quoted.repr() == "\"a'b\\\\c\\n\\t\"",
          "pyvalue string escape repr chooses double quote");
    PyValue double_quote = PyValue::string("a\"b");
    check(double_quote.repr() == "'a\"b'",
          "pyvalue string repr prefers single quote");
    PyValue both_quotes = PyValue::string("a'\"b");
    check(both_quotes.repr() == "'a\\'\"b'",
          "pyvalue string repr escapes single quote when both present");
    PyValue from_std = std::string("std");
    check(from_std.is_string() && from_std.as_string() == "std",
          "pyvalue std::string ctor");
    check(PyValue::none() == none, "pyvalue none factory");

    check_throws<UtilitiesError>([]() { PyValue(1).as_bool(); },
                                 "pyvalue as_bool wrong kind");
    check_throws<UtilitiesError>([]() { PyValue(1).as_float(); },
                                 "pyvalue as_float wrong kind");
    check_throws<UtilitiesError>([]() { PyValue(1).as_string(); },
                                 "pyvalue as_string wrong kind");
    check_throws<UtilitiesError>([]() { PyValue(true).as_int(); },
                                 "pyvalue as_int wrong kind");
    check_throws<UtilitiesError>([]() { PyValue(1).size(); },
                                 "pyvalue size scalar");
    check_throws<UtilitiesError>([]() { PyValue(1).items(); },
                                 "pyvalue items scalar");

    std::vector<PyValue> nested_items;
    nested_items.push_back(PyValue(1));
    nested_items.push_back(PyValue("x"));
    nested_items.push_back(PyValue(true));
    nested_items.push_back(
        PyValue::tuple(std::vector<PyValue>{PyValue(2),
                                            PyValue::list() }));
    PyValue nested = PyValue::list(nested_items);
    check(nested.is_list() && nested.is_container() && nested.is_sequence() &&
              nested.size() == 4 && nested.at(0).as_int() == 1 &&
              nested[1].as_string() == "x" && nested[2].as_bool() &&
              nested[3].is_tuple() && nested[3].at(0).as_int() == 2,
          "pyvalue nested list/tuple access");
    check(nested.repr() == "[1, 'x', True, (2, [])]",
          "pyvalue nested repr");
    check(nested.front().as_int() == 1 && nested.back().is_tuple(),
          "pyvalue front/back");
    check_throws<UtilitiesError>([&nested]() { nested.at(4); },
                                 "pyvalue at out of range");
    check_throws<UtilitiesError>([]() { PyValue(1).front(); },
                                 "pyvalue front scalar rejected");
    PyValue empty_tuple = PyValue::tuple();
    PyValue one_tuple = PyValue::tuple(std::vector<PyValue>{PyValue(1)});
    check(empty_tuple.repr() == "()" && one_tuple.repr() == "(1,)",
          "pyvalue tuple repr");
    check(PyValue().repr() == "None", "pyvalue default repr none");

    std::vector<PyValue> set_items;
    set_items.push_back(PyValue(1));
    set_items.push_back(PyValue(2));
    set_items.push_back(PyValue(1));
    set_items.push_back(PyValue("a"));
    set_items.push_back(PyValue::tuple(std::vector<PyValue>{PyValue(1)}));
    set_items.push_back(PyValue(true));
    PyValue my_set = PyValue::set(set_items);
    check(my_set.is_set() && my_set.size() == 5,
          "pyvalue set structural dedup order");
    check(my_set.repr() == "{1, 2, 'a', (1,), True}", "pyvalue set repr");
    check(PyValue::set().repr() == "set()", "pyvalue empty set repr");

    check(PyValue(1) == PyValue(1) && PyValue(1) != PyValue(true),
          "pyvalue kind-sensitive equality");
    check(PyValue::list() == PyValue::list(),
          "pyvalue empty list equality");
    check(PyValue::list(std::vector<PyValue>{PyValue(1)}) !=
              PyValue::tuple(std::vector<PyValue>{PyValue(1)}),
          "pyvalue list tuple inequality");
    check(PyValue::list(std::vector<PyValue>{PyValue(1), PyValue(2)}) <
              PyValue::list(std::vector<PyValue>{PyValue(1), PyValue(3)}),
          "pyvalue list ordering");
    check(PyValue(1) < PyValue("a"), "pyvalue kind ordering");
    check(PyValue::real(std::numeric_limits<double>::quiet_NaN()) ==
              PyValue::real(std::numeric_limits<double>::quiet_NaN()),
          "pyvalue nan structural equality");

    PyValue list_a = PyValue::list();
    PyValue list_b = list_a;
    list_a.append(PyValue(1));
    check(list_a.size() == 1 && list_b.empty() && list_a[0].as_int() == 1,
          "pyvalue append copy-on-write");
    list_a.extend(PyValue::tuple(
        std::vector<PyValue>{PyValue(2), PyValue(3)}));
    check(list_a.repr() == "[1, 2, 3]", "pyvalue extend container");
    PyValue set_a = PyValue::set();
    set_a.add(PyValue(1));
    set_a.add(PyValue(1));
    set_a.add(PyValue("x"));
    check(set_a.size() == 2 && set_a.repr() == "{1, 'x'}",
          "pyvalue add dedup");
    list_a.clear();
    set_a.clear();
    check(list_a.empty() && set_a.empty(), "pyvalue clear");
    check_throws<UtilitiesError>([&empty_tuple]() {
        empty_tuple.append(PyValue(1));
    }, "pyvalue append tuple rejected");
    check_throws<UtilitiesError>([&list_a]() {
        list_a.extend(PyValue(1));
    }, "pyvalue extend scalar rejected");
    check_throws<UtilitiesError>([&list_a]() {
        list_a.add(PyValue(1));
    }, "pyvalue add list rejected");
    check_throws<UtilitiesError>([&empty_tuple]() { empty_tuple.clear(); },
                                 "pyvalue clear tuple rejected");

    PyValue deep = PyValue::list();
    for (int i = 0; i < 520; ++i) {
        deep = PyValue::list(std::vector<PyValue>{deep});
    }
    check_throws<UtilitiesError>([&deep]() { deep.repr(); },
                                 "pyvalue repr recursion depth bound");
    check_throws<UtilitiesError>([&deep]() { (void)(deep == deep); },
                                 "pyvalue comparison recursion depth bound");
}

void test_py_container_iterables() {
    PyValue tree = PyValue::list(std::vector<PyValue>{
        PyValue(1),
        PyValue::list(std::vector<PyValue>{
            PyValue(2),
            PyValue::tuple(std::vector<PyValue>{
                PyValue(3), PyValue::set(std::vector<PyValue>{PyValue(4)})})})});
    check(flatten(tree).repr() == "[1, 2, 3, 4]",
          "py flatten heterogeneous unlimited");
    check(flatten(tree, 0) == tree && flatten(tree, 0).is_list(),
          "py flatten levels zero returns input");
    check(flatten(tree, 1).repr() == "[1, 2, (3, {4})]",
          "py flatten levels one");
    check(flatten(tree, 2).repr() == "[1, 2, 3, {4}]",
          "py flatten levels two");
    check(flatten(tree, 3).repr() == "[1, 2, 3, 4]",
          "py flatten levels three");
    PyValue tuple_outer = PyValue::tuple(std::vector<PyValue>{
        PyValue(1), PyValue::list(std::vector<PyValue>{PyValue(2)})});
    check(flatten(tuple_outer).is_list() &&
              flatten(tuple_outer).repr() == "[1, 2]",
          "py flatten outer tuple returns list");
    PyValue set_outer = PyValue::set(std::vector<PyValue>{
        PyValue::tuple(std::vector<PyValue>{PyValue(1), PyValue(2)}),
        PyValue("a")});
    check(flatten(set_outer).repr() == "[1, 2, 'a']",
          "py flatten outer set element order");
    PyValue strings = PyValue::list(std::vector<PyValue>{
        PyValue("ab"), PyValue::list(std::vector<PyValue>{PyValue("cd")})});
    check(flatten(strings).repr() == "['ab', 'cd']",
          "py flatten leaves strings scalar");
    check(flatten(PyValue("ab")).repr() == "['a', 'b']",
          "py flatten top-level string iterates chars");
    check(flatten(PyValue("ab"), 0).repr() == "'ab'",
          "py flatten top-level string levels zero");
    check(flatten(PyValue("ab"), 1).repr() == "['a', 'b']",
          "py flatten top-level string levels one");
    check(flatten(PyValue("")).repr() == "[]",
          "py flatten empty string");
    check(flatten(PyValue(5), 0).as_int() == 5,
          "py flatten levels zero scalar passthrough");
    check_throws<UtilitiesError>([]() { flatten(PyValue(5)); },
                                 "py flatten scalar input");
    check_throws<UtilitiesError>([]() { flatten(PyValue(5), 1); },
                                 "py flatten positive scalar input");
    check_throws<UtilitiesError>([&tree]() { flatten(tree, -1); },
                                 "py flatten negative levels");
    PyValue deep = PyValue::list();
    for (int i = 0; i < 520; ++i) {
        deep = PyValue::list(std::vector<PyValue>{deep});
    }
    check_throws<UtilitiesError>([&deep]() { flatten(deep); },
                                 "py flatten recursion depth bound");

    PyValue unflat_seq = PyValue::list(std::vector<PyValue>{
        PyValue(1), PyValue("a"),
        PyValue::tuple(std::vector<PyValue>{PyValue(2), PyValue(3)}),
        PyValue(true)});
    check(unflatten(unflat_seq, 2).repr() == "[(1, 'a'), ((2, 3), True)]",
          "py unflatten hetero tuples");
    check(unflatten(unflat_seq, 1).repr() ==
              "[(1,), ('a',), ((2, 3),), (True,)]",
          "py unflatten n=1");
    check(unflatten(PyValue::list(), 2).repr() == "[]",
          "py unflatten empty");
    check_throws<UtilitiesError>([&unflat_seq]() { unflatten(unflat_seq, 0); },
                                 "py unflatten n=0");
    check_throws<UtilitiesError>([&unflat_seq]() { unflatten(unflat_seq, 3); },
                                 "py unflatten length mismatch");
    check_throws<UtilitiesError>([]() { unflatten(PyValue(1), 2); },
                                 "py unflatten scalar");
    check(unflatten(PyValue("abcd"), 2).repr() ==
              "[('a', 'b'), ('c', 'd')]",
          "py unflatten top-level string");

    PyValue seq = PyValue::list(std::vector<PyValue>{
        PyValue(1), PyValue("a"), PyValue(true), PyValue(), PyValue(3)});
    PyValue how = PyValue::tuple(std::vector<PyValue>{
        PyValue(2), PyValue::list(std::vector<PyValue>{PyValue(2)}),
        PyValue::set(std::vector<PyValue>{PyValue(1)})});
    check(reshape(seq, how).repr() == "[(1, 'a', [True, None], {3})]",
          "py reshape hetero nested template");
    PyValue tuple_seq = PyValue::tuple(std::vector<PyValue>{
        PyValue(1), PyValue(2), PyValue(3), PyValue(4)});
    PyValue tuple_how = PyValue::list(std::vector<PyValue>{
        PyValue::list(std::vector<PyValue>{PyValue(2)}),
        PyValue::list(std::vector<PyValue>{PyValue(2)})});
    PyValue tuple_out = reshape(tuple_seq, tuple_how);
    check(tuple_out.is_tuple() && tuple_out.size() == 1 &&
              tuple_out[0].is_list() && tuple_out[0].size() == 2 &&
              tuple_out.repr() == "([[1, 2], [3, 4]],)",
          "py reshape preserves outer tuple kind");
    PyValue set_seq = PyValue::set(std::vector<PyValue>{
        PyValue(1), PyValue(2), PyValue(3), PyValue(4)});
    PyValue set_how = PyValue::tuple(std::vector<PyValue>{PyValue(4)});
    PyValue set_out = reshape(set_seq, set_how);
    check(set_out.is_set() && set_out.size() == 1,
          "py reshape preserves outer set kind");
    check(reshape(PyValue::list(), PyValue::list(
              std::vector<PyValue>{PyValue(1)})).repr() == "[]",
          "py reshape empty seq");
    PyValue zero_how = PyValue::list(std::vector<PyValue>{
        PyValue::list(std::vector<PyValue>{PyValue(0)}),
        PyValue::tuple(), PyValue(4)});
    check(reshape(tuple_seq, zero_how).repr() ==
              "([[], (), 1, 2, 3, 4],)",
          "py reshape nested zero template");
    check(reshape(PyValue::list(std::vector<PyValue>{
              PyValue(1), PyValue(2), PyValue(3), PyValue(4)}),
              zero_how).repr() == "[[[], (), 1, 2, 3, 4]]",
          "py reshape nested zero template list outer");
    ReshapeTemplate typed_how = ReshapeTemplate::tuple_of(
        {ReshapeTemplate::count_of(2),
         ReshapeTemplate::list_of({ReshapeTemplate::count_of(1)})});
    check(reshape(PyValue::list(std::vector<PyValue>{
              PyValue(1), PyValue(2), PyValue(3)}), typed_how).repr() ==
              "[(1, 2, [3])]",
          "py reshape ReshapeTemplate bridge");
    check_throws<UtilitiesError>([&seq]() {
        reshape(seq, PyValue::list(std::vector<PyValue>{PyValue(-1)}));
    }, "py reshape negative count");
    check_throws<UtilitiesError>([&seq]() {
        reshape(seq, PyValue::list(std::vector<PyValue>{PyValue(0)}));
    }, "py reshape zero total");
    check_throws<UtilitiesError>([&seq]() {
        reshape(seq, PyValue::list(std::vector<PyValue>{PyValue(3)}));
    }, "py reshape non-divisible");
    check_throws<UtilitiesError>([&seq]() {
        reshape(seq, PyValue::list(
            std::vector<PyValue>{PyValue("x")}));
    }, "py reshape non-int leaf");
    check_throws<UtilitiesError>([&seq]() { reshape(seq, PyValue(4)); },
                                 "py reshape root count");
    check(reshape(PyValue("ab"), PyValue::list(
              std::vector<PyValue>{PyValue(1)})).repr() ==
              "\"[['a'], ['b']]\"",
          "py reshape string seq mirrors Python str(list)");
    check(reshape(tuple_seq, PyValue::list(std::vector<PyValue>{
              PyValue(true)})).repr() == "([1], [2], [3], [4])",
          "py reshape bool template counts as int");
    check(reshape(tuple_seq, PyValue::tuple(std::vector<PyValue>{
              PyValue(false), PyValue(2)})).repr() == "((1, 2), (3, 4))",
          "py reshape false template counts as zero");
    check_throws<UtilitiesError>([]() {
        reshape(PyValue(1), PyValue::list(
            std::vector<PyValue>{PyValue(1)}));
    }, "py reshape scalar seq");
    PyValue deep_how = PyValue::list(std::vector<PyValue>{PyValue(1)});
    for (int i = 0; i < 520; ++i) {
        deep_how = PyValue::list(std::vector<PyValue>{deep_how});
    }
    check_throws<UtilitiesError>([&seq, &deep_how]() {
        reshape(seq, deep_how);
    }, "py reshape recursion depth bound");

    PyValue pal = PyValue::list(std::vector<PyValue>{
        PyValue(1), PyValue::tuple(std::vector<PyValue>{PyValue(2)}),
        PyValue("a"), PyValue::tuple(std::vector<PyValue>{PyValue(2)}),
        PyValue(1)});
    check(is_palindromic(pal), "py is_palindromic true");
    check(is_palindromic(pal, 1, -1), "py is_palindromic slice middle");
    check(!is_palindromic(pal, 0, 2), "py is_palindromic slice false");
    check(is_palindromic(PyValue("abcbb"), 1, -1),
          "py is_palindromic top-level string slice");
    check(!is_palindromic(PyValue("abcbb")),
          "py is_palindromic top-level string false");
    check(is_palindromic(PyValue("")), "py is_palindromic empty string");
    check_throws<UtilitiesError>([]() { is_palindromic(PyValue(1)); },
                                 "py is_palindromic scalar");

    std::vector<PyValue> generic;
    generic.push_back(PyValue(1));
    generic.push_back(PyValue::list(std::vector<PyValue>{PyValue(1)}));
    generic.push_back(PyValue(1));
    check(group(generic).size() == 3, "pyvalue generic group");
    check(uniq(generic).size() == 2, "pyvalue generic uniq");
    check(has_dups(generic), "pyvalue generic has_dups");
    std::vector<PyValue> perm_seq{PyValue(1), PyValue(1), PyValue(2)};
    check(multiset_permutations(perm_seq).size() == 3,
          "pyvalue generic multiset_permutations");
}

}  // namespace

int main() {
    test_iterables_edges();
    test_sift_dict_graph();
    test_memoization();
    test_timing();
    test_timethis();
    test_boundary_flatten_reshape_capture();
    test_boundary_numbered_symbols();
    test_boundary_graphs_partitions();
    test_py_container_basics();
    test_py_container_iterables();
    std::cout << "utilities_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    if (g_failures != 0) {
        std::cerr << "utilities_api failures: " << g_failures << "\n";
        return 1;
    }
    return 0;
}
