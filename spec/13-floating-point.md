# 13 — The floating-point contract (normative in fsht-01:01)

## The default is strict

Freshet's default floating-point semantics are **strict, IEEE-754-like
per operation**: no reassociation, no contraction (FMA), NaN and signed
zero preserved. Fast-math is an explicit opt-in for the HPC throughput
workflow. This is a *language-level contract*, not an optimiser hint — it
affects program correctness, not just performance.

```ebnf
fp_mode ::= "strict" (default) | "@strictfp" | "@fastmath" | "--fast-math"
```

| mode | spelling | effect |
|---|---|---|
| strict | (default, no annotation) | every operation matches the IEEE-754 reference for its type; reductions are bit-reproducible |
| strict-FP | `@strictfp` on the fn | the same per-operation semantics plus the strict rounding-environment attribute |
| contract-only | `@fma_contract` on the fn (fsht-03:04, 2026-11-24) | contraction ONLY: `a*b+c` chains may fuse into one correctly-rounded FMA; **no** reassociation, **no** NaN or signed-zero relaxation, every other operation strict |
| fast-math | `@fastmath` on the fn, or `--fast-math` build-wide | reassociation, contraction and NaN/signed-zero relaxation are permitted; reduction order may vary run to run |

## Consequential rules

* The mode is **per-function**; one program may mix strict and fast-math
  functions. `@strictfp` always wins over `@fastmath` on the same
  function.
* `sin/cos/tan/log2/log10` call libm under the strict default (their
  errno-visible memory is not hidden behind an intrinsic) and lower to
  LLVM intrinsics (vectorisable) only under fast-math; `--veclib=libmvec`
  replaces them with vector routines.
* FMA contraction happens **only** under fast-math — or under
  `@fma_contract`, which grants contraction alone (the third row above).
  The explicit `fma(a, b, c)` builtin (fsht-03:04, 2026-11-24) is
  always available and is **mode-independent**: it computes
  a·b+c with a SINGLE rounding in every mode, including strict
  (it lowers to the exact `llvm.fma`), so an arithmetic-heavy kernel can
  buy the FMA speed-up without giving up strict semantics anywhere
  else. `@reproducible` regions keep it bit-identical across thread
  counts.
* `@fma_contract` and `@strictfp` together: `@strictfp` wins outright.
* `@reproducible` regions (chapter 12) override fast-math for the
  reduction: strict order, bitwise thread-count independence.

## `fmin` / `fmax` and min/max reductions: NaN and ±0 (fsht-03:04, 2026-11-24)

The scalar `fmin(a, b)` / `fmax(a, b)` builtins and the
`reduction(min:)` / `reduction(max:)` clauses compute the **IEEE-754
`minNum`/`maxNum`** operation (the LLVM `llvm.minnum`/`llvm.maxnum`
intrinsic spelling, stable across the whole supported backend matrix):

* **Quiet NaN operands lose to numbers**: `fmin(NaN, x) == x` for every
  finite `x` (and `fmax` likewise); `fmin(NaN, NaN) == NaN`.
* A reduction over a span containing NaNs therefore skips them, exactly
  like a serial `if (v < best) { best = v; }` loop does; an all-NaN
  span reduces to NaN.
* **Signed zero**: `min(-0.0, +0.0)` may return either zero (the
  operation is permitted to treat them as equal); programs that depend on
  the sign of a zero extremum must compare with `f64::bits`-style
  inspection rather than on `min`'s choice. All other pairs are exact.
* The reductions' neutral elements are `+inf` (min) and `-inf` (max).

## Conformance requirements

MUST-level: the strict default with no reassociation/contraction, the
per-function opt-in family, `@strictfp` precedence, and configuration
equivalence — a conforming compiler's optimisation passes must not change
FP-observable output between build modes unless the source opted into
`@fastmath`/`--fast-math`. The distinction between measured and
guaranteed behaviour is part of this contract: `@reproducible` is a
guarantee; everything about fast-math is documented relaxation.
