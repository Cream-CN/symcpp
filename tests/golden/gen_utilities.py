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
    strongly_connected_components, connected_components, multiset,
    roundrobin, sequence_partitions, sequence_partitions_empty, partitions,
    ordered_partitions, binary_partitions, multiset_combinations,
    multiset_permutations, permute_signs, signed_permutations, reshape,
    numbered_symbols,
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

# --- boundary-completion golden rows -------------------------------------

def add_raw(op, input_text, want_text):
    if "\t" in input_text or "\n" in input_text or "\t" in want_text or "\n" in want_text:
        raise ValueError("unsupported character in raw row")
    ROWS.append((op, input_text, want_text))

# --- heterogeneous Python nested container (PyValue) golden rows --------
# These rows preserve Python repr exactly, including tuples, sets, strings,
# bools, None, floats and outer container kinds.
HETERO_FLATTEN_CASES = [
    [1, [2, 3], (4, None)],
    [True, [1, ["a", 2.5]], (None, (3,)), {6}, [], (), set()],
    (1, [2, (3, {4})]),
    [0, [1, [2, [3, [4]]]]],
]
for case in HETERO_FLATTEN_CASES:
    add_raw("flatten_py", repr(case), repr(flatten(case)))
    add_raw("flatten_py" + opts(levels=0), repr(case),
            repr(flatten(case, levels=0)))
    for levels in (1, 2, 3):
        add_raw("flatten_py" + opts(levels=levels), repr(case),
                repr(flatten(case, levels=levels)))

RESHAPE_PY_CASES = [
    ([4], [1, "a", None, True]),
    ([1, (2,)], [10, 20, 30, 40, 50, 60]),
    ((2, [2], {1}), [1, "a", True, None, 3]),
    (([0], (), 4), [1, 2, 3, 4]),
    ((1, [2]), [1, 2, 3, 4, 5, 6]),
    (([2], [2]), (1, 2, 3, 4)),
    ([1], []),
]
for how, seq in RESHAPE_PY_CASES:
    add_raw("reshape_py", repr([how, seq]), repr(reshape(seq, how)))

for seq, n in (([1, "a", (2, 3), True], 2),
               ([1, "a", (2, 3), True], 1),
               ([], 2)):
    add_raw("unflatten_py" + opts(n=n), repr(seq),
            repr(unflatten(seq, n)))

for seq, i, j in (([1, "a", (2,), "a", 1], 0, None),
                  ([1, "a", (2,), "a", 1], 1, -1),
                  ([1, [2], [3]], 0, None),
                  ((), 0, None)):
    opts_i = opts(i=i) if j is None else opts(i=i, j=j)
    # use explicit marker for j=None to distinguish default slicing
    if j is None:
        want = is_palindromic(seq, i=i)
    else:
        want = is_palindromic(seq, i=i, j=j)
    add_raw("is_palindromic_py" + opts_i, repr(seq),
            "True" if want else "False")

# Top-level strings are Python iterables yielding one-character strings;
# nested strings remain scalars in flatten, matching SymPy is_sequence.
for text in ("ab", "", "abcbb"):
    add_raw("flatten_py", repr(text), repr(flatten(text)))
    add_raw("flatten_py" + opts(levels=0), repr(text),
            repr(flatten(text, levels=0)))
    add_raw("flatten_py" + opts(levels=1), repr(text),
            repr(flatten(text, levels=1)))
for text, n in (("abcd", 2), ("abc", 1), ("", 2)):
    add_raw("unflatten_py" + opts(n=n), repr(text),
            repr(unflatten(text, n)))
for text, i, j in (("abcbb", 0, None), ("abcbb", 1, -1),
                   ("abcbb", -4, -1), ("", 0, None)):
    opts_i = opts(i=i) if j is None else opts(i=i, j=j)
    want = is_palindromic(text, i=i) if j is None else is_palindromic(text, i=i, j=j)
    add_raw("is_palindromic_py" + opts_i, repr(text),
            "True" if want else "False")
