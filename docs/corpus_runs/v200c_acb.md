# Corpus run — `v200c_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v200c_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made
with the rung's own build over that commit. The run binary is the rung's
release anchor `ed0020bb45ff92d8e45a6605a2018d2f`, the value
[`port/v200c_acb/README.md`](../../port/v200c_acb/README.md) records and
`./build.sh` checks.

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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `fd3bd6821896804647ac3d0a05051f35` | 111 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `a68b0f3d297e81cc3c211c688eed5962` | 154 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `33e02646dc0de9c1e54a9b9ca8df8f0f` | 83005 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `89947db67afbc3bd1f21771b8a4ec7fd` | 27217 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `c1ff18663f4484eb1a2c9a23a9f2505e` | 225651 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `3e110b2a97768e77127968921425eebb` | 149303 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `f9cebf9be25ddbe7e628b3a71a102c0b` | 58453 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `9a03ce40e21625ac7a2edc67f9750e8b` | 110496 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `f0a9e4a4924add7eba5835b68065890f` | 9423 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `446c1f34a1425faa8aa448af1f1c5659` | 68583 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `8659695d4915f687ced35b55e7c63822` | 15636 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `42a21fec2e9481f50375c6f74e8bc316` | 24194 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `4bfd914d979b08b803fa5c9e46171bb8` | 15477 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `1bb103c8310e459901955f886aeea34e` | 4860 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `359c8e5cefc2cd216242bbcc8c8d74c6` | 4474 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `37384df3a162c1455e0840593cb42ddf` | 11398 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `a901a4483635805ec58d9b5cb2518287` | 48712 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `33f7d76a57867239619223a8928ac797` | 11606 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `7528b40fad2f2b5bf3c80ac8ab80e697` | 13581 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `5f16e42cd209d8a8db50f8cf0b64602f` | 9330 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `78c961bf90f77ce1882344a13e17703d` | 15294 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `3812183732af085d13ee8414a37a6f93` | 42055 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `d477d50e173f3327206e98bf363033f5` | 38734 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `fe223a116eeb48ca76f38c6dc2ded020` | 7146 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `3bb78c80ea3090bee176dfa2037f230b` | 2755 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `3f4c8824409aa34e34413f117735c1dc` | 1102 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `897e8711a7ab0452541976e89f2673d0` | 158908 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `0c6437f12130671ae29731cb820f1fed` | 103586 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `91dac011da057c12fbcb393e617621c5` | 143538 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `511c1725aff79c6f327219e8713947c1` | 48709 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `5a3010ab301332bcdf028ce75f6abbbd` | 11450 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `b5571216f392a7c9ecf6d34f77484a4a` | 1612 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `cd330933b6713b74054dbbba82e7ed76` | 765198 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `dde0c81fc5ba3e9c0a290b1c916263c8` | 1169599 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `72da7179027861c211a87a3eaebf8c29` | 424442 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `ab17c1f2478241cbdaa673e2381f14c3` | 435558 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `bfa59aa2fe9c188d8120d15b28678e85` | 8037986 | **OK** | ASL16.NII |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `eebd03cbad5deaae09b3394f5b9c3ac8` | 16130513 | **OK** | ASL32.NII |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `2033f17b5e9ba6cb271f759f1cc10f31` | 2499218 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `07ca86da6a1bef8cef337e652309bf79` | 15724920 | **OK** | MOZILLA |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `bff9a16cb5844dc3689c42b19b27d510` | 2554198 | **STRADDLE** | straddle (adjudicated): on this member the ORIGINAL is non-invertible. The adjudicating run is byte-exact native vs port on BOTH legs — archive 8c4161c301b05ba0cecd72e274097b95, restored ffd93796d35af4014c925e6c35aa55cc. This cell has its OWN archive (bff9a16cb5844dc3689c42b19b27d510) built with an UNPINNED mtime, so its restored bytes are not byte-pinned and are not claimed here; what is measured to be regime-invariant is the defect SITE, input byte 5785763 (two archives, two restored md5s, same first-diff). roundtrip-broken rc=0 |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `c8dc5bddfab14723190185aa698530a8` | 1568021 | **OK** | NCI |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `7f43ee838415c5d059f92350e3f8742d` | 2542238 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `154fa6cfbffcd0a9dba144d67770d9a7` | 2642766 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `c284ce5e9f33e5fe2d0003f294febc37` | 1108347 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `c9a0109e71be743bbe5fee90b453cc91` | 3955496 | **OK** | SAMBA |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `aaab96bc62a6505f495c1ecc4be7331e` | 4732459 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `361cb5d4da2231594c21175cd33dd541` | 7579607 | **OK** | WEBSTER |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `4f483b0da8aa407a21a05a2d190705e3` | 389654 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `705223a3df637c9e97e3f78cd1801546` | 4354819 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `2593915fcfb04e81d7633b1a0a58029b` | 122881 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `8fb2745a863ebfc6f764c198323e2e95` | 12269 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `701838723bbb4bb49c1e3fd8ea214fd2` | 10852 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `9a5504acd964c5ee2d6bba32e713b128` | 14704 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `48739901aad9b736c300bea9d40ed557` | 32259 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `b6ab80f373a4f647f7dd65f4caeff3b7` | 80834 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `9353230ec9590ea4d36780621466c568` | 150698 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=56 ABORT=1 TIMEOUT=0 ERROR=0 STRADDLE=1 (n=58)
