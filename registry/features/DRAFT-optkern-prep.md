# Registry DRAFT additions — OptKern proposal (2026-11-24)

**Status of this file: DRAFT.** These entries are the language-surface
proposals prepared in the 2026-11-24 OptKern-Proposal round ("what
Freshet and Penstock need for large-scale compute workloads"). Registry
identifiers are permanent and none are assigned to these proposals yet,
so every entry below carries its **target subset and a proposed
identifier** and MUST be assigned a real identifier by the maintainer
before any of this becomes normative. Items marked
*reference-implementation: Penstock* are already implemented in the
Penstock development tree; the language-level rules below describe what
that implementation does.

## 01 core — function attributes

### [pending] fsht-03:04-01.03.07 — `@fma_contract`

Status: proposed (draft identifier; reference implementation: Penstock)
Spec: ch. 13 (mode table row 3)

Permits floating-point **contraction only** inside the annotated
function: `a*b+c` chains may fuse into one correctly-rounded FMA.
Reassociation, NaN and signed-zero relaxation remain forbidden — the
mode is strictly weaker than `@fastmath`, orthogonal to `@strictfp`
(which still wins outright), and honoured by `@reproducible` regions.
Motivation: the upcoming TopOpt elasticity operator is arithmetic-heavy; strict
FP costs a large factor on FMA hardware and blanket fast-math destroys
reproducibility.

History:
- 2026-11-24 — proposed with the OptKern proposal requirements;
  Penstock implements it (per-instruction `contract` fast-math flag).

## 03 memory — allocation and alignment

### [pending] fsht-03:04-03.01.04 — `try_malloc` (fallible allocation)

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 25 (runtime), ch. 18 surface note

`try_malloc(T, n) -> Option<*T>`: the fallible allocation path. `None`
means the request was refused (exhaustion) — the program recovers, which
is exactly the planned `workspace_requirement`-then-refuse design.
Pairing with the ownership checker: the `Some` payload is
ownership-tracked like a `malloc` result and freed through `free()`.

History:
- 2026-11-24 — proposed; Penstock implements it (frt_try_malloc).

### [pending] fsht-03:04-03.01.05 — `malloc_aligned` + `assume_aligned`

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 25

`malloc_aligned(T, n, A)` — the ownership-tracked allocation with the
caller's alignment promise (compile-time power of two ≥ 16; AVX2 wants
32, AVX-512 and streaming stores 64 — the same reasoning that gives
`soa()` planes 64 bytes). `freshet.assume_aligned(p, A)` asserts an
already-allocated buffer's alignment to the optimiser
(`llvm.assume((p & (A-1)) == 0)`) so vector loops drop peel/remainder
code. `FRT_HUGEPAGE=1` adds the transparent-huge-page hint for large
allocations; **first touch still determines page placement**.

History:
- 2026-11-24 — proposed; Penstock implements both.

## 04 parallelism — parfor strides and reductions

### [pending] fsht-03:04-04.01.03 — `by` stride on parfor ranges

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 12

`parfor (i in a..b by S)` with a compile-time positive constant `S`:
the iteration grid is `a, a+S, ... < b`; chunk boundaries partition the
range so every grid value belongs to exactly one chunk. `by -1` keeps
its historical descending meaning and is now REALLY lowered (the
historical implementation parsed the flag and then ran the region
ascending — a descending parfor silently executed zero iterations).
Eight-colour smoothers are the motivating shape (`i in c..n by 2`).

History:
- 2026-11-24 — proposed + defect fix (the un-lowered `by -1`); Penstock
  implements both.

### [pending] fsht-03:04-04.02.04 — `argmin` / `argmax` reductions

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 12

