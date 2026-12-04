Real runs of the REAL original (OW32 dos4g-LE via DOS/32A v26.1.2 under QEMU).
Build: the AC.C+AC_ASM.ASM sources as-is, wcc386 -bt=dos -mf (int=32, word=unsigned=32),
wlink system dos4g; run: dos32a.exe ac.exe c <src> <z>  |  d for decompression.

Contents (run_trace.serial — the full AC output: CRC/Size_out/P-D):
  ABN.TXT  (6601) -> ABN.Z  56 B, CRC=6C8BD93E, roundtrip OK (ABN.BIN==ABN.TXT)
  SRC.C    (26639) -> SRC.Z  7421 B, CRC=611DB4D7, roundtrip OK (SRC.BIN==SRC.C)
  SMALL.TXT(43)   -> SMALL.Z 43 B,  CRC=4AE27187, roundtrip OK (SMALL.BIN==SMALL.TXT)
  RAND.BIN (20000) -> RAND.Z = 0 (the >100% mark — abort, as in the 16-bit SC build, roundtrip fail)

Agreement with other builds (md5 ABN.Z=262b1244… under BOTH DOS32A AND the 16-bit SC build!):
  - ABN.Z byte-for-byte == the 16-bit SC build (56 B)
  - SRC.Z: DOS32A 7421 vs SC16 7429 (a difference of 8 B)
  - SMALL.Z: the first 13 B are common with the port, then divergence
  - Port v0_ac: ABN.Z=3142 (!!) vs the original 56 — THE PORT DIVERGES STRONGLY from the original
    (a common header c9 19 00 86 = Ln, then the code: byte 7: the port fd vs the original bc)

Conclusion: the reference for v0 = these files + the trace. The port needs a check against them.

=== THE LADDER IS OPEN: THE ORIGINAL ACB BINARIES RUN UNDER QEMU! ===
(09.09.2026)

Method: FreeDOS + CWSDPMI.EXE (21325, taken from the image) next to ACB.EXE in one folder.
[ACB.EXE is an MZ stub: "Fatal error, DPMI host does not support..." — without CWSDPMI
it prints only usage; with CWSDPMI it switches to 32-bit and works fully.]

Verified on ABN.TXT (6601 B):
  1.01a English  Compress: Data 6613, Code 63 -> ABN_101a.ACB (66 B), list OK
  1.17a (117A)   Compress: Data 6617, Code 55 -> ABN_117a.ACB (58 B)
  2.00c (200C)   Compress: Data 6617, Code 55 -> ABN_200c.ACB (58 B)
                 Restore: ABN.TXT RESTORED BYTE-FOR-BYTE (md5 02bfb721...)
Commands: acb.exe b arch.acb FILE   |  acb.exe l arch.acb  |  acb.exe r arch.acb dir
(in RUN.BAT: ctty com1 -> the ACB output goes to the serial log)

Also DOS/32A v26.1.2 (calculatetech), downloaded from GitHub, runs OUR dos4g-LE
AC.EXE (unlike the built-in DOS/4G stub, which under QEMU says "Can't run DOS/4G(W)",
and unlike the CWSDPMI-CauseWay stub cwstub, which crashes with Exception 0D in its own
wrapper at EIP=000000B5). The ACB binaries do not need DOS32A — CWSDPMI is enough for them.
