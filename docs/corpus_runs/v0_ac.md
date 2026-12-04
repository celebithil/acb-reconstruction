# Corpus run — `v0_ac`

[Index](../CORPUS_RUNS.md) · corpus of record:
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) @
`fd01e05b0e8d1736e7178427297f3790402d4bf4`

Run of `v0_ac` over all 58 data files of the pinned corpus (the corpus
repository's own [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
is not a member of the run), made with the
step-0 kernel's own build over that commit.
Binary the run actually invoked: `a0cafc5b8d7bf95fd61c2611f821e7e1`.
The step-0 kernel has no release anchor, so this is whatever build the
run used.

Per member the run compresses (`ac c X Z`, success rc=1), restores
(`ac d Z X`, rc=1) and byte-compares the result with the input. Each row
records the member, its input size and md5 (`size(X)`, `md5(X)`), the
produced archive's md5 and size (`md5(Z)`, `Zsize`), the status, and the
run's own note (the `P=`/`D=` markers, or the straddle detail). Status
vocabulary and the STRADDLE promotion rule: see the
[index](../CORPUS_RUNS.md).

| file | size(X) | md5(X) | md5(Z) | Zsize | status | note |
|---|---:|---|---|---:|---|---|
| `artificial/aaa.txt` | 100000 | `1af6d6f2f682f76f80e606aeaaee1680` | `705478ef4e843bd49e57d557990912bf` | 269 | **OK** | P= 0 D= 1823 |
| `artificial/alphabet.txt` | 100000 | `eeb430124056cecabbfbc7e88a1a8b46` | `dc7a839333c05aa8b0d7a54609ccf6c3` | 201 | **OK** | P= 0 D= 2450 |
| `artificial/a.txt` | 1 | `0cc175b9c0f1b6a831c399e269772661` | `0710f722203c05e08cfd94606c2fc785` | 5 | **OK** | - |
| `artificial/random.txt` | 100000 | `0e9cb1628d455e9d7723bcb3a6c5da18` | `73b8cd4c7e7ef3df9b0708b6e45fbb29` | 85093 | **OK** | P= 85 D= 111 |
| `calgary/bib` | 111261 | `d45d5d7b6f908c18a8a76cca9744a970` | `d12b2ec896306c4da0dc68c70e022898` | 27766 | **OK** | P= 24 D= 302 |
| `calgary/book1` | 768771 | `0a0fdbaf0589c9713bde9120cbb20199` | `843d2bcaf7e4cd61f486542e52bddc80` | 241947 | **STRADDLE** | straddle: restored == native decode md5 9896068210c93c5978b5a3a1ffb5c972, first-diff byte 35346; roundtrip-broken rc=1 |
| `calgary/book2` | 610856 | `c529dcfed445b656db844b3b8133d0dd` | `03b2189716b7b9de739511c287809e61` | 163659 | **OK** | P= 26 D= 266 |
| `calgary/geo` | 102400 | `23642c127bdf1c964fbfd5330fad35c0` | `9a06c0270f87ed3a5b0543be9c6dc444` | 65222 | **OK** | P= 63 D= 3 |
| `calgary/news` | 377109 | `43a8e87a4af8e29a07dd67f21bc0598c` | `ec2edd51a85d8e54cdd545479efaaaee` | 116908 | **OK** | P= 31 D= 1751 |
| `calgary/obj1` | 21504 | `54772267d11d18d972f4b85386e7414c` | `d58bc5e2e10958e2e75fef5c327c4472` | 10372 | **OK** | P= 48 D= 0 |
| `calgary/obj2` | 246814 | `58a94ec5245a7039ad9c1dafce6d4e12` | `6705a20fc09d315d012dcda3ee9b742a` | 77602 | **OK** | P= 31 D= 196 |
| `calgary/paper1` | 53161 | `2687bd7a2b6da940452d07a57778430c` | `33be0d6461810eb7084002c7db8d41f6` | 16142 | **OK** | P= 30 D= 92 |
| `calgary/paper2` | 82199 | `1d46f1ed5c91c7aff89aacb27a9d4c45` | `5420025397c4a41c9eb67cbe4fd8af7c` | 24937 | **OK** | P= 30 D= 120 |
| `calgary/paper3` | 46526 | `6da289bac0a9b89b1f9c6ce7ff092049` | `836388c9815aff89ce36ddcab763228d` | 15784 | **OK** | P= 33 D= 62 |
| `calgary/paper4` | 13286 | `daed0ca8a863978f5f3321eccb58676c` | `c5d17914ca6592cabbb2a6ce0b4cded5` | 4918 | **OK** | P= 36 D= 135 |
| `calgary/paper5` | 11954 | `fc6dc510d8efb378f33426927c3bb79e` | `413f067755bfc8fc61a6a60b25e34811` | 4545 | **OK** | P= 38 D= 851 |
| `calgary/paper6` | 38105 | `6496a0bafa5f9a7f305b09732fd478ce` | `ef0bd0d8594cadc3b4857473748327b9` | 11839 | **OK** | P= 31 D= 335 |
| `calgary/pic` | 513216 | `29eca86237730fce52232612036284b9` | `7ecd4db89bb1be3168a36ae14a4bcd83` | 52720 | **OK** | P= 10 D= 10756 |
| `calgary/progc` | 39611 | `237810d59b006d7dc03ba4afa47342d9` | `6a86320b6f3729352c82d1c4e4db76ac` | 12132 | **OK** | P= 30 D= 209 |
| `calgary/progl` | 71646 | `b9dc47bbc625276dd1c403fbc8efa171` | `ab806101ea049eaf3025a0016abe8f11` | 14542 | **OK** | P= 20 D= 1766 |
| `calgary/progp` | 49379 | `3aa2be79cd1a96e68476829e0f6f6813` | `7cf70019199d36f64d0810f01ca60762` | 9897 | **OK** | P= 20 D= 133 |
| `calgary/trans` | 93695 | `a95453458cb440a7320ebc6215af0fd0` | `10a435fcedc0c2f9152f378096de206c` | 16177 | **OK** | P= 17 D= 2089 |
| `canterbury/alice29.txt` | 148481 | `b41da93aee51bb493f42d8995e1e13ff` | `1a752b4ec1a30e3cf626bbdc34c7585f` | 43637 | **OK** | P= 29 D= 158 |
| `canterbury/asyoulik.txt` | 125179 | `2183e4e23c67c1dcc6cb84e13d8863bf` | `0a91177d865ac6aeaa9afab0e8080ae1` | 40406 | **OK** | P= 32 D= 264 |
| `canterbury/cp.html` | 24603 | `d4b4e81b46ae7a3cbc2b733bbd6d8cc8` | `a4d3bbd08f4e0e1e666cfb7b7b4cd603` | 7297 | **OK** | P= 29 D= 517 |
| `canterbury/fields.c` | 11150 | `82640457a3569c49615974b5053a73df` | `9bfaf53fa1da9318e9e50bfb49730967` | 2812 | **OK** | P= 25 D= 391 |
| `canterbury/grammar.lsp` | 3721 | `ad6ff075a8058262564493050f67f702` | `b0e5e9f360d4488e1acb0d4369d30e81` | 1155 | **OK** | P= 29 D= 230 |
| `canterbury/kennedy.xls` | 1029744 | `b408d2207b18aba5a378548698735d64` | `81ee397e355c36a546a37043523fb7ba` | 213669 | **OK** | P= 20 D= 167 |
| `canterbury/lcet10.txt` | 419235 | `0fd1dfaae0930d05cdad2b278e63d84f` | `d9d1f9900a8bfc9054173e896b8b160a` | 109700 | **OK** | P= 26 D= 0 |
| `canterbury/plrabn12.txt` | 471162 | `2584bf5ebacdad34814a2a382da557ca` | `d396ff80b139c198218a07c9f2185e03` | 149640 | **OK** | P= 31 D= 461 |
| `canterbury/ptt5` | 513216 | `29eca86237730fce52232612036284b9` | `7ecd4db89bb1be3168a36ae14a4bcd83` | 52720 | **OK** | P= 10 D= 10756 |
| `canterbury/sum` | 38240 | `0d347e6c137c15616ee2becc0123e0a3` | `c944dd90e02c9c665ecfcfa35a3ee4a5` | 12624 | **OK** | P= 33 D= 36 |
| `canterbury/xargs.1` | 4227 | `7bcc27abddbcc8dc56d9b1950ce93a69` | `123dd1ccdb6ceb947dabef73990f29b2` | 1590 | **OK** | P= 37 D= 108 |
| `large/bible.txt` | 4047392 | `93fb92788b569c0387a50f4c99720ee7` | `6b37d063779f780d2680709a8cda53de` | 881075 | **OK** | P= 21 D= 898 |
| `large/E.coli` | 4638690 | `e847a1b370f150bb96904a463cef9c8b` | `14f274840ce26026dc36e32eca6f922a` | 1250681 | **OK** | P= 26 D= 442 |
| `large/world192.txt` | 2408281 | `3a7b394e4cc3c7d2ad1f0f27a701ca31` | `20f0d35009dd2a01e8b44ce2b35eafd5` | 501347 | **OK** | P= 20 D= 174 |
| `miscellaneous/pi.txt` | 1000000 | `99e38ddabac48d5b156ae7c154055367` | `57fc4a25af1d44c5e1fd9814c388783e` | 459680 | **OK** | P= 45 D= 59 |
| `neuro/asl16.nii` | 19071328 | `9c2f52dfac6b03ccf73dbfcaa81b3999` | `-` | - | **ABORT** | rc=0 |
| `neuro/asl32.nii` | 38142304 | `83a3b53828454e56383a777bdc0bf6db` | `-` | - | **ABORT** | rc=0 |
| `silesia/dickens` | 9991663 | `fada8948b0885c9225f530d28527dc20` | `b9e146aff0be27f6bde84d5110f83a07` | 2913449 | **OK** | P= 29 D= 376 |
| `silesia/mozilla` | 51220480 | `c7789a2097f1ff944b0c737430a339b3` | `-` | - | **ABORT** | rc=0 |
| `silesia/mr` | 9970564 | `38e623e3093b7bf2003ca4b1bbc19927` | `d9c8d3aab336cf6d6e4d513f66f4de7a` | 2776533 | **OK** | P= 27 D= 1199 |
| `silesia/nci` | 33553445 | `31f85bc8706f3c921104e7c169e2e2e1` | `-` | - | **ABORT** | rc=0 |
| `silesia/ooffice` | 6152192 | `573c4ae915e36631d8f2dcffb9b9b66d` | `33f577f50b84c598cbf14d7a37b3a8b1` | 3216693 | **STRADDLE** | straddle: restored == native decode md5 9f4c864b650386b7d80a332fd9fa2276, first-diff byte 4053147; roundtrip-broken rc=1 |
| `silesia/osdb` | 10085684 | `e734b0c48e6a982adfb5802da3032ecd` | `0e8b9a20f2608e4589ad3afa603cf998` | 3117203 | **OK** | P= 30 D= 324 |
| `silesia/reymont` | 6627202 | `d8f54d78105079775f32d76dc55fc671` | `5860944f4c8f964bd19af0943ce24114` | 1347346 | **OK** | P= 20 D= 16 |
| `silesia/samba` | 21606400 | `154eaea7ea70e89f6339ff0abf4112ca` | `-` | - | **ABORT** | rc=0 |
| `silesia/sao` | 7251944 | `79e95a22e18cd82b7e42bf91b380d30b` | `8eaa1a909bdfa480fd73708693c78ffd` | 5218597 | **OK** | P= 71 D= 134 |
| `silesia/webster` | 40527865 | `fece26048bb718fb3f7907e0f6337d79` | `-` | - | **ABORT** | rc=0 |
| `silesia/xml` | 5345280 | `9b09c0c80104adb8aae910b7d7db003e` | `a4a6c286301015778d2b1f9f35825932` | 556973 | **OK** | P= 10 D= 6289 |
| `silesia/x-ray` | 8474240 | `9baec32ad14ec3eff487d254382cb91c` | `74d94e3c8f19a1923c7b33d943ac3137` | 5201333 | **OK** | P= 61 D= 103 |
| `snappy/fireworks.jpeg` | 123093 | `386e2f7e8fdd081414d352bed4b16fcd` | `-` | - | **ABORT** | P= 104 D= 4710 |
| `snappy/geo.protodata` | 118588 | `b736f02606a593ef84d09d1551f3b791` | `29e1ed39a1e31663fe18abcf2b80e154` | 12847 | **OK** | P= 10 D= 556 |
| `snappy/html` | 102400 | `fbb33303ec4e491cda0c1e6158f92c89` | `8558eb8f2fe7b6e61928bc8857f9b981` | 11901 | **OK** | P= 11 D= 442 |
| `snappy/html_x_4` | 409600 | `ee9d470d7c784f76f673b4b0112db3e1` | `bae2a41eb49f45d91e6f5887650c7851` | 14800 | **OK** | P= 3 D= 1112 |
| `snappy/kppkn.gtb` | 184320 | `46e784cd4316797358615c081fa8aeae` | `bc940e4796fe2b33c57bc5036f70dc9d` | 34328 | **OK** | P= 18 D= 84 |
| `snappy/paper-100k.pdf` | 102400 | `5dac9c546f3e54a914b474cb20931c9f` | `ea92c46c4b21a09e416ccab8e982f9a4` | 84488 | **OK** | P= 82 D= 4 |
| `snappy/urls.10K` | 702087 | `3a17366df3dc01b3156f375815db9195` | `3ffaff855e63dd0392257e344e44f091` | 161112 | **OK** | P= 22 D= 470 |

Tally (recomputed from the table above): OK=49 ABORT=7 TIMEOUT=0 ERROR=0 STRADDLE=2 (n=58)