`reduction(argmin: best, best_i)` accumulates the (value, index) pair
of the extreme element; ties resolve to the smaller index (the first
occurrence in iteration order — the stability rule that makes "where is
the largest density change?" answer the same cell every time). NaN
operands never win (ordered comparisons); `@reproducible` keeps the
pair combine bitwise-deterministic across thread counts.

History:
- 2026-11-24 — proposed; Penstock implements it.

## 05 I/O — positioned and parallel file access

### [pending] fsht-03:04-05.08.02 — positioned I/O and mapped windows

Status: proposed (draft; reference implementation: Penstock runtime)
Spec: ch. 25

Extends registry `fsht-04:01-05.08.01` (mmap-style windows, chunked
ingestion) with the runtime primitives parallel regions need for
billion-voxel checkpoints: `frt_pread`/`frt_pwrite` at absolute offsets
(parfor chunks write disjoint file ranges), `frt_fsync` /
`frt_ftruncate` (durability + preallocation), and read-only/read-write
`mmap` windows (`frt_mmap_ro`/`frt_mmap_rw`/`frt_munmap`). Evidence from
the Freshet-Scientific docs: the FDO run-length writer encodes each
column twice and uses up to 16 bytes of workspace per row (~16 GB for a
billion-row column) — positioned writes remove the double encode.

History:
- 2026-11-24 — proposed; the Penstock runtime implements the
  primitives (extern fn surface); the stdlib spelling follows the
  registry decision.

## 08 numeric semantics — FP modes and exact FMA

### [pending] fsht-03:04-08.02.03 — the `fma` builtin

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 13

`fma(a, b, c)` computes a·b+c with a **single rounding** in every FP
mode (it lowers to `llvm.fma`, exact and deterministic) — the
mode-independent spelling the ch. 13 table's contract-only row
complements. `@reproducible` regions keep it bit-identical across
thread counts.

History:
- 2026-11-24 — proposed; Penstock implements it.

### [pending] fsht-03:04-08.02.04 — `min`/`max` NaN and ±0 semantics (correction of the spelling assumption)

Status: proposed (draft; defect documentation)
Spec: ch. 13

Documents what the operations always computed: the scalar `fmin`/`fmax`
builtins and the `min`/`max` reductions are IEEE-754 `minNum`/`maxNum`
(LLVM `llvm.minnum`/`llvm.maxnum`, the spelling that exists on **every**
LLVM 19–23). Quiet NaN operands lose to numbers; `min(-0.0, +0.0)` may
return either zero. The historical compiler comment believed LLVM 20+
renamed the intrinsic to `llvm.fmin`/`llvm.fmax` — those identifiers do
not exist as intrinsics and linked as unresolved symbols (the
Freshet-Scientific 0.2.1/0.3.0 link failure); the Penstock fix emits
`minnum`/`maxnum` on the whole matrix, and this entry records the
semantics so the workarounds (the serial `max_f64`) can retire.

History:
- 2026-11-24 — correction + documentation.

## 10 toolchain — observability and dispatch

### [pending] fsht-03:04-10.06.01 — numerical profiling report (measured)

Status: in development (reference implementation: Penstock)
Spec: ch. 25

Per-parfor-region **measured** bytes/s and FLOP/s: the runtime timing
file v2 carries measured wall time, iteration counts and (under
`FRT_PERF=1`, where the PMU allows) per-thread hardware-counter
aggregates; the compiler's static per-iteration flops/bytes census
supplies the model half; the report labels every number with where it
came from (`[static]`/`[backend]`/`[runtime]`/`[hw]` — never mixed).
A roofline summary compares achieved rates against the bundled
machine-profile microbenchmark (`tools/machine_profile.c`: STREAM-style
triad + FMA peak).

History:
- 2026-11-24 — implemented in the Penstock development tree.

### [pending] fsht-03:04-10.03.03 — `--march-levels` (one artefact, many machines)

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 25

`--march-levels=x86-64-v3,x86-64-v4`: every parfor chunk function (the
hot kernels) is emitted once per ISA rung plus a baseline version, and
dispatched through an ifunc resolver backed by the runtime's CPUID
ladder probe; the module-level `-march` becomes the first (baseline)
entry so all non-versioned code runs on the weakest machine. The chosen
level is named in `--report`.

History:
- 2026-11-24 — proposed; Penstock implements it.

### [pending] fsht-03:04-10.06.02 — vectorisation verdicts

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 19 (report surface)

A stable per-kernel verdict: the backend optimisation record's
loop-vectorize remarks are correlated back to the parfor region registry
(chunk fn ↔ fn:line) and every region reports VECTORIZED / NOT VECTORIZED
with the backend's own missed reason and the source line. `@hpc_strict`
(the existing per-fn flag) / `--strict-performance` make a NOT-VECTORIZED
verdict a hard error (F0930) instead of a table row.

History:
- 2026-11-24 — proposed; Penstock implements the verdict table.

## 02 data types — views and narrowing

### [pending] fsht-03:04-02.04.02 — rank-generic grid views (`view` module)

Status: proposed (draft; reference implementation: Penstock stdlib)
Spec: ch. 7 (library section)

`View<T, const R: usize>` { data, shape, strides } over an existing
span; row-major construction guarantees the unit-stride inner dimension;
`view_at*`/`view_set*` accessors, `view_plane` slicing and
`view_interior*` halo-stripped sub-views alias the parent storage
without copies. Indexing sugar awaits operator overloading
(`fsht-04:01-01.05.01`); until then the accessor functions are the
surface.

History:
- 2026-11-24 — proposed; Penstock `modules/view.fsht`.

### [pending] fsht-03:04-02.09.03 — `narrow_cast` (intentional narrowing)

Status: proposed (draft; reference implementation: Penstock)
Spec: ch. 2 (numeric semantics)

`narrow_cast(x)` — the explicit intentional narrowing cast: the plain
`as` conversion with the F0211 warning silent, destination resolved
from the context. Mixed-precision code (f64 compute, f32 storage) stops
being warning noise.

History:
- 2026-11-24 — proposed; Penstock implements it.

## Machine query

### [pending] fsht-03:04-03.05.01 — the machine-profile query surface

Status: proposed (draft; reference implementation: Penstock runtime)
Spec: ch. 25

The `machine` module / `freshet.machine_*` intrinsics: physical cores,
logical threads, SMT, NUMA nodes, L1D/L2/L3 bytes, page size, total and
available RAM — the values the planned machine-profile file and
workspace_requirement refusal gate on. 0 is "unknown on this platform"
(the ch. 25 rule: a query never aborts a program).

History:
- 2026-11-24 — proposed; Penstock implements it.

## Deferrals (unchanged)

`fsht-04:01-08.03.01` (portable SIMD types — now backed by implemented
libfsh native backends on x86/ARM, awaiting the language-surface
decision), associated types + generic traits (ch. 21 §6 deferral),
`split_mut`/`chunks_mut` (ch. 24 §8 deferral), array/custom-combiner
reductions, `f16`/`bf16`. None of these gained language surface from
this preparation round.
