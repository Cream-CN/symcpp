// Temporary diagnostic: replay ask_fact step by step for one expression.
#include <cstdio>
#include <cstring>
#include <vector>

#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/add.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/printing/repr.hpp"
#include "core/assumptions_internal.hpp"
#include "core/tri_internal.hpp"
#include "recipe.hpp"

using namespace symcpp;

int main(int argc, char** argv) {
    const char* recipe = argc > 1 ? argv[1] : "(pow (pow (int 2) (rat -1 3)) (rat 1 2))";
    const char* factname = argc > 2 ? argv[2] : "integer";
    golden::Parser parser(recipe);
    const ExprPtr expr = golden::eval(parser.parse_all());
    std::printf("expr = %s\n", printing::sstr(expr).c_str());
    const int fact = detail::fact_id(factname);
    std::printf("fact %s id %d\n", factname, fact);

    detail::FactKB kb;
    detail::seed_kb(kb, *expr);

    std::vector<int> queue;
    std::vector<char> queued(static_cast<std::size_t>(detail::kFactCount), 0);
    queue.push_back(fact);
    queued[static_cast<std::size_t>(fact)] = 1;
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const int cur = queue[i];
        if (kb.has(cur)) {
            std::printf("  [%-24s] known = %s\n", detail::kFactNames[cur], tri_str(kb.get(cur)));
            continue;
        }
        const Tri v = detail::eval_handler(*expr, cur);
        std::printf("  handler(%-20s) = %s\n", detail::kFactNames[cur], tri_str(v));
        if (v != Tri_Unknown) kb.deduce(cur, v);
        const Tri answered = kb.get(fact);
        if (answered != Tri_Unknown) {
            std::printf("  => answered %s\n", tri_str(answered));
            return 0;
        }
        for (int k = detail::kPrereqStart[cur]; k < detail::kPrereqStart[cur + 1]; ++k) {
            const int p = detail::kPrereqData[k];
            if (queued[static_cast<std::size_t>(p)] != 0) continue;
            queued[static_cast<std::size_t>(p)] = 1;
            queue.push_back(p);
        }
    }
    std::printf("  => final %s\n", tri_str(kb.has(fact) ? kb.get(fact) : Tri_Unknown));
    return 0;
}
