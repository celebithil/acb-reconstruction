# Materials — ACB RE provenance collection

This directory collects source materials related to the ACB (Associative Coder of
Buyanovsky) reverse-engineering project: the pinned native binaries, the author's
documents, the third-party papers that describe the method, the 1994 source, the two
step-0 build stands, and the notes on how to run all of it. The tables below pin
each file's size and md5; [`MANIFEST.md5`](MANIFEST.md5) pins the whole tree.

## Layout

```mermaid
flowchart TD
  M["materials/ - provenance collection"]

  M --> EM["EMULATION.md - running, imaging, checks"]
  M --> IDX["INDEX.md - section 5c: running and emulation"]
  M --> READ["README.md - this file"]
  M --> MAN["MANIFEST.md5 - 334 live rows"]

  M --> NAT["native_exe/ - the eight pinned release EXEs"]
  M --> DOCSD["docs/ - the author's collected documentation"]
  M --> V0D["v0_dos/ - 16-bit Watcom rebuild<br/>AC.EXE / DOSBox configs / ref"]
  M --> V0S["v0_symc/ - Symantec C++ 6.1 stand<br/>QEMU drivers / guest build scripts"]
  M --> REST["papers/ / cosci/ / src/"]

  IDX -.->|points to| EM
  READ -.->|points to| EM
  MAN -.->|covers| EM

  classDef new fill:#fff4e5,stroke:#e8710a,color:#5a2b00
  classDef entry fill:#e8f0fe,stroke:#1a73e8,color:#0b2a5b
  class EM new
  class IDX,READ,MAN entry
```

## Running it: [`EMULATION.md`](EMULATION.md)

