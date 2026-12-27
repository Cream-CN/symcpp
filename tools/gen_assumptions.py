#!/usr/bin/env python3
"""Regenerate src/core/assumptions_rules.cpp from the frozen SymPy checkout.

The assumption rule tables (`full_implications`, `beta_rules`, `beta_triggers`,
`prereq`) are pre-compiled data upstream as well
(`sympy/core/assumptions_generated.py`); SymPy regenerates them with
`bin/ask_update.py`.  We do the same, but emit C++ tables so the library never
parses rules at run time.

Usage:
    python tools/gen_assumptions.py
"""
from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests" / "golden"))

import _sympyenv  # noqa: E402

OUT = ROOT / "src" / "core" / "assumptions_rules.cpp"

HEADER = """\
// SymC++ core/assumptions_rules.cpp
// GENERATED FILE - do not edit by hand.
// Produced by tools/gen_assumptions.py from the frozen SymPy at
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86 (sympy/core/assumptions_generated.py).
// Mirrors sympy/core/facts.py FactRules tables.
#include "core/assumptions_internal.hpp"

namespace symcpp {
namespace detail {
"""


def main() -> int:
    stub = _sympyenv.ensure_version_stub()
    sp = _sympyenv.import_sympy(stub)  # noqa: F841
    from sympy.core.assumptions_generated import (  # noqa: E402
        beta_rules,
        beta_triggers,
        defined_facts,
        full_implications,
        prereq,
    )

    facts = sorted(defined_facts) + ["polar"]  # `polar` has rules-less support upstream
    index = {f: i for i, f in enumerate(facts)}
    n = len(facts)

    out = [HEADER]
    out.append("const char* const kFactNames[] = {")
    for f in facts:
        out.append('    "%s",' % f)
    out.append("};")
    out.append("const int kFactCount = %d;" % n)
    out.append("")

    # --- alpha chains -------------------------------------------------------
    impl_data = []
    impl_start = []
    impl_count = []
    for f in facts:
        for value in (False, True):
            impl_start.append(len(impl_data))
            items = sorted(full_implications.get((f, value), set()))
            impl_count.append(len(items))
            for (ifact, ivalue) in items:
                impl_data.append((index[ifact], 1 if ivalue else 0))
    impl_start.append(len(impl_data))
    out.append("const Impl kImplData[] = {")
    for (ifact, ivalue) in impl_data:
        out.append("    {%d, %d}," % (ifact, ivalue))
    out.append("};")
    out.append("const int kImplStart[] = {")
    out.append("    " + ", ".join(str(v) for v in impl_start) + ",")
    out.append("};")
    out.append("")

    # --- beta chains -------------------------------------------------------
    beta_cond = []
    beta_idx = []
    for (cond, (ifact, ivalue)) in beta_rules:
        cstart = len(beta_cond)
        for (cfact, cvalue) in sorted(cond):
            beta_cond.append((index[cfact], 1 if cvalue else 0))
        beta_idx.append((cstart, len(cond), index[ifact], 1 if ivalue else 0))
    out.append("const Impl kBetaCond[] = {")
    for (cfact, cvalue) in beta_cond:
        out.append("    {%d, %d}," % (cfact, cvalue))
    out.append("};")
    out.append("const BetaRuleIndex kBetaRuleIdx[] = {")
    for (cstart, ccount, ifact, ivalue) in beta_idx:
        out.append("    {%d, %d, %d, %d}," % (cstart, ccount, ifact, ivalue))
    out.append("};")
    out.append("const int kBetaRuleCount = %d;" % len(beta_idx))
    out.append("")

    # --- beta triggers -----------------------------------------------------
    trig_start = []
    trig_data = []
    for f in facts:
        for value in (False, True):
            trig_start.append(len(trig_data))
            for ridx in beta_triggers.get((f, value), []):
                trig_data.append(ridx)
    trig_start.append(len(trig_data))
    out.append("const int kBetaTriggerStart[] = {")
    out.append("    " + ", ".join(str(v) for v in trig_start) + ",")
    out.append("};")
    out.append("const int kBetaTriggerData[] = {")
    out.append("    " + ", ".join(str(v) for v in trig_data) + ",")
    out.append("};")
    out.append("")

    # --- prerequisites -----------------------------------------------------
    pre_start = []
    pre_data = []
    for f in facts:
        pre_start.append(len(pre_data))
        for p in sorted(prereq.get(f, set())):
            pre_data.append(index[p])
    pre_start.append(len(pre_data))
    out.append("const int kPrereqStart[] = {")
    out.append("    " + ", ".join(str(v) for v in pre_start) + ",")
    out.append("};")
    out.append("const int kPrereqData[] = {")
    out.append("    " + ", ".join(str(v) for v in pre_data) + ",")
    out.append("};")
    out.append("")
    out.append("}  // namespace detail")
    out.append("}  // namespace symcpp")
    out.append("")

    # impl_count is only needed while generating; keep the file free of it.
    OUT.write_text("\n".join(out), encoding="utf-8", newline="\n")
    print("wrote %s: %d facts, %d alpha facts, %d beta rules, %d triggers, %d prereq links"
          % (OUT.relative_to(ROOT), n, len(impl_data), len(beta_idx),
             len(trig_data), len(pre_data)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
