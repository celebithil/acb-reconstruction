# Corpus run — `v117a_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v117a_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
rung's own build over that commit.
Binary the run actually invoked: `e8e186db3249cb1059e612a2425a62cb`.
This is the rung's release anchor ([`port/v117a_acb/README.md`](../../port/v117a_acb/README.md)), the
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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `032a3cb01a665c693a699479c7cbae1e` | 31 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `6e84bbf4648355a7b2eacf7afe50e66c` | 83 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `aceb73c9dc5f534ccfcfef9d205e0fba` | 82290 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `426b13cf504ed1d1738a11ca983bd4c2` | 27406 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `771e9623764e0836b4bf19686da8071a` | 226729 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `30d75c26e80a923dcb4857c27ce8484c` | 150878 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `37c595b53a044d002429c150266566ed` | 60300 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `934280ea79ad7483bbf414c876cd7c43` | 111227 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `2e889988e01fdbd4a5affa2f9da6fb2c` | 9533 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `0263361d2a531c166f2560cd88af26a5` | 70103 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `e4d96a7ee2e1157e268dabde23a63dd3` | 15822 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `fe8163b04ff28a11f17285c850707846` | 24406 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `ca9a1b92ebba6dcae0042867fdab6a36` | 15599 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `88b57efb99cda892124a7397f160597f` | 4909 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `66dc64a2360ba03082a472e97ecf801c` | 4514 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `7b345100f776e13624d880df697f7ca4` | 11520 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `f3cd843bbafe31eaf3d739c85fc5c985` | 49949 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `e8ef286965cbdf74e33f4b7c84a5f3ed` | 11699 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `13589a4db8c7a1a55e62d073aaa9d685` | 13784 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `9f45b73941a51cb2fb2958a5120bb349` | 9400 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `2358de1b7b5e9188969f01a467674b1f` | 15430 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `55e61369d611472dd9b53d27e138b0ed` | 42357 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `3ab651b68c45a1e9c288cbbaf127cca3` | 39026 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `6d8d54faf5be3ab2b123ac455821b3c8` | 7194 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `8e307a7c430b47f9c47046edd197cde4` | 2778 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `4b640ec78ce3368a1c96c0a00655bdf1` | 1117 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `ce4a6cbd6bb8ed09c86a78b465eb9384` | 156030 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `7e830eac70dfe7fae6ba3b7a991b1b18` | 104571 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `c5e615b399dfa66695e481bdf4ee69b7` | 144458 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `707d95e180790090c4b9be8a746d4423` | 49949 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `92b8c770f84626e4d3d0c008f6f6ee49` | 11651 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `0ba7213a8af89384cb627b1b45a27729` | 1628 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `75828789152965b85a6b4f985b343825` | 769310 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `8665dfdf8d51a7c812a88f8c3863ea61` | 1174268 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `30ccaf32b7ec4abbd977e5a3685591fe` | 427239 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `696f7b1aeaeba169760c5655b7b66e4f` | 439862 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `0410d87c0bdcc133225b1522620c4488` | 8026232 | **ERROR** | roundtrip-broken rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `ab6bfad550d0e8c71d55723758d11da9` | 16019699 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `3b319e19c016e319bb409204f482fb2f` | 2508037 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `03cfc7c271a927285f88eca1836fd174` | 16057940 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `183fe8e26933fd77afa491428c387dc0` | 2585700 | **OK** | MR |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `0e49a6917d22a79f7ab28551f582d7f6` | 1611843 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `b1da72176a85a247627b2209f073a8e6` | 2600196 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `e180e9a8aa97622d37ac581306d934b7` | 2674451 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `4f58c385e824ee76f1300128d7a600b1` | 1133996 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `29c00629cfebdb4ae195eb185f3b3d87` | 4018979 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `c6e726fc230ab1ce54392934cf2d54ce` | 4832601 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `26693334de3af4b7ca8372a36af14009` | 7645555 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `c164dd548fd6478b5d78e9f9ef1e2ab4` | 394310 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `4b2a78f5d0caafaa8166052c5c6c596d` | 4463286 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `c3bf9fa7295c6cded986123a43a88382` | 123018 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `12e2b87b5a67fe1ac4074d9d47844352` | 12337 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `a87e9559da17d299b9aa55e8c38766cd` | 10965 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `827f93a531b51b1de959e54d265d17a4` | 14794 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `87ab5460f3756364038cbd6bcab82d8f` | 32278 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `e564ade511b2cefe9318d0189ff957f3` | 80981 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `dfff9fa854b99cc757dd830c177f2a61` | 151431 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=51 ABORT=1 TIMEOUT=0 ERROR=6 STRADDLE=0 (n=58)