How to *run* this material rather than read it: which binary starts under QEMU and which
under DOSBox (measured — the eight 32-bit natives run under QEMU and were measured not to
start under the two DOSBox builds), how the FAT images are made with mtools only, how a run
is driven and its output pulled back, the three rules that decide byte-equality (8.3 name,
pinned mtime + `mcopy -m`, the rung's stream-format id), and the exact md5 every step must
reproduce. Both worked examples are end-to-end: the 2.00c native (`bca58a26…`, 312 B) and
the 16-bit `v0_dos` rebuild (`7654a0cd…`), the latter identically in QEMU and in DOSBox.

## papers/

| File | Size | MD5 | Description |
|------|------|-----|-------------|
| `31762104215700.pdf` | 9,814,821 B | `10b8beaa6c908744366e55976261dcab` | M.Sc. thesis: "Implementing Associative Coder of Buyanovsky (ACB) data compression" by Sean Michael Lambert (Montana State University, 1999). Text render at `docs/31762104215700.txt`. © 1999 Sean Michael Lambert. |
| `MI-KOD-09-ACB-4.pdf` | 164,219 B | `e6c44e90f29e1c31a335ea17e649ac40` | Lecture slides: "ACB — Data Compression (MI-KOD), 9. Context Methods III" by Jan Holub (CTU Prague, 2011). Text render at `docs/MI-KOD-09-ACB-4.txt`. © 2011 Jan Holub. |
| `acb.pdf` | 120,959 B | `fc44ffec8a1fc50911dc7502ddfa0979` | Article: "ACB Compression Method and Query Preprocessing in Text Retrieval Systems" by Tomáš Skopal (VŠB-TU Ostrava). Text render at `docs/acb.txt`. |
| `acb_cz.pdf` | 420,841 B | `3e23c3b00d1bcce5734b5cff30b0b553` | Czech-language ACB documentation (Cerman, 2003) — its 42 page renders are at `docs/acb_cz_pages/`. |
| `valach.pdf` | 124,015 B | `77c6fe0194f711b74f295787b0e78332` | Author's abstract of Master's thesis: "Efficient implementation of ACB compression algorithm for ExCom library" by Ing. Michal Valach (CTU Prague, 2011). |
| `valacmic_2011dipl.pdf` | 1,218,095 B | `ad81f1ed066e68d0e64d4adb629d605a` | Full Master's thesis: "Efficient implementation of ACB compression algorithm for ExCom library" by Bc. Michal Valach (CTU Prague, May 2011). Detailed ACB implementation with suffix trees/arrays. CTU Prague, 2011. |

## native_exe/

The canonical committed set of the eight native `ACB.EXE` ladder rungs: one directory per
rung, the rung id in the repo's `v101a...v200c` form, and inside it the binary keeps its
native name `ACB.EXE`. All eight md5/size pairs agree with the ladder column of
[`docs/SPEC.md`](../docs/SPEC.md). Multi-source copies of the same md5 are identities, not
separate files; the committed set lets any gate or capture script address the natives
in-repo.

| File | Size | MD5 | Description |
|------|------|-----|-------------|
| `v101a/ACB.EXE` | 55,525 B | `f5561564b8143c2b5a65f8e7dcd1ca22` | Native rung 1 (ACB 1.01a, 3.09.1995). Shareware ACB © G. Buyanovsky. |
| `v102c/ACB.EXE` | 54,945 B | `2779810d93a14ce78a9ad302701e6e1b` | Native rung 2 (1.02c, 4.12.1995). Shareware ACB © G. Buyanovsky. |
| `v108b/ACB.EXE` | 68,833 B | `5bdce4da443f7a4903c7a63e6af98aaa` | Native rung 3 (1.08b, 6.30.1995); no release distro exists for this version. Shareware ACB © G. Buyanovsky. |
| `v113b/ACB.EXE` | 70,289 B | `48e393819e695ea79b9719d1dcf56b39` | Native rung 4 (1.13b, 8.22.1995). Shareware ACB © G. Buyanovsky. |
| `v117a/ACB.EXE` | 71,041 B | `bf36f564ca0bdfc78832d1a364009b09` | Native rung 5 (1.17a, 2.15.1996). Shareware ACB © G. Buyanovsky. |
| `v123c/ACB.EXE` | 72,577 B | `80518b49a667f3eab4d81a37b7e51248` | Native rung 6 (1.23c, 6.23.1996). Shareware ACB © G. Buyanovsky. |
| `v129b/ACB.EXE` | 71,817 B | `b8a8a87d3983356691b135b3ac1d3720` | Native rung 7 (1.29b, 11.30.1996), a bare MZ/DPMI drop with no docs. Shareware ACB © G. Buyanovsky. |
| `v200c/ACB.EXE` | 71,849 B | `277af97270a9394a833879e6b4f26821` | Native rung 8 (2.00c, 4.25.1997) — the target of the reconstruction. Shareware ACB v2.00c English (Apr 2008), © G. Buyanovsky. |

## cosci/

| File | Size | MD5 | Description |
|------|------|-----|-------------|
| `COSCI 170a - Information Theory.htm` | 76,274 B | `784689798339da4f8575bd88f5760321` | Saved web page: COSCI 170a - Information Theory course material (Brandeis University) — archived course page on information theory (the mathematical foundation of arithmetic coding / ACB). Filename and `_files/` sibling tree use the ASCII spelling; the page body keeps 13 U+FFFD bytes where the cp1252 specials were lost by the browser save. |
| `cosci170.htm` | 31,712 B | `46cf1a04518a4f27383898058eac0e36` | Word-97 save of the same cosci course page (Prof. Martin Cohn): the student ACB paper "The "ACB" Algorithm - FINAL" with the six figures referenced as sibling `Image1.gif`...`Image6.gif`; charset windows-1252 (no `charset` deviation), title carries the cp1252 en dash (0x96). |
| `acbref.htm` | 22,998 B | `07f6aca4115618d72d5e06c2c470d0c8` | "Some One Else's Site - ACB Reference Material" — the 1999 ACB reference-web collection of Sean Lambert (cs.montana.edu), author of the M.Sc. thesis at `papers/` (no images, us-ascii). |
| `Image1.gif` | 6,619 B | `d91965aeaa21fc42258b5951047218e5` | Figure 1 of `cosci170.htm` (sibling reference `SRC="Image1.gif"`); md5-identical to the save-tree copy `COSCI 170a ..._files/Image1.gif`. |
| `Image2.gif` | 5,745 B | `60537dfae14c2a7978de0a7f346bddff` | Figure 2 of `cosci170.htm` (sibling reference `SRC="Image2.gif"`); md5-identical to the save-tree copy `COSCI 170a ..._files/Image2.gif`. |
| `Image3.gif` | 6,032 B | `88b68e26a562f98fa869c068f028460d` | Figure 3 of `cosci170.htm` (sibling reference `SRC="Image3.gif"`); md5-identical to the save-tree copy `COSCI 170a ..._files/Image3.gif`. |
| `Image4.gif` | 5,145 B | `e3ee3ade7721adabbacc2c19d9463357` | Figure 4 of `cosci170.htm` (sibling reference `SRC="Image4.gif"`); md5-identical to the save-tree copy `COSCI 170a ..._files/Image4.gif`. |
| `Image5.gif` | 5,597 B | `40f989aaf285517e106eb7fe598fddfa` | Figure 5 of `cosci170.htm` (sibling reference `SRC="Image5.gif"`); md5-identical to the save-tree copy `COSCI 170a ..._files/Image5.gif`. |
| `Image6.gif` | 5,499 B | `dc4d6e9c300fd0bb74cec9f0a6a54146` | Figure 6 of `cosci170.htm` (sibling reference `SRC="Image6.gif"`); md5-identical to the save-tree copy `COSCI 170a ..._files/Image6.gif`. |

The six sibling GIFs are md5-identical to the tracked save-tree copies in
`COSCI 170a ..._files/`, so one image set serves both saves.

### Readable PDF renders

Single-file PDFs printed from the bit-exact htm sources above; the htm originals (and the
big save with its `_files/` tree) are the untouched evidence layer.

| PDF | Rendered from | Source MD5 | Images | Pages | Size | MD5 |
|-----|---------------|------------|--------|-------|------|-----|
| `cosci170.pdf` | `cosci170.htm` (the pristine Word-97 donor save) | `46cf1a04518a4f27383898058eac0e36` | 6 | 11 | 185,893 B | `38eed50ad97015130c2006ce67838eac` |
| `acbref.pdf` | `acbref.htm` | `07f6aca4115618d72d5e06c2c470d0c8` | 0 | 9 | 90,613 B | `292d7c5a18e76ec4a892e09a69c51d21` |

Renderer: `google-chrome-stable 157.0.8103.38 headless`, flags `--headless
--no-sandbox --disable-gpu --user-data-dir=<scratch> --no-pdf-header-footer --print-to-pdf`
(letter pages; no date/URL header). The `cosci170.pdf` title carries the proper en dash
(«COSCI 170a – Information Theory») — the pristine save holds it as the cp1252 byte 0x96,
which the renderer resolves correctly. Printing landmines for this Chrome:
`--blink-settings=scriptEnabled=false` silently produces NO file; one transient launch
printed the New-Tab page instead of the target file (a fresh-profile re-render of the same
command reproduced the correct page — the committed numbers come from the clean run). The
big browser save was not separately rendered: its text layer was diffed against the
pristine-save render and proved the same body — one PDF covers both saves.

## src/ — the step-0 donor set

Bit-exact copies of the step-0 materials: the Rosetta-stone pair `AC.C` +
`AC_ASM.ASM` of the v0 (step-0) reconstruction. Both sources are byte-identical to
the tracked port refs.

| File | Size | MD5 | Description |
|------|------|-----|-------------|
| `src/AC.C` | 26,639 B | `273640ac2b4b4556f1139f4e41a57c01` | The step-0 kernel C source (the "associative coding" of the Monitor 1994 article); byte-identical to the tracked refs `port/v0_ac/raw/AC.orig.c` and `port/v0_ac/ref/SRC.C`. The header carries Buyanovsky's private contacts — the root-README licensing paragraph applies verbatim. |
| `src/AC_ASM.ASM` | 2,385 B | `4d1dbc30ed89c727137611ae2564abc1` | The step-0 assembler-functions file (the "7 assembler functions in C" supplement of `AC.C`); byte-identical to the tracked ref `port/v0_ac/raw/AC_ASM.orig.asm`. |

## v0 stands: `v0_dos/` + `v0_symc/`

Two exhibits of their own build history — not rungs of the ladder, not built by the repo's
`build.sh`. Each carries a step-by-step `BUILD.md` (fresh-clone instructions) alongside its
long research README and its own `ALGORITHM.md`.

| stand | what it is | files | excluded (reproducible or licensed out) |
|---|---|---:|---|
| `v0_dos/` | the Watcom 2.0 DOS16 cross-build of the same 1994 source: `ac.c` + `ac_asm_shim.c`, header patches, DOSBox configs, guest snapshots, `ref/` expected outputs + the `corpus/CORPUS.md` link record (≈0.13 MB) | 53 | build products `*.obj/EXE/err/out/lnk`, `t_min.*`; the 1994 corpus inputs (legacy four + guest-snapshot copies) |
| `v0_symc/` | the original built by its real era compiler (Symantec C++ 6.1, FreeDOS/QEMU): `AC.C` + `AC_ASM.ASM`, guest `.bat` build scripts, 76 `INCLUDE/` headers, `qemu/` text drivers, `ow32/` 32-bit experiment (≈0.53 MB), [`CORPUS/CORPUS.md`](v0_symc/CORPUS/CORPUS.md) as the corpus link record | 177 | `BIN/` (24 compiler execs), `LIB/` (11 runtime files) — **licensing**; `qout*/` captures, `qemu/` images+logs, `ow32/AC32{,D}`; the 1994 corpus inputs |

The compiler cargo is excluded on licence grounds; `BUILD.md` documents what must be
sourced (24 + 11 names, model-to-library mapping, `.ZP9` archives) and how to rebuild the
whole chain with mtools, QEMU and DOSBox.

## docs/ — author's collected documentation

60 files copied bit-exact from the author's collected documentation (donor structure
preserved verbatim: `rtf/`, `acb_cz_pages/`, `monitor94/`, plus four text renders in the
root). The section also carries the six text entities of the ctxmodel drop (two article
carriers, two release READMEs, two correspondence letters under `mail/`) — the block below.
The four text renders correspond to the PDFs under `papers/`; the two PNG sets are
pre-rendered pages of the Czech ACB document and of the Monitor 8/1994 issue.

