# Corpus run — `v123c_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v123c_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
rung's own build over that commit.
Binary the run actually invoked: `635d666bb2c5c1d34583736d84b426dd`.
This is the rung's release anchor ([`port/v123c_acb/README.md`](../../port/v123c_acb/README.md)), the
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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `8cedbe7d3ff1b63862dd1edb7fa8e432` | 35 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `5bd3856b65f98c4631bc8c4a3eab76d5` | 86 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `56fb93eaf416e20c2fb48e479c82a918` | 82274 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `d12b77ba2f5b51932164b11c22dc3f19` | 27404 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `e64b06e3fce805b7500df78d8b801961` | 226605 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `7f0725c569185d3f7bce0ac57e2f30ed` | 150589 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `d4a92d866aab1f19cdbacdb4445abec2` | 60183 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `070a50c8a71f341f0f1897a08fd23c19` | 111145 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `9375445fe1ffe7acd032be1a2d1db7a1` | 9539 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `b8d8b58ba67fe90048fc404a00c1b00e` | 69789 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `1970a68c58ff8c1f9852a2b477982d2f` | 15799 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `b1d2319af5bbb6e9a41f0a303cf9acb8` | 24392 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `9f8fbe4deb92ce782d33a5064f51bfcc` | 15592 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `803051f507da6c6183a813e13d249921` | 4902 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `30687f39ec155db3d0e876ea543a68e0` | 4509 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `9cb75713d4bc5d637003b77654724729` | 11501 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `514f3840cd34825772e29f13993f6abc` | 49373 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `e3ca24e19e61e20b8a99344e6900f0ff` | 11672 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `2fad7aecc168c28f4b3db44f3f9c14e8` | 13738 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `f1630f236a420c647cd715e56e39ea94` | 9378 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `79194f23e4eb9dd6afaec43f8f4b10d3` | 15414 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `5f54be75ae981844f1237e4da68ef87d` | 42294 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `9e903e198e5a071f1de398c3b01ed2d8` | 39015 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `3ea240063722a7f920ab04449350821e` | 7186 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `35f7315a838e40c0b065ede53a469f2f` | 2771 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `53f09182c2bbfd77f3d5908ff04e746f` | 1111 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `0cee2a208409e872e6a593824795d72f` | 153478 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `e3e32943ac3dc342578f536249e6ce6e` | 104445 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `dc726db3d49b17ed7de421b9e2bfe854` | 144438 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `91cff675c3b16cb2264713fbb41e9fe2` | 49371 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `bd1c35ebbb22fb3163384f869ee31149` | 11592 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `29dec297e45d63627bf780410829d4be` | 1626 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `3149fb6bd09607ae36c0ff595ac8c9cd` | 768216 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `5757df6db11ac180e7c7f1bbe59d1c03` | 1178980 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `be731b8f5a5381255d39648260ba2d39` | 426099 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `90acbc04da3d3508336644a7419ac0f2` | 440642 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `48cd57f4e20006dadce82450cf009da4` | 8045175 | **ERROR** | roundtrip-broken rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `6410de97415155a879fcc683a0d6235a` | 15982997 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `a0e61cca45a46eb868d4596388e86ab3` | 2507608 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `d06f09d6e5b6e6d7f742e5ce11e46f57` | 16007348 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `60fb729ed7a1ee845d63848052e1f32d` | 2593017 | **OK** | MR |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `984e3dc6f6a7778473e5d7a05e43bff0` | 1602420 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `b0d7c1329e318e812ae3e828566ad409` | 2595422 | **OK** | OOFFICE |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `4171708d4d46960f4d2de105914c085a` | 2677056 | **OK** | OSDB |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `50f840510b6e88683f1cea629076f041` | 1123407 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `33f532e658e767ca17a68b121023c553` | 4007216 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `2a9d6b18b5ab398eeb303084c71a1bfc` | 4832347 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `8d7741c1c729e5cdd5c38612c665d754` | 7624709 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `a616b9dc5c4496f410525c20467ab6ac` | 393665 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `62902b73cf65945e98ca1313bdeddf20` | 4473916 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `8824167668ae9ae175b255af55aa9293` | 123032 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `fb987a5e9c33d5ab02523ec4c232bc8c` | 12341 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `e529a45798389601b458691986120cc9` | 10941 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `f4a3d2be7c5b090f9a7570ca17b7b226` | 14772 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `da7728982adc139d400facb06ccad44f` | 32135 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `db9c74072f12d2a528fb66543f1b204e` | 81037 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `e6e5bf0c29ed6a2bc0410819836b3bb9` | 151014 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=51 ABORT=1 TIMEOUT=0 ERROR=6 STRADDLE=0 (n=58)
