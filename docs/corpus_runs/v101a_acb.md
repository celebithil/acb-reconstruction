# Corpus run — `v101a_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v101a_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
rung's own build over that commit.
Binary the run actually invoked: `c596fc9a7caa0c39f9116d2a368dfa69`.
This is the rung's release anchor ([`port/v101a_acb/README.md`](../../port/v101a_acb/README.md)), the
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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `672c9db0c8e6abf8f565a310687697af` | 51 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `2957cdd78cf9047a6d51e84c33f161f8` | 150 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `87370a5060b383d0773a25d2cae95bc7` | 76923 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `bc9345be89f1b4c2e1f4be23ddde0ead` | 28146 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `9d49912a5dbb34faae33b1f4397b4e12` | 233745 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `fc773fa2351f1f98e95bba451f34ada1` | 156317 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `c71d8d37b586570fee4baff81fcb5a50` | 61469 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `613b74975bbb8c9b335f8b2fd9f7d43e` | 113251 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `e957d8b382739c142fd355a56e40a282` | 9952 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `04909035fd2301d545975193399d3a6d` | 73670 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `54ad26fc6b9fdbb27c2779e4f9a9c064` | 16048 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `5d16bc582ce15d65ae16d56fa275a615` | 24786 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `bf8cd2f1edb33b4275a5a00a404d7094` | 15731 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `9e26e00f35e7217205e94b6964492b8c` | 4930 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `1fd831979b90715a27920abf5978ed2a` | 4541 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `f47b7775f1a67f8c0d335e808fe7a273` | 11728 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `c61730111c329a9ad0c4e1b2dfae550e` | 55500 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `53f3f35dfc7e22cc6ca15df9091fd59f` | 11821 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `01ce1a4304f6a1fc5d660c290590c0bf` | 14312 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `a4dd8781e2abc317cab1aa692b655c6d` | 9733 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `93c39e614ed0adf22937feadf59a956d` | 16053 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `69639a8a8004ea6d7701c2d0af77e276` | 43389 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `ea5ba580c71a2895ef020d876e0067ea` | 39668 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `d537b3c46cb1ec7b4525d8cb39d7d860` | 7238 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `3e3e6b3416912a9d478d42b92f0c82a9` | 2830 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `16371a7f21290a63945d454d0bb66658` | 1136 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `ec42597ff635e133a987ff5b70b3f3cf` | 168465 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `1f53baaf049227f8338c3a16cad3425b` | 107879 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `7c57a088e547cf53aadb181c5bfbf153` | 148165 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `60c57c83306835fa9ca0cb1350e4bd37` | 55505 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `da77f8ce9cf04053c23136a49ca90d48` | 12236 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `c1bc82ecd3a49ffe408595dc56bec0fb` | 1627 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `ba78cfde8ff996da57435f5dc391114b` | 836330 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `746cbb4222411e2d64be537ed68fe77c` | 1168920 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `7a160d84f1b845891776cc60a34e6e07` | 466982 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `fd71502ecac97e89ab96b698464717f7` | 430861 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `4682ebc29f8e5c4aa5b7bcbd4010756f` | 8169423 | **ERROR** | roundtrip-broken rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `4f9b79f5851fa244d66f84bd7c79ffb4` | 16894647 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `ccfc2e7b6cb01417e738498080465e39` | 2697025 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `21ed3b0f3e3fd5fd2fdb4ea163effbf6` | 17029334 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `b99725f37671e943cb688a5f534b3405` | 2574252 | **OK** | MR |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `79927273800110b382907f4cbd308d45` | 1992198 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `cd78e4c5cca080ff41e84b3d66b7c208` | 2719656 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `668b0c38706c0b06164d9689fcc85620` | 2805989 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `a6aa155a10290330c528729234960b05` | 1343270 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `5068ad86e1a04675c0f5df587e1dabf7` | 4285064 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `fad130c7287d536dafbaa4ca26f85dde` | 4963811 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `21054ed4303847f1e8b1707be6089378` | 8462902 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `1841d50a16116339afd8839e66292a7e` | 440151 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `0740721f69291bccd1793c5da0a42439` | 4203703 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `07be09cc814e75f2daed891ab4810c3a` | 123746 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `d0744f2d1179a07f39589c816ade7105` | 12896 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `1825c842fc3a37a8ed45d233b0dc5607` | 11451 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `5402193189fc518e43ac5061d864e9d7` | 16785 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `99d3427f1f7d0fb1c4fd5aa519117e04` | 33569 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `af58dba774778bfaf26ee2c38e7bba37` | 81787 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `db4fc41ef50fb0036af597dd5a26fd08` | 155786 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=50 ABORT=1 TIMEOUT=0 ERROR=7 STRADDLE=0 (n=58)