| File | Size | MD5 | Description |
|------|------|-----|-------------|
| `docs/31762104215700.txt` | 140,523 B | `6cd5399db8e10a91c61fb39e29e5d52e` | Text render of the Lambert M.Sc. thesis (the PDF is at `papers/31762104215700.pdf`). |
| `docs/acb.txt` | 16,081 B | `5ef2ab8b7398869018184f5e21179e5f` | Text render of the Skopal ACB text-retrieval paper (the PDF is at `papers/acb.pdf`). |
| `docs/MI-KOD-09-ACB-4.txt` | 13,381 B | `84b79463b3005196a5411460bd3d6051` | Text render of the MI-KOD/9 lecture slides (the PDF is at `papers/MI-KOD-09-ACB-4.pdf`). |
| `docs/valacmic_2011dipl.txt` | 257,804 B | `fc5384785c59e7d41488718521600d7f` | Text render of the Valach M.Sc. thesis (PDF at `papers/valacmic_2011dipl.pdf`). |
| `docs/rtf/AC_ST_EN_1995.DOC` | 36,767 B | `52d78f98f3c50fe310958699e6dbadd3` | Buyanovsky Georgii, «RESEARCH METHOD OF PSEUDOSTOCHASTIC SYSTEMS» — the 1995 edition (Word-97 binary save). |
| `docs/rtf/AC_ST_EN_1995.txt` | 25,305 B | `5fdf517d91a39ad6aee8fc3a8f7f2791` | Text extraction of the 1995 DOC. |
| `docs/rtf/AC_ST_EN_2000.DOC` | 48,937 B | `a2a56bbd9b26d2f443f71786d85af820` | Same paper, 2000 edition (Word-97 binary save). |
| `docs/rtf/AC_ST_EN_2000.txt` | 26,651 B | `5df4064c1ad8f2045698a5d89b788439` | Text extraction of the 2000 DOC. |

