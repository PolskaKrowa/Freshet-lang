# 07 — modules & FFI features (fsht-03:03)

### fsht-01:01-07.01.01 — modules and visibility

Status: normative. Spec: [ch. 16](../../spec/16-modules.md)

`module`/`import`/`pub`; private by default; qualified names
(`mod::item`); importing is a language-level dependency, never textual
inclusion; `F0004` for missing/private/ambiguous imports and cycles.

History:
- fsht-01:01 — first standardised.

### fsht-01:01-07.01.02 — multi-file compilation

Status: normative. Spec: [ch. 16](../../spec/16-modules.md)

`penstock main.fsht util.fsht` — every `.fsht` argument is a module of
one program (first is the entry); internal symbol disambiguation
`u_<module>$<name>` only on collisions; C-ABI names preserved for
`main`/`export fn`/`extern fn`.

History:
- fsht-01:01 — first standardised.

### fsht-01:01-07.01.03 — project manifest

Status: normative (reference implementation). Spec: [ch. 16](../../spec/16-modules.md)

`penstock build [dir]` with `penstock.toml` (`[project]/[target]/
[build]/[link]/[modules]`), whole-program content-hash dependency cache.

History:
- fsht-01:01 — first standardised.

### fsht-01:01-07.02.01 — function pointers

Status: normative. Spec: [ch. 17](../../spec/17-ffi.md)

First-class pointer-sized `fn(P...) -> R` values; name coercion;
reassignable slots; indirect calls type-checked; unknown effects →
`F0307` inside parfor, forbidden in `@pure`.

History:
- fsht-01:01 — first standardised.

### fsht-01:01-07.02.02 — C callbacks and extern linkage

Status: normative. Spec: [ch. 17](../../spec/17-ffi.md)

`extern fn` with fn-pointer parameters gives the C callback ABI
(Freshet functions run as `qsort` comparators); `export fn` keeps exact
C symbols; string literals NUL-terminated for interop.

History:
- fsht-01:01 — first standardised.

### fsht-04:01-07.03.01 — variadic `extern fn`

Status: proposed (not scheduled).

Better C interoperability (e.g. `printf`-family); out of scope in
fsht-01:01, recorded here so the boundary is explicit.

### fsht-04:01-07.04.01 — automatic C header generation

Status: in development (first cut implemented, target fsht-04:01). Spec:
[ch. 17](../../spec/17-ffi.md) (the deferral note records the in-development
first cut).
Reference implementation: Penstock 0.1.0-INDEV (conformance:
`tests/pos_c_header.fsht`, the `--emit-c-header` symbol/prototype checks and
the generated-header-as-valid-C consumer compile in `tests/run.sh`).

Easier library interoperability: generate C headers from Freshet
`export fn` declarations; bindings used to be declared, not generated.

**Implemented first cut (Penstock, pre-ratification):**
`penstock --emit-c-header[=<file>]` (automatic `<stem>.h` naming when the
flag is bare) writes a header mirroring the emitted ABI: `export fn`
prototypes with C scalar parameter/return types, struct bodies with their
C layout, tagged-union enums as `{ tag, payload }`, `{ ptr, len }` pair
typedefs for `Span<T>` (`fsh_span_T`), and by-address aggregate
parameters. The header is emitted from the typed AST (the SOURCE
surface, not the optimiser's view) and is itself valid C — the
conformance compiles a consumer that references every exported symbol.
Ratification promotes the design to normative with a spec chapter; until
then the capability is a reference-compiler preview.

History:
- fsht-04:01 (proposed) — first proposed (out of fsht-01:01 scope,
  recorded so the boundary is explicit).
- fsht-04:01 (accepted, checklist audit 2026-11-22) — moved onto the
  fsht-04 track by the maintainer's 28-item checklist review: the
  reference compiler was to implement it ahead of ratification.
- fsht-04:01 (in development) — first cut implemented in Penstock
  0.1.0-INDEV per the surface above, with conformance in the compiler
  tree's regression suite.

### fsht-04:02-10.05.01 — package manager

Status: deferred (target fsht-04:02 at the earliest).

External library distribution. NOTE (maintainer): the registry package
requires a custom webserver for package hosting, which the maintainer
will manage personally — the feature is deferred until that
infrastructure exists, not for language-design reasons.