for how, text in (([1], "ab"), ([2], "abcd")):
    add_raw("reshape_py", repr([how, text]), repr(reshape(text, how)))
for how, seq in (([True], [1, 2, 3, 4]),
                 ([False, 2], [1, 2, 3, 4]),
                 ((True,), [1, 2])):
    add_raw("reshape_py", repr([how, seq]), repr(reshape(seq, how)))

# flatten(levels=...), exercised through C++ compile-time flatten_levels<L>.
FLATTEN_DEPTH_CASES = [
    ([1, 2, 3], [[1, 2], [3], []]),
    ([[1, 2], [3]], [[[1, 2], [3]], [[4]]]),
]
for _, case in FLATTEN_DEPTH_CASES:
    for levels in (0, 1, 2, 3):
        try:
            want = flatten(case, levels=levels)
        except ValueError:
            continue
        add("flatten_levels" + opts(levels=levels), fmt(case), want)

# reshape: template and sequence share one input pair [how, seq], want keeps
# Python tuple/list syntax exactly as repr() emits it.
RESHAPE_CASES = [
    ([4], list(range(1, 9))),
    ((4,), list(range(1, 9))),
    ((2, 2), list(range(1, 9))),
    ((2, [2]), list(range(1, 9))),
    (((2,), [2]), list(range(1, 9))),
    ((1, [2], 1), list(range(1, 9))),
    (([[1], 1, (2,)],), list(range(1, 9))),
    (([1], 1, (2,)), list(range(1, 9))),
    ((0, 4), list(range(1, 9))),
    (([0], 4), list(range(1, 5))),
    (((0,), 4), list(range(1, 5))),
    (([0], (0,), 4), list(range(1, 5))),
    (([], (), 4), list(range(1, 5))),
    (([[1], [2]],), [1]),
]
for how, seq in RESHAPE_CASES:
    try:
        result = reshape(seq, how)
        add_raw("reshape", repr([how, seq]), repr(result))
    except Exception:
        pass

# numbered_symbols: prefix|start|comma-excluded-names|count
for prefix, start, excluded, count in (
    ("x", 0, [], 5),
    ("x", 3, [], 3),
    ("x", 1, ["x1", "x3"], 4),
    ("y_", -1, [], 3),
    ("z", 0, ["z0", "z1", "z2"], 2),
):
    gen = numbered_symbols(prefix, start=start,
                           exclude=[sp.Symbol(name) for name in excluded])
    names = [next(gen).name for _ in range(count)]
    add_raw("numbered_symbols",
            "%s|%d|%s|%d" % (prefix, start, ",".join(excluded), count),
            ",".join(names))

# graph components
GRAPH_CASES = [
    ([1, 2, 3, 4], [[1, 2], [2, 1], [2, 3], [3, 4]]),
    ([1, 2, 3, 4], [[1, 2], [2, 3]]),
    ([1, 2, 3, 4], [[1, 2], [1, 3], [2, 4], [3, 4]]),
    ([1, 2, 3], [[1, 2]]),
    ([1, 2, 3], []),
    ([], []),
    ([1, 2, 3, 4, 5, 6],
     [[1, 2], [2, 1], [3, 4], [4, 3], [4, 5], [5, 4], [6, 6]]),
    ([1, 2, 3], [[1, 2], [2, 3], [3, 1], [1, 3]]),
]
for verts, edges in GRAPH_CASES:
    text = fmt([verts, edges])
    graph = (verts, [tuple(e) for e in edges])
    add("strongly_connected_components", text,
        strongly_connected_components(graph))
    add("connected_components", text, connected_components(graph))

# multiset / roundrobin / sequence partitions
for seq in ([], [1], [2, 1, 2, 3, 1], [1, 1, 1], [3, 2, 1]):
    add("multiset", fmt(seq), multiset(seq))