**ctxmodel drop — the text entities.** Six files spread under this section from the
author's `ACB.rar` container:

| File | Size | MD5 | Description |
|------|------|-----|-------------|
| `docs/ACB.HTM` | 11,674 B | `24f94056ded7c6a555dda07afeaca614` | HTML carrier of the author's article "ACB, DMC, PPM, LZ - CLASSIFICATION, IDEA, COMPARISON" (early-web page, carrying the author's e-mail address in its `mailto:` link); cf. `docs/TECHNIQ.TXT`, the same article as plain text. |
| `docs/TECHNIQ.TXT` | 15,636 B | `234ebf3de38401cbc80e158d7d9af067` | The same classification article as CRLF plain text. |
| `docs/README_117A.TXT` | 6,871 B | `b90256a0a117e31dc571c8ca372e8ee0` | Native shareware readme of ACB v1.17a — "ARCHIVER FOR COMMUNICATION PURPOSES - 'TAUGHT CHANNEL'"; version-suffix naming per the `AC_ST_EN_1995/_2000` precedent. |
| `docs/README_123C.TXT` | 8,907 B | `191bb2cd1d234c5981809a64fa5a75f1` | Native shareware readme of ACB v1.23c (same "TAUGHT CHANNEL" series). |
| `docs/mail/ACB_1997.TXT` | 4,268 B | `0be4dec1a77850c06980084413a3f4c5` | Fidonet netmail from Vadim Yoockin (2:5020/1042.50, 29 Jun 97), cp1251: a step-by-step explanation of the ACB prediction scheme (the Monitor 8/94 tie-in, the 2048-symbol prediction window, the 256-symbol alphabet, log2(Ni)); plain text. |
| `docs/mail/GB_1997.TXT` | 22,066 B | `b4543564db87ef9c52c04fad9bb48ec8` | George Buyanovsky's English post: the "INFORMATION CONSERVATION LAW" theorem as the answer to the FAQ question "how much tighter can it get", the full Calgary-corpus solid/EXE test tables (P120 stand; Symantec C++ 6.1 / RAR 2.0 / PKZIP 2.04g comparisons; `ACB_1.23c/1.26a/1.29b` rows), and the author's contact details as printed in the post. |

