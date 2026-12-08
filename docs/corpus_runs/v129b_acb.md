# Corpus run — `v129b_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v129b_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made
with the rung's own build over that commit. The run binary is the rung's
release anchor `e0d0a6d624061b9b8425f7313451ee10` — the binary this run
actually invoked.

**Current anchor (2026-12-08):** `3f421eb2ba03d1048344e2c90b566f52`, size
unchanged (145 948 B), the value
[`port/v129b_acb/README.md`](../../port/v129b_acb/README.md) records and
`./build.sh` checks. The difference to the run binary is one change:
`acb_scan_build_text()` now allocates the three `ACB_PRESORT` scratch tables
(`dst`/`used`/`tmp`) on the heap instead of the stack, with `free` on every
exit path. It is behaviour-neutral: on the new build the rung's gates are
`run_gate_129b.sh` **TOTAL 66/0** and `run_gate_129b_gate.sh` **GATE 22/0**.
The table below is left with the md5 of the build the run really used.

Per member the run compresses (`acb b ARCH FILE`, success rc=0), restores
(`acb r ARCH RTDIR`, rc=0) and byte-compares the result with the input; the
input's DOS-normalized name is coded into the archive payload. Each row
records the member, its input size and md5 (`size(X)`, `md5(X)`), the
produced archive's md5 and size (`md5(Z)`, `Zsize`), the status, and the
port's own note (a progress marker, the coded DOS name, or the failure or
straddle detail). Status vocabulary and the STRADDLE promotion rule: see
the [index](../CORPUS_RUNS.md).

| file | size(X) | md5(X) | md5(Z) | Zsize | status | note |
|---|---:|---|---|---:|---|---|
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `684f138781be6d3c868731dcfad0b969` | 110 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `5215a648482a52b5035d65b69ad549bf` | 154 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `d9a4ebaefd343031d5db121ac87ce3f8` | 82509 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `d964c367c890a862d3335479bc27f6e7` | 27209 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `88429d2fdd9cfe66b61d9869f3822b01` | 225763 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `64b6fdf9c77351819c03ac95f4b9fbf8` | 149337 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `42fda385c290c3aa83dfb91b81cf3958` | 58533 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `bdfa31fb9b388b1fbdb8e1e323138139` | 110475 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `b24a3cf711bcef9c904431b0b8134dc2` | 9433 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `304bb9a3b1cc1d1a4cac70cab6fb5e8d` | 68645 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `952352db3ebedf867a87103322847fdb` | 15638 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `6a68785733d46e0218cac17ff587f737` | 24201 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `14ba8539ba69d134abc28d83d5f48ddd` | 15484 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `4bce6f2f2a03d350c75c89fcb6d1765b` | 4859 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `b059cb61591a733230c33e22542c540c` | 4471 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `c3b43fe37f4ccd2a39affa53acf1b123` | 11395 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `3012a0c081939cdd5ccdcefbeb64bbeb` | 48677 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `279db37c04c2db079356d1cac6c393f4` | 11599 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `e0c4c90ae93f1baea57e8016119d9f0f` | 13574 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `28ee5f69801b68ec2fa4b65270211c6d` | 9318 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `0b659b005cf1f4829146f18494e6d971` | 15277 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `4725dd36b942e64c0910464ce6ecdf83` | 42057 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `9688f285532dfec2bcbeb88e178f7249` | 38745 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `51bc8a684491af72b70ae436ef31f7ca` | 7138 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `e9eee144e4bf592e3cf53366970f8913` | 2751 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `fd926bb74476796f3f5689bdb31cc706` | 1102 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `3e1742a64a00cba16d038c1f08e67f06` | 158737 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `f6a119298afa31069864184fc289e6a5` | 103614 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `ca3ab21246c070121b016c7db3087c34` | 143604 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `4f65195fda9bc22f153ad6ffafb7943b` | 48760 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `8d358fe15644940bbc92dccd850773da` | 11441 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `6b7ea614485fab9d0ca2326b530e4f53` | 1611 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `403dc07d44661d14d9040b55384c4412` | 764924 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `84aba6d24003d1a24aa36dbd891eec63` | 1171918 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `73f5129b2a3da7e49a749f80fef3c29c` | 424222 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `6a925264b38f0ebd7ac0586b88d221fe` | 436411 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `19170f23e3f28483f33deb38eccc4c52` | 8045985 | **ERROR** | roundtrip-broken rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `05994cdebd8f2258dad63b4fd92baa8f` | 16012729 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `3cebb18091e5f8c300be683a4f35d552` | 2499814 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `2a9891247f4d7d353203809c07930d27` | 15746867 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `7e88faacbd16c616d208061b0458ffa1` | 2561157 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `946d958b1f4dae35adcaf8ed31fddc98` | 1566391 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `b0da63ebaa0a2417fb48e636b30125f8` | 2546887 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `66144ce0387e0cf3466c8699b0a1aed7` | 2644091 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `960a3ba7d0d0321b9a22ecd612887cc2` | 1109263 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `83a6ff485c9a98f59bf8a15e5361b6a8` | 3957288 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `6fb7512a56fb0f846be10e53ca0dd2cd` | 4748000 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `67dcc1830e82e5c7f1984e253a1270a9` | 7582011 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `8aba4840b9e31c070d1fdba5771155bb` | 389377 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `afb032777c72f77882c00c0d4345eca0` | 4606548 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `9ad6b9f3f3d8572167f9d7f233960774` | 122975 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `ff34b977c30c0787b449d4af03c55c60` | 12290 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `dcec1d19aed4fc4dbf5b6cfb8d06303e` | 10835 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `2eefa7f99b35b4a2578538241a3cb459` | 14684 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `8f1ca738a2705e46e95e778ff3ab546d` | 32253 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `4ad8f0ca9e3024a0098c6788cf55e4aa` | 81593 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `14bd44868c1f1af1943a0b94faad7d9f` | 150568 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=49 ABORT=1 TIMEOUT=0 ERROR=8 STRADDLE=0 (n=58)
