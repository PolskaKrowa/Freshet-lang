# 12 — Parallelism: `parfor` (normative in fsht-01:01)

## Grammar

```ebnf
parfor_stmt ::= [ "@reproducible" ] "parfor" "(" identifier "in"
                 expr ".." expr [ "by" step ] ")" [ clauses ] block
clauses     ::= "[" clause { "," clause } "]"
clause      ::= reduction | "threads" ":" int | "chunk" ":" int
              | affinity | "collapse" ":" int
reduction   ::= "reduction" "(" op ":" identifier ")"
              | "reduction" "(" argop ":" identifier "," identifier ")"
op          ::= "+" | "-" | "*" | "min" | "max"
argop       ::= "argmin" | "argmax"
step        ::= int-literal > 0 | "-" "1"
affinity    ::= "affinity" ":" ( "close" | "spread" )
```

## Execution model (fsht-01:01-04.01.01)

* The iteration space `[lo, hi)` is split into chunks executed by a
  persistent work-stealing worker pool (size `FRT_THREADS`, default all
  cores); the calling thread participates. Step is ±1 — `by -1` iterates
  descending internally.
* **`by S` (fsht-03:04, 2026-11-24)**: a compile-time positive constant
  stride. The iteration values are `lo, lo+S, lo+2S, ...` below `hi`;
  chunk boundaries partition the *range*, so every iteration value
  belongs to exactly one chunk and the iteration set is exactly the
  strided grid — the eight-colour smoother is `parfor (i in c..n by 2)`.
  `by -1` keeps its historical descending meaning: the values run from
  `lo` down to (but not including) `hi`.
* Writes to captured scalars/structs race → **`F0307`**, unless the
  accumulator is a declared reduction. Writes through pointers
  (`a[i] = ...`, `a[i].f = ...`) and through `soa` handles are the
  intended data-parallel pattern and are allowed (stride quality is
  `F0403`'s business).
* Indirect calls (fn pointers) inside a `parfor` body are `F0307`
  (unknown effects).

## Reductions (fsht-01:01-04.02.01)

`reduction(+:acc)` makes the accumulator a per-chunk register value;
chunks combine with the operator after the region. `+`/`-`
accumulators SHOULD be initialised to 0 (`F0308`); `*` MUST be 1
(`F0309`); `min`/`max` are supported. Float reductions use fast-math so
the vectoriser may reorder them — `@strictfp` on the enclosing function
or `@reproducible` on the region buys back determinism.

### `argmin` / `argmax` (fsht-03:04, 2026-11-24)

`reduction(argmin: best, best_i)` accumulates the **(value, index)
pair** of the smallest element — `best` (numeric, `mut`) holds the value
and `best_i` (`usize`, `mut`) the index of its first occurrence. The
body updates both together:

```freshet
parfor (i in 0..n) [reduction(argmin: best, best_i)] {
    let v: f64 = f(i);
    if (v < best) { best = v; best_i = i; }
}
```

* The combine is lexicographic: a strictly better value wins; a **tie**
  resolves to the **smaller index** — the first occurrence in iteration
  order. The tie rule is what makes the result *stable* ("where is the
  largest density change?" answers the same cell every time).
* The neutral element is `(+inf, 0)` for `argmin` and `(-inf, 0)` for
  `argmax`; an iteration whose value ties the neutral still records its
  index.
* Under `@reproducible` the pair combine is bitwise-deterministic for
  any thread count (the fixed-block partition fixes the partial set and
  order).
* NaN: `argmin`/`argmax` compare with `fcmp olt`/`ogt` — **a NaN
  operand never wins** (all ordered comparisons against NaN are false),
  so a NaN element is skipped exactly like the scalar `min`/`max`
  reductions below skip theirs.

## `@reproducible` (fsht-01:01-04.02.03)

```
@reproducible parfor (i in 0..n) [reduction(+: acc)] { ... }
```

requests a **deterministic** parallel reduction: the range is partitioned
into fixed blocks (the `chunk:` clause, else 8192) independent of the
worker count; every partial is computed in strict IEEE-754 order (the
accumulator chain is never reassociated or vectorised); partials combine
in ascending block order with strict-FP adds. The result is
bitwise-identical for any `FRT_THREADS` / affinity / scheduler on the same
binary. `min`/`max` are included. Without the flag, reductions may use
fast-math reassociation and thread-count-derived chunking — faster, but
the float result can differ between runs.

## Nesting

* **Rectangular nesting** (inner bounds independent of the outer var, no
  conflicting reductions): the compiler collapses — the inner loop is
  serialised inside the outer chunk function, the whole nested space runs
  in one parallel region and the inner loop vectorises.
* **Dynamic nesting**: the chunk function itself dispatches; inner
  chunks are stealable tasks in the global pool. The caller helps until
  its region drains — no thread ever blocks on a region, so nesting
  cannot deadlock.

## `break`/`continue` inside `parfor` (lane-local)

`continue;` skips the rest of the current iteration; `break;` stops the
**current chunk's** remaining iterations — other chunks are unaffected.
Neither terminates the whole region: iterations already dispatched
elsewhere still run. Reduction accumulators observed by a chunk that
broke early still combine. Use a flag + `if` when global termination is
intended. Nested `for`/`while` loops inside the body bind
`break`/`continue` to themselves as usual.

## Clauses and intrinsics

`threads:8`, `chunk:4096`, `affinity:close` (large contiguous ranges,
cache-friendly) and `affinity:spread` (~8T small interleaved ranges
spreading hot lines across cores) are advisory scheduling knobs.
`freshet.threads()` reports the pool size.

## Conformance requirements

The chunked execution model, the `F0307` race rejection for captured
scalar writes, reduction semantics with their init-value diagnostics, and
`@reproducible`'s bitwise thread-count independence are MUST-level.
Lane-local `break`/`continue` is MUST-level. Affinity semantics are
SHOULD-level (best-effort placement). Parallelism is limited to `parfor`
data parallelism in fsht-01:01 — task-level concurrency, atomics and
synchronisation primitives are future work recorded in the registry.

## Proposals (fsht-03:04 candidates — NOT normative; identifiers pending)

The 2026-11-24 TopOpt preparation document proposes, and the Penstock
reference implementation does NOT yet implement:

* **Multi-index `parfor`.** `parfor (k, j) in (0..nz, 0..ny)` — a
  multi-index loop form over rectangular index spaces with specified
  collapse behaviour (one parallel region, the inner dimension unit
  stride, the whole space enumerated in row-major order). Pairs with
  the rank-generic grid view (ch. 7) so 3D indexing stops being
  hand-rolled arithmetic. Interim: rank-2/3 accessors over a linear
  `parfor` are already a library (Penstock `modules/view.fsht`).
* **`tile:` clause.** `parfor ... [tile: 32]` — cache blocking: the
  iteration space is traversed in `tile`-sized hyper-rectangles with
  defined interaction with `collapse` (tiles are logical, collapse
  still merges rectangular nests) and `@reproducible` (fixed-block
  tiling keeps the block partition a pure function of the range, so
  reduction combine order is unchanged).
* **Array and custom-combiner reductions** (`reduction(+: a[0..n])`,
  Welford/Chan `(count, mean, M2)` merging) and **`split_mut`/
  `chunks_mut`** (safe disjoint mutable sub-spans, ch. 24 §8) — see the
  registry drafts.
