# Corpus run — `v102c_acb`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v102c_acb` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
rung's own build over that commit.
Binary the run actually invoked: `8a50e2c3daf181efbc042cb62155a7b5`.
This is the rung's release anchor ([`port/v102c_acb/README.md`](../../port/v102c_acb/README.md)), the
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
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `f95282b11c0c5a1c9cbbbf112d6f62d1` | 51 | **OK** | AAA.TXT |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `addc084990a025994583a5f940eb37d0` | 150 | **OK** | ALPHABET.TXT |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `-` | - | **ABORT** | rc=0 |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `7528c933c570e3ed3a900f10ed6338c9` | 76921 | **OK** | RANDOM.TXT |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `9c45c9b493ec89cc90267b2fe9242d6f` | 28035 | **OK** | BIB |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `4165b0ff2c90721123b00e26c2687880` | 231132 | **OK** | BOOK1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `4a3040e2e0097ac896ba1ce535da7a72` | 154438 | **OK** | BOOK2 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `644320c22964a3cb0431abb1d6564806` | 61466 | **OK** | GEO |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `a7ad5cbb9acce7759814ca24edd25118` | 112886 | **OK** | NEWS |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `3c5e278ea50fbf94f121851d4c8aa232` | 9953 | **OK** | OBJ1 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `5b98f71c54b4d9f3fee0c920c73c76ef` | 73513 | **OK** | OBJ2 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `831504dd2461eb1053a8a8f3b383ae7a` | 16016 | **OK** | PAPER1 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `bc759ac89ae532178b53e3e30af9c44f` | 24695 | **OK** | PAPER2 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `0eae221a076d8f8845556f821c3aa186` | 15710 | **OK** | PAPER3 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `ece923eea174589f053a3980d649a924` | 4930 | **OK** | PAPER4 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `d8d361542d0dcd7a0bc6c91cfb37c546` | 4540 | **OK** | PAPER5 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `d4889b149c90f080f02db29a5779ba78` | 11713 | **OK** | PAPER6 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `c36f241aac7c4cfcba561caae6c4dc01` | 53965 | **OK** | PIC |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `1af1045e5f3ee9382059c6019eba9e9e` | 11811 | **OK** | PROGC |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `f89091be64a0aa4163e686fac489dd29` | 14255 | **OK** | PROGL |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `dffefa6fecaa1963d02f9bfc8ba44840` | 9690 | **OK** | PROGP |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `e5328af322e7a71691b3615c1a5bc23c` | 15961 | **OK** | TRANS |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `ffee598a451a3ba655748ffdc0682a6e` | 43086 | **OK** | ALICE29.TXT |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `e4bd95f839f98cacfa83e015bf82feff` | 39533 | **OK** | ASYOULIK.TXT |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `2c34c98d77629891d15c2394085edf13` | 7227 | **OK** | CP.HTM |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `8ef35638ea508cb4f432e8e64d4e8f6d` | 2828 | **OK** | FIELDS.C |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `aa91eb273d3fa477828600c3a56dc707` | 1136 | **OK** | GRAMMAR.LSP |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `2af8a2b5dcf55352db793d3a06b581e3` | 168499 | **OK** | KENNEDY.XLS |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `ed4cc87366d74517ba3e8b7284ca51ea` | 106664 | **OK** | LCET10.TXT |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `2f866129a8525fad833071d46ed2c280` | 147075 | **OK** | PLRABN12.TXT |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `64e207c5607205447b2ab23364f35566` | 53962 | **OK** | PTT5 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `7ae20f752bcf1f9928781326404243ee` | 12234 | **OK** | SUM |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `ecfc8659ecb9e87b3d5fcef28388f59f` | 1627 | **OK** | XARGS.1 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `9f8b4999325575a565f7e76c28f686dc` | 814196 | **OK** | BIBLE.TXT |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `2c64541bf8b5fe591103210204113144` | 1150448 | **OK** | E.COL |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `762f33ad03337a5277a53aaedfb473b0` | 461682 | **OK** | WORLD192.TXT |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `9fb1af423d0e3cf3841464d159677cc0` | 430862 | **OK** | PI.TXT |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `5aa24eded0ed38aa9385064d62756bcf` | 8165495 | **ERROR** | roundtrip-broken rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `c518af8fcb63f29f736ac25585d67164` | 16657168 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `151a3540174c0a23053ad9bea6a1c97d` | 2650569 | **OK** | DICKENS |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `827457fae07aca801f5bfbd78df616db` | 16974711 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `bf3b9f49bf8bd628296e6791becd4744` | 2570222 | **OK** | MR |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `ff784bdba581f458d4dfd8d6a26f9d5e` | 1922044 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `86b5d36a5eb47d9d8fe02ba5a6679b51` | 2716255 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `3338cfe355ca8cde789ab7720dbd5ed5` | 2793010 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `fe0cb9762f6421c433846fd1ce747154` | 1286500 | **OK** | REYMONT |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `bc4a41bd39ed3e6b3f64152133e7bb93` | 4257577 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `5da0e0577efb1adb2e4fbbd7b4347572` | 4959001 | **OK** | SAO |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `09fe34aef3cff5700b4d242855150e75` | 8263118 | **ERROR** | roundtrip-broken rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `ef26cb2fc3ddeb75ca5041706b14f0c8` | 428772 | **OK** | XML |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `4af595105fb18a93d7e9e631f8328ec4` | 4203709 | **OK** | X-RAY |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `95ed96f79426c075f437c954576019a6` | 123745 | **OK** | FIREWORK.JPE |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `f48c462d43358344c76389c74784fa7c` | 12889 | **OK** | GEO.PRO |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `499d21449aafcca8845f4fa9551d326c` | 11349 | **OK** | HTML |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `89abb9cb731313f948e5d653e68fc97f` | 16388 | **OK** | HTML_X_4 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `38495b730685b3f71eaa0b05fcd2ff60` | 32934 | **OK** | KPPKN.GTB |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `39dd4f34a1db5664115f5b0d0bbb0e6d` | 81785 | **OK** | PAPER-10.PDF |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `83951b87475d65ed3f06d05075d055d4` | 154752 | **OK** | URLS.10K |

Tally (recomputed from the table above): OK=49 ABORT=1 TIMEOUT=0 ERROR=8 STRADDLE=0 (n=58)
