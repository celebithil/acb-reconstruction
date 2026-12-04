# port/v0_ac — the AC.C kernel (1994) in readable C

The **step-0** port: the whole associative-coding kernel of `AC.C` ("Monitor"
8/94) — analogy funnel, arithmetic coder, and the 7 assembler routines of
`AC_ASM.ASM` rewritten in C. It is the *kernel* only; the archiver container
(CLI, catalogue, version gate) starts at `port/v101a_acb`.

| | |
|---|---|
| Canonical build | `make -C port/v0_ac ac` — **`gcc -m32` only** |
| Other builds | `ac-clang` (clang −m32), `ac-16`, `ac-64`, `ac-64-clang` — non-canonical |
| Pin | **none** — step 0 has no release anchor; the gate builds its own variants |
| Gate | the step-0 comparison gate — **49 passed, 0 failed** |

**The canonical build is 32-bit and only 32-bit.** The 64-bit build matches on
"abundant" data and diverges on adversarial data (all-zeros: 88 B vs 89 B), so it
does not participate in any comparison — see "Acceptance criterion of a step"
in [`../../CONTRIBUTING.md`](../../CONTRIBUTING.md).

`raw/` keeps the original 1994 sources verbatim (`AC.orig.c`, `AC_ASM.orig.asm`); `ref/`
holds the `.Z` reference archives the gate compares against. The 1994 identifiers
stay in the trailing comments and the `snake_case` renames follow
[`docs/NAMING.md`](../../docs/NAMING.md) §1 (rule 6 there is the byte-identity
test); the kernel itself is described in [`ALGORITHM.md`](ALGORITHM.md).

`ac` and its siblings are build products and are **not tracked**
(`.gitignore`: `port/*/ac`, `port/*/ac-*`).