`docs/acb_cz_pages/` — 42 page renders of the Czech ACB document (its PDF is
`papers/acb_cz.pdf`):

| File | Size | MD5 |
|------|------|-----|
| `page-01.png` | 58,053 B | `080af1595635bf6cc35baddce0ecb1ef` |
| `page-02.png` | 106,379 B | `ef923cb01c5e01ff38b06c60e681ee3c` |
| `page-03.png` | 91,944 B | `1ac93c7d7a8efc39d1ecbb2f9a750299` |
| `page-04.png` | 173,692 B | `73a09cc03a04261eaf740238b26d2a87` |
| `page-05.png` | 168,272 B | `d197fcd6f9b429348b4db969f93f9830` |
| `page-06.png` | 129,927 B | `50a9e5ec5416339d4e748931092e6419` |
| `page-07.png` | 155,048 B | `67228d559b369d25220019ddba65dcf2` |
| `page-08.png` | 148,449 B | `2932add829aa24049ede05c09b8e3369` |
| `page-09.png` | 146,743 B | `244d79e98008d2d2836b8c4cf3369ce8` |
| `page-10.png` | 121,302 B | `1570a07e62e31cfefdbeda7818727e33` |
| `page-11.png` | 152,036 B | `d1b6a3e37172ec4ee12026a6bbd4c4d4` |
| `page-12.png` | 154,849 B | `6af06570d20a191a812b65906340ab80` |
| `page-13.png` | 139,127 B | `1c53d885e955855ffd8dcafcf5ef9dcb` |
| `page-14.png` | 97,179 B | `f517e501b2a17872e43f39cc2a3e47f1` |
| `page-15.png` | 105,578 B | `2be468706b9e87e36a73ffc7d0d82270` |
| `page-16.png` | 66,886 B | `73c5cadb59508e6ee62687eb0cd2a856` |
| `page-17.png` | 154,862 B | `c5bf3f4fed069f7fae7e261a21ebde70` |
| `page-18.png` | 138,434 B | `d31692341e72d87bc45421b7b6456e6f` |
| `page-19.png` | 111,264 B | `e0d57cc2468255542dea509bcd96df05` |
| `page-20.png` | 87,488 B | `36685885614d0f54c0ab9e82be524804` |
| `page-21.png` | 86,019 B | `d648801a1166a5e37fcd93ccf7f36529` |
| `page-22.png` | 183,469 B | `090d220af3f81587b7853642ff49f71f` |
| `page-23.png` | 156,837 B | `73810578ebeb7626b3aa0112b38d533c` |
| `page-24.png` | 156,506 B | `3ff4656703df2a0a23e2ad0b4e61bb15` |
| `page-25.png` | 157,746 B | `51047650210476c253d87d4dc9a7e55c` |
| `page-26.png` | 183,209 B | `5c158ad6a443fa538a60aec9531931a2` |
| `page-27.png` | 89,022 B | `c23f15e969db8ec87dbeee697bfb9da3` |
| `page-28.png` | 122,213 B | `e29fce4229673e714d8c2cf93d076d73` |
| `page-29.png` | 175,593 B | `82ab113e0cc9df2e0019a09ed28fb852` |
| `page-30.png` | 162,844 B | `a3d41972559ccea9c7dc14c8e0c2d59e` |
| `page-31.png` | 104,739 B | `9958a03382c485526c8f8487e9ea941b` |
| `page-32.png` | 105,413 B | `65d1f03e921d1f935ea64bc9ba8790dc` |
| `page-33.png` | 94,277 B | `62c0958cd39b89d8a82f87d3f1c8f95e` |
| `page-34.png` | 116,792 B | `2f003d26e5d1c6deeac21ac70fdd85e1` |
| `page-35.png` | 131,400 B | `09dffa75ad379df0c18faf203524226b` |
| `page-36.png` | 132,935 B | `703aa79548501f54a4ee0fa1ee674742` |
| `page-37.png` | 152,706 B | `58ae5e470902ac5cbdab0b0ba2f44a2a` |
| `page-38.png` | 64,783 B | `6b91704ecb1d6560eabc7b7f0f48df68` |
| `page-39.png` | 101,857 B | `21d9820f1fcf730b6b3474eec31e9e96` |
| `page-40.png` | 29,874 B | `e69a765e0430e904dcbc598036582594` |
| `page-41.png` | 148,501 B | `e55574825b8b3e9540ed63efb0ef90fa` |
| `page-42.png` | 46,576 B | `4a9c58d80f4702857642b79c19f25e2a` |

