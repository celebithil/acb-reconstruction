# Corpus run — `v113b_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v113b_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
rung's own build over that commit.
Binary the run actually invoked: `64528f13878e624448689d897ab8aaf4`.
This is the rung's release anchor ([`port/v113b_acb/README.md`](../../port/v113b_acb/README.md)), the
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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `9f9c1fc9a6e356738d81f0600ec75f80` | 30 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `d0f0344df34ac3d14f1e6cbfd61795bf` | 82 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `744d84ee23e155168d51550e132fff5e` | 82046 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `e178b0d924a95f6983ec88297c549727` | 27521 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `9af521e829797435858a77613961b383` | 227263 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `2d20921aee9fa5a4fb3f0b1d567a4ea8` | 151676 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `cddc45b812eb6a8263394832d0c02237` | 60629 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `5610428fe08600ef5ce470e68cb0e2cd` | 111945 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `5645ffa8ac96ca1b1c17120e23a0f76c` | 9604 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `a003e977c42ad8ab72fc7793393a9fca` | 71137 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `ea05293ea5dfa572317b9ce374852639` | 15904 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `8464c5d8cd097d1eabbacc60af718e99` | 24493 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `d83b285dcb2ced55100cbb62893a9486` | 15649 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `5ad9c61c7040da4c651ad320a8f2108c` | 4934 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `5f1f5edcc94607df72a0a3095e4e00cf` | 4529 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `4bad91cc35a85202501d2de3dff3907f` | 11589 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `f741ffdeb4729490e15fd8cf24ad36e8` | 50246 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `8e70978a19f684ca0377ceb13d919691` | 11774 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `b437df286e010ced1f6c6a1615add6b9` | 13928 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `9e2aa8bedb0d81a43614319c26bf4394` | 9534 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `578af957130491ef4a5c7d6c9240afbc` | 15583 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `a5f0a2cfc621fbab2ff8cfb4d961c790` | 42444 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `777ff69df490829332ea1c5cecb0ee2e` | 39142 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `e0ad16c1e6e4fdfeabd816c247a68cff` | 7225 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `ec538e2a4414e47c687ac07a4e35c14c` | 2805 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `dd3234113273384ae6ce38589d05b919` | 1127 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `6060e681d58712795021093b25141274` | 148360 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `25a8cc0fb7c9c670bb5da8e3410163e6` | 104973 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `33fdbac29a2d12cf48a92030e9b0436e` | 144794 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `b407c5599f09b1ef9063b7061ee22061` | 50247 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `7f42a0249d796c3195bb995e31ecb20a` | 11778 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `81b8c995d46a9fac9e0b28c3193cd4f9` | 1637 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `cfeac0b94c08f8f5f601c0e00b314012` | 788339 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `d797c3829fd523fcd21adf3400ecbdb3` | 1166433 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `6040f1b8a0891d5787e3a21344c81266` | 449090 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `c2428fe3b6ebd15fd03ab8f1a00bcc03` | 437319 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `a57c6516d94e5417c287afdf882d483a` | 8130065 | **ERROR** | roundtrip-broken rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `692173bf3b5910e571ba0ed2cbba9a18` | 16180418 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `de22ce537174d81f4387c52224d342db` | 2591270 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `9f06cd802f2a8078ceb21e5aa61ae9b5` | 16453655 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `613a8e35b6312a5ae658d1e8266781b0` | 2661456 | **OK** | MR |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `67a6cb73764cf7643121f8532545a12a` | 1711078 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `726d61953df9d4239257f22553185a2d` | 2649831 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `a3814f550741a44afae643fa3119ea6d` | 2723919 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `785c7731c89ffb4ca48fdbb5dae8f1ea` | 1201851 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `786a44e597898b639b5c213a84a3d1e4` | 4123372 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `b96ca30bb585be871b43807915322b28` | 4855840 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `414e614db4ccef32ab9d5e282b5cb592` | 7999007 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `c95a7181e8e1f7c42f49f4f4ad74e55d` | 400609 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `014716c01e2da75ab6c34358de1a3e12` | 4466133 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `c2969bcdca2bceaa34a65f259792a4bb` | 122871 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `a26d6188674ab93e0f689d814825923e` | 12401 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `36fb5dd45ceec33ae32d4678a7ef4204` | 11091 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `501a56889be935eca1b411ea5fd16727` | 14933 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `d3cdc5438b86fa6aa88bab7e96131c56` | 32427 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `0b0bbd924a3132ad569c33676ac30eec` | 80819 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `f99ad25837150a4c6b877630a52c2d05` | 152297 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=51 ABORT=1 TIMEOUT=0 ERROR=6 STRADDLE=0 (n=58)
