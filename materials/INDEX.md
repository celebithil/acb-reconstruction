# Materials index

> Paths in §1–§4 name the **donor archive layout** of the original distribution, not
> repository paths; the files themselves live under `materials/` (see
> [`materials/README.md`](README.md) for what each directory holds).

Goal: a bit-for-bit reimplementation of **ACB.EXE v2.00c** (Buyanovsky; banner date 04.25.1997) in C.

## 1. Original binaries (the RE/test references)

| Version | Date | Size | Location | md5 |
|---|---|---|---|---|
| 1.01a | 1995-03-09 | 55525 | `zips/ACB.ver.1.01a.English/ACB.EXE` | f5561564… |
| 1.02c (AC.EXE?) | 1995-04-12 | 54945 | `rars/ACB/102C/ACB.EXE` | 2779810d… |
| 1.08b | 1995-06-30 | 68833 | `zips/1.08b/ACB.EXE` | 5bdce4da… |
| 1.13b | 1995-08-22 | 70289 | `zips/ACB.ver.1.13b.English/ACB.EXE` | 48e39381… |
| 1.17a | 1996-02-15 | 71041 | `zips/ACB.ver.1.17a.English/ACB.EXE` = `rars/ACB/117A/` | bf36f564… |
| 1.23c | 1996-06-23 | 72577 | `rars/ACB/123C/ACB.EXE` | `80518b49a667f3eab4d81a37b7e51248` |
| 1.29b | 1996-11-30 | 71817 | `exe/1.29b/ACB.EXE` | b8a8a87d… |
| **2.00c (the goal)** | 1997-04-25 | 71849 | root `../ACB.EXE` = `zips/ACB.ver.2.00c.English/` = `rars/ACB/200C/` | 277af972… |

All EXEs are MZ (a 16-bit stub + the Doug Huffman DPMI/VCPI extender + 32-bit flat code).

## 2. The v1.02c kernel sources (the "Rosetta stone")

- `rars/AC.C` — the algorithm kernel (Symantec C++ 6.1, `SC -mx`): the suffix-array
 dictionary (`Find`, `F_Cmp`, `InsPtr`, `StrFrcL`), the bit comparison (`BitCmpLn`),
 the arithmetic coder (`CodAH`, `WriteEnd`, `BND Bp`), CRC, the analogy-funnel
 weights (`EVR`, `EVRFB`), the constants LTC=256, MaxLen=256, Wight=2048,
 STC=2048, STL=1024, LSDEF32=262144.
- `rars/AC_ASM.ASM` — the assembly functions: `Dvc`, `Dvd`, `Log2int`, `Log2ie`,
 `SetBit`, `GetBit`, `memmove4`.
- Duplicates: `rars/ac_src/` (from the nested `ACB/AC_SRC.RAR`) — the md5s agree.

## 3. Buyanovsky's documents

- `rars/ACB/AC_ST_EN.DOC` (2000, 48937 B) and `rars/AC_ST_EN.DOC` (1995, 36767 B) —
 the article "Research Method of Pseudostochastic Systems" (RTF); the text:
 `docs/rtf/AC_ST_EN_2000.txt`, `docs/rtf/AC_ST_EN_1995.txt`.
 The theory: the data ring, pointers, the index, the "funnel of analogies", the
 reliability criteria, lemmas 1–3.
- `zips/ACB.ver.2.00c (full).English/README.TXT` — the commands, the limits (4096
 files, title ≤256 KB, file ≤64 MB, volumes `*.00b…*.acb`, EP +3.2%, password <17),
 the trainable channel (the context stabilizes against a ~1671 KB background).
- `zips/ACB.ver.1.17a.English/TECHNIQ.TXT` — the LZ/PPM/DMC/ACB classification,
 comparative tests.
- `zips/ACB.ver.1.13b.English/ACB.TXT`, `RESUME.TXT`, `zips/ACB.ver.1.01a.English/ACB.LET`.
- `rars/ACB/ACB.HTM`, `rars/ACB/ZIP2ACB.BAT`.

## 4. Third-party descriptions of the algorithm

- `docs/31762104215700.txt` — **Lambert, MSc thesis, Montana State, 1999**:
 "Implementing ACB data compression" — the most detailed analysis of the method.
- `docs/valacmic_2011dipl.txt` — **Valach, diploma thesis, CTU Prague, 2011**: an
 efficient implementation (suffix tree/suffix array/B+tree), a survey of
 implementations (Cerman 2003, Děcký 2006, Šimek 2009).