`docs/monitor94/` — ten page renders (p12...p21) of the article pages of the Monitor
8/1994 issue, the journal carrying G. Buyanovsky's original Russian ACB article
(«Ассоциативное кодирование», pp. 10–19 = PDF pages 12–21). © 1994 Monitor journal.

| File | Size | MD5 |
|------|------|-----|
| `p12.png` | 1,010,262 B | `3dfdbe8556f3e4a3d6531a2fc8245c0b` |
| `p13.png` | 1,118,623 B | `0cccc959b39a215ba61d9810a02edcea` |
| `p14.png` | 1,096,720 B | `913d639b862b2adbf7e629ef4067d8ba` |
| `p15.png` | 1,142,835 B | `5fee0595a31f414d4c80310a2265fd55` |
| `p16.png` | 882,164 B | `4ed6bb45937c0d7de3852522cbdadfd3` |
| `p17.png` | 878,907 B | `97e88b661ec590fa47308587df22380c` |
| `p18.png` | 808,455 B | `4dbabfb9563f96153523c790822779a4` |
| `p19.png` | 833,072 B | `b324e01e0cb05caca66167022b309598` |
| `p20.png` | 810,890 B | `3a92ea752204c6306c4a33a512a223a7` |
| `p21.png` | 765,734 B | `6f8e2a8daadedc4942b9534df962b8fb` |
