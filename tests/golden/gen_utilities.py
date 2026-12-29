#!/usr/bin/env python3
"""Generate tests/golden/golden_utilities.tsv from the frozen SymPy checkout.

Columns (tab separated): op, input, want.  The op may carry key=value options
after `|`.  All inputs and outputs are canonical Python literals restricted to
ints, bools and nested lists; tuples/dicts are normalized to lists so the C++
runner can compare without a type-tagged encoding.
"""
import math
import sys
from pathlib import Path

sys.dont_write_bytecode = True

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from _sympyenv import ensure_version_stub, import_sympy  # noqa: E402

stub = ensure_version_stub()
try:
    sp = import_sympy(stub)
finally:
    if stub is not None and stub.exists():
        stub.unlink()

from sympy.utilities.iterables import (  # noqa: E402
    flatten, unflatten, group, variations, subsets, cartes, prefixes,
    postfixes, common_prefix, common_suffix, take, uniq, has_dups,
    has_variety, is_palindromic, rotate_left, rotate_right, least_rotation,
    minlex, rotations, runs, sift, dict_merge, topological_sort,
)
from sympy.utilities.memoization import (  # noqa: E402
    recurrence_memo, assoc_recurrence_memo,
)

ROWS = []


def norm(v):
    if isinstance(v, tuple):
        return [norm(x) for x in v]
    if isinstance(v, list):
        return [norm(x) for x in v]
    if isinstance(v, dict):
        return [[norm(k), norm(val)] for k, val in v.items()]
    if isinstance(v, (bool, int)):
        return v
    raise TypeError("unsupported golden value: %r" % (v,))


def fmt(v):
    if isinstance(v, list):
        return "[" + ", ".join(fmt(x) for x in v) + "]"
    if isinstance(v, bool):
        return "True" if v else "False"
    if isinstance(v, int):
        return str(v)
    raise TypeError("unsupported formatted value: %r" % (v,))


def add(op, input_text, value):
    want = fmt(norm(value))
    if "\t" in input_text or "\n" in input_text:
        raise ValueError("bad input text: %r" % input_text)
    ROWS.append((op, input_text, want))


def opts(**kw):
    if not kw:
        return ""
    parts = []
    for key in sorted(kw):
        val = kw[key]
        if isinstance(val, bool):
            val = "true" if val else "false"
        parts.append("%s=%s" % (key, val))
    return "|" + ",".join(parts)


LIST_CASES = [
    [], [1], [1, 2, 3], [1, 1, 2, 2, 2, 3], [3, 1, 2, 1, 2],
    [2, 3, 1, 1, 2], [1, 2, 2, 3, 1], [3, 3, 1, 2, 2, 1],
    [5, 4, 3, 2, 1], [1, 3, 2, 4], [-1, 0, 1, 0, -1],
]

for seq in LIST_CASES:
    text = fmt(seq)
    add("flatten1", text, list(flatten(seq)))
    add("group", text, list(group(seq)))
    add("group_counts", text, list(group(seq, multiple=False)))
    add("prefixes", text, list(prefixes(seq)))
    add("postfixes", text, list(postfixes(seq)))
    add("uniq", text, list(uniq(seq)))
    add("has_dups", text, has_dups(seq))
    add("has_variety", text, has_variety(seq))
    add("rotate_left" + opts(k=2), text, list(rotate_left(seq, 2)))
    add("rotate_left" + opts(k=-1), text, list(rotate_left(seq, -1)))
    add("rotate_right" + opts(k=2), text, list(rotate_right(seq, 2)))
    add("rotate_right" + opts(k=-1), text, list(rotate_right(seq, -1)))
    add("least_rotation", text, least_rotation(seq))
    add("minlex", text, list(minlex(seq)))
    add("minlex" + opts(directed="false"), text, list(minlex(seq, directed=False)))
    add("rotations" + opts(dir=1), text, list(rotations(seq, 1)))
    add("rotations" + opts(dir=-1), text, list(rotations(seq, -1)))
    add("runs", text, list(runs(seq)))
    add("runs" + opts(ge="true"), text, list(runs(seq, lambda a, b: a >= b)))
    for i, j in ((0, -1), (1, -1), (-2, 0), (1, 2)):
        add("is_palindromic" + opts(i=i, j=j), text,
            is_palindromic(seq, i=i, j=j))
    add("take" + opts(n=3), text, list(take(seq, 3)))
    add("take" + opts(n=0), text, list(take(seq, 0)))
    add("take" + opts(n=-1), text, list(take(seq, -1)))

for seq in ([1, 1, 2, 1], [1, 2, 3, 4], [1, 2, 3, 4, 5, 6]):
    text = fmt(seq)
    add("unflatten" + opts(n=2), text, list(unflatten(seq, 2)))
    if len(seq) % 3 == 0:
        add("unflatten" + opts(n=3), text, list(unflatten(seq, 3)))

for n in (0, 1, 2, 3):
    seq = [1, 2, 3]
    add("variations" + opts(n=n, rep="false"), fmt(seq),
        list(variations(seq, n)))
    add("variations" + opts(n=n, rep="true"), fmt(seq),
        list(variations(seq, n, repetition=True)))
    add("subsets" + opts(k=n, rep="false"), fmt(seq),
        list(subsets(seq, n)))
    add("subsets" + opts(k=n, rep="true"), fmt(seq),
        list(subsets(seq, n, repetition=True)))
add("subsets_all" + opts(rep="false"), fmt([1, 2]), list(subsets([1, 2])))
add("subsets_all" + opts(rep="true"), fmt([1, 2]),
    list(subsets([1, 2], repetition=True)))

for seqs in ([[1, 2], [3, 4]], [[1], []], [[1, 2, 3]]):
    add("cartes", fmt(seqs), list(cartes(*seqs)))

