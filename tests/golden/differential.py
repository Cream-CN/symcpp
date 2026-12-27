#!/usr/bin/env python3
"""Random differential test for the assumption handlers.

For each seed it generates random recipes, asks the frozen SymPy for every
fact, and replays them through the C++ runners.  Recipes whose canonical form
(str/srepr) already differs from upstream are counted separately: the fact
answers are only meaningful once the expression tree agrees.

Usage:
    python tests/golden/differential.py [--seeds 424242,987654] [--count 500]
"""
from __future__ import annotations

import argparse
import os
import random
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True

GOLDEN_DIR = Path(__file__).resolve().parent
if str(GOLDEN_DIR) not in sys.path:
    sys.path.insert(0, str(GOLDEN_DIR))

import _sympyenv  # noqa: E402
from gen_assumptions import FACTS, has_zero_pow  # noqa: E402
from gen_golden import (  # noqa: E402
    UNSUPPORTED_TOKENS,
    build_sympy,
    parse_sexpr,
    random_recipe,
)

ROOT = GOLDEN_DIR.parents[1]
BUILD_DIR = Path(os.environ.get("SYMCPP_BUILD_DIR", Path(os.environ["TEMP"]) / "symcpp-build"))
RUNNER = BUILD_DIR / "runner.exe"
ASSUMPTIONS_RUNNER = BUILD_DIR / "assumptions_runner.exe"


def run(cmd) -> subprocess.CompletedProcess:
    return subprocess.run([str(c) for c in cmd], cwd=str(ROOT), capture_output=True, text=True)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--seeds", default="424242,987654,13579")
    ap.add_argument("--count", type=int, default=500)
    opts = ap.parse_args()

    for exe in (RUNNER, ASSUMPTIONS_RUNNER):
        if not exe.exists():
            raise SystemExit("missing %s (build the tests first)" % exe)

    stub = _sympyenv.ensure_version_stub()
    sp = _sympyenv.import_sympy(stub)

    failures = 0
    for seed in [s.strip() for s in opts.seeds.split(",") if s.strip()]:
        tag = "seed%s" % seed
        tree_tsv = BUILD_DIR / ("tree_%s.tsv" % tag)
        ok_txt = BUILD_DIR / ("ok_%s.txt" % tag)
        facts_tsv = BUILD_DIR / ("facts_%s.tsv" % tag)

        rng = random.Random(int(seed))
        recipes = []
        seen = set()
        attempts = 0
        while len(recipes) < opts.count and attempts < opts.count * 20:
            attempts += 1
            recipe = random_recipe(rng, depth=rng.randint(1, 4))
            if recipe in seen:
                continue
            tree = parse_sexpr(recipe)
            try:
                expr = build_sympy(tree, sp)
                text = sp.srepr(expr)
            except Exception:
                continue
            if any(tok in text for tok in UNSUPPORTED_TOKENS) or has_zero_pow(tree, sp):
                continue
            seen.add(recipe)
            recipes.append((recipe, expr))

        tree_lines = ["# recipe<TAB>sstr<TAB>srepr"]
        for recipe, expr in recipes:
            tree_lines.append("\t".join([recipe, sp.sstr(expr), sp.srepr(expr)]))
        tree_tsv.write_text("\n".join(tree_lines) + "\n", encoding="utf-8")

        res = run([RUNNER, tree_tsv, ok_txt])
        print("%s tree: %s" % (tag, res.stdout.strip()))
        ok = set(line for line in ok_txt.read_text(encoding="utf-8").splitlines() if line.strip())

        fact_lines = ["# recipe<TAB>fact<TAB>answer"]
        answered = 0
        for recipe, expr in recipes:
            if recipe not in ok:
                continue
            for fact in FACTS:
                value = getattr(expr, "is_" + fact)
                text = "None" if value is None else ("True" if value is True else "False")
                fact_lines.append("\t".join([recipe, fact, text]))
                answered += 1
        facts_tsv.write_text("\n".join(fact_lines) + "\n", encoding="utf-8")
        print("%s facts: %d recipes (%d skipped: canonical form differs), %d answers"
              % (tag, len(ok), len(recipes) - len(ok), answered))

        res = run([ASSUMPTIONS_RUNNER, facts_tsv])
        print("%s result: %s" % (tag, res.stdout.strip()))
        if res.returncode != 0:
            failures += 1
            print(res.stderr.strip())

    print("differential: %s" % ("ok" if failures == 0 else "%d group(s) failed" % failures))
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