for seqs in ([[1, 2], [3], [4, 5, 6]], [[], [1]], [[1, 2, 3]],
             [[1], [2], [3]], []):
    add("roundrobin", fmt(seqs), list(roundrobin(*seqs)))
for seq, n in (([1, 2, 3], 2), ([1, 2, 3, 4], 2), ([1, 2, 3], 1),
               ([1, 2, 3], 3), ([1, 2], 3), ([1, 2, 3], 0),
               ([], 2), ([], 1)):
    text = fmt(seq)
    add("sequence_partitions" + opts(n=n), text,
        list(sequence_partitions(seq, n)))
    add("sequence_partitions_empty" + opts(n=n), text,
        list(sequence_partitions_empty(seq, n)))

# integer partitions: normalize dict to sorted [key, count] pairs.
def norm_partition_map(mp):
    return [[k, mp[k]] for k in sorted(mp)]

for n in (0, 1, 2, 3, 4, 5, 6):
    add("partitions", str(n), [norm_partition_map(p) for p in partitions(n)])
    add("partitions_with_size", str(n),
        [[cnt, norm_partition_map(p)] for cnt, p in partitions(n, size=True)])
for n, m, k in ((6, 2, 3), (6, 3, 2), (5, 2, 0), (5, 0, 2),
                (5, 1, 5), (5, 5, 1), (7, 3, 4), (4, -2, 2)):
    ps = partitions(n, m, k)
    add("partitions" + opts(m=m, k=k), str(n),
        [norm_partition_map(p) for p in ps])

def snapshot_partitions(iterable):
    # upstream yields the same mutable list reference in the m-branch;
    # snapshot copies represent the intended independent sequence values.
    return [list(p) for p in iterable]

for n in (0, 1, 2, 3, 4, 5, 6):
    add("ordered_partitions", str(n), snapshot_partitions(ordered_partitions(n)))
    for m in (1, 2, 3):
        add("ordered_partitions" + opts(m=m), str(n),
            snapshot_partitions(ordered_partitions(n, m)))
        add("ordered_partitions" + opts(m=m, sort="false"), str(n),
            snapshot_partitions(ordered_partitions(n, m, sort=False)))
for n in (0, 1, -1, -3):
    add("ordered_partitions", str(n), snapshot_partitions(ordered_partitions(n)))

for n in range(1, 17):
    # snapshot each yield because upstream yields one mutable list reference
    snaps = [list(p) for p in binary_partitions(n)]
    add("binary_partitions", str(n), snaps)

# multiset combinations / permutations and signs
MULTI_CASES = [
    ([1, 1, 2, 2, 3], 2),
    ([1, 1, 1], 2),
    ([1, 2, 3], 2),
    ([1, 2, 2, 3], 3),
    ([1, 2], 0),
    ([], 0),
    ([1, 2], 3),
]
for seq, k in MULTI_CASES:
    add("multiset_combinations" + opts(n=k), fmt(seq),
        list(multiset_combinations(seq, k)))

MULTI_PERM_CASES = [
    ([1, 1, 2], None),
    ([1, 1, 2], 2),
    ([1, 1, 2], 1),
    ([1, 1, 2], 0),
    ([1, 1, 2], 4),
    ([], None),
    ([], 2),
    ([1, 2, 3], None),
    ([], 0),
]
for seq, size in MULTI_PERM_CASES:
    text = fmt(seq)
    if size is None:
        add("multiset_permutations", text, list(multiset_permutations(seq)))
    else:
        add("multiset_permutations" + opts(size=size), text,
            list(multiset_permutations(seq, size)))

for seq in ([0, 1, 2], [1, 2], [], [0, 0], [1, 2, 3], [-2, 0, 1]):
    add("permute_signs", fmt(seq), list(permute_signs(seq)))
    add("signed_permutations", fmt(seq), list(signed_permutations(seq)))

out = HERE / "golden_utilities.tsv"
lines = ["\t".join(row) for row in ROWS]
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print("wrote %d rows to %s" % (len(ROWS), out))