- `docs/MI-KOD-09-ACB-4.txt` — Holub's slides: the triples (d,l,a), the
 "swiss miss is missing" example.
- `docs/acb.txt` — Skopal (DATESO'02): contexts/contents, ACB for text search.
- `docs/acb_cz_pages/page-*.png` — **Cerman, 2003** (a scan without a text layer,
 42 pages); the original — `papers/acb_cz.pdf`.
- `cosci/COSCI 170a - Information Theory.htm`, `cosci/cosci170.htm`,
  `cosci/acbref.htm` — the course page.

The original PDFs of the third-party works live in `papers/`:
`papers/31762104215700.pdf` (Lambert), `papers/MI-KOD-09-ACB-4.pdf` (Holub),
`papers/acb.pdf` (Skopal), `papers/acb_cz.pdf` (Cerman) and `papers/valach.pdf`
+ `papers/valacmic_2011dipl.pdf` (Valach).

## 5. Correspondence (CP866 → UTF-8)

- `uu/ACB.UU.utf8.txt` — V. Yoockin, Fido, 29.06.1997: a description of the
 **bit version of ACB** from the "Monitor 8/94" journal (prehistory/predictors,
 the funnel depth ≤2048, etc.).
- `uu/GB.UU.utf8.txt` — Buyanovsky's FAQ: "the law of conservation of information".

## 5a. The original publication (Monitor 8/94)

- `docs/monitor94/p12…p21.png` — the article "Associative coding"
 (Russian: «Ассоциативное кодирование»), G. Buyanovsky, pp. 10–19 = PDF pages
 12–21; page renders of the article (scale=100).
- The article's listings = AC.C/AC_ASM.ASM (textually identical to v1.02c).

## 5b. The v0 stands

Two step-0 stands — demonstration exhibits of rung 0; the compiler cargo
(Symantec BIN/LIB) is excluded on licence grounds:

- `v0_dos/` — a cross-build of the same source with Watcom 2.0 (DOS16 `huge`):
 `ac.c` + `ac_asm_shim.c` (the 7 asm procedures rewritten in C), the licence
 header patches `owincl_patches/`, the DOSBox configs, the guest snapshots,
 the corpus + the references `ref/`. Build/run — step by step in `BUILD.md`.
- `v0_symc/` — the same 1994 source built with its real compiler
 Symantec C++ 6.1 under FreeDOS/QEMU: `AC.C` + `AC_ASM.ASM`, the guest
 build BAT scripts, 76 headers `INCLUDE/`, the QEMU drivers `qemu/*.sh`,
 the `ow32/` experiment (the 32-bit DOS/32A path) and a README stating what
 the stand establishes. BIN/ (24 files) and LIB/ (11 files) are excluded
 (licence), but their composition and role are described in
 [`README.md`](v0_symc/README.md) / [`BUILD.md`](v0_symc/BUILD.md).

The 1994 test-corpus inputs are not part of the tree: `v0_dos/corpus/` and
`v0_symc/CORPUS/` carry the link record `CORPUS.md` (the md5/sizes of the 1994
legacy four + a link to the main corpus
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`). The
reference outputs `ref/*.ac`/`ref/*.log` are committed. The run of the whole
main corpus on every port — in [`docs/CORPUS_RUNS.md`](../docs/CORPUS_RUNS.md).

## 5c. Running and emulation

- [`EMULATION.md`](EMULATION.md) — how to *run* the material: which binary runs under
 QEMU and which under DOSBox (measured, with the failures named), how the FAT images are
 built with mtools, how a run is driven and its output pulled back, the three rules that
 decide byte-equality (8.3 name, pinned mtime + `mcopy -m`, rung's format id), and the
 exact md5 every step must reproduce. The 32-bit natives do not run under the DOSBox
 builds measured; QEMU is the proven path for them.

## 6. Checksums

- [`MANIFEST.md5`](MANIFEST.md5) — the md5s of the live data files of the
 catalog: **334 live** rows. It covers every tracked file under `materials/`
 except [`README.md`](README.md) and `MANIFEST.md5` itself: 336 tracked files
 against 334 live manifest rows.
> The donor archive also carried `md5_source_files.txt` and `md5_manifest.txt`;
> their content is covered by the rows above.

## The reference runs

The reference runs were made under **QEMU + FreeDOS** (the 32-bit native does not
start under the DOSBox builds measured, see [`EMULATION.md`](EMULATION.md) §5.3);
the corpus × modes work is recorded in [`docs/CORPUS_RUNS.md`](../docs/CORPUS_RUNS.md) and in the
native-oracle per-rung captures.