for seqs in ([[1, 2, 3], [1, 2, 4]], [[1, 2], [1, 2, 3]], [[1, 2, 3]],
             [[1, 2], [1, 2]], [[1, 2], [2, 1]], [[1, 2], []]):
    add("common_prefix", fmt(seqs), list(common_prefix(*seqs)))
    add("common_suffix", fmt(seqs), list(common_suffix(*seqs)))

for seq, mod in (([1, 2, 3, 4, 5], 2), ([1, 2, 3, 4, 5, 6], 3),
                 ([], 2), ([-2, -1, 0, 1, 2], 2)):
    text = fmt(seq)
    add("sift" + opts(mod=mod), text, sift(seq, lambda v, m=mod: v % m))
    add("sift_binary" + opts(mod=mod), text,
        sift(seq, lambda v, m=mod: v % m == 0, binary=True))

add("dict_merge",
    fmt([[[1, 2]], [[2, 3], [1, 4]], [[5, 6], [2, 7]]]),
    dict_merge({1: 2}, {2: 3, 1: 4}, {5: 6, 2: 7}))
add("dict_merge", fmt([]), dict_merge())

GRAPHS = [
    ([1, 2, 3, 4], [[1, 2], [1, 3], [2, 4], [3, 4]]),
    ([1, 2, 3], []),
    ([1, 2, 3, 4], [[1, 2], [2, 3], [4, 1]]),
    ([4, 3, 2, 1], [[1, 2], [1, 3], [2, 4], [3, 4]]),
    ([1, 2, 3, 4, 5], [[1, 2], [1, 3], [2, 5], [3, 5], [4, 5]]),
    ([], []),
]
for verts, edges in GRAPHS:
    text = fmt([verts, edges])
    graph = (verts, [tuple(e) for e in edges])
    add("topological_sort", text, topological_sort(graph))
    add("topological_sort_neg", text,
        topological_sort(graph, key=lambda v: -v))

for depth_case in ([[1, [2, 3], [[4]], []], [5, [6]]],
                   [[1], [2], []], [[[1, 2], [3]], [[4]]]):
    # Only homogeneous-structure cases are handled by typed C++ flatten.
    pass
add("flatten2", fmt([[1, 2], [3], []]), list(flatten([[1, 2], [3], []])))
add("flatten2", fmt([[], []]), list(flatten([[], []])))
add("flatten3", fmt([[[1, 2], [3]], [[4]]]),
    list(flatten([[[1, 2], [3]], [[4]]])))
add("flatten3", fmt([[[], []], [[1]]]), list(flatten([[[], []], [[1]]])))

# deterministic small-alphabet random differential cases (ties in rotations,
# runs, grouping and palindromic slices are the interesting edge cases)
import random  # noqa: E402
rng = random.Random(20261229)
for _case in range(24):
    length = rng.randint(0, 7)
    seq = [rng.randint(-2, 2) for _ in range(length)]
    text = fmt(seq)
    add("least_rotation", text, least_rotation(seq))
    add("minlex", text, list(minlex(seq)))
    add("minlex" + opts(directed="false"), text, list(minlex(seq, directed=False)))
    add("rotations" + opts(dir=1), text, list(rotations(seq, 1)))
    add("rotations" + opts(dir=-1), text, list(rotations(seq, -1)))
    k = rng.randint(-8, 8)
    add("rotate_left" + opts(k=k), text, list(rotate_left(seq, k)))
    add("rotate_right" + opts(k=-k), text, list(rotate_right(seq, -k)))
    add("runs", text, list(runs(seq)))
    add("runs" + opts(ge="true"), text, list(runs(seq, lambda a, b: a >= b)))
    add("group", text, list(group(seq)))
    add("uniq", text, list(uniq(seq)))
    add("has_dups", text, has_dups(seq))
    add("has_variety", text, has_variety(seq))
    for i, j in ((0, -1), (1, -2), (-2, -1)):
        add("is_palindromic" + opts(i=i, j=j), text,
            is_palindromic(seq, i=i, j=j))

# timeutils deterministic scale selection (mirrors sympy/utilities/timeutils.py)
from sympy.utilities.timeutils import _scales, _units  # noqa: E402
for t in (0.0, 1e-12, 1e-9, 1e-7, 1e-6, 1e-5, 1e-4, 1e-3, 0.01, 0.1,
          0.2, 1.0, 2.5, 60.0, 999.0, 1500.0):
    if t <= 0:
        order = 3
    else:
        order = min(-int(math.floor(math.log10(t)) // 3), 3)
    idx = order if order >= 0 else 4 + order
    if idx < 0:
        idx = 0
    if idx > 3:
        idx = 3
    want = "{:g}|{}".format(_scales[idx], _units[idx])
    ROWS.append(("time_scale", repr(t), want))

# memoization recurrence helpers
@recurrence_memo([1])
def factorial(n, prev):
    return n * prev[-1]

factorial(6)
add("recurrence_factorial", "6",
    [factorial.fetch_item(i) for i in range(factorial.cache_length())])

@recurrence_memo([1, 2])
def other_recurrence(n, prev):
    return prev[-1] + prev[-2] + n

other_recurrence(7)
add("recurrence_other", "7",
    [other_recurrence.fetch_item(i) for i in range(other_recurrence.cache_length())])

@assoc_recurrence_memo(lambda i: 1)
def binomial_row(i, j, cache):
    return cache[i][j - 1] * (i - j + 1) // j

rows = []
for i in range(5):
    rows.append([binomial_row(i, j) for j in range(i + 1)])
add("assoc_binomial", "4", rows)

out = HERE / "golden_utilities.tsv"
lines = ["\t".join(row) for row in ROWS]
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print("wrote %d rows to %s" % (len(ROWS), out))
