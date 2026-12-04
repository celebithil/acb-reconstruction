# Corpus run — `v108b_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v108b_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
rung's own build over that commit.
Binary the run actually invoked: `7ae6e966c6615a61da341a9afba40e85`.
This is the rung's release anchor ([`port/v108b_acb/README.md`](../../port/v108b_acb/README.md)), the
binary `./build.sh` verifies.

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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `-` | - | **ABORT** | rc=0 |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `-` | - | **ABORT** | rc=0 |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `-` | - | **ABORT** | last-prog Passed...98% rc=0 |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `6d706d3fdfe2711e05f79438e011dbf1` | 27713 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `97e0634dae72aee83504bf5c87796b7f` | 228066 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `46b99a583b822844ce5549269b2af950` | 152980 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `d2d7f71b83d4ca234b1e5249b60b01d0` | 60489 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `54ec4d5ef0d41d01213f2a9a618d4ec1` | 113064 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `88bc481b3e235d5bd3553a0076167e30` | 9748 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `2afb4a6d7c0bc04097ec9d0800821e9e` | 72206 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `435c2f699ed7d00a6a79001dd6fbaf92` | 16029 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `2871478c20744419043085c9ed03e92e` | 24622 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `9c50c7f309dbed855ca3ae7199a64f2b` | 15756 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `4e5a5f669a8c3b03831fee24379a37fd` | 4980 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `b246a75a037d74d6d4d768fe48cda8f0` | 4559 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `a4a1ba0c87ac6c0f7b400b090cc721ed` | 11723 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `62e27196116ca0429be1805dc9b118ed` | 52061 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `8cc25c9160c97641299864aa5402602b` | 11878 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `19905f77669f91fe68b21e4649493f5f` | 14242 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `b705df63ddda1b1a4360b349f5da679b` | 9710 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `120adf1116c74317e9605a24be637d9d` | 15925 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `-` | - | **ABORT** | last-prog Passed...97% rc=0 |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `-` | - | **ABORT** | last-prog Passed...98% rc=0 |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `-` | - | **ABORT** | last-prog Passed...55% rc=0 |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `-` | - | **ABORT** | rc=0 |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `-` | - | **ABORT** | last-prog Passed...98% rc=0 |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `8bc29588e320294d355c900c4b928184` | 52061 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `63e85e0efc524fef9cbb4dd443f06621` | 11943 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `-` | - | **ABORT** | last-prog Passed...48% rc=0 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `-` | - | **ABORT** | last-prog Passed...84% rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `826bf7387dd8e7065e72c20b265f32e7` | 2605031 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `bd8e10aa27d1dc643d168afb2fd6d517` | 16666634 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `9460a114e2ab9c2e9e59bba1324aebe1` | 2536569 | **OK** | MR |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `04c8ca2339c186a5febee81e3cc3942f` | 1858717 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `f101f60fefc01b8263f884314047f6ab` | 2671260 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `cefce28cb05405207530103f71c0534b` | 2766116 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `6238646ae8b3931d089eddbe9cf83aa8` | 1238854 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `d67836ac8bc5c8fdc1e2e829e759914b` | 4182350 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `49970080cc2a3445082fbb5764563f18` | 4896841 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `5cc35d719d3eee298369e2b18fdfa530` | 8105829 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `cee879dadec5f85f384aee81bb3c38f5` | 419869 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `1b362c237b30573318d20d970b494f27` | 4211073 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `-` | - | **ABORT** | last-prog Passed...72% rc=0 |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `b59d71465f6709275c6b8e4d1197785b` | 11375 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `83eb22d6c012267d20bd641d80a8aab7` | 16181 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `-` | - | **ABORT** | last-prog Passed...99% rc=0 |

Tally (recomputed from the table above): OK=30 ABORT=24 TIMEOUT=0 ERROR=4 STRADDLE=0 (n=58)
