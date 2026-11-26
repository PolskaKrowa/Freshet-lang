# 07 — Arrays, spans & SoA (normative in fsht-01:01)

## Fixed-size arrays `[T; N]` (fsht-01:01-02.03.01)

```ebnf
array_type    ::= "[" type ";" int_literal "]"
array_literal ::= "[" expr { "," expr } "]"
```

* The length is part of the type; `sizeof([T; N]) = N * sizeof(T)`.
* `.len` is a **compile-time constant** (`a.len`).
* Arrays are values: assignment and parameter passing copy (`memcpy`),
  the callee sees its own copy.
* Constant indices outside `0..N-1` are `F0212` at compile time;
  non-constant indices are bounds-checked in checked builds and trap
  otherwise; a proven-safe index is never checked.
* An array literal adopts its annotation; without one it is inferred from
  its elements. Nesting (`[[i64; 2]; 2]`), arrays of structs and
  arrays-in-structs are all valid.

## Spans `Span<T>` (fsht-01:01-02.04.01)

```ebnf
span_ctor ::= "span" "(" expr "," expr ")" | "span" "(" identifier ")"
slice     ::= postfix "[" expr ".." expr "]"
span_ops  ::= identifier "." ("len" | "ptr") | identifier "[" expr "]"
```

* A span is a borrowed `(ptr, len)` pair passed **by value** — the
  signature carries the valid range instead of a separate count argument.
* `span(p, n)` views raw memory; `span(arr)` views a fixed array;
  `v[a..b]` is a sub-view with **no copy**.
* Indexing is bounds-checked in checked builds; slicing validates
  `0 <= a <= b <= len`.
* Mutation through a span writes the underlying storage;
  `borrowed` parameters (chapter 03) make view read-onlyness a checked
  contract. `v.ptr` hands the raw pointer out (FFI).

## SoA arrays `soa(S)` (fsht-01:01-02.05.01)

```ebnf
soa_type  ::= "soa" "(" struct_type ")"
soa_ctor ::= "soa_new" "(" struct_type "," expr ")"
soa_free  ::= "soa_free" "(" expr ")"
soa_len   ::= "soa_len" "(" expr ")"
```

* A `soa(S)` value is a descriptor handle:
  `{ i32 nf, i64 n, ptr planes[nf] }` — one 64-byte-aligned plane per
  field of S.
* `s[i].f` lowers to `planes[f_idx][i]` — **unit-stride** loads that
  vectorise; nested field paths (`s[i].f.g`) resolve the inner struct's
  plane.
* Access shape is identical to AoS source — `b[i].x = 1.0` — which is the
  point: switching `malloc(Body, n)` to `soa_new(Body, n)` changes only
  the declaration and the free call.

The AoS→SoA advisories and the provably-safe automatic transform are
compiler capabilities documented in chapter 15/19 (`F0408`, `F0903`);
the `soa(S)` language surface above is what the standard fixes.

## Conformance requirements

Array value semantics, compile-time `.len`, checked-build bounds rules,
span `(ptr, len)` pair semantics, slicing validation and the SoA plane
addressing are MUST-level. The descriptor's exact field layout
(`{i32 nf, i64 n, ptr planes}`) is normative for interop with the runtime
C ABI (libfsh).

## Rank-generic grid views (fsht-03:04, 2026-11-24 — library surface)

`Span<T>` is one-dimensional and contiguous by design (chapter 7); every
3D index in grid codes is otherwise hand-rolled arithmetic
(`row * (nx + 1) + col`). The **`view` module** (Penstock
`modules/view.fsht`) adds the library-level grid view the TopOpt class
of workloads needs:

```freshet
pub struct View<T, const R: usize> {
    data: Span<T>,
    shape: [usize; R],
    strides: [usize; R],
}
```

* `view_new2/3` construct **row-major** views over an existing span —
  the inner dimension is **unit stride** (the vectorisable one), and the
  accessors are a single multiplication chain, so bounds-check
  elimination can see through them (the `F0402`/`F0403` stride-quality
  diagnostics keep applying to the underlying span arithmetic).
* `view_at1/2/3` / `view_set1/2/3` are the accessors; `view_plane` takes
  a 2D slice along axis 0 of a 3D view (no copy — aliasing the parent's
  storage); `view_interior2/3` strip `pad` halo cells from every axis
  (a sub-view, deliberately non-contiguous).
* Indexing sugar (`v[i, j, k]`) requires operator overloading (registry
  `fsht-04:01-01.05.01`, not scheduled) — until then the accessor
  functions ARE the surface, as the registry entry records.

The multi-index loop form that pairs with views
(`parfor (k, j) in (0..nz, 0..ny)`) is a chapter 12 proposal, not yet
normative.
