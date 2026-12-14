/* ac_core.c - ACB kernel, Approach B port (v113b: 1.13b; v117a: + 1.17a twin;
 * v117a: + 1.23c engine layer; v123c: + the p10 2.00c kernel)
 * =========================================================================
 * p01..p06: the 1.13b engine, transcribed 1:1 from the native 1.13b
 * image (the 1.13b rung of the version ladder).
 * p07..p08: the 1.17a engine twin (g117_* symbols + acb117_core_*
 * exports) appended below, sharing the g113 arena/accessors and the
 * p06 I/O pair g113_stream_read/g113_stream_write (reuse proven safe).
 * The 1.17a engine was the ACTIVE rung of port/v117a_acb; here it stays
 * only as the version-ladder reference, exactly like the 1.13b engine.
 * p09: the 1.23c engine layer (g123_* symbols + acb123_core_* exports),
 * the ACTIVE rung of port/v123c_acb.
 * p10: the 2.00c kernel (g200_* symbols + acb200_core_* exports).
 * In this tree the 2.00c kernel is wired in and its CLI byte gate is at
 * TOTAL 90/0 (the 2.00c gate suite), so the BYTES this port
 * emits are the 2.00c kernel's.  1.13b, 1.17a and 1.23c stay in the file as
 * the version-ladder reference.
 *
 * The encode entry acb200_core_encode_stream_at and the
 * decode entry acb200_core_decode_stream_at BOTH run the
 * 2.00c engine (g200_engine_session); there is no twin
 * dispatch in the file (`grep -c 'g123_F8252|g200_F7c67'` = 0).
 * CONS-FORMAT reads 11/0.  The byte gate totals 71/0, with DEC 11,
 * DECX 8 and LIST 11 green together with ENC/ENCX, CONS-FORMAT and
 * CONS-VALUE.
 * The per-function tables are not in this file; they live in
 * ENGINE_MAP_200c.md.
 *
 * Per-rung transcription status (each engine verified verbatim against
 * the native disassembly of its own version; the instruction-level
 * tables live in ENGINE_MAP_200c.md):  1.13b EXACT, 1.17a EXACT plus
 * one transcription fix in the 5-arg symbol-coder threshold, 1.23c
 * EXACT, 2.00c EXACT.
 *
 * Flat memory model: g113_mem, a 16 MiB flat array (grown from the
 * 8 MiB bound of the 1.13b image for the 1.17a twin, whose maximum
 * touch exceeds it), indexed by the RUNTIME flat address the original
 * uses, so every byte the original touches lives at the same offset
 * and the port is structurally deterministic; .data blobs are re-seeded
 * on every API entry from acb_seed.h, acb_seed_117.h and acb_seed_123.h.
 *
 * Scope notes (conscious elisions, per project policy):
 *   - the magic CRC gate cell is satisfied by seeding, never recomputed;
 *   - the two structurally unreachable hooks are transcribed but never fire;
 *   - progress prints are cosmetic and kept;
 *   - the weight-adjustment rings are structural and kept;
 *   - aborts use the ctx_aborted flag plus the unwinding re-invoke.
 *
 * Provenance (native addresses, per-instruction citations, disassembly
 * dumps, image hashes, seed-blob contents, the per-rung verification
 * tables and the g200 role tables) lives in
 * port/v200c_acb/ENGINE_MAP_200c.md, not in this file.
 *
 * Built as: gcc -m32 -O2 -Wall -Wno-unused-variable \
 *           -Wno-unused-but-set-variable -DNDEBUG acb.c ac_port.c -lm
 * =========================================================================
 */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <stdarg.h>
#include <time.h>
/* 1.01a trie-seed bitmap, 76896 bytes (native VA 0x7255b0, mem32 dump
 * md5 b8daf9f54e3cd73d9cd3c7252f04bfda): a version-ladder reference with
 * no consumer in any rung, removed as dead data.  It must NOT be re-seeded:
 * copying the frozen bitmap into coder_init was the multi-chunk defect
 * (the allocator must start from the pristine image).  Bytes recoverable
 * from git history; this seed must not be re-instated. */

/* === 1.13b seeds (inherited by this rung): the two .data image blobs
 * re-seeded at every API entry (g113_seed_image_blobs), because both regions
 * double as the twin's scratch.
 *
 * Both blobs are the 1.13b island CARRIED FORWARD, and that is measured, not
 * assumed: acb_seed_v117_code is byte-identical to acb_seed_v113_code and
 * occurs verbatim in NO 1.17a/1.23c/1.29b/2.00c image (only in the 1.13b image
 * at DS:0x9BA0, where it is the first 1745 bytes of the DEC window);
 * acb_seed_v117_config is the 1.13b 138-byte block cut inside " Time " and
 * occurs in the 1.08b/1.13b images at DS:0xBE24/0xC3D4, never in 1.17a+.  The
 * same strings sit at DS:0xC649/0xC6EF on 1.17a, 0xCC0D/0xCCDF on 1.23c,
 * 0xC90D/0xC9CB on 1.29b and 0xC92D/0xC9EB on 2.00c, so this blob cannot be
 * sourced from any rung's own image -- it is the twin's snapshot (the
 * self-CRC text block whose CRC must be 0xC73F38D3, plus the 6 template
 * weights {270,33,11,3,2,1}, sum 320, and the message strings).
 * Reference census on the rung's own image (u32 and u16): DS:0x9BA0 and
 * DS:0xC3D4 have ZERO references on 1.17a/1.23c/1.29b/2.00c, so the re-seed
 * of these two blobs is port-only -- it feeds the retained g113 engine,
 * whose scratch they are; the rung's own engine is seeded from its own
 * tables.  Confirmed dynamically on the released 1.29b and 2.00c binaries: a
 * 1.13b archive is refused at the version gate ("For decompressing use ACB
 * 1.13." / "Process aborted", version_gate/gate/byte_68.LOG), so the 1.13b
 * decode path never runs there either. === */
static const char acb_seed_v117_code[1745] =
    "                 Associative Coder by Buyanovsky\n"
    "ACB 1.13b Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 8.22.1995\n"
    "Internet E-mail: george@acb.alma-ata.su   fax:7_3272_623856  tel:7_3272_271317\n"
    "Usage: ACB <command> <[path\\]archive_name>[\"context_name] [<[path\\]mask>] [...]\n"
    "Command: b -Backup files to archive with recurse subdirectories\n"
    "   bf      -Backup only files to archive without recurse subdirectories\n"
    "bN | bfN   -Where N is size (Kb) of Volumes (enable multiple Volumes)\n"
    "   r       -Restore files from archive , l      -List archive contents\n"
    "   p[PSW]  -Error Protection           , c[PSW] -Error Correction\n"
    "   d[PSW]  -Deprotection of archive, where PSW -password (len<17) can be absent\n"
    "In case of deficit of disk space multivolume archive is created automatically!!\n"
    "Examples: ACB b win c:\\win  -packing of the catalogue WIN with subdirectories\n"
    "ACB b360 d:\\awin c:\\win\\*.* -packing in multivolume archive (by 360 Kb.)\n"
    "ACB r d:\\awin e:\\win3    -in catalogue WIN3 copy c:\\win\\*.* with subdirectories\n"
    "ACB p awin  -protection awin.acb->awin.acp,   ACB c awin -testing awin.acp\n"
    "ACB bf512pKVARK wrc c:\\win\\*.rc -packing only files *.rc from catalogue WIN in\n"
    "multivolume archive (512Kb) with setting of protection mode with password=KVARK\n"
    "ACB cKVARK wrc -testing and correcting of archive wrc.acp\n"
    "ACB dKVARK wrc -deprotected wrc.acp->wrc.acb\n"
    "ACB rKVARK wrc -restore all data from wrc.acp in the current catalogue\n"
    "ACB lKVARK wrc -contents of wrc.acp   Note: After r-operation wrc.acp->wrc.acb\n"
    "If you think that work on improving the algorithm of associative\n"
    "coding should be continued, transfer US$ 50 on the account:\n"
    "        S.W.I.F.T: ABKZKZKX, AT YR ALMATY BRANCH ACCOUNT 015117018\n"
    "                press any key to continue ......";
unsigned int acb_seed_v117_code_len = 1745;
/* decoded: +0 u32 tpl_weights[6] (== v108b G108_TPL_INIT[0..5]) = [270, 33, 11, 3, 2, 1],
 * the template-model initial frequencies (sum 320);
 * +24 76-byte message-string block -- the 1.13b block CUT inside " Time ":
 *      +24 " Data size= %-10u\n" (18)   +43 "ACB.EXE CRC Error !!!" (21)
 *      +65 "Code size= %u  Ratio = %u%% " (28)
 *      +94 " Time " (6, NO terminator: the seed ends here) */
static const struct __attribute__((packed)) {
    unsigned int tpl_weights[6];   /* the 6 template-model initial frequencies */
    char data_size[19];            /* " Data size= %-10u\n" */
    char crc_error[22];            /* "ACB.EXE CRC Error !!!" */
    char code_size[29];            /* "Code size= %u  Ratio = %u%% " */
    char time_cut[6];              /* " Time " -- the seed stops INSIDE the last
                                    * string; no NUL lives here in the native */
} acb_seed_v117_config = {
    {270, 33, 11, 3, 2, 1},
    " Data size= %-10u\n",
    "ACB.EXE CRC Error !!!",
    "Code size= %u  Ratio = %u%% ",
    {' ', 'T', 'i', 'm', 'e', ' '}
};
unsigned int acb_seed_v117_config_len = 100;
/* acb_seed_117_data: 1.17a runtime data island: 2352 bytes, re-seeded
 * at every g117 API entry by the g117 seed section.  It is the 1.17a island
 * carried forward unchanged by this rung: byte-identical to the 1.17a flat
 * image (65912 B, md5 4eb64524155eab1f4d30d406730ee615, per ENGINE_MAP_117a.md)
 * at DS:0xC640 (= flat 0xf848); data md5 89c8993083666516ae141c8e9d14c2e7. */
/* DECODED MEANING (offsets are this array's own; the map describes bytes):
 *   +0x000 "u bits.\n"                (tail of a message cut by the island base)
 *   +0x009 "Invalid password !!"
 *   +0x01D "Found Error !!!  %u bits corrected !!!\n"
 *   +0x045 "Error not found."
 *   +0x060 "Context is saved."
 *   +0x074 10 x u32 {1427,308,153,94,30,18,9,5,2,1}, sum 2047 -- the 1.17a
 *          template/LCP model's INITIAL FREQUENCIES: the twin copies them from
 *          50868 (= this island's base 50752 + 0x74) and calls
 *          g117_tpl_adjust(i) cfg[i] times; each call adds +4 to the class
 *          weight (native 0x93B0), so the seed leaves 4*W[i]; sum 2047 =
 *          ring 2048 - 1, so the init never evicts a class
 *   +0x09C " Data size= %-10u\n"      (the five-string message block starts here)
 *   +0x0AF "ACB.EXE CRC Error !!!"
 *   +0x0C5 "Code size= %u  Ratio = %u%% "
 *   +0x0E2 " Time = %d sec.       \n"
 *   +0x0FA "Passed... %-2u %% \r"
 *   +0x220 "Floating point not loaded"
 *   +0x2D5 "(null)"
 *   +0x2E4 "Floating point not loaded"
 *   +0x58C "PATH"
 *   +0x5C8 "\nHeap is corrupted\n"; the two bytes 0xD1 0x8F after it belong to
 *          the following table, not to the string
 *   +0x90C "\r\nStack Overflow\r\n$"
 * HOW IT IS CONSUMED: cell by cell, by absolute DS address -- the u32 census
 * finds one reference each for the ladder (0xC6B4) and for the five message
 * strings (0xC6DC/0xC6EF/0xC705/0xC722/0xC73A), while the island base
 * 0xC640 has no reference at all.  That is why the whole block must stay a
 * byte-exact image at the same layout.
 * Everything else is the Borland C++/DOS runtime's own .data: zero fills,
 * integer cells, and a nine-entry table at +0x1B8 of {u32 offset, u32
 * selector}.  All nine selectors are 0x2B (the DPMI flat code selector) and
 * the offsets step by 2 over DS 0x6E40..0x6E50: the nine two-byte
 * "push cs; pop ss" slots that fall through into the RTL x87-precision body
 * (fninit ... at 0x6E52; the precise run leaves ecx=3, a forced no-FPU run
 * leaves ecx=0, stored at DS 0xC75C).  The second field is a SELECTOR, not
 * the length 43, and the slots are code, not help text.  Measured on the
 * native at runtime, watchpoints armed at reset, positive control (DS:0xC6B4
 * read by the rep movsd at flat 0x81B3) firing in the same interval: the
 * table and the slots are read ZERO times, while the body is entered by one
 * direct near call 0x6E52 from the C-runtime startup at runtime 0x13A, which
 * bypasses them; the "sub edx, 0x6E40; cmp edx, 0x10" check at flat 0xDE7 is
 * a stub-side value-provenance test, not a table read.  So in this build the
 * table is orphaned RTL scaffolding.  The region mixes strings, pointers
 * and scalars, so it
 * stays a raw snapshot: literals cannot preserve the non-string bytes, and
 * this array IS the native .data image at DS:0xC640. */
static const unsigned char acb_seed_117_data[2352] = {
    0x75,0x20,0x62,0x69,0x74,0x73,0x2e,0x0a,0x00,0x49,0x6e,0x76,0x61,0x6c,0x69,0x64,
    0x20,0x70,0x61,0x73,0x73,0x77,0x6f,0x72,0x64,0x20,0x21,0x21,0x00,0x46,0x6f,0x75,
    0x6e,0x64,0x20,0x45,0x72,0x72,0x6f,0x72,0x20,0x21,0x21,0x21,0x20,0x20,0x25,0x75,
    0x20,0x62,0x69,0x74,0x73,0x20,0x63,0x6f,0x72,0x72,0x65,0x63,0x74,0x65,0x64,0x20,
    0x21,0x21,0x21,0x0a,0x00,0x45,0x72,0x72,0x6f,0x72,0x20,0x6e,0x6f,0x74,0x20,0x66,
    0x6f,0x75,0x6e,0x64,0x2e,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x43,0x6f,0x6e,0x74,0x65,0x78,0x74,0x20,0x69,0x73,0x20,0x73,0x61,0x76,0x65,0x64,
    0x2e,0x00,0x00,0x00,0x93,0x05,0x00,0x00,0x34,0x01,0x00,0x00,0x99,0x00,0x00,0x00,
    0x5e,0x00,0x00,0x00,0x1e,0x00,0x00,0x00,0x12,0x00,0x00,0x00,0x09,0x00,0x00,0x00,
    0x05,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x20,0x44,0x61,0x74,
    0x61,0x20,0x73,0x69,0x7a,0x65,0x3d,0x20,0x25,0x2d,0x31,0x30,0x75,0x0a,0x00,0x41,
    0x43,0x42,0x2e,0x45,0x58,0x45,0x20,0x43,0x52,0x43,0x20,0x45,0x72,0x72,0x6f,0x72,
    0x20,0x21,0x21,0x21,0x00,0x43,0x6f,0x64,0x65,0x20,0x73,0x69,0x7a,0x65,0x3d,0x20,
    0x25,0x75,0x20,0x20,0x52,0x61,0x74,0x69,0x6f,0x20,0x3d,0x20,0x25,0x75,0x25,0x25,
    0x20,0x00,0x20,0x54,0x69,0x6d,0x65,0x20,0x3d,0x20,0x25,0x64,0x20,0x73,0x65,0x63,
    0x2e,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x0a,0x00,0x50,0x61,0x73,0x73,0x65,0x64,
    0x2e,0x2e,0x2e,0x20,0x25,0x2d,0x32,0x75,0x20,0x25,0x25,0x20,0x0d,0x00,0x00,0x00,
    0x24,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x3f,
    0x13,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x3f,0x13,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,
    0x42,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,0x44,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,
    0x46,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,0x48,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,
    0x4a,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,0x4c,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,
    0x4e,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,0x50,0x6e,0x00,0x00,0x2b,0x00,0x00,0x00,
    0x71,0x02,0x00,0x00,0x70,0x00,0x1b,0x00,0x3e,0x26,0x00,0x00,0x78,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x46,0x6c,0x6f,0x61,0x74,0x69,0x6e,0x67,0x20,0x70,0x6f,0x69,0x6e,0x74,0x20,0x6e,
    0x6f,0x74,0x20,0x6c,0x6f,0x61,0x64,0x65,0x64,0x00,0x00,0x00,0x69,0x00,0x00,0x00,
    0x62,0x00,0x00,0x00,0x6f,0x00,0x00,0x00,0x64,0x00,0x00,0x00,0x75,0x00,0x00,0x00,
    0x78,0x00,0x00,0x00,0x70,0x00,0x00,0x00,0x58,0x00,0x00,0x00,0x73,0x00,0x00,0x00,
    0x63,0x00,0x00,0x00,0x65,0x00,0x00,0x00,0x45,0x00,0x00,0x00,0x66,0x00,0x00,0x00,
    0x67,0x00,0x00,0x00,0x47,0x00,0x00,0x00,0x5b,0x00,0x00,0x00,0x6e,0x00,0x00,0x00,
    0x25,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x4e,0x72,0x00,0x00,0xe7,0x72,0x00,0x00,
    0x15,0x73,0x00,0x00,0x43,0x73,0x00,0x00,0x67,0x73,0x00,0x00,0x71,0x73,0x00,0x00,
    0x71,0x73,0x00,0x00,0x71,0x73,0x00,0x00,0xac,0x73,0x00,0x00,0x1b,0x74,0x00,0x00,
    0x9d,0x74,0x00,0x00,0x9d,0x74,0x00,0x00,0x9d,0x74,0x00,0x00,0x9d,0x74,0x00,0x00,
    0x9d,0x74,0x00,0x00,0xb1,0x74,0x00,0x00,0xe2,0x74,0x00,0x00,0xc8,0x75,0x00,0x00,
    0xd6,0x75,0x00,0x00,0x00,0x28,0x6e,0x75,0x6c,0x6c,0x29,0x00,0x30,0x00,0x30,0x78,
    0x00,0x30,0x58,0x00,0x46,0x6c,0x6f,0x61,0x74,0x69,0x6e,0x67,0x20,0x70,0x6f,0x69,
    0x6e,0x74,0x20,0x6e,0x6f,0x74,0x20,0x6c,0x6f,0x61,0x64,0x65,0x64,0x00,0x00,0x00,
    0x2d,0x00,0x00,0x00,0x2b,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x23,0x00,0x00,0x00,
    0x30,0x00,0x00,0x00,0x2a,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xd0,0x78,0x00,0x00,
    0xf3,0x78,0x00,0x00,0xfa,0x78,0x00,0x00,0x01,0x79,0x00,0x00,0x08,0x79,0x00,0x00,
    0x0f,0x79,0x00,0x00,0x63,0x7e,0x00,0x00,0x6c,0x00,0x00,0x00,0x68,0x00,0x00,0x00,
    0x4c,0x00,0x00,0x00,0x4e,0x00,0x00,0x00,0x46,0x00,0x00,0x00,0xd9,0x79,0x00,0x00,
    0xe0,0x79,0x00,0x00,0xe7,0x79,0x00,0x00,0xee,0x79,0x00,0x00,0xf5,0x79,0x00,0x00,
    0x73,0x00,0x00,0x00,0x25,0x00,0x00,0x00,0x63,0x00,0x00,0x00,0x64,0x00,0x00,0x00,
    0x69,0x00,0x00,0x00,0x62,0x00,0x00,0x00,0x6f,0x00,0x00,0x00,0x75,0x00,0x00,0x00,
    0x70,0x00,0x00,0x00,0x58,0x00,0x00,0x00,0x78,0x00,0x00,0x00,0x66,0x00,0x00,0x00,
    0x65,0x00,0x00,0x00,0x45,0x00,0x00,0x00,0x67,0x00,0x00,0x00,0x47,0x00,0x00,0x00,
    0x6e,0x00,0x00,0x00,0x25,0x7a,0x00,0x00,0x82,0x7a,0x00,0x00,0x88,0x7a,0x00,0x00,
    0xad,0x7a,0x00,0x00,0xad,0x7a,0x00,0x00,0xef,0x7a,0x00,0x00,0xf8,0x7a,0x00,0x00,
    0x10,0x7b,0x00,0x00,0x2e,0x7b,0x00,0x00,0x5e,0x7b,0x00,0x00,0x63,0x7b,0x00,0x00,
    0xb8,0x7c,0x00,0x00,0xb8,0x7c,0x00,0x00,0xb8,0x7c,0x00,0x00,0xb8,0x7c,0x00,0x00,
    0xb8,0x7c,0x00,0x00,0xfd,0x7c,0x00,0x00,0x20,0x00,0x2b,0x00,0x2d,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x18,0x18,
    0x18,0x08,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x28,0x28,0x28,
    0x28,0x28,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x48,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,
    0x10,0x10,0x10,0x10,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x10,0x10,
    0x10,0x10,0x10,0x10,0x10,0x81,0x81,0x81,0x81,0x81,0x81,0x01,0x01,0x01,0x01,0x01,
    0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x10,
    0x10,0x10,0x10,0x10,0x10,0x82,0x82,0x82,0x82,0x82,0x82,0x02,0x02,0x02,0x02,0x02,
    0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x10,
    0x10,0x10,0x10,0x20,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x00,0x3a,0x5c,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x41,0x54,0x48,
    0x00,0x20,0x5c,0x00,0x5c,0x00,0x3a,0x00,0x2e,0x00,0x2e,0x2e,0x00,0x00,0x00,0x00,
    0x00,0x00,0x1f,0x00,0x3b,0x00,0x5a,0x00,0x78,0x00,0x97,0x00,0xb5,0x00,0xd4,0x00,
    0xf3,0x00,0x11,0x01,0x30,0x01,0x4e,0x01,0x6d,0x01,0x00,0x00,0xfc,0xcb,0x00,0x00,
    0x00,0x00,0x00,0x00,0xfc,0xcb,0x00,0x00,0x0a,0x48,0x65,0x61,0x70,0x20,0x69,0x73,
    0x20,0x63,0x6f,0x72,0x72,0x75,0x70,0x74,0x65,0x64,0x0a,0xd1,0x8f,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x02,0x01,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x06,0x01,0x00,0x00,
    0x02,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x80,0x01,0x00,0x00,0x03,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x01,0x00,0x00,
    0x04,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0xc0,0x91,0x00,0x00,0x02,0x00,0x00,0x00,0x82,0x00,0x00,0x00,0x80,0x00,0x00,0x00,
    0x01,0x00,0x00,0x00,0x81,0x00,0x00,0x00,0x52,0x92,0x00,0x00,0x5e,0x92,0x00,0x00,
    0x5e,0x92,0x00,0x00,0x6b,0x92,0x00,0x00,0xc2,0x92,0x00,0x00,0x0d,0x0a,0x53,0x74,
    0x61,0x63,0x6b,0x20,0x4f,0x76,0x65,0x72,0x66,0x6c,0x6f,0x77,0x0d,0x0a,0x24,0x00,
    0x8d,0x9c,0x00,0x00,0xbc,0x9c,0x00,0x00,0xe6,0x9c,0x00,0x00,0xe2,0x91,0x00,0x00,
    
};
/* acb_seed_123_data: 1.23c runtime data island: 2416 bytes, re-seeded
 * at every g123 API entry by g123_seed_image_blobs (the encode/
 * decode stream entries in ac_port.c).  It is the 1.23c island: byte-identical
 * to the 1.23c flat image (67448 B, md5 10e1fd20b9d845a2407916047ff856cf, per
 * ENGINE_MAP_123c.md) at DS:0xCC00 (= flat 0xfe08); data md5
 * a8fade21f89bb9e394acf548660590fa. */
/* DECODED MEANING (offsets are this array's own; the map describes bytes):
 *   +0x000 " %-9u bits.\n"            (tail of a message cut by the island base)
 *   +0x00D "Invalid password !!"
 *   +0x021 "Found Error !!!  %u bits corrected !!!\n"
 *   +0x049 "Error not found."
 *   +0x05C "Context is saved."
 *   +0x070 23 x u32 {2662,633,321,185,77,40,24,22,18,15,13,10,7,5,3,3,2,2,2,1,
 *          1,1}, sum 4048 -- the template/LCP model's INITIAL FREQUENCIES: the
 *          twin copies them from 52336 (= this island's base 52224 + 0x70) and
 *          calls g123_tpl_adjust(i) cfg[i] times; each call adds +4 to the
 *          class weight, so the seed leaves 4*W[i]; sum 4048 = ring
 *          4096 - 48, so the init never evicts.  The SAME 23 values are
 *          seeded separately on 1.29b/2.00c as acb_seed_129/200_config
 *          (A_CONFIG), so that table is this island's ladder lifted out.
 *   +0x0CC " Data size= %-10u\n"
 *   +0x0DF "ACB.EXE CRC Error !!!"
 *   +0x0F5 "Code size= %u  Ratio = %u%% "
 *   +0x112 " Time = %d sec.            \n"
 *   +0x138 "Passed... %-10u bytes\r"
 *   +0x260 "Floating point not loaded"
 *   +0x315 "(null)"
 *   +0x324 "Floating point not loaded"
 *   +0x5CC "PATH"
 *   +0x608 "\nHeap is corrupted\n"; the two bytes 0x41 0x95 after it belong to
 *          the following table, not to the string
 *   +0x94C "\r\nStack Overflow\r\n$"
 * HOW IT IS CONSUMED: cell by cell, by absolute DS address -- the u32 census
 * finds one reference each for the ladder (0xCC70) and for the two checked
 * messages (0xCC0D invalid-password, 0xCCDF self-CRC error), while the island
 * base 0xCC00 has no code reference (the `push 0xcc00` calls at 0x7c8b/0x84cf
 * are the index-workspace SIZE in dwords, a number that merely coincides with
 * the island address).
 * Everything else is the Borland C++/DOS runtime's own .data: zero fills,
 * integer cells, and a nine-entry table at +0x1F8 of {u32 offset, u32
 * selector}.  All nine selectors are 0x2B (the DPMI flat code selector) and
 * the offsets step by 2 over DS 0x73B0..0x73C0: the nine two-byte
 * "push cs; pop ss" slots that fall through into the RTL x87-precision body
 * (fninit ... at 0x73C2; the precise run leaves ecx=3, a forced no-FPU run
 * leaves ecx=0, stored at DS 0xCD5C).  The second field is a SELECTOR, not
 * the length 43, and the slots are code, not help text.  Measured on the
 * native at runtime, watchpoints armed at reset, positive control (DS:0xC6B4
 * read by the rep movsd at flat 0x81B3) firing in the same interval: the
 * table and the slots are read ZERO times, while the body is entered by one
 * direct near call 0x73C2 from the C-runtime startup at runtime 0x13A, which
 * bypasses them; the range check at flat 0xDE7 ("sub edx, 0x73B0; cmp edx,
 * 0x10") is a stub-side value-provenance test, not a table read.  So in this
 * build the table is orphaned RTL scaffolding.  The region mixes strings,
 * pointers and scalars, so it
 * stays a raw snapshot: literals cannot preserve the non-string bytes, and
 * this array IS the native .data image at DS:0xCC00. */
static const unsigned char acb_seed_123_data[2416] = {
    0x20,0x25,0x2d,0x39,0x75,0x20,0x62,0x69,0x74,0x73,0x2e,0x0a,0x00,0x49,0x6e,0x76,
    0x61,0x6c,0x69,0x64,0x20,0x70,0x61,0x73,0x73,0x77,0x6f,0x72,0x64,0x20,0x21,0x21,
    0x00,0x46,0x6f,0x75,0x6e,0x64,0x20,0x45,0x72,0x72,0x6f,0x72,0x20,0x21,0x21,0x21,
    0x20,0x20,0x25,0x75,0x20,0x62,0x69,0x74,0x73,0x20,0x63,0x6f,0x72,0x72,0x65,0x63,
    0x74,0x65,0x64,0x20,0x21,0x21,0x21,0x0a,0x00,0x45,0x72,0x72,0x6f,0x72,0x20,0x6e,
    0x6f,0x74,0x20,0x66,0x6f,0x75,0x6e,0x64,0x2e,0x00,0x00,0x00,0x43,0x6f,0x6e,0x74,
    0x65,0x78,0x74,0x20,0x69,0x73,0x20,0x73,0x61,0x76,0x65,0x64,0x2e,0x00,0x00,0x00,
    0x66,0x0a,0x00,0x00,0x79,0x02,0x00,0x00,0x41,0x01,0x00,0x00,0xb9,0x00,0x00,0x00,
    0x4d,0x00,0x00,0x00,0x28,0x00,0x00,0x00,0x18,0x00,0x00,0x00,0x16,0x00,0x00,0x00,
    0x12,0x00,0x00,0x00,0x0f,0x00,0x00,0x00,0x0d,0x00,0x00,0x00,0x0a,0x00,0x00,0x00,
    0x07,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x03,0x00,0x00,0x00,
    0x02,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x20,0x44,0x61,0x74,
    0x61,0x20,0x73,0x69,0x7a,0x65,0x3d,0x20,0x25,0x2d,0x31,0x30,0x75,0x0a,0x00,0x41,
    0x43,0x42,0x2e,0x45,0x58,0x45,0x20,0x43,0x52,0x43,0x20,0x45,0x72,0x72,0x6f,0x72,
    0x20,0x21,0x21,0x21,0x00,0x43,0x6f,0x64,0x65,0x20,0x73,0x69,0x7a,0x65,0x3d,0x20,
    0x25,0x75,0x20,0x20,0x52,0x61,0x74,0x69,0x6f,0x20,0x3d,0x20,0x25,0x75,0x25,0x25,
    0x20,0x00,0x20,0x54,0x69,0x6d,0x65,0x20,0x3d,0x20,0x25,0x64,0x20,0x73,0x65,0x63,
    0x2e,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x0a,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x61,0x73,0x73,0x65,0x64,0x2e,0x2e,
    0x2e,0x20,0x25,0x2d,0x31,0x30,0x75,0x20,0x62,0x79,0x74,0x65,0x73,0x0d,0x00,0x00,
    0x24,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x3f,
    0x13,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x3f,0x13,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xb0,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,
    0xb2,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,0xb4,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,
    0xb6,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,0xb8,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,
    0xba,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,0xbc,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,
    0xbe,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,0xc0,0x73,0x00,0x00,0x2b,0x00,0x00,0x00,
    0x71,0x02,0x00,0x00,0x70,0x00,0x1b,0x00,0x3e,0x26,0x00,0x00,0x78,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x46,0x6c,0x6f,0x61,0x74,0x69,0x6e,0x67,0x20,0x70,0x6f,0x69,0x6e,0x74,0x20,0x6e,
    0x6f,0x74,0x20,0x6c,0x6f,0x61,0x64,0x65,0x64,0x00,0x00,0x00,0x69,0x00,0x00,0x00,
    0x62,0x00,0x00,0x00,0x6f,0x00,0x00,0x00,0x64,0x00,0x00,0x00,0x75,0x00,0x00,0x00,
    0x78,0x00,0x00,0x00,0x70,0x00,0x00,0x00,0x58,0x00,0x00,0x00,0x73,0x00,0x00,0x00,
    0x63,0x00,0x00,0x00,0x65,0x00,0x00,0x00,0x45,0x00,0x00,0x00,0x66,0x00,0x00,0x00,
    0x67,0x00,0x00,0x00,0x47,0x00,0x00,0x00,0x5b,0x00,0x00,0x00,0x6e,0x00,0x00,0x00,
    0x25,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xbe,0x77,0x00,0x00,0x57,0x78,0x00,0x00,
    0x85,0x78,0x00,0x00,0xb3,0x78,0x00,0x00,0xd7,0x78,0x00,0x00,0xe1,0x78,0x00,0x00,
    0xe1,0x78,0x00,0x00,0xe1,0x78,0x00,0x00,0x1c,0x79,0x00,0x00,0x8b,0x79,0x00,0x00,
    0x0d,0x7a,0x00,0x00,0x0d,0x7a,0x00,0x00,0x0d,0x7a,0x00,0x00,0x0d,0x7a,0x00,0x00,
    0x0d,0x7a,0x00,0x00,0x21,0x7a,0x00,0x00,0x52,0x7a,0x00,0x00,0x38,0x7b,0x00,0x00,
    0x46,0x7b,0x00,0x00,0x00,0x28,0x6e,0x75,0x6c,0x6c,0x29,0x00,0x30,0x00,0x30,0x78,
    0x00,0x30,0x58,0x00,0x46,0x6c,0x6f,0x61,0x74,0x69,0x6e,0x67,0x20,0x70,0x6f,0x69,
    0x6e,0x74,0x20,0x6e,0x6f,0x74,0x20,0x6c,0x6f,0x61,0x64,0x65,0x64,0x00,0x00,0x00,
    0x2d,0x00,0x00,0x00,0x2b,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x23,0x00,0x00,0x00,
    0x30,0x00,0x00,0x00,0x2a,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x7e,0x00,0x00,
    0x63,0x7e,0x00,0x00,0x6a,0x7e,0x00,0x00,0x71,0x7e,0x00,0x00,0x78,0x7e,0x00,0x00,
    0x7f,0x7e,0x00,0x00,0xd3,0x83,0x00,0x00,0x6c,0x00,0x00,0x00,0x68,0x00,0x00,0x00,
    0x4c,0x00,0x00,0x00,0x4e,0x00,0x00,0x00,0x46,0x00,0x00,0x00,0x49,0x7f,0x00,0x00,
    0x50,0x7f,0x00,0x00,0x57,0x7f,0x00,0x00,0x5e,0x7f,0x00,0x00,0x65,0x7f,0x00,0x00,
    0x73,0x00,0x00,0x00,0x25,0x00,0x00,0x00,0x63,0x00,0x00,0x00,0x64,0x00,0x00,0x00,
    0x69,0x00,0x00,0x00,0x62,0x00,0x00,0x00,0x6f,0x00,0x00,0x00,0x75,0x00,0x00,0x00,
    0x70,0x00,0x00,0x00,0x58,0x00,0x00,0x00,0x78,0x00,0x00,0x00,0x66,0x00,0x00,0x00,
    0x65,0x00,0x00,0x00,0x45,0x00,0x00,0x00,0x67,0x00,0x00,0x00,0x47,0x00,0x00,0x00,
    0x6e,0x00,0x00,0x00,0x95,0x7f,0x00,0x00,0xf2,0x7f,0x00,0x00,0xf8,0x7f,0x00,0x00,
    0x1d,0x80,0x00,0x00,0x1d,0x80,0x00,0x00,0x5f,0x80,0x00,0x00,0x68,0x80,0x00,0x00,
    0x80,0x80,0x00,0x00,0x9e,0x80,0x00,0x00,0xce,0x80,0x00,0x00,0xd3,0x80,0x00,0x00,
    0x28,0x82,0x00,0x00,0x28,0x82,0x00,0x00,0x28,0x82,0x00,0x00,0x28,0x82,0x00,0x00,
    0x28,0x82,0x00,0x00,0x6d,0x82,0x00,0x00,0x20,0x00,0x2b,0x00,0x2d,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x18,0x18,
    0x18,0x08,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x28,0x28,0x28,
    0x28,0x28,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x48,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,
    0x10,0x10,0x10,0x10,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x84,0x10,0x10,
    0x10,0x10,0x10,0x10,0x10,0x81,0x81,0x81,0x81,0x81,0x81,0x01,0x01,0x01,0x01,0x01,
    0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x10,
    0x10,0x10,0x10,0x10,0x10,0x82,0x82,0x82,0x82,0x82,0x82,0x02,0x02,0x02,0x02,0x02,
    0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x10,
    0x10,0x10,0x10,0x20,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x00,0x3a,0x5c,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x41,0x54,0x48,
    0x00,0x20,0x5c,0x00,0x5c,0x00,0x3a,0x00,0x2e,0x00,0x2e,0x2e,0x00,0x00,0x00,0x00,
    0x00,0x00,0x1f,0x00,0x3b,0x00,0x5a,0x00,0x78,0x00,0x97,0x00,0xb5,0x00,0xd4,0x00,
    0xf3,0x00,0x11,0x01,0x30,0x01,0x4e,0x01,0x6d,0x01,0x00,0x00,0xfc,0xd1,0x00,0x00,
    0x00,0x00,0x00,0x00,0xfc,0xd1,0x00,0x00,0x0a,0x48,0x65,0x61,0x70,0x20,0x69,0x73,
    0x20,0x63,0x6f,0x72,0x72,0x75,0x70,0x74,0x65,0x64,0x0a,0x41,0x95,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x02,0x01,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x06,0x01,0x00,0x00,
    0x02,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x80,0x01,0x00,0x00,0x03,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x01,0x00,0x00,
    0x04,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x30,0x97,0x00,0x00,0x02,0x00,0x00,0x00,0x82,0x00,0x00,0x00,0x80,0x00,0x00,0x00,
    0x01,0x00,0x00,0x00,0x81,0x00,0x00,0x00,0xc2,0x97,0x00,0x00,0xce,0x97,0x00,0x00,
    0xce,0x97,0x00,0x00,0xdb,0x97,0x00,0x00,0x32,0x98,0x00,0x00,0x0d,0x0a,0x53,0x74,
    0x61,0x63,0x6b,0x20,0x4f,0x76,0x65,0x72,0x66,0x6c,0x6f,0x77,0x0d,0x0a,0x24,0x00,
    0xfd,0xa1,0x00,0x00,0x2c,0xa2,0x00,0x00,0x56,0xa2,0x00,0x00,0x52,0x97,0x00,0x00,
};

/* -- types ---------------------------------------------------------------- */
typedef uint32_t u32;
typedef int32_t  s32;
typedef uint64_t u64;
typedef int64_t  s64;
typedef uint8_t  u8;
typedef int8_t   s8;

/* =======================================================================
 * p01 - flat-memory model (deliverable, verified transcriptions)
 * flat 8 MB array g113_mem (BSS-zero == EXE startup state; the two .data
 * blobs are re-seeded at every API entry exactly as the image provides
 * them). Every byte the original touches exists at the same offset here,
 * so determinism is structural - no "equivalent" rewriting.
 *
 * Chunk order: p01..p06 appended in sequence; only the last chunk (p06)
 * defines the 5 exported acb_core_* functions.
 * ======================================================================= */

typedef uint16_t u16;

/* -- flat memory + accessors --------------------------------------------- */

static u8 g113_mem[16777216];

/* role: (unlisted) memory accessor - read one dword at off flat-image offset
 * interface: off = flat-image byte offset [in]; returns the little-endian dword stored there. */
/* was g113_m32 */
static u32 g113_read_dword(u32 off) { u32 val; memcpy(&val, g113_mem + off, 4); return val; }
/* role: (unlisted) memory accessor - write one dword at off flat-image offset
 * interface: off = flat-image byte offset [in]; value = the dword to store [in]; returns nothing. */
/* was g113_m32w */
static void g113_write_dword(u32 off, u32 value) { memcpy(g113_mem + off, &value, 4); }
/* role: (unlisted) memory accessor - read one word at off flat-image offset
 * interface: off = flat-image byte offset [in]; returns the little-endian word stored there. */
/* was g113_m16 */
static u16 g113_read_word(u32 off) { u16 val; memcpy(&val, g113_mem + off, 2); return val; }
/* role: (unlisted) memory accessor - write one word at off flat-image offset
 * interface: off = flat-image byte offset [in]; value = the word to store [in]; returns nothing. */
/* was g113_m16w */
static void g113_write_word(u32 off, u16 value) { memcpy(g113_mem + off, &value, 2); }
/* role: (unlisted) memory accessor - read one byte at off flat-image offset
 * interface: off = flat-image byte offset [in]; returns the byte stored there. */
/* was g113_m8 */
static u8 g113_read_byte(u32 off) { return g113_mem[off]; }
/* role: (unlisted) memory accessor - write one byte at off flat-image offset
 * interface: off = flat-image byte offset [in]; value = the byte to store [in]; returns nothing. */
/* was g113_m8w */
static void g113_write_byte(u32 off, u8 value) { g113_mem[off] = value; }

/* role: (unlisted) bit helper - test one bit at off flat-image offset
 * interface: bitmap = flat-image byte base of the bit map [in]; bitnum = bit index, LSB-first
 *            inside each byte [in]; returns the bit value 0/1. */

/* was g113_bt */
static int g113_bit_test(u32 bitmap, u32 bitnum) { return (g113_mem[bitmap + (bitnum >> 3)] >> (bitnum & 7)) & 1; }
/* role: (unlisted) bit helper - toggle one bit at off flat-image offset
 * interface: bitmap = flat-image byte base of the bit map [in]; bitnum = bit index, LSB-first
 *            inside each byte [in]; returns nothing; XORs that bit. */
/* was g113_btc */
static void g113_bit_toggle(u32 bitmap, u32 bitnum) {
    u32 off = bitmap + (bitnum >> 3);
    g113_mem[off] ^= (u8)(1u << (bitnum & 7));
}

/* role: (unlisted) bit helper - complement one bit of the 32-bit-form bit string
 * interface: bitmap = flat-image byte offset of the bit string base [in]; bitnum = bit index,
 *            WORD-SCALED exactly as the native `btc dword [base], reg` does it
 *            (word = bitmap + 4*(bitnum>>5), bit = bitnum&31) [in]; returns nothing; XORs it.
 * The 2.00c sites are 0x8577 / 0x85c3 (trie_insert_range) and 0x8a2b / 0x8a78 (walk loop),
 * all `btc dword [0xe6e6f0], reg` with reg = bitpos>>3 (measured on
 * the 2.00c flat image: `shr esi,3 / 0fbb 35 f0e6e600`). A memory-form BT*
 * is NOT a single-dword operation: the CPU addresses the bit string at base + 4*(index/32).
 * Pre-fix this helper always touched the dword at the BASE, so every index >= 32 aliased
 * onto the first word.  This is the WRITE side and it is NOT inert on the fresh path: the
 * fresh member still writes the index block, so a pre-fix build reproduces the fresh
 * member's PAYLOAD (C1) but not its CONTAINER (the index bitmap differs); every chained
 * member then diverges in payload, container and restored bytes alike.  Measured by the
 * gate's pre-fix control (the 2.00c context gate), which reverts both helpers
 * in a scratch copy and requires all four containers to move. */
static void g113_btc32(u32 bitmap, u32 bitnum) {
    u32 w, off = bitmap + 4u * (bitnum >> 5);
    memcpy(&w, g113_mem + off, 4);
    w ^= 1u << (bitnum & 31u);
    memcpy(g113_mem + off, &w, 4);
}

/* role: (unlisted) bit helper - return the index of the highest set bit
 * interface: v = a 32-bit value [in]; returns the index of its highest set bit (0 for 0). */

/* was g113_bsr */
static u32 g113_log2_floor(u32 v) { u32 r = 0; while (v >>= 1) r++; return r; }

/* role: (unlisted) bit helper - rotate left through the carry, n in 1..31
 * interface: v = the value to rotate [in]; n = rotation count, 1..31 [in]; carry_bit = the carry cell,
 *            set to the last bit rotated out [in/out]; returns the rotated value. */

/* was g113_rcl */
static u32 g113_rotate_left_carry(u32 v, int n, u32 *carry_bit) {
    for (int i = 0; i < n; i++) { u32 c = *carry_bit; *carry_bit = (v >> 31) & 1; v = (v << 1) | c; }
    return v;
}

static const u8 *g113_in;      /* input stream base */
static u32 g113_inlen;         /* input stream length */
static u32 g113_inpos;         /* input stream pos */
static u8 *g113_out;           /* output accumulator */
static u32 g113_outlen;        /* output length */
static u32 g113_outcap;        /* output capacity */
/* -- stream I/O (flat image <-> code stream) -------------------------------- */
/* role: stream_read (R35) - copy input stream bytes into the flat image
 * interface: buf = flat-image destination of the bytes [out]; count = byte count to attempt [in];
 *            returns nothing; advances the shared input cursor by the bytes actually transferred. */
static void g113_stream_read(u32 buf, u32 count) {
    u32 n = count;
    if (n > g113_inlen - g113_inpos) n = g113_inlen - g113_inpos;
    memcpy(g113_mem + buf, g113_in + g113_inpos, n);
    g113_inpos += n;
}
/* role: stream_write (R36) - append flat-image bytes to the output accumulator
 * interface: buf = source bytes to append [in]; n = byte count [in]; returns nothing.
 *            Appends to the global output accumulator (out_stream/out_stream_len). */
static void g113_stream_write(u32 buf, u32 n) {
    if (g113_outlen + n > g113_outcap) {
        u32 nc = g113_outcap ? g113_outcap * 2 : 65536;
        while (nc < g113_outlen + n) nc *= 2;
        g113_out = (u8 *)realloc(g113_out, nc);
        g113_outcap = nc;
    }
    memcpy(g113_out + g113_outlen, g113_mem + buf, n);
    g113_outlen += n;
}

/* -- walk frame helpers --------------------------------------------------- */
/* was g113_abort */
static int g113_ctx_aborted;
/* role: walk_unwind (R16) - walk/DFS unwinder: set the abort flag
 * interface: no parameters; returns nothing; sets the abort flag (ctx_aborted) so the walk/DFS
 *            unwinds at its next checkpoint (R16). */
static void g113_walk_unwind(void) { g113_ctx_aborted = 1; }
/* role: walk_abort_clamp (R18) - abort entry: clamp the counter, raise the flag
 * interface: no parameters; returns nothing; clamps the funnel counter cell to 0x35 and raises
 *            the abort flag (R18). */
/* was g113_abort_099d4 */
static void g113_walk_abort_clamp(void) { g113_write_dword(118268, 0x35); g113_ctx_aborted = 1; }

/* role: walk_frame_save (R15) - frame save for the unwinder (no-op in the port)
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */

static void g113_walk_frame_save(void) { }

/* role: seed_image_blobs (R37) - re-seed the image .data blobs at API entry
 * interface: no parameters; returns nothing; copies the two .data image blobs (code buffer at
 *            39840, config at 50132) back into the flat image at every API entry (R37). */
/* -- seeds (.data image blobs; re-seeded at every API entry) ------------- */
/* was g113_seed_buffers */
static void g113_seed_image_blobs(void) {
    memcpy(g113_mem + 39840, acb_seed_v117_code, sizeof(acb_seed_v117_code)); /* 1745 B */
    memcpy(g113_mem + 50132, &acb_seed_v117_config, sizeof(acb_seed_v117_config)); /* 100 B */
}

/* role: movsd_words (R32) - copy a run of dwords forward; the counter is in dwords
 * interface: ndwords = dword count [in]; src = source flat-image byte offset [in]; dst =
 *            destination flat-image byte offset [out]; returns nothing (R32). */
static void g113_move_dwords(u32 ndwords, u32 src, u32 dst) {
    memmove(g113_mem + dst, g113_mem + src, (size_t)ndwords * 4);
}

/* role: stosd_zero_words (R33) - store zeroes; the counter is in dwords
 * interface: ndwords = dword count [in]; dst = destination flat-image byte offset [out];
 *            returns 0 (R33). */
static u32 g113_stosd_zero_words(u32 ndwords, u32 dst) {
    memset(g113_mem + dst, 0, (size_t)ndwords * 4);
    return 0;
}

/* role: memset_bytes (R34) - byte fill (memset)
 * interface: dst = destination flat-image byte offset [out]; byte = the fill value [in];
 *            count = byte count [in]; returns dst (R34). */

static u32 g113_memset_bytes(u32 dst, u32 byte, u32 count) {
    memset(g113_mem + dst, (int)(u8)byte, count);
    return dst;
}

/* role: range_mul_div (R28) - encode scale (range+1)*val/total - 1
 * interface: total = model total weight [in]; range = current range span (Hi-Lo) [in];
 *            val = cumulative weight up to the entry [in]; returns the scaled interval
 *            width (range+1)*val/total - 1 (encode side). */

static u32 g113_range_mul_div(u32 total, u32 range, u32 val) {
    if (range == 4294967295u)
        return (u32)(((u64)val << 32) / total) - 1;
    u64 p = (u64)(range + 1) * val;
    return (u32)(p / total) - 1;
}

/* role: range_mul_div_cf (R29) - decode scale ((val+1)*total-1)/(range+1)
 * interface: range = current range span (Hi-Lo) [in]; total = model total weight [in];
 *            val = coder offset from the range low bound [in]; returns the decode target
 *            ((val+1)*total-1)/(range+1) (the entry index the decoder lands on). */

static u32 g113_range_mul_div_cf(u32 range, u32 total, u32 val) {
    u32 lo, hi, a1, adjust;
    lo = val + 1;
    if (lo == 0) {
        hi = total;
        lo = 4294967295u;
        adjust = 1;
    } else {
        u64 prod = (u64)lo * total;
        hi = (u32)(prod >> 32);
        lo = (u32)prod;
        u32 carry_bit = (hi != 0) ? 1 : 0;
        adjust = (lo < 1u + carry_bit) ? 1 : 0;
        lo = lo - 1u - carry_bit;
    }
    if (adjust) hi = hi - 1;
    a1 = range + 1;
    if (a1 == 0) return hi;
    return (u32)((((u64)hi << 32) | lo) / a1);
}

/* role: (unlisted) image CRC - reflected CRC over count bytes at a flat-image base (poly 0xFFFFFFF7)
 * interface: count = byte count [in]; base = flat-image byte offset of the region [in];
 *            returns its reflected CRC over count bytes (poly 0xFFFFFFF7, MSB-first) (R31). */
static u32 g113_crc_reflected(u32 count, u32 base) {
    u32 crc = 0;
    for (u32 i = 0; i < count; i++) {
        u32 cur = g113_read_byte(base + i);
        for (int b = 0; b < 8; b++) {
            u32 bitval = (cur >> 7) & 1;
            u32 oldmsb = (crc >> 31) & 1;
            crc <<= 1;
            if (bitval != oldmsb) crc ^= 4294967287u;
            cur = (cur << 1) & 0xFF;
        }
    }
    return crc;
}

/* role: (unlisted) bit helper - rotate left through the carry, 8-bit operands
 * interface: v = the byte to rotate [in]; n = rotation count, 1..8 [in]; carry_bit = the carry cell,
 *            set to the last bit rotated out [in/out]; returns the rotated byte. */

/* was g113_rcl8 */
static u8 g113_rotate_left_carry8(u8 v, int n, u32 *carry_bit) {
    for (int i = 0; i < n; i++) {
        u32 c = *carry_bit;
        *carry_bit = (v >> 7) & 1;
        v = (u8)((v << 1) | c);
    }
    return v;
}

/* role: tpl_adjust (R25) - adjust the LCP weight and its ring
 * interface: sym = the match-length symbol whose LCP weight is bumped [in]; returns nothing;
 *            the bump is balanced against the SL step ring (evicted symbol loses the same weight). */

static void g113_length_model_update(u32 sym) {
    u32 idx = sym;
    u16 c0 = (u16)(g113_read_word(108780 + idx * 8) + 7);
    g113_write_word(108780 + idx * 8, c0);                 /* add word */
    u32 ring_idx = g113_read_dword(118224);                      /* old head */
    g113_write_dword(118224, (ring_idx + 1) & 1023);
    u32 base = g113_read_dword(118228);
    u32 slot = base + ring_idx * 4;
    u32 ev = g113_read_dword(slot);
    g113_write_dword(slot, idx);
    if ((s32)ev >= 0) {
        u16 c1 = (u16)(g113_read_word(108780 + ev * 8) - 7);
        g113_write_word(108780 + ev * 8, c1);              /* sub word */
    } else {
        g113_write_dword(118256, g113_read_dword(118256) + 7);
    }
}

/* role: tpc_adjust_unsorted (R27) - byte-model weight adjustment without resorting
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing;
 *            bumps the entry weight by 0xd and balances it against the SC step ring, with no
 *            list resorting (R27). */

static void g113_tpc_adjust_unsorted(u32 sym) {
    u32 idx = sym;
    u32 hp = g113_read_dword(104684 + idx * 4);
    g113_write_dword(hp, g113_read_dword(hp) + 0xd);
    u32 ring_idx = g113_read_dword(118216);
    g113_write_dword(118216, (ring_idx + 1) & 511);
    u32 base = g113_read_dword(118220);
    u32 slot = base + ring_idx * 4;
    u32 ev = g113_read_dword(slot);
    g113_write_dword(slot, idx);
    if ((s32)ev >= 0) {
        u32 hp2 = g113_read_dword(104684 + ev * 4);
        g113_write_dword(hp2, g113_read_dword(hp2) - 0xd);
    } else {
        g113_write_dword(118252, g113_read_dword(118252) + 0xd);
    }
}

/* role: tpc_adjust (R26) - byte-model weight adjustment with list resorting
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing;
 *            the entry is bubbled down the ordered list and the bump balanced against the
 *            SC step ring (the evicted symbol is bubbled back up). */

static void g113_byte_model_update(u32 sym) {
    u32 stride = 8;
    u32 node = g113_read_dword(104684 + sym * 4);            /* node */
    u32 adj, va, vb;
    g113_write_dword(node, g113_read_dword(node) + 0xd);              /* count[node] += 0xd */
    adj = node - stride;                                  /* prev slot */
    va = g113_read_dword(node);
    vb = g113_read_dword(adj);
    while ((u32)va > (u32)vb) {
        if ((u32)node <= 102636) break;
        g113_write_dword(node, vb);                              /* swap counts */
        g113_write_dword(adj, va);
        va = g113_read_dword(node + 4);                          /* node sym */
        vb = g113_read_dword(adj + 4);                          /* prev sym */
        g113_write_dword(node + 4, vb);
        g113_write_dword(adj + 4, va);
        g113_write_dword(104684 + vb * 4, node);                /* head[prev_sym] = node */
        g113_write_dword(104684 + va * 4, adj);                /* head[node_sym] = prev */
        node -= stride;
        adj -= stride;
        va = g113_read_dword(node);
        vb = g113_read_dword(adj);
    }
    vb = g113_read_dword(118216);
    node = g113_read_dword(118220);
    va = g113_read_dword(node + vb * 4);                    /* evicted */
    g113_write_dword(node + vb * 4, sym);
    vb = (vb + 1) & 511;
    g113_write_dword(118216, vb);
    if ((s32)va < 0) {
        g113_write_dword(118252, g113_read_dword(118252) + 0xd);
        return;
    }
    node = g113_read_dword(104684 + va * 4);                /* head[evicted] */
    adj = node;
    g113_write_dword(node, g113_read_dword(node) - 0xd);              /* count[evicted] -= 0xd */
    adj = node + stride;                                  /* next slot */
    va = g113_read_dword(node);
    vb = g113_read_dword(adj);
    while ((u32)va < (u32)vb) {
        if ((u32)adj >= 104684) return;
        g113_write_dword(node, vb);                              /* swap counts */
        g113_write_dword(adj, va);
        va = g113_read_dword(node + 4);
        vb = g113_read_dword(adj + 4);
        g113_write_dword(node + 4, vb);
        g113_write_dword(adj + 4, va);
        g113_write_dword(104684 + vb * 4, node);
        g113_write_dword(104684 + va * 4, adj);
        node += stride;
        adj += stride;
        va = g113_read_dword(node);
        vb = g113_read_dword(adj);
    }
}

/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap (once per session)
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked. */

static void g113_trie_rebuild_from_bitmap(void) {
    u32 bitpos = 0, tmp, node, slot_idx, child, lvl_pos, win_ptr;
    u8 winb;
    u32 carry_bit;
    int step, done;
    for (;;) {
        if ((u32)bitpos >= g113_read_dword(118316)) break;
        tmp = bitpos >> 3;
        if (g113_bit_test(7500928, tmp)) {
            win_ptr = tmp + 118912;
            lvl_pos = bitpos;
            node = 939136;                            /* trie root */
            done = 0;
            while (!done) {
                /* one window byte per pass: eight trie frames, one bit each */
                win_ptr--;
                winb = g113_read_byte(win_ptr);
                for (step = 0; step < 8; step++) {
                    slot_idx = 0;
                    lvl_pos = lvl_pos - 1;
                    if ((s32)lvl_pos < 0) { lvl_pos = 0; done = 1; break; }
                    carry_bit = 0;
                    winb = g113_rotate_left_carry8(winb, 1, &carry_bit);
                    slot_idx = g113_rotate_left_carry(slot_idx, 3, &carry_bit);
                    child = g113_read_dword(slot_idx + node);
                    if ((s32)child <= 0) { done = 1; break; }
                    node = child;
                }
            }
            child = slot_idx;
            lvl_pos = bitpos - lvl_pos;                          /* sub; neg -> depth */
            slot_idx = g113_read_dword(50104) + 0x20;
            slot_idx = g113_log2_floor(slot_idx) << 4;                 /* limit */
            if ((u32)lvl_pos > slot_idx) {
                if ((s32)g113_read_dword(child + node) <= 0) {
                    tmp = bitpos + g113_read_dword(child + node);
                    if ((u32)tmp >= 2048) {
                        tmp = (u32)(0 - bitpos);
                        g113_write_dword(child + node, tmp);
                    }
                }
            } else {
                if ((s32)g113_read_dword(child + node) <= 0) {
                    tmp = (u32)(0 - bitpos);
                    slot_idx = g113_read_dword(118232);
                    g113_write_dword(slot_idx, tmp);
                    g113_write_dword(slot_idx + 4, tmp);
                    g113_write_dword(child + node, slot_idx);
                    g113_write_dword(118232, slot_idx + 8);
                    g113_write_dword(50104, g113_read_dword(50104) + 1);
                }
            }
        }
        bitpos += 8;
    }
}

/* role: insert_trie_node (R22) - trie node insert at one position
 * interface: pos = text bit position of the byte to insert into the trie [in]; returns nothing;
 *            descends the trie from pos-1 and links a fresh leaf node when the slot is unlinked. */

static void g113_insert_trie_node(u32 pos) {
    u32 tmp, node, limit, slot_idx;
    tmp = g113_read_dword(118340);
    node = g113_read_dword(118344);
    slot_idx = g113_read_dword(118348);
    tmp = tmp - pos;                                   /* sub */
    tmp = (u32)(0 - tmp);
    limit = g113_read_dword(50104) + 0x20;
    limit = g113_log2_floor(limit) << 4;
    if ((s32)g113_read_dword(slot_idx + node) > 0) return;
    if ((u32)tmp > limit) {
        tmp = pos;
        limit = tmp + g113_read_dword(slot_idx + node);               /* pos + slot */
        if ((u32)limit < 2048) return;
        tmp = pos >> 3;
        g113_bit_toggle(7500928, tmp);
        tmp = (u32)(0 - (tmp << 3));
        g113_write_dword(slot_idx + node, tmp);
        return;
    }
    tmp = pos >> 3;
    g113_bit_toggle(7500928, tmp);
    tmp = (u32)(0 - (tmp << 3));                       /* -(pos>>3<<3) */
    limit = g113_read_dword(118232);
    g113_write_dword(limit, tmp);
    g113_write_dword(limit + 4, tmp);
    g113_write_dword(slot_idx + node, limit);
    g113_write_dword(118232, limit + 8);
    g113_write_dword(50104, g113_read_dword(50104) + 1);
}

/* role: trie_insert_range (R23) - insert over a position range (match extender)
 * interface: run_len = the run length bounding the insert loop [in]; text_bitpos = text bit
 *            position base of the first insert, +8 per step [in]; returns nothing; extends the
 *            trie over the range.  The walk depth is the derived local
 *            iters = min(bsr(run_len + run_len/2 + 1) + 1, run_len).
 *            (R23; native 0x84ec, two args [ebp+8]=A [ebp+0xc]=B). */

static void g113_trie_insert_range(u32 run_len, u32 text_bitpos) {
    u32 pos = text_bitpos;
    u32 iters;
    u32 tmp, node, slot_idx, child, win_ptr, pos0, lvl_pos;
    u8 winb;
    u32 carry_bit;
    int step, done;
    iters = g113_log2_floor(run_len + (run_len >> 1) + 1) + 1;
    if ((u32)iters > run_len) iters = run_len;
    for (;;) {
        lvl_pos = pos;
        pos0 = lvl_pos;
        node = 939136;
        slot_idx = lvl_pos >> 3;
        win_ptr = slot_idx + 118912;
        done = 0;
        while (!done) {
            /* one window byte per pass: eight trie frames, one bit each */
            win_ptr--;
            winb = g113_read_byte(win_ptr);
            for (step = 0; step < 8; step++) {
                slot_idx = 0;
                lvl_pos = lvl_pos - 1;
                if ((s32)lvl_pos < 0) { lvl_pos = 0; done = 1; break; }
                carry_bit = 0;
                winb = g113_rotate_left_carry8(winb, 1, &carry_bit);
                slot_idx = g113_rotate_left_carry(slot_idx, 3, &carry_bit);
                child = g113_read_dword(slot_idx + node);
                if ((s32)child <= 0) { done = 1; break; }
                node = child;
            }
        }
        child = slot_idx;
        lvl_pos = pos0 - lvl_pos;
        slot_idx = g113_read_dword(50104) + 0x20;
        slot_idx = g113_log2_floor(slot_idx) << 4;
        if ((u32)lvl_pos > slot_idx) {
            if ((s32)g113_read_dword(child + node) <= 0) {
                slot_idx = pos0 + g113_read_dword(child + node);              /* pos + slot */
                if ((u32)slot_idx >= 2048) {
                    lvl_pos = pos0 >> 3;
                    g113_bit_toggle(7500928, lvl_pos);
                    lvl_pos = (u32)(0 - (lvl_pos << 3));
                    g113_write_dword(child + node, lvl_pos);
                }
            }
        } else {
            if ((s32)g113_read_dword(child + node) <= 0) {
                lvl_pos = pos0 >> 3;
                g113_bit_toggle(7500928, lvl_pos);
                lvl_pos = (u32)(0 - (lvl_pos << 3));
                slot_idx = g113_read_dword(118232);
                g113_write_dword(slot_idx, lvl_pos);
                g113_write_dword(slot_idx + 4, lvl_pos);
                g113_write_dword(child + node, slot_idx);
                g113_write_dword(118232, slot_idx + 8);
                g113_write_dword(50104, g113_read_dword(50104) + 1);
            }
        }
        pos += 8;
        iters = iters - 1;
        if (iters == 0) break;
    }
}

/* == coder core: chunk transfer, range renorm/step, match measure/copy ===== */
/* role: code_chunk_transfer (R7) - transfer the bit cursor across the 0x10000-bit chunk edge
 * interface: bitpos = code bit cursor just past the 0x10000-bit chunk edge [in]; returns the
 *            cursor shifted down by 0x10000 after the chunk is flushed/refilled. */
static u32 g113_code_chunk_transfer(u32 bitpos) {
    if (g113_read_dword(102064) != 0) {
        g113_stream_write(39840, 8192);
        g113_move_dwords(4, 48032, 39840);
        g113_stosd_zero_words(2048, 39856);
    } else {
        g113_move_dwords(4, 48032, 39840);
        g113_stream_read(39856, 8192);
    }
    return bitpos - 65536u;
}

/* role: range_renormalize (R6) - renormalise the range and emit the carry bit
 * interface: codepos = code bit cursor [in]; returns the code bit cursor after the carry bits
 *            of the refilled window are emitted. */

static u32 g113_range_renormalize(u32 codepos) {
    u32 bc, c_low = 1, c_high = 1;
    bc = g113_read_dword(118212);
    g113_write_dword(118204, g113_read_dword(118204) << 1);
    g113_write_dword(118208, g113_read_dword(118208) << 1);
    for (;;) {
        if (bc == 0) break;
        bc--;
        c_low++;
        if ((s32)g113_read_dword(118204) >= 0) break;
        g113_write_dword(118204, g113_read_dword(118204) << 1);
    }
    bc = g113_read_dword(118212);
    for (;;) {
        if (bc == 0) break;
        bc--;
        c_high++;
        if ((s32)g113_read_dword(118208) < 0) break;
        g113_write_dword(118208, g113_read_dword(118208) << 1);
    }
    g113_write_dword(118204, 2147483647);
    if (c_low > c_high) {
        c_low = c_high;
        g113_write_dword(118204, 2147483648);
    }
    for (;;) {
        if (c_low == 0) break;
        c_low--;
        if ((s32)g113_read_dword(118204) < 0)
            g113_bit_toggle(39840, codepos);
        codepos++;
        g113_write_dword(118204, g113_read_dword(118204) << 1);
        g113_write_dword(118212, g113_read_dword(118212) - 1);
    }
    g113_write_dword(118204, 0);
    g113_write_dword(118208, 4294967295);
    return codepos;
}

/* role: range_step (R5) - arithmetic coder step over the table
 * interface: total = model total weight [in]; codepos_out = code bit cursor [in/out];
 *            symbol = symbol to encode (>= 0) or -1 to decode [in]; nfreqs = live entry
 *            count [in]; table = interleaved {weight, value} model table [in];
 *            returns the value field of the selected entry (the coded symbol). */

static u32 g113_range_step(u32 total, u32 codepos_out, u32 symbol, u32 nfreqs, u32 table) {
    u32 bitpos, range, prefix, entry;
    u32 val, acc, tbl, entry_ptr, nbits, bits, low_run, high_run;
    u32 carry_bit;
    if (nfreqs == 1) return g113_read_dword(table + 4);
    bitpos = g113_read_dword(codepos_out);
    range = g113_read_dword(118208) - g113_read_dword(118204);
    if ((total << 1) > range) {
        bitpos = g113_range_renormalize(bitpos);
        range = 4294967295;
    }
    if ((s32)symbol < 0) {
        /* -- DECODE ---------- */
        bits = g113_read_dword(118212);                      /* rem */
        val = bitpos + bits;
        bits = 33 - bits;
        acc = g113_read_dword(118284);                      /* acc */
        for (;;) {
            bits = bits - 1;
            if (bits == 0) break;
            carry_bit = g113_bit_test(39840, val);
            acc = g113_rotate_left_carry(acc, 1, &carry_bit);
            val++;
        }
        g113_write_dword(118284, acc);
        g113_write_dword(118212, bits);
        acc = acc - g113_read_dword(118204);
        val = g113_range_mul_div_cf(range, total, acc);
        tbl = table;
        entry_ptr = tbl;
        acc = 0;
        for (;;) {
            if ((u32)acc > val) break;
            entry_ptr = tbl;
            acc += g113_read_dword(tbl);
            tbl += 8;
        }
        entry = entry_ptr;
        acc = acc - g113_read_dword(entry_ptr);
        prefix = acc;
    } else {
        /* -- ENCODE: find literal in model ----------------------------------- */
        acc = 0;
        tbl = table;
        val = symbol;
        for (;;) {
            if (val == g113_read_dword(tbl + 4)) { prefix = acc; entry = tbl; break; }
            acc += g113_read_dword(tbl);
            tbl += 8;
        }
    }
    /* -- COMMON ---------- */
    val = g113_read_dword(entry);                        /* entry.count */
    val += prefix;                                /* + prefix = total */
    val = g113_range_mul_div(total, range, val);
    val += g113_read_dword(118204);
    g113_write_dword(118208, val);
    val = g113_range_mul_div(total, range, prefix);
    val = val + 1;
    g113_write_dword(118204, g113_read_dword(118204) + val);
    nbits = 0x20;
    acc = g113_read_dword(118208);
    high_run = acc;
    acc = acc ^ g113_read_dword(118204);
    if ((s32)acc >= 0) {
        val = bitpos;
        low_run = g113_read_dword(118204);
        do {
            if ((s32)low_run < 0) g113_bit_toggle(39840, val);
            nbits = nbits - 1;
            val = val + 1;
            low_run <<= 1;
            high_run = (high_run << 1) | 1;
            acc <<= 1;
        } while ((s32)acc >= 0);
        bitpos = val;
        g113_write_dword(118204, low_run);
        g113_write_dword(118208, high_run);
    }
    g113_write_dword(118212, nbits);
    g113_write_dword(codepos_out, bitpos);
    return g113_read_dword(entry + 4);
}

/* role: measure_match_run (R20) - match-length measurement
 * interface: max_match = cap on the measured length (window-1) [in]; out_byte = out slot:
 *            the first differing source byte, or -1 on a full match [out]; src_pos = source
 *            window position [in]; returns the matched run length. */

static u32 g113_measure_match_run(u32 max_match, u32 out_byte, u32 src_pos) {
    u32 left = max_match, cmp_ptr = g113_read_dword(118280), src_ptr = src_pos, byte = 0;
    for (;;) {
        byte = g113_read_byte(src_ptr);
        if (byte != g113_read_byte(cmp_ptr)) {
            g113_write_dword(out_byte, byte);
            left = left - max_match;
            left = (u32)0 - left;
            return left;                           /* matched */
        }
        cmp_ptr++; src_ptr++;
        left--;
        if (left == 0) break;
    }
    g113_write_dword(out_byte, 4294967295);
    return max_match;
}

/* role: copy_match_run (R21) - restored-run copying
 * interface: run_len = number of bytes to copy [in]; space = window space left after the run
 *            (window-1) [in]; out_byte = out slot: the byte past the run, or -1 when space
 *            reached 0 [out]; src_pos = source window position [in]; returns run_len. */

static u32 g113_copy_match_run(u32 run_len, u32 space, u32 out_byte, u32 src_pos) {
    u32 left = run_len, src_ptr = src_pos, room = space, dst_ptr = g113_read_dword(118280), byte = 0;
    for (;;) {
        byte = g113_read_byte(src_ptr);
        left = left - 1;
        if ((s32)left < 0) {
            g113_write_dword(out_byte, byte);
            return run_len;
        }
        g113_write_byte(dst_ptr, (u8)byte);
        dst_ptr++; src_ptr++;
        room = room - 1;
        if (room == 0) break;
    }
    g113_write_dword(out_byte, 4294967295);
    return run_len;
}

/* role: ctx_encode_decode (R3) - match-length symbol coder (funnel, transient, LCP, rollback)
 * interface: codepos_out = code bit cursor [in/out]; symbol_out = out slot for the match
 *            length written by the run helper [out]; text_bitpos = current text bit position
 *            [in]; returns the coded match length (0 means a literal byte follows). */

static u32 g113_ctx_encode_decode(u32 codepos_out, u32 symbol_out, u32 text_bitpos) {
    u32 tmp, ptr, cnt;
    u32 scan_cursor;             /* scan end, then the clamped scan span */
    u32 slot_cursor;             /* transient slot-array cursor (0x1a0ec) */
    u32 slot_sym;                /* a slot's symbol id, used as a head index */
    u32 w_count;                 /* weight-table count being accumulated */
    u32 lcp_sum;                 /* LCP leftover accumulator */
    u32 slot_count;              /* slot count copied into the weight table */
    u32 funnel_row;              /* funnel-table row cursor (0x18f4c) */
    u32 lcp_weight;              /* weight-table base/entry (0x1a8ec) */
    u32 scan_start, scan_len, tot, ntx, saved_total, scale, leftover;
    u32 result;
    u8 iter, lim;

    if (g113_read_dword(118268) == 0 || g113_read_dword(118304) > 2000u) {
        g113_write_dword(symbol_out, 4294967295);
        return 0;
    }
    ntx = 0;
    tmp = (u32)0 - g113_read_dword(102216);
    tmp = (u32)((s32)tmp >> 3);
    scan_start = tmp + 118912;
    scan_cursor = (text_bitpos >> 3) + 118912;
    g113_write_dword(118280, scan_cursor);                      /* compare ptr */
    cnt = 256;
    scan_len = 256;
    scan_cursor = scan_cursor - scan_start + 1;
    if (scan_cursor < cnt) scan_len = scan_cursor;
    tmp = g113_read_dword(118240) - g113_read_dword(118280) + 1;
    if (tmp < scan_len) scan_len = tmp;

    tot = 0;
    slot_cursor = 106732;
    funnel_row = 102220;
    lim = g113_read_byte(118268);
    iter = 1;
    for (;;) {
        if (iter >= lim) break;
        ptr = g113_read_dword(funnel_row + 4);
        ptr = (u32)0 - ptr;
        ptr >>= 3;
        ptr += 118912;

        /* match run at this funnel slot: a shorter run than scan_len falls
         * through to the transient-table update below */
        tmp = 0;
        if (g113_read_byte(ptr) == g113_read_byte(scan_start)) {
            u32 z, scan_cur, dist;
            u8 zcl;

            tmp = 0xff;
            scan_cur = scan_start;
            if (scan_cur <= ptr) {
                dist = g113_read_dword(118280) - ptr;
                if ((u32)tmp > dist) tmp = dist;
            } else {
                dist = g113_read_dword(118280) - scan_cur;
                if ((u32)tmp > dist) tmp = dist;
            }
            z = tmp;
            zcl = (u8)z;
            ptr++; scan_cur++;
            for (;;) {
                u8 b = g113_read_byte(ptr);
                if (g113_read_byte(scan_cur) != b) break;
                zcl--;
                if (zcl != 0) { ptr++; scan_cur++; continue; }
                zcl = 1;
                break;
            }
            zcl--;
            tmp = (u32)(u8)((u8)tmp - zcl);
        }
        if (tmp < scan_len) {
            ptr = g113_read_dword(tmp * 4 + 105708);        /* transient head[len] */
            if (ptr != 0) {
                tmp = g113_read_dword(funnel_row);                  /* funnel slot count */
                g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
                tot += tmp;
                funnel_row += 8; iter++;
                continue;
            }

            g113_write_dword(tmp * 4 + 105708, slot_cursor);        /* head[len] = slot */
            g113_write_dword(slot_cursor + 4, tmp);                  /* slot.sym = len */
            tmp = (u32)(u8)(lim - iter);
            tmp >>= 1;
            tmp += g113_read_dword(funnel_row);
            g113_write_dword(slot_cursor, tmp);
            tot += tmp;
            slot_cursor += 8;
        }
        funnel_row += 8; iter++;
    }

    ntx = (slot_cursor - 106732) >> 3;
    if (ntx != 0) {
        saved_total = g113_read_dword(118256);
        tmp = saved_total * 4 + saved_total;
        cnt = g113_read_dword(118304);
        if (cnt < 1100)
            tmp += saved_total;
        if (cnt < 900) {
            tmp += saved_total;
            tmp += saved_total;
            tmp += saved_total;
        }
        cnt = (g113_read_dword(118268) >> 1) + 0x22;
        tmp = (u32)(((u64)tmp * cnt) / 0x3c);
        tmp >>= 1;
        cnt = g113_read_dword(118360);
        {   u32 blend = cnt;
            cnt <<= 10; blend <<= 9; cnt += blend;      /* x1536 */
            tmp += cnt;
        }
        tmp >>= 1;
        scale = tmp;

        cnt = ntx;
        ptr = 106732;
        {   u32 divisor = tot;
            do {
                tmp = (u32)(((u64)g113_read_dword(ptr) * scale) / divisor);  /* mul;div */
                g113_write_dword(118256, g113_read_dword(118256) + tmp);
                slot_sym = g113_read_dword(ptr + 4);
                g113_write_dword(slot_sym * 4 + 105708, 0);
                lcp_weight = slot_sym * 8 + 108780;
                w_count = g113_read_dword(lcp_weight);
                g113_write_dword(ptr, w_count);
                tmp += w_count;
                g113_write_dword(lcp_weight, tmp);
                ptr += 8; cnt--;
            } while (cnt != 0);
        }
    }
    if (scan_len < 256) {
        lcp_sum = g113_read_dword(118256);
        cnt = scan_len;
        ptr = cnt * 8 + 108780;
        cnt = 256 - scan_len;
        do {
            lcp_sum -= g113_read_dword(ptr);
            ptr += 8;
            cnt--;
        } while (cnt != 0);
        leftover = lcp_sum;
        if (g113_read_dword(102064) == 0) {
            result = g113_range_step(leftover, codepos_out, (u32)-1, scan_len, 108780);
            result = g113_copy_match_run(result, scan_len - 1, symbol_out, scan_start);
        } else {
            /* ENC short */
            result = g113_measure_match_run(scan_len - 1, symbol_out, scan_start);
            result = g113_range_step(leftover, codepos_out, result, scan_len, 108780);
        }
    } else {
        /* L8fb7 long scan */
        if (g113_read_dword(102064) == 0) {
            result = g113_range_step(g113_read_dword(118256), codepos_out, (u32)-1, 256, 108780);
            result = g113_copy_match_run(result, scan_len - 1, symbol_out, scan_start);
        } else {
            result = g113_measure_match_run(scan_len - 1, symbol_out, scan_start);
            result = g113_range_step(g113_read_dword(118256), codepos_out, result, 256, 108780);
        }
    }
    if (ntx != 0) {
        g113_write_dword(118256, saved_total);
        ptr = 106732;
        lcp_weight = 108780;
        cnt = ntx;
        do {
            tmp = g113_read_dword(ptr + 4);
            slot_count = g113_read_dword(ptr);
            g113_write_dword(lcp_weight + tmp * 8, slot_count);        /* LCP count = slot_count */
            ptr += 8; cnt--;
        } while (cnt != 0);
    }
    g113_length_model_update(result);
    return result;
}

/* role: process_symbol (R4) - literal-byte coder (byte model, EWMA, threshold ladder)
 * interface: sym = literal byte to encode, or -1 to decode [in]; codepos_ptr = code bit
 *            cursor [in/out]; text_bitpos = text bit position of the byte being coded [in];
 *            returns the coded literal byte. */

static u32 g113_process_symbol(u32 sym, u32 codepos_ptr, u32 text_bitpos) {
    u32 e, tmp, cnt, ptr;
    u32 byte_cost;               /* 118304 value against the threshold ladder */
    u32 running_total;           /* 118252 accumulator */
    u32 head_count;              /* a head-table entry's count */
    u32 slot_cursor;             /* transient slot-array cursor (0x1a0ec) */
    u32 remaining;               /* 118268 - n2 */
    u32 slot_sym;                /* a slot's symbol id, used as a head index */
    u32 slot_count;              /* slot count stored into a head entry */
    u32 head_entry;              /* head-table entry (0x198ec) */
    u32 head_base;                /* head-table base (0x198ec) */
    u32 funnel_row;              /* funnel-table row cursor (0x18f44) */
    u32 b1, b2, n2, tot2, saved_total, old_bp, result;
    u8 rem, hits;

    e = 0x34;
    {   u32 ew = g113_read_dword(118292) >> 0xb;
        e = e - (ew + 1) - ((ew + 1) >> 1);
    }
    {   u32 ew = g113_read_dword(118296) >> 0xa;
        e = e - (ew + 1) - ((ew + 1) >> 1);
    }
    {   u32 ew = g113_read_dword(118300) >> 9;
        e = e - (ew + 1) - ((ew + 1) >> 1);
    }
    {   u32 ew = g113_read_dword(118304) >> 8;
        e = e - (ew + 1) - ((ew + 1) >> 1);
    }
    if (e <= 3)
        g113_write_dword(118268, 0);

    tmp = 1;
    byte_cost = g113_read_dword(118304);
    if (byte_cost >= 768) tmp <<= 1;
    if (byte_cost >= 895) tmp <<= 1;
    if (byte_cost >= 1111) tmp <<= 1;
    if (byte_cost >= 1391) tmp <<= 1;
    if (byte_cost >= 1599) tmp <<= 1;
    if (byte_cost >= 1807) {
        tmp <<= 1;
        g113_write_dword(118300, 4096);
        g113_write_dword(118296, 8192);
        g113_write_dword(118292, 16384);
    }
    if (byte_cost >= 2049) tmp <<= 2;
    if (tmp != g113_read_dword(118352)) {
        tmp = tmp - g113_read_dword(118352);
        g113_write_dword(118352, g113_read_dword(118352) + tmp);
        cnt = 256;
        ptr = 102636;
        running_total = g113_read_dword(118252);
        do {
            running_total += tmp;
            g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
            ptr += 8; cnt--;
        } while (cnt != 0);
        g113_write_dword(118252, running_total);
    }

    /* the coded symbol and the last-symbol cell both leave the head table:
     * decrement their counts and remember them for the restore below */
    b1 = 0; b2 = 0;
    tmp = sym;
    if ((s32)tmp >= 0) {
        head_entry = g113_read_dword(tmp * 4 + 104684);        /* head[sym] */
        head_count = g113_read_dword(head_entry);
        g113_write_dword(head_entry, 0);                        /* count = 0 */
        b1 = head_count;
        g113_write_dword(118252, g113_read_dword(118252) - head_count);
    }
    if ((s32)sym < 0 || sym != g113_read_dword(118356)) {
        tmp = g113_read_dword(118356);
        if ((s32)tmp >= 0) {
            head_entry = g113_read_dword(tmp * 4 + 104684);
            head_count = g113_read_dword(head_entry);
            g113_write_dword(head_entry, 0);
            b2 = head_count;
            g113_write_dword(118252, g113_read_dword(118252) - head_count);
        }
    }
    n2 = 0;
    if (g113_read_dword(118268) != 0) {
        tot2 = 0;
        slot_cursor = 106732;
        funnel_row = 102212;
        cnt = g113_read_dword(118268);
        rem = (u8)cnt; hits = 0;
        for (;;) {
            ptr = g113_read_dword(funnel_row + 4);
            ptr = (u32)0 - ptr;
            ptr >>= 3;
            tmp = g113_read_byte(ptr + 118912);
            if (tmp == sym) {
                funnel_row += 8;
                hits = (u8)(hits + 1);
            } else {
                ptr = g113_read_dword(tmp * 4 + 105708);
                if (ptr != 0) {
                    tmp = g113_read_dword(funnel_row);                  /* funnel count */
                    g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
                    tot2 += tmp;
                    funnel_row += 8;
                } else {
                    g113_write_dword(tmp * 4 + 105708, slot_cursor);
                    g113_write_dword(slot_cursor + 4, tmp);                  /* sym = byte */
                    tmp = g113_read_dword(funnel_row);                      /* funnel count */
                    g113_write_dword(slot_cursor, tmp);                      /* count (no >>1 formula) */
                    tot2 += tmp;
                    slot_cursor += 8; funnel_row += 8;
                }
            }
            rem = (u8)(rem - 1);
            if (rem == 0) break;
        }
        n2 = (slot_cursor - 106732) >> 3;
        if (hits != 0)
            g113_write_dword(118268, g113_read_dword(118268) - 1);
    }
    if (n2 != 0) {
        u32 divisor;
        tmp = tot2;
        divisor = (u32)((u64)tmp * g113_read_dword(118268));
        tmp = g113_read_dword(118360);
        cnt = tmp >> 2;
        tmp += cnt;                               /* x1.25 */
        tmp += e;
        tmp >>= 1;
        remaining = g113_read_dword(118268) - n2;
        {   u64 p1 = (u64)tmp * remaining;
            u64 p2 = (u64)(u32)p1 * g113_read_dword(118252);
            if ((u32)(p2 >> 32) == 0)
                tmp = (u32)p2 >> 3;
            else
                tmp = (u32)p2;

        }
        g113_write_dword(118268, tmp);

        saved_total = g113_read_dword(118252);
        cnt = n2;
        ptr = 106732;
        do {
            tmp = (u32)(((u64)g113_read_dword(ptr) * g113_read_dword(118268)) / divisor);
            g113_write_dword(118252, g113_read_dword(118252) + tmp);
            slot_sym = g113_read_dword(ptr + 4);
            g113_write_dword(slot_sym * 4 + 105708, 0);
            head_entry = g113_read_dword(slot_sym * 4 + 104684);
            head_count = g113_read_dword(head_entry);
            g113_write_dword(ptr, head_count);
            tmp += head_count;
            g113_write_dword(head_entry, tmp);
            ptr += 8; cnt--;
        } while (cnt != 0);
    }

    old_bp = g113_read_dword(codepos_ptr);
    if (g113_read_dword(102064) != 0) {
        /* ENC: literal = window byte at text_bitpos */
        result = g113_read_byte((text_bitpos >> 3) + 118912);
        result = g113_range_step(g113_read_dword(118252), codepos_ptr, result, 256, 102636);
    } else {
        result = g113_range_step(g113_read_dword(118252), codepos_ptr, (u32)-1, 256, 102636);
    }

    tmp = g113_read_dword(codepos_ptr) - old_bp;
    {   u32 old = g113_read_dword(118304);
        u32 nv = (old << 8) + (tmp << 8) - old;
        g113_write_dword(118304, nv >> 8);
    }
    {   u32 old = g113_read_dword(118300);
        u32 nv = (old << 9) + (tmp << 9) - old;
        g113_write_dword(118300, nv >> 9);
    }
    {   u32 old = g113_read_dword(118296);
        u32 nv = (old << 0xa) + (tmp << 0xa) - old;
        g113_write_dword(118296, nv >> 0xa);
    }
    {   u32 old = g113_read_dword(118292);
        u32 nv = (old << 0xb) + (tmp << 0xb) - old;
        g113_write_dword(118292, nv >> 0xb);
    }

    if (n2 != 0) {
        g113_write_dword(118252, saved_total);
        ptr = 106732;
        head_base = 104684;
        cnt = n2;
        do {
            u32 head;
            tmp = g113_read_dword(ptr + 4);
            slot_count = g113_read_dword(ptr);
            head = g113_read_dword(head_base + tmp * 4);
            g113_write_dword(head, slot_count);
            ptr += 8; cnt--;
        } while (cnt != 0);
    }

    tmp = sym;
    if ((s32)tmp >= 0) {
        head_entry = g113_read_dword(tmp * 4 + 104684);
        g113_write_dword(head_entry, b1);
        g113_write_dword(118252, g113_read_dword(118252) + b1);
    }
    if ((s32)sym < 0 || sym != g113_read_dword(118356)) {
        tmp = g113_read_dword(118356);
        if ((s32)tmp >= 0) {
            head_entry = g113_read_dword(tmp * 4 + 104684);
            g113_write_dword(head_entry, b2);
            g113_write_dword(118252, g113_read_dword(118252) + b2);
        }
    }
    g113_write_dword(118288, g113_read_dword(118288) - 1);
    if (g113_read_dword(118288) != 0) {
        g113_tpc_adjust_unsorted(result);
    } else {
        g113_byte_model_update(result);
        g113_write_dword(118288, (g113_read_dword(118300) >> 0xa) + 1);
    }
    return result;
}

/* -- model emit + tree walks (funnel/leaf/context collectors) -------------- */
/* role: emit_funnel_slot_enc (R13) - write one funnel slot, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker
 *            dword [in]; value = the row value dword [in]; returns the advanced slot (R13). */
/* was g113_p05emit_dec */
/* was g113_p05emit_plain */
static u32 g113_emit_funnel_slot_enc(u32 slot, u32 *budget, u32 marker, u32 value)
{

    if ((s32)*budget <= 0) { g113_walk_abort_clamp(); return slot; }
    g113_write_dword(slot, marker);
    g113_write_dword(slot + 4, value);
    slot += 8;
    --*budget;
    if (*budget == 0)
        g113_walk_abort_clamp();
    return slot;
}
/* role: emit_funnel_slot_dec (R12) - write one funnel slot with byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker
 *            dword [in]; value = the row value dword [in]; window_base = flat-image byte base of
 *            the text window, read to dedup the row [in]; returns the advanced slot (R12). */
/* was g113_p05emit_enc */
/* was g113_p05emit_dedup */
static u32 g113_emit_funnel_slot_dec(u32 slot, u32 *budget, u32 marker, u32 value, u32 window_base)
{
    u32 b;
    /* Funnel invariant: never write with an exhausted budget (see
     * g113_emit_funnel_slot_enc). */
    if ((s32)*budget <= 0) { g113_walk_abort_clamp(); return slot; }
    g113_write_dword(slot + 4, value);
    b = (u32)0 - value;
    b >>= 3;
    b = g113_read_byte(window_base + b);
    if (b == g113_read_dword(118356)) return slot;
    g113_write_dword(slot, marker);
    slot += 8;
    --*budget;
    if (*budget == 0)
        g113_walk_abort_clamp();
    return slot;
}

/* role: collect_leaf_rows (R10) - recursive in-order DFS of the funnel, with dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; window_base =
 *            flat-image byte base of the text window (118912) [in]; slot = funnel write cursor
 *            [in/out]; budget = remaining row budget cell [in/out]; marker = the row marker
 *            dword [in]; returns the advanced funnel write cursor (R10). */

static u32 g113_collect_leaf_rows(u32 node, u32 window_base, u32 slot, u32 *budget, u32 marker)
{
    u32 cur, child, right;
    if (g113_ctx_aborted) return slot;

    cur = node;
    child = g113_read_dword(cur);
    if ((s32)child <= 0) {

        slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        if (g113_ctx_aborted) return slot;

        child = g113_read_dword(cur + 4);
        if ((s32)child > 0) {
            right = child;
            child = g113_read_dword(right);
            if ((s32)child <= 0) {
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                if (g113_ctx_aborted) return slot;

                child = g113_read_dword(right + 4);
                if ((s32)child > 0) {
                    slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
                } else {
                    if ((s32)g113_read_dword(right) > 0) {
                        slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                    }
                }
                return slot;
            }

            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
            if (g113_ctx_aborted) return slot;

            child = g113_read_dword(right + 4);
            if ((s32)child <= 0) {
                if ((s32)g113_read_dword(right) > 0) {   /* guard: right.left > 0 */
                    slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                }
                return slot;
            }
            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
            return slot;
        }

        if ((s32)g113_read_dword(cur) > 0) {
            slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        }
        return slot;
    }

    cur = child;
    child = g113_read_dword(cur);
    if ((s32)child <= 0) {

        slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        if (g113_ctx_aborted) return slot;

        child = g113_read_dword(cur + 4);
        if ((s32)child > 0) {
            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
        } else {
            if ((s32)g113_read_dword(cur) > 0) {
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                if (g113_ctx_aborted) return slot;
            }
        }
    } else {
        slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
        if (g113_ctx_aborted) return slot;

        child = g113_read_dword(cur + 4);
        if ((s32)child <= 0) {
            if ((s32)g113_read_dword(cur) > 0) {     /* left.left > 0 (recursed) */
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                if (g113_ctx_aborted) return slot;
            }
        } else {
            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
            if (g113_ctx_aborted) return slot;
        }
    }

    child = g113_read_dword(node + 4);
    if ((s32)child <= 0) {
        if ((s32)g113_read_dword(node) > 0) {    /* node.left > 0 */
            slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        }
        return slot;
    }
    right = child;
    child = g113_read_dword(right);
    if ((s32)child <= 0) {
        slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        if (g113_ctx_aborted) return slot;

        child = g113_read_dword(right + 4);
        if ((s32)child > 0) {
            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
        } else {
            if ((s32)g113_read_dword(right) > 0) {
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
            }
        }
        return slot;
    }

    slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
    if (g113_ctx_aborted) return slot;

    child = g113_read_dword(right + 4);
    if ((s32)child <= 0) {
        if ((s32)g113_read_dword(right) > 0) {   /* right.left > 0 (recursed) */
            slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        }
        return slot;
    }
    slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
    return slot;
}

/* role: collect_leaf_rows_enc (R11) - recursive in-order DFS of the funnel, without dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; slot = funnel write
 *            cursor [in/out]; budget = remaining row budget cell [in/out]; marker = the row
 *            marker dword [in]; returns the advanced funnel write cursor (R11). */

static u32 g113_collect_leaf_rows_enc(u32 node, u32 slot, u32 *budget, u32 marker)
{
    u32 c1, c2;

    c1 = g113_read_dword(node);
    if ((s32)c1 <= 0) {

        slot = g113_emit_funnel_slot_enc(slot, budget, marker, c1);
        if (g113_ctx_aborted) return slot;
        c2 = g113_read_dword(node + 4);
        if ((s32)c2 > 0)
            slot = g113_collect_leaf_rows_enc(c2, slot, budget, marker);

        return slot;
    }

    slot = g113_collect_leaf_rows_enc(c1, slot, budget, marker);
    if (g113_ctx_aborted) return slot;
    c2 = g113_read_dword(node + 4);
    if ((s32)c2 <= 0) {

        if ((s32)g113_read_dword(node) > 0)
            slot = g113_emit_funnel_slot_enc(slot, budget, marker, c2);
    } else {
        slot = g113_collect_leaf_rows_enc(c2, slot, budget, marker);
    }
    return slot;
}

/* role: collect_context_rows (R8) - context-row walk, dedup branch (last cell >= 0) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = trie node pool byte offset to descend from [in]; returns nothing;
 *            consumes one text bit per frame and appends context rows to the global ctx_table. */
static void g113_collect_context_rows(u32 node_off)
{
    u32 node, wbuf, tmp, aux, cnt, slot_sel, pos_bits, walkend;
    u8 winb;
    int step, leaf_stop;


    if (g113_read_dword(118268) >= 0x35) return;
    node = node_off;
    wbuf = 116972;
    tmp = g113_read_dword(118264);
    pos_bits = tmp;
    tmp >>= 3;
    tmp += 118912;
    g113_write_dword(118340, tmp);

    /* one window byte per pass: eight trie frames, one bit each */
    for (;;) {
        g113_write_dword(118340, g113_read_dword(118340) - 1);
        winb = (u8)g113_read_byte(g113_read_dword(118340));
        slot_sel = 0;
        if ((s32)(--pos_bits) < 0) {
            /* bits exhausted: the left slot of this node is the last row */
            tmp = pos_bits;
            tmp++;
            cnt = g113_read_dword(node);
            aux = g113_read_dword(node + 4);
            g113_write_dword(wbuf, aux);
            break;
        }
        leaf_stop = 0;
        for (step = 0; step < 8; step++) {
            slot_sel = (u32)((winb >> 7) & 1) << 2;
            winb = (u8)(winb << 1);
            cnt = g113_read_dword(node + slot_sel);
            slot_sel ^= 4;
            aux = g113_read_dword(node + slot_sel);
            g113_write_dword(wbuf, aux);
            if ((s32)cnt <= 0) { leaf_stop = 1; break; }
            wbuf += 4;
            node = cnt;
            slot_sel = 0;
            if (step < 7) pos_bits--;
        }
        if (leaf_stop) { tmp = pos_bits; break; }
    }

    if (cnt == aux && wbuf != 116972)
        wbuf -= 4;

    walkend = wbuf;
    wbuf = (wbuf - 116972) >> 2;
    wbuf++;
    g113_write_dword(118272, wbuf);
    g113_write_dword(118340, tmp);
    g113_write_dword(118344, node);
    slot_sel ^= 4;
    g113_write_dword(118348, slot_sel);
    if ((s32)cnt <= 0) {
        tmp = g113_read_dword(118236);
        if (g113_read_dword(118272) > tmp) {
            tmp = (u32)0 - cnt;
            tmp >>= 3;
            tmp = g113_read_byte(tmp + 118912);
            if (tmp != g113_read_dword(118356)) {
                g113_write_dword(102216, cnt);
                tmp = g113_read_dword(118272) - g113_read_dword(118236);
                tmp <<= (g113_read_dword(118260) & 31);
                g113_write_dword(118260, g113_read_dword(118260) - 1);
                g113_write_dword(118268, g113_read_dword(118268) + 1);
                g113_write_dword(102212, tmp);
            }
        }
    }

    /* walk the saved context rows back: positive = subtree, negative = leaf byte */
    for (;;) {
        tmp = g113_read_dword(118272);
        if (tmp <= g113_read_dword(118236)) break;
        aux = g113_read_dword(walkend);
        walkend -= 4;
        if ((s32)aux > 0) {
            /* subtree node_off -> DFS ENC */
            wbuf = g113_read_dword(118272) - g113_read_dword(118236);
            cnt = g113_read_dword(118260);
            if (cnt != 0) {
                g113_write_dword(118260, g113_read_dword(118260) - 1);
                cnt >>= 1;
                wbuf <<= (cnt & 31);
            }
            cnt = 0x35 - g113_read_dword(118268);
            slot_sel = g113_read_dword(118268) * 8 + 102212;
            cnt = g113_collect_leaf_rows(aux, 118912, slot_sel, &cnt, wbuf);
            if (g113_ctx_aborted) return;           /* DFS budget abort pivot */
            g113_write_dword(118268, (cnt - 102212) >> 3);
            g113_write_dword(118272, g113_read_dword(118272) - 1);
            continue;
        }
        /* leaf byte: a row is pushed unless it is the last coded byte */
        tmp = (u32)0 - aux;
        tmp >>= 3;
        tmp = g113_read_byte(tmp + 118912);
        if (tmp != g113_read_dword(118356)) {
            tmp = g113_read_dword(118272) - g113_read_dword(118236);
            tmp <<= (g113_read_dword(118260) & 31);
            cnt = g113_read_dword(118268);
            g113_write_dword(cnt * 8 + 102212, tmp);
            g113_write_dword(cnt * 8 + 102216, aux);
            cnt++;
            g113_write_dword(118268, cnt);
            if (cnt == 0x35) {
                g113_walk_unwind();
                return;
            }
        }
        g113_write_dword(118272, g113_read_dword(118272) - 1);
    }
}

/* role: collect_context_rows_enc (R9) - context-row walk, plain branch (last cell < 0) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: root = flat-image byte offset of the trie root (939136) to descend from [in];
 *            returns nothing; consumes one text bit per frame and appends context rows to the
 *            walk buffer (R9). */
static void g113_collect_context_rows_enc(u32 root)
{
    u32 node, wbuf, tmp, aux, cnt, slot_sel, pos_bits, walkend;
    u8 winb;
    int step, leaf_stop;


    if (g113_read_dword(118268) >= 0x35) return;
    node = root;
    wbuf = 116972;
    tmp = g113_read_dword(118264);
    pos_bits = tmp;
    tmp >>= 3;
    tmp += 118912;
    g113_write_dword(118340, tmp);

    /* one window byte per pass: eight trie frames, one bit each */
    for (;;) {
        g113_write_dword(118340, g113_read_dword(118340) - 1);
        winb = (u8)g113_read_byte(g113_read_dword(118340));
        slot_sel = 0;
        if ((s32)(--pos_bits) < 0) {
            /* bits exhausted: the left slot of this node is the last row */
            tmp = pos_bits;
            tmp++;
            cnt = g113_read_dword(node);
            aux = g113_read_dword(node + 4);
            g113_write_dword(wbuf, aux);
            break;
        }
        leaf_stop = 0;
        for (step = 0; step < 8; step++) {
            slot_sel = (u32)((winb >> 7) & 1) << 2;
            winb = (u8)(winb << 1);
            cnt = g113_read_dword(node + slot_sel);
            slot_sel ^= 4;
            aux = g113_read_dword(node + slot_sel);
            g113_write_dword(wbuf, aux);
            if ((s32)cnt <= 0) { leaf_stop = 1; break; }
            wbuf += 4;
            node = cnt;
            slot_sel = 0;
            if (step < 7) pos_bits--;
        }
        if (leaf_stop) { tmp = pos_bits; break; }
    }

    if (cnt == aux && wbuf != 116972)
        wbuf -= 4;

    walkend = wbuf;
    wbuf = (wbuf - 116972) >> 2;
    wbuf++;
    g113_write_dword(118272, wbuf);
    g113_write_dword(118340, tmp);
    g113_write_dword(118344, node);
    slot_sel ^= 4;
    g113_write_dword(118348, slot_sel);
    if ((s32)cnt <= 0) {
        tmp = g113_read_dword(118236);
        if (g113_read_dword(118272) > tmp) {
            g113_write_dword(102216, cnt);
            tmp = g113_read_dword(118272) - g113_read_dword(118236);
            tmp <<= (g113_read_dword(118260) & 31);
            g113_write_dword(118260, g113_read_dword(118260) - 1);
            g113_write_dword(118268, g113_read_dword(118268) + 1);
            g113_write_dword(102212, tmp);
        }
    }

    /* walk the saved context rows back: positive = subtree, negative = leaf byte */
    for (;;) {
        tmp = g113_read_dword(118272);
        if (tmp <= g113_read_dword(118236)) break;
        aux = g113_read_dword(walkend);
        walkend -= 4;
        if ((s32)aux > 0) {
            /* subtree root -> DFS DEC */
            wbuf = g113_read_dword(118272) - g113_read_dword(118236);
            cnt = g113_read_dword(118260);
            if (cnt != 0) {
                g113_write_dword(118260, g113_read_dword(118260) - 1);
                cnt >>= 1;
                wbuf <<= (cnt & 31);
            }
            cnt = 0x35 - g113_read_dword(118268);
            slot_sel = g113_read_dword(118268) * 8 + 102212;
            cnt = g113_collect_leaf_rows_enc(aux, slot_sel, &cnt, wbuf);
            if (g113_ctx_aborted) return;           /* DFS budget abort pivot */
            g113_write_dword(118268, (cnt - 102212) >> 3);
            g113_write_dword(118272, g113_read_dword(118272) - 1);
            continue;
        }
        /* leaf byte: the plain branch pushes it unconditionally */
        tmp = (u32)0 - aux;
        tmp >>= 3;
        tmp = g113_read_byte(tmp + 118912);   /* native loads the byte; this branch never compares it */
        tmp = g113_read_dword(118272) - g113_read_dword(118236);
        tmp <<= (g113_read_dword(118260) & 31);
        cnt = g113_read_dword(118268);
        g113_write_dword(cnt * 8 + 102212, tmp);
        g113_write_dword(cnt * 8 + 102216, aux);
        cnt++;
        g113_write_dword(118268, cnt);
        if (cnt == 0x35) {
            g113_walk_unwind();
            return;
        }
        g113_write_dword(118272, g113_read_dword(118272) - 1);
    }
}

/* role: walk_prep (R14) - dispatcher: symbol cell, counters, shift, depth limit
 * interface: last_byte = the last coded byte, the dispatcher symbol cell (118356); negative
 *            selects the plain branch [in]; text_bitpos = text bit position the trie walk
 *            descends from [in]; returns nothing; resets the walk depth/row/shift state and
 *            launches the context walk (R14). */
static void g113_walk_prep(u32 last_byte, u32 text_bitpos)
{
    u32 tmp, k133, cnt, aux, scanp;

    g113_write_dword(118356, last_byte);
    g113_write_dword(118264, text_bitpos);
    g113_write_dword(118272, 0);
    g113_write_dword(118268, 0);
    tmp = g113_read_dword(50104);
    g113_write_dword(118260, 4);
    tmp += 4;
    tmp = g113_log2_floor(tmp);
    k133 = 307;
    {   u64 m = (u64)tmp * k133;
        tmp = (u32)m;
    }
    tmp >>= 9;
    g113_write_dword(118236, tmp);

    g113_ctx_aborted = 0;
    g113_walk_frame_save();
    if ((s32)last_byte >= 0) {
        g113_collect_context_rows(939136);
        if (g113_ctx_aborted) {
            g113_ctx_aborted = 0;
            g113_collect_context_rows(939136);
        }
    } else {
        g113_collect_context_rows_enc(939136);
        if (g113_ctx_aborted) {
            g113_ctx_aborted = 0;
            g113_collect_context_rows_enc(939136);
        }
    }

    aux = g113_read_dword(50104);
    aux += aux;
    aux = g113_log2_floor(aux);
    tmp = g113_read_dword(102212);

    tmp = (u32)tmp / aux;
    g113_write_dword(118360, tmp);

    cnt = g113_read_dword(118268);
    if (cnt >= 2) {
        scanp = 102220;
        cnt--;
        for (;;) {
            tmp = g113_read_dword(102212);
            if (tmp != g113_read_dword(scanp)) break;
            aux = g113_read_dword(102216);
            if ((s32)aux >= (s32)g113_read_dword(scanp + 4)) {
                {   u32 t = g113_read_dword(scanp + 4);
                    g113_write_dword(scanp + 4, aux);
                    g113_write_dword(102216, t);
                }
            }
            scanp += 8;
            cnt--;
            if (cnt == 0) break;
        }
    }

}

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

/* -- engine printing + session --------------------------------------------- */
/* role: engine_vprintf (R39) - vprintf with a format string from the flat image
 * interface: fmt_off = flat-image byte offset of the NUL-terminated format string [in]; ... =
 *            the printf arguments [in]; returns nothing; prints through vprintf (R39). */

static void g113_engine_vprintf(u32 fmt_off, ...) {
    va_list ap;
    va_start(ap, fmt_off);
    vprintf((const char *)(g113_mem + fmt_off), ap);
    va_end(ap);
}

/* role: dos_clock_seconds (R41) - read the DOS clock: seconds from 1980-01-01
 * interface: unused = argument the native never reads (the port keeps the arity) [in]; returns
 *            the DOS clock as seconds elapsed since 1980-01-01 (R41). */

static u32 g113_dos_clock_seconds(u32 unused) {
    time_t t;
    struct tm *tm_;
    u32 y, days, yy;
    (void)unused;
    t = time(NULL);
    tm_ = localtime(&t);
    y = (u32)tm_->tm_year + 1900;
    days = 0;
    for (yy = 1980; yy < y; yy++) {
        int leap = (yy % 4 == 0 && (yy % 100 != 0 || yy % 400 == 0));
        days += leap ? 366u : 365u;
    }
    days += (u32)tm_->tm_yday;
    return ((days * 24u + (u32)tm_->tm_hour) * 3600u)
         + (u32)tm_->tm_min * 60u + (u32)tm_->tm_sec;
}

/* role: engine_print_line (R40) - line print plus a newline
 * interface: s_off = flat-image byte offset of the NUL-terminated string [in]; returns 0;
 *            prints it to stdout followed by a newline (R40). */

static u32 g113_engine_print_line(u32 s_off) {
    fputs((const char *)(g113_mem + s_off), stdout);
    fputc('\n', stdout);
    return 0;
}

/* role: main_loop (R2) - walk loop: walk_prep, length/literal, trie insert, chunk tail
 * interface: codepos_ptr = code bit cursor [in/out]; total_bits = total input text bits (the
 *            progress denominator) [in]; text_bitpos = text bit position to start the walk
 *            loop at [in]; returns the finished text bit position. */

static u32 g113_main_loop(u32 codepos_ptr, u32 total_bits, u32 text_bitpos) {
    u32 bpos = text_bitpos;                      /* text_bitpos */
    u32 stat = 0;                       /* stat */
    u32 run;
    g113_write_dword(codepos_ptr + 4, 4294967295);
    while (bpos < g113_read_dword(118248)) {
        g113_walk_prep(g113_read_dword(codepos_ptr + 4), bpos);
        run = g113_ctx_encode_decode(codepos_ptr, codepos_ptr + 4, bpos);
        if (run == 0) {
            g113_write_byte(118912 + (bpos >> 3),
                     (u8)g113_process_symbol(g113_read_dword(codepos_ptr + 4), codepos_ptr, bpos));
            g113_insert_trie_node(bpos);
            g113_write_dword(codepos_ptr + 4, 4294967295);
            if (bpos < g113_read_dword(118248)) {
                bpos += 8;
                stat = stat + 1;
            }
        } else {
            if ((int)g113_read_dword(codepos_ptr + 4) >= 0 || g113_read_dword(118360) < 0x2a)
                g113_trie_insert_range(run, bpos);
            stat += run;
            bpos += run << 3;
        }

        if (g113_read_dword(codepos_ptr) >= 65536) {
            g113_write_dword(codepos_ptr, g113_code_chunk_transfer(g113_read_dword(codepos_ptr)));
            g113_write_dword(118308, g113_read_dword(118308) + 65536);
        }
        if ((stat & 2047) == 0 && g113_read_dword(48088) != 0) {
            u32 den = total_bits - (g113_read_dword(118320) >> 3);
            g113_engine_vprintf(50250,
                       100 * (((g113_read_dword(118312) - g113_read_dword(118320)) >> 3)
                              + stat) / den);
        }
    }
    g113_write_dword(118312, g113_read_dword(118312) + (stat << 3));
    return bpos;
}

/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1). */

static u32 g113_engine_session(u32 file_size) {
    u32 i, ci, cp, cell, t0;

    if (g113_read_dword(48088) != 0)
        g113_engine_vprintf(50156, file_size);
    g113_write_dword(118220, 110828);
    g113_write_dword(118228, 112876);
    if (g113_read_dword(50108) == 0)
        g113_write_dword(50108, g113_crc_reflected(1745, 39840));

    g113_write_dword(118252, 4096);
    for (i = 0; i < 256; i++) {
        g113_write_dword(102636 + 8 * i, 0x10);
        g113_write_dword(102636 + 8 * i + 4, i);
        g113_write_dword(104684 + 4 * i, 102636 + 8 * i);
    }

    g113_write_dword(118256, 256);
    for (i = 0; i < 256; i++) {
        g113_write_dword(108780 + 8 * i, 1);
        g113_write_dword(108780 + 8 * i + 4, i);
    }

    g113_memset_bytes(110828, -1, 2048);
    g113_memset_bytes(112876, -1, 4096);
    g113_write_dword(118224, 0);
    g113_write_dword(118216, 0);

    for (ci = 0; ci < 6; ci++) {
        cp = g113_read_dword(50132 + 4 * ci);
        while (cp != 0) { g113_length_model_update(ci); cp--; }
    }
    g113_write_dword(118208, 4294967295);

    g113_stosd_zero_words(256, 105708);
    g113_write_dword(118204, 0);
    g113_write_dword(118212, 0);
    g113_write_dword(118312, 0);
    g113_write_dword(118308, 0);
    g113_write_dword(118304, 1280);
    g113_write_dword(118300, 3072);
    g113_write_dword(118296, 7168);
    g113_write_dword(118292, 16384);

    if (file_size > 820224) {
        g113_write_dword(118248, 6561792);
        g113_write_dword(118240, 939136);
    } else if (g113_read_dword(102064) == 0 && g113_read_dword(50104) == 0) {
        g113_write_dword(118248, (file_size + 256) << 3);          /* DEC fresh */
        g113_write_dword(118240, file_size + 119168);
    } else {
        g113_write_dword(118248, file_size << 3);
        g113_write_dword(118240, file_size + 118912);
    }

    if (g113_read_dword(102064) != 0) {
        g113_stream_read(118912, g113_read_dword(118248) >> 3);      /* ENC */
        g113_stosd_zero_words(2052, 39840);
    } else {
        u32 n = g113_read_dword(118248) >> 2;                   /* DEC */
        if (n >= 8208) n = 8208;
        g113_stream_read(39840, n);
    }

    g113_stosd_zero_words(25632, 7500928);
    g113_write_dword(939140, 0);
    g113_write_dword(939136, 0);
    g113_write_dword(118316, 0);
    g113_write_dword(118232, 939144);
    g113_write_dword(50104, 1);
    g113_write_dword(118288, 1);
    g113_write_dword(118352, 0x10);

    if (g113_read_dword(50108) != 3342809299u) {
        g113_engine_print_line(50175);
        return 0;
    }

    g113_write_dword(118320, g113_read_dword(118316));
    g113_write_dword(118244, (g113_read_dword(118316) >> 3) + 118912);
    g113_write_dword(118368, 0);                                /* cell = 0 */
    t0 = g113_dos_clock_seconds(0);
    while (g113_read_dword(118316) != g113_read_dword(118248)) {
        g113_write_dword(118316, g113_main_loop(118368, file_size, g113_read_dword(118316)));
        if ((g113_read_dword(118312) >> 3) >= file_size) break;
        if (g113_read_dword(102064) == 0) {
            u32 wptr = g113_read_dword(118244);
            if (wptr == 118912)
                g113_stream_write(118912, 205056);
            else if (wptr < 323968)
                g113_stream_write(wptr, 323968 - wptr);
        }
        {   u32 wptr = g113_read_dword(118244) - 205056;
            if (wptr < 118912 || (int)wptr < 0) wptr = 118912;
            g113_write_dword(118244, wptr);
        }

        g113_move_dwords(153792, 323968, 118912);            /* text slide */
        g113_move_dwords(19224, 7526560, 7500928);           /* bitmap slide */
        g113_stosd_zero_words(6408, 7577824);                     /* bitmap tail */
        g113_write_dword(939140, 0);
        g113_write_dword(939136, 0);
        g113_write_dword(118232, 939144);
        g113_write_dword(50104, 1);
        g113_write_dword(118316, 4921344);
        g113_trie_rebuild_from_bitmap();
        if (g113_read_dword(102064) != 0)
            g113_stream_read(734080, 205056);                 /* ENC refill */
        {   u32 processed = g113_read_dword(118312) >> 3;
            if (file_size - processed < 205056) {
                u32 bb = file_size + 615168 - processed;
                g113_write_dword(118248, bb);
                g113_write_dword(118240, bb + 118912);
                g113_write_dword(118248, bb << 3);
            }
        }
    }

    cell = g113_read_dword(118368);
    cell = g113_range_renormalize(cell);
    g113_write_dword(118368, cell);
    g113_write_dword(118308, g113_read_dword(118308) + cell);

    if (g113_read_dword(102064) != 0 && g113_read_dword(48088) != 0) {
        u32 total = g113_read_dword(118308);
        g113_engine_vprintf(50197,
                   (total >> 3) + ((total & 7) ? 1 : 0),
                   total / ((g113_read_dword(118312) - g113_read_dword(118320)) / 0x64));
    }
    if (g113_read_dword(48088) != 0)
        g113_engine_vprintf(50226, g113_dos_clock_seconds(0) - t0);

    if (g113_read_dword(102064) == 0) {
        u32 src = g113_read_dword(118244);
        g113_stream_write(src, (g113_read_dword(118316) >> 3) + 118912 - src);
        return file_size;
    } else {
        cell = g113_read_dword(118368);
        g113_stream_write(39840, (cell >> 3) + ((cell & 7) ? 1 : 0));
        return ((g113_read_dword(118308) >> 3)
                + ((g113_read_dword(118308) & 7) ? 1 : 0));
    }
}

/* -- public API (acb_core_*) ----------------------------------------------- */
/* role: (unlisted) state reset - zero the trie count so the session takes the fresh-DEC window path (the ladder's R45 reset_fresh_state is the 1.23c cell, not a 1.13b role)
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */
void acb_core_reset_first_call(void) {
    g113_write_dword(50104, 0);
}
/* role: (unlisted) UI - set the progress-print flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */
void acb_core_set_progress(int on) {
    g113_write_dword(48088, on ? 1 : 0);
}
/* role: (unlisted) public API - encode entry: seed blobs, set ENC mode, run engine_session (R1)
 * interface: data = input bytes [in]; size = input byte count [in]; stream_off = starting
 *            position of the shared input cursor [in]; out_len = out slot for the archive
 *            length [out]; returns the output accumulator (the encoded archive). */
u8 *acb_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off,
                              u32 *out_len) {
    g113_seed_image_blobs();
    g113_in = data; g113_inlen = size; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(102064, 1);
    if (g113_engine_session(size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - thin wrapper: encode with stream_off = 0
 * interface: data = input bytes [in]; size = input byte count [in]; out_len = out slot for
 *            the archive length [out]; returns the encoded archive. */
u8 *acb_core_encode_stream(const u8 *data, u32 size, u32 *out_len) {
    return acb_core_encode_stream_at(data, size, 0, out_len);
}
/* role: (unlisted) public API - decode entry: seed blobs, set DEC mode, run engine_session (R1)
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; stream_off = starting position of the shared code
 *            cursor [in]; out_len = out slot for the decoded length [out]; returns the
 *            decoded buffer. */
u8 *acb_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                              u32 stream_off, u32 *out_len) {
    g113_seed_image_blobs();
    g113_in = code; g113_inlen = code_len; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(102064, 0);
    if (g113_engine_session(file_size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - thin wrapper: decode with stream_off = 0
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; out_len = out slot for the decoded length [out];
 *            returns the decoded buffer. */
u8 *acb_core_decode_stream(const u8 *code, u32 code_len, u32 file_size,
                           u32 *out_len) {
    return acb_core_decode_stream_at(code, code_len, file_size, 0, out_len);
}

/* ===================== 117a engine twin (p07..p08) ========================= */
/* -- 117a seeds ------------------------------------------------------------- */
/* role: seed_image_blobs (R37) - re-seed the 1.17a .data blob and patch the engine cells
 * interface: no parameters; returns nothing; copies the two .data image blobs (code buffer at
 *            39840, config at 50132) back into the flat image at every API entry (R37). */
/* was g117_seed_buffers */
static void g117_seed_image_blobs(void) {
    u32 sv = g113_read_dword(50840);         /* memcpy would clobber the trie count */
    memcpy(g113_mem + 50752, acb_seed_117_data, sizeof acb_seed_117_data);
    g113_write_dword(50840, sv);
    g113_write_dword(50844, 1068272333);
    g113_write_dword(48832, 18);             /* format marker: 18<<3 = 0x90 */
    g113_write_dword(53648, 0x37);           /* coder cap */
    g113_write_dword(53652, 7);
    g113_write_dword(53656, 0x1f);
}

/* was g117_abort */
static int g117_ctx_aborted;

/* -- 117a walk frame helpers ------------------------------------------------ */
/* role: walk_abort_clamp (R18) - abort entry: clamp the counter, raise the flag
 * interface: no parameters; returns nothing; clamps the funnel counter cell to 0x35 and raises
 *            the abort flag (R18). */
static void g117_walk_abort_clamp(void) {
    g113_write_dword(123232, g113_read_dword(53648));
    g117_ctx_aborted = 1;
}

/* -- 117a coder core: renorm, match measure/copy ---------------------------- */
/* role: range_renormalize (R6) - renormalise the range and emit the carry bit
 * interface: codepos = code bit cursor [in]; returns the code bit cursor after the carry bits
 *            of the refilled window are emitted. */

static u32 g117_range_renormalize(u32 codepos) {
    u32 bc, c_low = 1, c_high = 1;
    bc = g113_read_dword(123176);
    g113_write_dword(123168, g113_read_dword(123168) << 1);
    g113_write_dword(123172, g113_read_dword(123172) << 1);
    for (;;) {
        if (bc == 0) break;
        bc--;
        c_low++;
        if ((s32)g113_read_dword(123168) >= 0) break;
        g113_write_dword(123168, g113_read_dword(123168) << 1);
    }
    bc = g113_read_dword(123176);
    for (;;) {
        if (bc == 0) break;
        bc--;
        c_high++;
        if ((s32)g113_read_dword(123172) < 0) break;
        g113_write_dword(123172, g113_read_dword(123172) << 1);
    }
    g113_write_dword(123168, 2147483647);
    if (c_low > c_high) {
        c_low = c_high;
        g113_write_dword(123168, 2147483648);
    }
    for (;;) {
        if (c_low == 0) break;
        c_low--;
        if ((s32)g113_read_dword(123168) < 0)
            g113_bit_toggle(40576, codepos);
        codepos++;
        g113_write_dword(123168, g113_read_dword(123168) << 1);
        g113_write_dword(123176, g113_read_dword(123176) - 1);
    }
    g113_write_dword(123168, 0);
    g113_write_dword(123172, 4294967295);
    return codepos;
}

/* role: measure_match_run (R20) - match-length measurement
 * interface: max_match = cap on the measured length (window-1) [in]; out_byte = out slot:
 *            the first differing source byte, or -1 on a full match [out]; src_pos = source
 *            window position [in]; returns the matched run length. */

static u32 g117_measure_match_run(u32 max_match, u32 *out_byte, u32 src_pos) {
    u32 lcp = 0;
    u32 m = max_match;
    u32 s = src_pos;
    for (;;) {
        u8 c = g113_read_byte(s);
        if (c != g113_read_byte(g113_read_dword(123244) + lcp)) {
            *out_byte = c;
            return lcp;
        }
        lcp++; s++;
        m--;
        if (m != 0) continue;
        *out_byte = 4294967295;
        return max_match;
    }
}

/* role: copy_match_run (R21) - restored-run copying
 * interface: run_len = the countdown budget the native's arg1 carries (the decoded symbol the
 *            preceding range step returned) [in]; space = the run/window space left [in];
 *            cell = out slot: the byte past the run, or -1 when the space ran out [out];
 *            src = source window position [in]; returns run_len.
 *      MEASURED (the rung's flat image, identity addressing): the
 *            native reads this budget from arg1 at EVERY rung -- 1.17a 0x936e and 1.23c 0x98bc
 *            as `mov eax,[ebp+8]` then `dec eax; js` with `mov eax,[ebp+8]` on both exits, and
 *            1.29b / 2.00c INLINED at 0x9284-0x92af with the budget = eax = the return of the
 *            preceding `call 0x93fc` (range_step), those two rungs byte-identical there but
 *            for the documented 0x20 data-bank shift.  The budget comes from arg1, as it
 *            does at every rung, and the live g129/g200 paths and the 1.13b/1.17a/1.23c
 *            twins all read arg1; taking it from cnt (arg2) is a transcription error. */

static u32 g117_copy_match_run(u32 run_len, u32 space, u32 *cell, u32 src) {
    u32 d = g113_read_dword(123244);

    u32 s = src;
    u32 m = space;
    u32 budget = run_len;
    for (;;) {
        u8 c = g113_read_byte(s);
        budget = budget - 1;
        if ((s32)budget < 0) {
            *cell = c;
            return run_len;
        }
        g113_write_byte(d, c);
        d++; s++;
        m--;
        if (m != 0) continue;
        *cell = 4294967295;
        return run_len;
    }
}

/* -- 117a model: LCP/byte weights + trie insert ----------------------------- */
/* role: tpl_adjust (R25) - adjust the LCP weight and its ring
 * interface: sym = the match-length symbol whose LCP weight is bumped [in]; returns nothing;
 *            the bump is balanced against the SL step ring (evicted symbol loses the same weight). */

static void g117_tpl_adjust(u32 sym) {
    g113_write_word(sym * 8 + 108404, (u16)(g113_read_word(sym * 8 + 108404) + 4));
    u32 idx = g113_read_dword(123188);
    u32 e = (idx + 1) & 2047;
    g113_write_dword(123188, e);
    u32 slot = g113_read_dword(123192) + idx * 4;
    u32 old = g113_read_dword(slot);
    g113_write_dword(slot, sym);
    if ((s32)old >= 0)
        g113_write_word(old * 8 + 108404, (u16)(g113_read_word(old * 8 + 108404) - 4));
    else
        g113_write_dword(123220, g113_read_dword(123220) + 4);
}

/* role: insert_trie_node (R22) - trie node insert at one position
 * interface: pos = text bit position of the byte to insert into the trie [in]; returns nothing;
 *            descends the trie from pos-1 and links a fresh leaf node when the slot is unlinked. */

static void g117_insert_trie_node(u32 pos) {
    u32 tmp, node, limit, slot_idx;
    tmp = g113_read_dword(123296);
    node = g113_read_dword(123300);
    slot_idx = g113_read_dword(123304);
    tmp = pos - tmp;                       /* sub + neg */
    limit = g113_read_dword(50840) + 0x20;
    limit = g113_log2_floor(limit) << 4;
    if ((u32)tmp > limit) {
        /* the walk ran deeper than a fresh leaf's slot: link it into the
         * quadratic slot at the computed position */
        if ((s32)g113_read_dword(slot_idx + node) > 0) return;
        tmp = pos;
        limit = tmp + g113_read_dword(slot_idx + node);       /* pos + slot */
        if ((u32)limit < 2048) return;
        tmp = pos >> 3;
        g113_bit_toggle(15164368, tmp);
        tmp = (u32)(0 - (tmp << 3));
        g113_write_dword(slot_idx + node, tmp);
        return;
    }
    /* short enough: allocate a fresh 8-byte tree node */
    if ((s32)g113_read_dword(slot_idx + node) > 0) return;
    tmp = pos >> 3;
    g113_bit_toggle(15164368, tmp);
    tmp = (u32)(0 - (tmp << 3));
    limit = g113_read_dword(123196);
    g113_write_dword(limit, tmp);
    g113_write_dword(limit + 4, tmp);
    g113_write_dword(slot_idx + node, limit);
    g113_write_dword(123196, limit + 8);
    g113_write_dword(50840, g113_read_dword(50840) + 1);
}

/* -- 117a coder core: chunk transfer ---------------------------------------- */
/* role: code_chunk_transfer (R7) - transfer the bit cursor across the 0x10000-bit chunk edge
 * interface: bitpos = code bit cursor just past the 0x10000-bit chunk edge [in]; returns the
 *            cursor shifted down by 0x10000 after the chunk is flushed/refilled. */
static u32 g117_code_chunk_transfer(u32 bitpos) {
    if (g113_read_dword(102828) != 0) {
        g113_stream_write(40576, 8192);
        g113_move_dwords(4, 48768, 40576);
        g113_stosd_zero_words(2048, 40592);
    } else {
        g113_move_dwords(4, 48768, 40576);
        g113_stream_read(40592, 8192);
    }
    return bitpos + 4294901760;
}

/* -- 117a model: byte weights + trie range insert --------------------------- */
/* role: tpc_adjust_unsorted (R27) - byte-model weight adjustment without resorting
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing;
 *            bumps the entry weight by 0xd and balances it against the SC step ring, with no
 *            list resorting (R27). */

/* was g117_THROTTLE_9ab3 */
static void g117_tpc_adjust_unsorted(u32 sym) {
    u32 ring_idx, tmp, idx;
    idx = sym;
    ring_idx = g113_read_dword(idx * 4 + 110452);
    g113_write_dword(ring_idx, g113_read_dword(ring_idx) + 0x13);
    ring_idx = g113_read_dword(123180);
    tmp = ring_idx + 1;
    if (tmp == 363) tmp = 0;
    g113_write_dword(123180, tmp);
    tmp = g113_read_dword(123184);
    ring_idx = tmp + ring_idx * 4;
    tmp = g113_read_dword(ring_idx);
    g113_write_dword(ring_idx, idx);
    if ((s32)tmp >= 0) {
        ring_idx = g113_read_dword(tmp * 4 + 110452);
        g113_write_dword(ring_idx, g113_read_dword(ring_idx) - 0x13);
    } else {
        g113_write_dword(123216, g113_read_dword(123216) + 0x13);
    }
}

/* role: tpc_adjust (R26) - byte-model weight adjustment with list resorting
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing;
 *            the entry is bubbled down the ordered list and the bump balanced against the
 *            SC step ring (the evicted symbol is bubbled back up). */

/* was g117_THROTTLE_9b00 */
static void g117_tpc_adjust(u32 sym) {
    u32 stride = 8;
    u32 node, adj, va, vb;
    node = g113_read_dword(sym * 4 + 110452);
    adj = node;
    g113_write_dword(node, g113_read_dword(node) + 0x13);
    adj -= stride;
    for (;;) {
        va = g113_read_dword(node);
        vb = g113_read_dword(adj);
        if (!((s32)va > (s32)vb)) break;
        if ((u32)node <= 111476) break;
        g113_write_dword(node, vb);
        g113_write_dword(adj, va);
        va = g113_read_dword(node + 4);
        vb = g113_read_dword(adj + 4);
        g113_write_dword(node + 4, vb);
        g113_write_dword(adj + 4, va);
        g113_write_dword(vb * 4 + 110452, node);
        g113_write_dword(va * 4 + 110452, adj);
        node -= stride;
        adj -= stride;
        va = g113_read_dword(node);
        vb = g113_read_dword(adj);
        if ((s32)va > (s32)vb) continue;
        break;
    }

    vb = g113_read_dword(123180);
    node = g113_read_dword(123184);
    va = g113_read_dword(node + vb * 4);
    g113_write_dword(node + vb * 4, sym);
    vb++;
    if (vb == 363) vb = 0;
    g113_write_dword(123180, vb);
    if ((s32)va >= 0) {
        node = g113_read_dword(va * 4 + 110452);
        adj = node;
        g113_write_dword(node, g113_read_dword(node) - 0x13);
        adj += stride;
        for (;;) {
            va = g113_read_dword(node);
            vb = g113_read_dword(adj);
            if (!((s32)va < (s32)vb)) break;
            if ((u32)adj >= 113524) break;
            g113_write_dword(node, vb);
            g113_write_dword(adj, va);
            va = g113_read_dword(node + 4);
            vb = g113_read_dword(adj + 4);
            g113_write_dword(node + 4, vb);
            g113_write_dword(adj + 4, va);
            g113_write_dword(vb * 4 + 110452, node);
            g113_write_dword(va * 4 + 110452, adj);
            node += stride;
            adj += stride;
            va = g113_read_dword(node);
            vb = g113_read_dword(adj);
            if ((s32)va < (s32)vb) continue;
            break;
        }
    } else {
        g113_write_dword(123216, g113_read_dword(123216) + 0x13);
    }
}

/* role: trie_insert_range (R23) - insert over a position range (match extender)
 * interface: run_len = the run length bounding the insert loop [in]; text_bitpos = text bit
 *            position base of the first insert, +8 per step [in]; returns nothing; extends the
 *            trie over the range.  The walk depth is the derived local
 *            iters = min(bsr(run_len + run_len/2 + 1) + 1, run_len).
 *            (R23; native 0x84ec, two args [ebp+8]=A [ebp+0xc]=B). */

static void g117_trie_insert_range(u32 run_len, u32 text_bitpos) {
    u32 lvl_pos, tmp, node, slot_idx, child, win_ptr, pos0;
    u8 winb;
    u32 carry_bit;
    u32 cnt, pos;
    int step, done, first;

    lvl_pos = text_bitpos;
    child = run_len;
    node = child;
    tmp = child;
    node >>= 1;
    tmp += node;
    tmp++;
    tmp = g113_log2_floor(tmp);
    tmp++;
    if (tmp > child) tmp = child;
    cnt = tmp;                              /* entry pushes: {text_bitpos, cnt} */
    pos = lvl_pos;
    first = 1;
    for (;;) {
        if (first) {
            /* the caller seeded the walk state in cells 123296/123300/123304 */
            first = 0;
            pos0 = pos;
            lvl_pos = g113_read_dword(123296);
            node = g113_read_dword(123300);
            child = g113_read_dword(123304);
        } else {
            /* per-position walk */
            lvl_pos = pos;
            pos0 = lvl_pos;
            node = 1795024;
            slot_idx = lvl_pos >> 3;
            win_ptr = slot_idx + 123856;
            done = 0;
            while (!done) {
                /* one window byte per pass: eight trie frames, one bit each */
                win_ptr--;
                winb = g113_read_byte(win_ptr);
                for (step = 0; step < 8; step++) {
                    slot_idx = 0;
                    lvl_pos--;
                    if ((s32)lvl_pos < 0) { lvl_pos++; done = 1; break; }
                    carry_bit = 0; winb = g113_rotate_left_carry8(winb, 1, &carry_bit);
                    slot_idx = g113_rotate_left_carry(slot_idx, 3, &carry_bit);
                    child = g113_read_dword(slot_idx + node);
                    if ((s32)child <= 0) { done = 1; break; }
                    node = child;
                }
            }
            child = slot_idx;
        }
        /* insert handler: link the position into the trie slot it reached */
        lvl_pos = pos0 - lvl_pos;                           /* depth (sub/neg) */
        slot_idx = g113_read_dword(50840) + 0x20;
        slot_idx = g113_log2_floor(slot_idx) << 4;
        if ((u32)lvl_pos <= slot_idx) {
            if ((s32)g113_read_dword(child + node) <= 0) {
                lvl_pos = pos0 >> 3;
                g113_bit_toggle(15164368, lvl_pos);
                lvl_pos = (u32)(0 - (lvl_pos << 3));
                slot_idx = g113_read_dword(123196);
                g113_write_dword(slot_idx, lvl_pos);
                g113_write_dword(slot_idx + 4, lvl_pos);
                g113_write_dword(child + node, slot_idx);
                g113_write_dword(123196, slot_idx + 8);
                g113_write_dword(50840, g113_read_dword(50840) + 1);
            }
        } else {
            if ((s32)g113_read_dword(child + node) <= 0) {
                lvl_pos = pos0;
                slot_idx = lvl_pos + g113_read_dword(child + node);
                if ((u32)slot_idx >= 2048) {
                    lvl_pos = pos0 >> 3;
                    g113_bit_toggle(15164368, lvl_pos);
                    lvl_pos = (u32)(0 - (lvl_pos << 3));
                    g113_write_dword(child + node, lvl_pos);
                }
            }
        }
        pos += 8;
        cnt--;
        if (cnt == 0) break;
    }
}

/* -- 117a walk frame helpers (frame save) ----------------------------------- */
/* role: walk_frame_save (R15) - frame save for the unwinder
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */

static void g117_walk_frame_save(void)
{
    g117_ctx_aborted = 0;

}

/* -- 117a model emit + tree walks ------------------------------------------- */
/* role: emit_funnel_slot_dec (R12) - write one funnel slot with byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker
 *            dword [in]; value = the row value dword [in]; window_base = flat-image byte base of
 *            the text window, read to dedup the row [in]; returns the advanced slot (R12). */

/* was g117_p05emit_dec */
static u32 g117_emit_funnel_slot_dec(u32 slot, u32 *budget, u32 marker, u32 value, u32 window_base)
{
    g113_write_dword(slot + 4, value);
    if (g113_read_byte(window_base + ((u32)(0 - value) >> 3)) == g113_read_dword(123312))
        return slot;
    g113_write_dword(slot, marker);
    slot += 8;
    if (--*budget == 0) g117_walk_abort_clamp();
    return slot;
}

/* role: emit_funnel_slot_enc (R13) - write one funnel slot, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker dword
 *            [in]; value = the row value dword, written at slot+stride [in]; stride = the byte
 *            distance from the marker dword to the value dword [in]; returns the advanced slot. */

/* was g117_p05emit_enc */
static u32 g117_emit_funnel_slot_enc(u32 slot, u32 *budget, u32 marker, u32 value, u32 stride)
{
    g113_write_dword(slot, marker);
    g113_write_dword(slot + stride, value);
    slot += 8;
    if (--*budget == 0) g117_walk_abort_clamp();
    return slot;
}

/* role: collect_leaf_rows (R10) - recursive in-order DFS of the funnel, with dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; window_base =
 *            flat-image byte base of the text window (118912) [in]; slot = funnel write cursor
 *            [in/out]; budget = remaining row budget cell [in/out]; marker = the row marker
 *            dword [in]; returns the advanced funnel write cursor (R10). */

static u32 g117_collect_leaf_rows(u32 node, u32 window_base, u32 slot, u32 *budget, u32 marker)
{
    u32 n, c, l, r;
    if (g117_ctx_aborted) return window_base;                     /* unwound in real asm */
    n = node;
    l = g113_read_dword(n);
    if ((s32)l <= 0) {
        window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, l, marker);
        if (g117_ctx_aborted) return window_base;
        r = g113_read_dword(n + 4);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(n) > 0)
                window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
            return window_base;
        }

        c = r;
        l = g113_read_dword(c);
        if ((s32)l <= 0) {
            window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, l, marker);
            if (g117_ctx_aborted) return window_base;
            r = g113_read_dword(c + 4);
            if ((s32)r > 0)
                window_base = g117_collect_leaf_rows(r, window_base, slot, budget, marker);
            else if ((s32)g113_read_dword(c) > 0)
                window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
            return window_base;
        }
        window_base = g117_collect_leaf_rows(l, window_base, slot, budget, marker);
        if (g117_ctx_aborted) return window_base;
        r = g113_read_dword(c + 4);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(c) > 0)
                window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
            return window_base;
        }
        window_base = g117_collect_leaf_rows(r, window_base, slot, budget, marker);
        return window_base;
    }

    /* left child: descend (or emit the leaf), then continue with the right side */
    c = l;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, l, marker);
        if (g117_ctx_aborted) return window_base;
        r = g113_read_dword(c + 4);
        if ((s32)r > 0) {
            window_base = g117_collect_leaf_rows(r, window_base, slot, budget, marker);
            if (g117_ctx_aborted) return window_base;
        } else if ((s32)g113_read_dword(c) > 0) {
            window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
        }
    } else {
        window_base = g117_collect_leaf_rows(l, window_base, slot, budget, marker);
        if (g117_ctx_aborted) return window_base;
        r = g113_read_dword(c + 4);
        if ((s32)r > 0) {
            window_base = g117_collect_leaf_rows(r, window_base, slot, budget, marker);
            if (g117_ctx_aborted) return window_base;
        } else if ((s32)g113_read_dword(c) > 0) {
            window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
        }
    }

    r = g113_read_dword(n + 4);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(n) > 0)
            window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
        return window_base;
    }

    c = r;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, l, marker);
        if (g117_ctx_aborted) return window_base;
        r = g113_read_dword(c + 4);
        if ((s32)r > 0)
            window_base = g117_collect_leaf_rows(r, window_base, slot, budget, marker);
        else if ((s32)g113_read_dword(c) > 0)
            window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
        return window_base;
    }
    window_base = g117_collect_leaf_rows(l, window_base, slot, budget, marker);
    if (g117_ctx_aborted) return window_base;
    r = g113_read_dword(c + 4);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(c) > 0)
            window_base = g117_emit_funnel_slot_dec(window_base, budget, slot, r, marker);
        return window_base;
    }
    window_base = g117_collect_leaf_rows(r, window_base, slot, budget, marker);
    return window_base;
}

/* role: collect_leaf_rows_enc (R11) - recursive in-order DFS of the funnel, without dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; buf = funnel write
 *            cursor [in/out]; marker = the row marker dword [in]; budget = remaining row budget cell
 *            [in/out]; stride = the byte distance from a node's key to its value [in]; returns
 *            the advanced funnel write cursor. */

static u32 g117_collect_leaf_rows_enc(u32 node, u32 buf, u32 marker, u32 *budget, u32 stride)
{
    u32 n, c, l, r;
    if (g117_ctx_aborted) return buf;
    n = node;
    l = g113_read_dword(n);
    if ((s32)l <= 0) {
        buf = g117_emit_funnel_slot_enc(buf, budget, marker, l, stride);
        if (g117_ctx_aborted) return buf;
        r = g113_read_dword(n + stride);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(n) > 0)
                buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
            return buf;
        }

        c = r;
        l = g113_read_dword(c);
        if ((s32)l <= 0) {
            buf = g117_emit_funnel_slot_enc(buf, budget, marker, l, stride);
            if (g117_ctx_aborted) return buf;
            r = g113_read_dword(c + stride);
            if ((s32)r > 0)
                buf = g117_collect_leaf_rows_enc(r, buf, marker, budget, stride);
            else if ((s32)g113_read_dword(c) > 0)
                buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
            return buf;
        }
        buf = g117_collect_leaf_rows_enc(l, buf, marker, budget, stride);
        if (g117_ctx_aborted) return buf;
        r = g113_read_dword(c + stride);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(c) > 0)
                buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
            return buf;
        }
        buf = g117_collect_leaf_rows_enc(r, buf, marker, budget, stride);
        return buf;
    }

    /* left child: descend (or emit the leaf), then continue with the right side */
    c = l;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        buf = g117_emit_funnel_slot_enc(buf, budget, marker, l, stride);
        if (g117_ctx_aborted) return buf;
        r = g113_read_dword(c + stride);
        if ((s32)r > 0) {
            buf = g117_collect_leaf_rows_enc(r, buf, marker, budget, stride);
            if (g117_ctx_aborted) return buf;
        } else if ((s32)g113_read_dword(c) > 0) {
            buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
        }
    } else {
        buf = g117_collect_leaf_rows_enc(l, buf, marker, budget, stride);
        if (g117_ctx_aborted) return buf;
        r = g113_read_dword(c + stride);
        if ((s32)r > 0) {
            buf = g117_collect_leaf_rows_enc(r, buf, marker, budget, stride);
            if (g117_ctx_aborted) return buf;
        } else if ((s32)g113_read_dword(c) > 0) {
            buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
        }
    }

    r = g113_read_dword(n + stride);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(n) > 0)
            buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
        return buf;
    }

    c = r;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        buf = g117_emit_funnel_slot_enc(buf, budget, marker, l, stride);
        if (g117_ctx_aborted) return buf;
        r = g113_read_dword(c + stride);
        if ((s32)r > 0)
            buf = g117_collect_leaf_rows_enc(r, buf, marker, budget, stride);
        else if ((s32)g113_read_dword(c) > 0)
            buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
        return buf;
    }
    buf = g117_collect_leaf_rows_enc(l, buf, marker, budget, stride);
    if (g117_ctx_aborted) return buf;
    r = g113_read_dword(c + stride);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(c) > 0)
            buf = g117_emit_funnel_slot_enc(buf, budget, marker, r, stride);
        return buf;
    }
    buf = g117_collect_leaf_rows_enc(r, buf, marker, budget, stride);
    return buf;
}

/* role: collect_context_rows (R8) - context-row walk, dedup branch (last cell >= 0) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = trie node pool byte offset to descend from [in]; returns nothing;
 *            consumes one text bit per frame and appends context rows to the global ctx_table. */

/* was g117_DECHELPER_8a70 */
static void g117_collect_context_rows(u32 node_off)
{
    u32 nd, wbuf, tmp, cnt, aux, slot_sel, pos_bits, fend;
    u8 winb;
    u32 carry_bit;
    int step, leaf_stop;

    nd = node_off;
    wbuf = 103236;
    pos_bits = g113_read_dword(123228);
    tmp = (pos_bits >> 3) + 123856;
    g113_write_dword(123296, tmp);

    /* one window byte per pass: eight trie frames, one bit each */
    for (;;) {
        g113_write_dword(123296, g113_read_dword(123296) - 1);
        winb = g113_read_byte(g113_read_dword(123296));
        slot_sel = 0;
        if ((s32)(--pos_bits) < 0) {
            /* bits exhausted: the left slot of this node is the last row */
            tmp = pos_bits;
            tmp++;
            cnt = g113_read_dword(nd);
            aux = g113_read_dword(nd + 4);
            g113_write_dword(wbuf, aux);
            break;
        }
        leaf_stop = 0;
        for (step = 0; step < 8; step++) {
            slot_sel = (u32)((winb >> 7) & 1) << 2;
            winb = (u8)(winb << 1);
            cnt = g113_read_dword(nd + slot_sel);
            slot_sel ^= 4;
            aux = g113_read_dword(nd + slot_sel);
            g113_write_dword(wbuf, aux);
            if ((s32)cnt <= 0) { leaf_stop = 1; break; }
            wbuf += 4;
            nd = cnt;
            slot_sel = 0;
            if (step < 7) pos_bits--;
        }
        if (leaf_stop) { tmp = pos_bits; break; }
    }

    if (cnt == aux && wbuf != 103236)
        wbuf -= 4;

    fend = wbuf;
    wbuf = ((wbuf - 103236) >> 2) + 1;
    g113_write_dword(123236, wbuf);
    g113_write_dword(123296, tmp);
    g113_write_dword(123300, nd);
    slot_sel ^= 4;
    g113_write_dword(123304, slot_sel);

    if ((s32)cnt <= 0) {
        tmp = g113_read_dword(123200);                        /* K */
        if ((u32)tmp < g113_read_dword(123236)) {
            tmp = (u32)(0 - cnt) >> 3;
            if (g113_read_byte(tmp + 123856) != g113_read_dword(123312)) {
                g113_write_dword(104536, cnt);
                tmp = g113_read_dword(123236) - g113_read_dword(123200);    /* count - K */
                slot_sel = g113_read_dword(123224);                  /* shift */
                tmp <<= (slot_sel & 31);
                g113_write_dword(123224, slot_sel - 1);
                g113_write_dword(123232, g113_read_dword(123232) + 1);
                g113_write_dword(104532, tmp);
            }
        }
    }

    /* walk the saved context rows back: positive = subtree, negative = leaf byte */
    for (;;) {
        if ((u32)g113_read_dword(123236) <= g113_read_dword(123200)) return;
        aux = g113_read_dword(fend);
        fend -= 4;
        if ((s32)aux > 0) {
            /* subtree node_off -> DFS A */
            wbuf = g113_read_dword(123236) - g113_read_dword(123200);
            slot_sel = g113_read_dword(123224);
            if (slot_sel != 0) {
                g113_write_dword(123224, slot_sel - 1);
                slot_sel >>= 1;
                wbuf <<= (slot_sel & 31);
            }
            slot_sel = g113_read_dword(53648) - g113_read_dword(123232);
            cnt = g113_read_dword(123232) * 8 + 104532;
            nd = aux;
            aux = 123856;
            {   u32 db = slot_sel;
                cnt = g117_collect_leaf_rows(nd, cnt, wbuf, &db, aux);
                if (g117_ctx_aborted) return;              /* unwound in real asm */
            }
            cnt = (cnt - 104532) >> 3;
            g113_write_dword(123232, cnt);
            g113_write_dword(123236, g113_read_dword(123236) - 1);
            continue;
        }
        /* negative funnel value: append leaf unless it is the last coded byte */
        tmp = (u32)(0 - aux) >> 3;
        if (g113_read_byte(tmp + 123856) != g113_read_dword(123312)) {
            tmp = g113_read_dword(123236) - g113_read_dword(123200);
            slot_sel = g113_read_dword(123224);
            tmp <<= (slot_sel & 31);
            slot_sel = g113_read_dword(123232);
            g113_write_dword(slot_sel * 8 + 104532, tmp);
            g113_write_dword(slot_sel * 8 + 104536, aux);
            slot_sel++;
            g113_write_dword(123232, slot_sel);
            if (slot_sel == g113_read_dword(53648)) {
                g117_walk_abort_clamp();
                return;                                /* unwound in real asm */
            }
        }
        g113_write_dword(123236, g113_read_dword(123236) - 1);
    }
}

/* role: collect_context_rows_enc (R9) - context-row walk, plain branch (no dedup) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: root = flat-image byte offset of the trie root (939136) to descend from [in];
 *            returns nothing; consumes one text bit per frame and appends context rows to the
 *            walk buffer (R9). */

/* was g117_ENCHELPER_8d10 */
static void g117_collect_context_rows_enc(u32 root)
{
    u32 nd, wbuf, tmp, cnt, aux, slot_sel, pos_bits, fend;
    u8 winb;
    u32 carry_bit;
    int step, leaf_stop;

    nd = root;
    wbuf = 103236;                                  /* funnel collector */
    pos_bits = g113_read_dword(123228);                    /* bitpos */
    tmp = (pos_bits >> 3) + 123856;
    g113_write_dword(123296, tmp);                         /* window ptr */

    /* one window byte per pass: eight trie frames, one bit each */
    for (;;) {
        g113_write_dword(123296, g113_read_dword(123296) - 1);
        winb = g113_read_byte(g113_read_dword(123296));           /* window byte */
        slot_sel = 0;
        if ((s32)(--pos_bits) < 0) {
            /* bits exhausted: the left slot of this node is the last row */
            tmp = pos_bits;
            tmp++;
            cnt = g113_read_dword(nd);
            aux = g113_read_dword(nd + 4);
            g113_write_dword(wbuf, aux);
            break;
        }
        leaf_stop = 0;
        for (step = 0; step < 8; step++) {
            slot_sel = (u32)((winb >> 7) & 1) << 2;
            winb = (u8)(winb << 1);
            cnt = g113_read_dword(nd + slot_sel);          /* child-left */
            slot_sel ^= 4;
            aux = g113_read_dword(nd + slot_sel);          /* child-right */
            g113_write_dword(wbuf, aux);                   /* funnel slot */
            if ((s32)cnt <= 0) { leaf_stop = 1; break; }  /* orphan */
            wbuf += 4;
            nd = cnt;
            slot_sel = 0;
            if (step < 7) pos_bits--;
        }
        if (leaf_stop) { tmp = pos_bits; break; }
    }

    if (cnt == aux && wbuf != 103236)
        wbuf -= 4;

    fend = wbuf;
    wbuf = ((wbuf - 103236) >> 2) + 1;
    g113_write_dword(123236, wbuf);
    g113_write_dword(123296, tmp);
    g113_write_dword(123300, nd);
    slot_sel ^= 4;
    g113_write_dword(123304, slot_sel);

    if ((u32)g113_read_dword(123264) > 4094) {
        g117_walk_abort_clamp();
        return;                                     /* unwound in real asm */
    }
    if ((s32)cnt <= 0) {
        tmp = g113_read_dword(123200);                        /* K */
        if ((u32)tmp < g113_read_dword(123236)) {
            g113_write_dword(104536, cnt);
            tmp = g113_read_dword(123236) - g113_read_dword(123200);    /* count - K */
            slot_sel = g113_read_dword(123224);                  /* shift */
            tmp <<= (slot_sel & 31);
            g113_write_dword(123224, slot_sel - 1);
            g113_write_dword(123232, g113_read_dword(123232) + 1);
            g113_write_dword(104532, tmp);
        }
    }

    /* walk the saved context rows back: positive = subtree, negative = leaf byte */
    for (;;) {
        if ((u32)g113_read_dword(123236) <= g113_read_dword(123200)) return;
        aux = g113_read_dword(fend);
        fend -= 4;
        if ((s32)aux > 0) {
            /* subtree root -> DFS B */
            wbuf = g113_read_dword(123236) - g113_read_dword(123200);
            slot_sel = g113_read_dword(123224);
            if (slot_sel != 0) {
                g113_write_dword(123224, slot_sel - 1);
                slot_sel >>= 1;
                wbuf <<= (slot_sel & 31);
            }
            slot_sel = g113_read_dword(53648) - g113_read_dword(123232);
            cnt = g113_read_dword(123232) * 8 + 104532;
            nd = aux;
            aux = 4;
            {   u32 db = slot_sel;
                cnt = g117_collect_leaf_rows_enc(nd, cnt, wbuf, &db, aux);
                if (g117_ctx_aborted) return;              /* unwound in real asm */
            }
            cnt = (cnt - 104532) >> 3;
            g113_write_dword(123232, cnt);
            g113_write_dword(123236, g113_read_dword(123236) - 1);
            continue;
        }
        /* negative funnel value: append leaf (the plain branch never dedups) */
        tmp = g113_read_dword(123236) - g113_read_dword(123200);
        slot_sel = g113_read_dword(123224);
        tmp <<= (slot_sel & 31);
        slot_sel = g113_read_dword(123232);
        g113_write_dword(slot_sel * 8 + 104532, tmp);
        g113_write_dword(slot_sel * 8 + 104536, aux);
        slot_sel++;
        g113_write_dword(123232, slot_sel);
        if (slot_sel == g113_read_dword(53648)) {
            g117_walk_abort_clamp();
            return;                                    /* unwound in real asm */
        }
        g113_write_dword(123236, g113_read_dword(123236) - 1);
    }
}

/* -- 117a engine printing + session ----------------------------------------- */
/* role: engine_vprintf (R39) - vprintf with a format string from the flat image
 * interface: fmt_off = flat-image byte offset of the NUL-terminated format string [in]; ... =
 *            the printf arguments [in]; returns nothing; prints through vprintf (R39). */

static void g117_engine_vprintf(u32 fmt_off, ...) {
    va_list ap;
    va_start(ap, fmt_off);
    vprintf((const char *)(g113_mem + fmt_off), ap);
    va_end(ap);
}

static u32 g117_ctx_encode_decode(u32 *abp, u32 *last, u32 pos);
static u32 g117_process_symbol(u32 sym, u32 *abp, u32 pos);

/* role: main_loop (R2) - walk loop: walk_prep, length/literal, trie insert, chunk tail
 * interface: codepos_ptr = code bit cursor [in/out]; total_bits = total input text bits (the
 *            progress denominator) [in]; text_bitpos = text bit position to start the walk
 *            loop at [in]; returns the finished text bit position. */

static u32 g117_main_loop(u32 *codepos_ptr, u32 total_bits, u32 text_bitpos) {
    u32 kxl = *codepos_ptr;

    u32 cnt = 0;
    u32 last = 4294967295;
    u32 run_len;
    u32 bitpos = text_bitpos;
    while (bitpos < g113_read_dword(123212)) {
        u32 walk_base, derived_limit;
        g113_write_dword(123312, last);
        g113_write_dword(123228, bitpos);
        g113_write_dword(123236, 0);
        g113_write_dword(123232, 0);
        g113_write_dword(123224, 4);
        walk_base = (g113_log2_floor(g113_read_dword(50840) + 4) * 307) >> 9;
        g113_write_dword(123200, walk_base);
        if ((s32)last < 0) {
            g117_walk_frame_save();
            g117_collect_context_rows_enc(1795024);
        } else {
            g117_walk_frame_save();
            g117_collect_context_rows(1795024);
        }

        derived_limit = g113_read_dword(104532) / g113_log2_floor(g113_read_dword(50840) * 2);
        g113_write_dword(123316, derived_limit);
        if (g113_read_dword(123232) >= 2) {
            u32 wp = 104540;                     /* &buf[1].off */
            u32 n = g113_read_dword(123232) - 1;
            u32 off0 = g113_read_dword(104532);
            for (;;) {
                if (off0 != g113_read_dword(wp)) break;
                if ((s32)g113_read_dword(104536) >= (s32)g113_read_dword(wp + 4)) {
                    u32 t = g113_read_dword(wp + 4);
                    g113_write_dword(wp + 4, g113_read_dword(104536));
                    g113_write_dword(104536, t);
                }
                wp += 8; n--;
                if (n == 0) break;
            }
        }
        run_len = g117_ctx_encode_decode(&kxl, &last, bitpos);
        if (run_len == 0) {
            u8 lastb = (u8)g117_process_symbol(last, &kxl, bitpos);
            g113_write_byte(123856 + (bitpos >> 3), lastb);
            g113_write_byte(g113_read_dword(102976) + 102980, lastb);
            g117_insert_trie_node(bitpos);
            last = 4294967295;
            if (bitpos < g113_read_dword(123212)) {
                bitpos += 8;
                cnt++;
            }
        } else {
            u8 lastb = g113_read_byte(123856 + (bitpos >> 3));
            g113_write_byte(g113_read_dword(102976) + 102980, lastb);
            if ((s32)last >= 0 || g113_read_dword(123316) < 0x2a)
                g117_trie_insert_range(run_len, bitpos);
            cnt += run_len;
            bitpos += run_len << 3;
        }

        g113_write_dword(102976, g113_read_byte(123856 + ((bitpos - 8) >> 3)));
        if (kxl >= 65536) {
            kxl = g117_code_chunk_transfer(kxl);
            g113_write_dword(123272, g113_read_dword(123272) + 65536);
        }
        if ((cnt & 2047) == 0 && g113_read_dword(48824) != 0) {
            u32 den = total_bits - (g113_read_dword(123284) >> 3);
            g117_engine_vprintf(51002,
                       100 * (((g113_read_dword(123276) - g113_read_dword(123284)) >> 3)
                              + cnt) / den);
        }
    }
    *codepos_ptr = kxl;
    g113_write_dword(123276, g113_read_dword(123276) + (cnt << 3));
    return bitpos;
}

/* -- 117a coder core: range step + symbol coders ---------------------------- */
/* role: range_step (R5) - arithmetic coder step over the table
 * interface: model_total = model total weight [in]; codepos_out = pointer to the code bit cursor
 *            [in/out]; symbol = symbol to encode (>= 0) or -1 to decode [in]; table = pointer to
 *            the interleaved {weight, value} model table [in]; returns the value field of the
 *            selected entry (the coded symbol).  NOTE: the total-weight parameter is named
 *            model_total here because this function declares a local `total` = cum + entry.weight. */

static u32 g117_range_step(u32 model_total, u32 *codepos_out, u32 symbol, u32 table) {
    u32 bitpos, range, entry, q;
    u32 tmp, cum, tbl, entry_ptr, bits, nbits;
    u32 range_low, acc;
    bitpos = *codepos_out;
    range = g113_read_dword(123172) - g113_read_dword(123168);
    if ((model_total << 1) > range) {
        bitpos = g117_range_renormalize(bitpos);
        range = 4294967295;
    }
    if ((s32)symbol >= 0) {
    /* ---- ENCODE: find the literal in the model ---- */
    cum = 0;
    entry_ptr = table;
    for (;;) {
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
        if (symbol == g113_read_dword(entry_ptr + 4)) break;
        cum += g113_read_dword(entry_ptr); entry_ptr += 8;
    }
    entry = entry_ptr;
    {   /* HI = (range+1)*total/model_total - 1 + range_low; total = prefix + count */
        u32 total = cum + g113_read_dword(entry_ptr);
        tmp = range + 1;
        if (tmp != 0)
            tmp = (u32)(((u64)tmp * total) / model_total);
        else if (total != model_total)
            tmp = (u32)(((u64)total << 32) / model_total);
        tmp--;
        g113_write_dword(123172, tmp + g113_read_dword(123168));
    }
    {   /* range_low = (range+1)*prefix/model_total + range_low */
        tmp = range + 1;
        if (tmp != 0)
            tmp = (u32)(((u64)tmp * cum) / model_total);
        else if (cum != model_total)
            tmp = (u32)(((u64)cum << 32) / model_total);
        g113_write_dword(123168, g113_read_dword(123168) + tmp);
    }
    } else {
    /* ---- DECODE: bit refill ---- */
    bits = g113_read_dword(123176);
    tmp = bitpos + bits;
    bits = 0x21 - bits;
    cum = g113_read_dword(123248);
    for (;;) {
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
        bits--; if (bits == 0) break;
        { u32 carry_bit = (u32)g113_bit_test(40576, tmp); cum = g113_rotate_left_carry(cum, 1, &carry_bit); tmp++; }
    }
    g113_write_dword(123248, cum);
    g113_write_dword(123176, bits);
    range_low = g113_read_dword(123168);
    acc = cum;
    cum = acc - range_low;
    entry_ptr = range;
    tmp = cum + 1;
    if (tmp == 0) {
        u32 carry_bit = (acc < range_low) ? 1 : 0;
        u32 hi = model_total - 1;
        u32 lo = (u32)0 - 1 - carry_bit;
        if (range == 4294967295)
            q = hi;
        else
            q = (u32)((((u64)hi << 32) | lo) / (u32)(range + 1));
    } else {
        u64 product = (u64)tmp * model_total;
        u32 hi = (u32)(product >> 32), lo = (u32)product;
        u32 carry_bit = (hi != 0) ? 1 : 0;
        u32 lo2 = lo - 1 - carry_bit;
        u32 hi2 = hi - ((lo < (u32)(1 + carry_bit)) ? 1 : 0);
        if (range == 4294967295)
            q = hi2;
        else
            q = (u32)((((u64)hi2 << 32) | lo2) / (u32)(range + 1));
    }

    tbl = table;
    entry_ptr = tbl;
    cum = 0;
    for (;;) {
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
        if (cum > q) break;
        entry_ptr = tbl; cum += g113_read_dword(tbl); tbl += 8;
    }
    entry = entry_ptr;
    {   /* HI = (range+1)*cum/model_total - 1 + range_low; prefix = cum - entry.count */
        nbits = cum;
        tmp = range + 1;
        if (tmp != 0)
            tmp = (u32)(((u64)tmp * nbits) / model_total);
        else if (nbits != model_total)
            tmp = (u32)(((u64)nbits << 32) / model_total);
        tmp--;
        g113_write_dword(123172, tmp + g113_read_dword(123168));
        nbits -= g113_read_dword(entry_ptr);
        tmp = range + 1;
        if (tmp != 0)
            tmp = (u32)(((u64)tmp * nbits) / model_total);
        else if (nbits != model_total)
            tmp = (u32)(((u64)nbits << 32) / model_total);
        g113_write_dword(123168, g113_read_dword(123168) + tmp);
    }

    }

    /* ---- shared renorm ---- */
    nbits = 0x20;
    cum = g113_read_dword(123172);
    entry_ptr = cum;
    cum ^= g113_read_dword(123168);
    if ((s32)cum >= 0) {
    tmp = bitpos;
    tbl = g113_read_dword(123168);
    do {
        if ((s32)tbl < 0)
            g113_bit_toggle(40576, tmp);
        nbits--;
        tmp++;
        tbl <<= 1;
        entry_ptr = (entry_ptr << 1) | 1;
        cum <<= 1;
    } while ((s32)cum >= 0);
    bitpos = tmp;
    g113_write_dword(123168, tbl);
    g113_write_dword(123172, entry_ptr);
    }
    g113_write_dword(123176, nbits);
    *codepos_out = bitpos;
    return g113_read_dword(entry + 4);
}

/* role: ctx_encode_decode (R3) - match-length symbol coder (funnel, transient, LCP, rollback)
 * interface: codepos_out = code bit cursor [in/out]; symbol_out = out slot for the match
 *            length written by the run helper [out]; text_bitpos = current text bit position
 *            [in]; returns the coded match length (0 means a literal byte follows). */

static u32 g117_ctx_encode_decode(u32 *codepos_out, u32 *symbol_out, u32 text_bitpos) {
    u32 orig_lcp0, maxlen, mstart, cur, tot, sum, saved_total;
    u32 recount, hist_hit, scale, leftover, result;
    u32 tmp, n, cnt, tslot, ptr, funnel_row;
    if (g113_read_dword(123232) == 0) {
        *symbol_out = 4294967295;
        return 0;
    }
    orig_lcp0 = g113_read_dword(108404);
    g113_write_dword(123220, g113_read_dword(123220) - orig_lcp0);
    {
        u32 num = orig_lcp0 * 5;
        u32 den = g113_read_dword(123316) + 1;
        den += den >> 3;
        u32 v = (u32)(((u64)num) / den);
        g113_write_dword(108404, v);
        g113_write_dword(123220, g113_read_dword(123220) + v);
    }
    hist_hit = 0;
    recount = 0;
    maxlen = 256;
    cnt = (u32)0 - g113_read_dword(104536);
    mstart = ((s32)cnt >> 3) + 123856;
    cur = (text_bitpos >> 3) + 123856;
    g113_write_dword(123244, cur);
    n = cur - mstart + 1;
    if (n < 256) maxlen = n;
    tmp = g113_read_dword(123204) - cur + 1;
    if (tmp < maxlen) maxlen = tmp;
    if (g113_read_byte(mstart) ==
        g113_read_byte(g113_read_dword(102976) + 102980))
        hist_hit++;
    tot = 0;
    tslot = 106356;
    funnel_row = 104540;
    {
        u8 wcount = g113_read_byte(123232);
        u32 i = 1;
        for (;;) {
            u8 mb;
            if (i >= wcount) break;
            ptr = g113_read_dword(funnel_row + 4);
            ptr = (u32)0 - ptr;
            ptr >>= 3;
            ptr += 123856;
            mb = g113_read_byte(mstart);
            tmp = 0;
            if (g113_read_byte(ptr) == mb) {
                u32 zcl, ps, pm;
                tmp = 0xff;
                if (mstart <= ptr)
                    cnt = cur - ptr;
                else
                    cnt = cur - mstart;
                if ((u32)tmp > cnt) tmp = cnt;
                zcl = (u8)tmp;
                ps = ptr + 1;
                pm = mstart + 1;
                for (;;) {
                    u8 b = g113_read_byte(ps);
                    if (g113_read_byte(pm) != b) break;
                    zcl--;
                    if (zcl != 0) { ps++; pm++; continue; }
                    zcl = 1;
                    break;
                }
                zcl--;
                tmp = (u8)((u8)tmp - (u8)zcl);
            }
            if (tmp < maxlen) {
                ptr = g113_read_dword(tmp * 4 + 105332);
                if (ptr != 0) {
                    tmp = g113_read_dword(funnel_row);
                    g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
                    tot += tmp;
                    funnel_row += 8;
                    i++;
                    continue;
                }
                {
                    g113_write_dword(tmp * 4 + 105332, tslot);  /* head[matched] = slot */
                    g113_write_dword(tslot + 4, tmp);   /* slot.sym = matched */
                    tmp = (u32)((u8)(wcount - i)) >> 1;
                    tmp += g113_read_dword(funnel_row);
                    g113_write_dword(tslot, tmp);
                    tot += tmp;
                    tslot += 8;
                }
            }
            funnel_row += 8;
            i++;
        }
        sum = tot;
        recount = (tslot - 106356) >> 3;
    }
    if (recount != 0) {
        u32 h0 = g113_read_dword(105332);
        if (h0 != 0 && hist_hit == 1) {
            u32 c0 = g113_read_dword(h0);
            g113_write_dword(h0, ((c0 * 3) >> 2) + 1);
        }
        saved_total = g113_read_dword(123220);
        tmp = saved_total;
        cnt = tmp;
        tmp <<= 2;
        {
            u32 ewma = g113_read_dword(123268);
            if (ewma < 1100) {
                tmp += cnt;
                tmp += cnt;
                if (ewma < 900) {
                    tmp += cnt; tmp += cnt; tmp += cnt;
                }
            }
        }
        cnt = g113_read_dword(123232) + g113_read_dword(53652);
        tmp = (u32)(((u64)tmp * cnt) / g113_read_dword(53656));
        tmp >>= 1;
        {
            u32 derived_limit = g113_read_dword(123316);
            cnt = derived_limit << 9;
            n = cnt + cnt;
            cnt += n;
            n = cnt; cnt = (cnt << 3) - n;
            n = tmp; tmp = (tmp << 3) + n;
            tmp = (tmp + cnt) >> 4;
        }
        {
            u32 sh = (g113_log2_floor(sum) + 6) & 31;
            scale = (u32)((((u64)tmp) << sh) / sum);
            n = recount;
            ptr = 106356;
            do {
                u32 w = (u32)(((u64)g113_read_dword(ptr) * scale) >> sh);
                g113_write_dword(123220, g113_read_dword(123220) + w);
                {
                    u32 sym = g113_read_dword(ptr + 4);
                    g113_write_dword(sym * 4 + 105332, 0);
                    {
                        u32 old = g113_read_dword(sym * 8 + 108404);
                        g113_write_dword(ptr, old);
                        g113_write_dword(sym * 8 + 108404, w + old);
                    }
                }
                ptr += 8;
                n--;
            } while (n != 0);
        }
    }
    {
        if (maxlen < 256) {
            u32 t = g113_read_dword(123220);
            u32 e8 = maxlen * 8 + 108404;
            u32 j = 256 - maxlen;
            do {
                t -= g113_read_dword(e8);
                e8 += 8;
            } while (--j != 0);
            leftover = t;
        }
    }
    if (g113_read_dword(102828) == 0) {
        result = (maxlen >= 256)
               ? g117_range_step(g113_read_dword(123220), codepos_out, (u32)-1, 108404)
               : g117_range_step(leftover, codepos_out, (u32)-1, 108404);
        result = g117_copy_match_run(result, maxlen - 1, symbol_out, mstart);
    } else {                               /* ENC */
        if (maxlen >= 256) {
            result = g117_measure_match_run(maxlen - 1, symbol_out, mstart);
            result = g117_range_step(g113_read_dword(123220), codepos_out, result, 108404);
        } else {
            result = g117_measure_match_run(maxlen - 1, symbol_out, mstart);
            result = g117_range_step(leftover, codepos_out, result, 108404);
        }
    }
    if (recount != 0) {
        g113_write_dword(123220, saved_total);
        ptr = 106356;
        cnt = recount;
        do {
            u32 sym = g113_read_dword(ptr + 4);
            g113_write_dword(sym * 8 + 108404, g113_read_dword(ptr));
            ptr += 8;
        } while (--cnt != 0);
    }
    {
        u32 now = g113_read_dword(108404);
        g113_write_dword(123220, g113_read_dword(123220) - now + orig_lcp0);
        g113_write_dword(108404, orig_lcp0);
    }
    g117_tpl_adjust(result);
    return result;
}

/* role: process_symbol (R4) - literal-byte coder (byte model, EWMA, threshold ladder)
 * interface: sym = literal byte to encode, or -1 to decode [in]; codepos_ptr = code bit
 *            cursor [in/out]; text_bitpos = text bit position of the byte being coded [in];
 *            returns the coded literal byte. */

static u32 g117_process_symbol(u32 sym, u32 *codepos_ptr, u32 text_bitpos) {
    u32 e, tmp, n, scr, ptr, head_entry;
    u32 byte_cost;               /* 123268 value against the threshold ladder */
    u32 ewma_old;                /* an EWMA cell value being blended */
    u32 ntx, walk_tot, saved_total, saved_sym = 0, saved_b0 = 0, old_bp, result;
    u32 fcnt;

    /* ---- e = 0x34 - sum((w>>k)+1+((w>>k)+1)>>1), k = 11,10,9,8 ---- */
    tmp = 0x34;
    byte_cost = g113_read_dword(123256) >> 11;
    byte_cost++; tmp -= byte_cost; byte_cost >>= 1; tmp -= byte_cost;
    byte_cost = g113_read_dword(123260) >> 10;
    byte_cost++; tmp -= byte_cost; byte_cost >>= 1; tmp -= byte_cost;
    byte_cost = g113_read_dword(123264) >> 9;
    byte_cost++; tmp -= byte_cost; byte_cost >>= 1; tmp -= byte_cost;
    byte_cost = g113_read_dword(123268) >> 8;
    byte_cost++; tmp -= byte_cost; byte_cost >>= 1; tmp -= byte_cost;
    e = tmp;
    if ((u32)e <= 3)
        g113_write_dword(123232, 0);

    byte_cost = g113_read_dword(123268);
    tmp = 1;
    if (byte_cost >= 748) {
        tmp <<= 1;
        if (byte_cost >= 895) {
            tmp <<= 1;
            if (byte_cost >= 1161) {
                tmp <<= 1;
                if (byte_cost >= 1391) {
                    tmp <<= 1;
                    if (byte_cost >= 1599) {
                        tmp <<= 1;
                        if (byte_cost >= 1807) {
                            tmp <<= 2;
                            g113_write_dword(123264, 4096);
                            g113_write_dword(123260, 8192);
                            g113_write_dword(123256, 16384);
                            if (byte_cost >= 1884)
                                tmp <<= 2;
                        }
                    }
                }
            }
        }
    }
    if (g113_read_dword(123308) != tmp) {
        u32 delta = tmp - g113_read_dword(123308);
        g113_write_dword(123308, tmp);
        u32 t = g113_read_dword(123216);
        ptr = 111476;
        scr = 256;
        do {
            t += delta;
            g113_write_dword(ptr, g113_read_dword(ptr) + delta);
            ptr += 8;
        } while (--scr != 0);
        g113_write_dword(123216, t);
    }

    tmp = sym;
    if ((s32)tmp >= 0) {
        head_entry = g113_read_dword(tmp * 4 + 110452);
        n = g113_read_dword(head_entry);
        g113_write_dword(head_entry, 0);
        saved_sym = n;
        g113_write_dword(123216, g113_read_dword(123216) - n);
    }
    if ((s32)sym < 0 || sym != g113_read_dword(123312)) {
        tmp = g113_read_dword(123312);
        if ((s32)tmp >= 0) {
            head_entry = g113_read_dword(tmp * 4 + 110452);
            n = g113_read_dword(head_entry);
            g113_write_dword(head_entry, 0);
            saved_b0 = n;
            g113_write_dword(123216, g113_read_dword(123216) - n);
        }
    }
    /* ---- funnel -> walk transients ---- */
    ntx = 0;
    fcnt = g113_read_dword(123232);
    if (fcnt != 0) {
        u32 tot = 0;
        u32 slot = 106356;
        u32 fp = 104532;
        u32 rem = fcnt;
        u32 hits = 0;
        for (;;) {
            u32 wb, h, c;
            ptr = ((u32)0 - g113_read_dword(fp + 4)) >> 3;
            wb = g113_read_byte(ptr + 123856);
            if (wb == sym) {
                fp += 8;
                hits++;
            } else {
                h = g113_read_dword(wb * 4 + 105332);
                if (h != 0) {
                    c = g113_read_dword(fp);
                    g113_write_dword(h, g113_read_dword(h) + c);
                    tot += c;
                } else {
                    g113_write_dword(wb * 4 + 105332, slot);
                    g113_write_dword(slot + 4, wb);
                    c = g113_read_dword(fp);
                    g113_write_dword(slot, c);
                    tot += c;
                    slot += 8;
                }
                fp += 8;
            }
            rem--;
            if (rem != 0) continue;
            break;
        }
        walk_tot = tot;
        ntx = (slot - 106356) >> 3;
        if (hits != 0)
            g113_write_dword(123232, fcnt - 1);
    }
    if (ntx != 0) {
        /* ---- derive new funnel count + rescale into byte model ---- */
        {   u32 divisor, sh;
            u32 fcnt2 = g113_read_dword(123232);
            u64 p0 = (u64)walk_tot * fcnt2;
            divisor = (u32)p0;
            tmp = g113_read_dword(123316);
            scr = tmp >> 2;
            tmp += scr;
            scr = tmp << 2;
            tmp += scr;
            scr = e + e;
            scr += e;
            tmp += scr;
            tmp >>= 3;
            {   u32 cnt = fcnt2 - ntx;
                u64 p1 = (u64)tmp * cnt;
                u64 p2 = (u64)(u32)p1 * g113_read_dword(123216);
                g113_write_dword(123232, (u32)(p2 >> 3));
            }
            saved_total = g113_read_dword(123216);
            tmp = g113_read_dword(123232);
            sh = (g113_log2_floor(divisor) + 6) & 31;
            tmp = (u32)(((u64)tmp << sh) / divisor);
            g113_write_dword(123232, tmp);
            n = g113_read_dword(102976);
            tmp = g113_read_byte(n + 102980);
            tmp = tmp * 4 + 105332;
            if (g113_read_dword(tmp) != 0) {
                u32 model_head = g113_read_dword(tmp);
                u32 c = g113_read_dword(model_head);
                g113_write_dword(model_head, ((c << 3) - c) >> 2);
            }
            n = ntx;
            ptr = 106356;
            do {
                u32 w = (u32)(((u64)g113_read_dword(ptr) * g113_read_dword(123232)) >> sh);
                g113_write_dword(123216, g113_read_dword(123216) + w);
                {
                    u32 s2 = g113_read_dword(ptr + 4);
                    u32 pp = g113_read_dword(s2 * 4 + 110452);
                    g113_write_dword(s2 * 4 + 105332, 0);
                    {
                        u32 oc = g113_read_dword(pp);
                        g113_write_dword(ptr, oc);
                        g113_write_dword(pp, w + oc);
                    }
                }
                ptr += 8;
            } while (--n != 0);
        }

    }
    old_bp = *codepos_ptr;
    result = (g113_read_dword(102828) == 0)
           ? g117_range_step(g113_read_dword(123216), codepos_ptr, (u32)-1, 111476)
           : g117_range_step(g113_read_dword(123216), codepos_ptr,
                        g113_read_byte((text_bitpos >> 3) + 123856), 111476);
    tmp = *codepos_ptr - old_bp;
    ewma_old = g113_read_dword(123268);                  /* ewma4 k=8 */
    scr = ewma_old << 8; tmp <<= 8;
    scr = (scr + tmp - ewma_old) >> 8;
    g113_write_dword(123268, scr);
    ewma_old = g113_read_dword(123264);                  /* ewma3 k=9 */
    scr = ewma_old << 9; tmp <<= 1;
    scr = (scr + tmp - ewma_old) >> 9;
    g113_write_dword(123264, scr);
    ewma_old = g113_read_dword(123260);                  /* ewma2 k=10 */
    scr = ewma_old << 10; tmp <<= 1;
    scr = (scr + tmp - ewma_old) >> 10;
    g113_write_dword(123260, scr);
    ewma_old = g113_read_dword(123256);                  /* ewma1 k=11 */
    scr = ewma_old << 11; tmp <<= 1;
    scr = (scr + tmp - ewma_old) >> 11;
    g113_write_dword(123256, scr);
    if (ntx != 0) {
        g113_write_dword(123216, saved_total);
        ptr = 106356;
        scr = ntx;
        do {
            u32 s3 = g113_read_dword(ptr + 4);
            u32 c3 = g113_read_dword(ptr);
            g113_write_dword(g113_read_dword(s3 * 4 + 110452), c3);
            ptr += 8;
        } while (--scr != 0);
    }
    if ((s32)sym >= 0) {
        u32 p6 = g113_read_dword(sym * 4 + 110452);
        g113_write_dword(p6, saved_sym);
        g113_write_dword(123216, g113_read_dword(123216) + saved_sym);
    }
    if ((s32)sym < 0 || sym != g113_read_dword(123312)) {
        u32 b1 = g113_read_dword(123312);
        if ((s32)b1 >= 0) {
            u32 p7 = g113_read_dword(b1 * 4 + 110452);
            g113_write_dword(p7, saved_b0);
            g113_write_dword(123216, g113_read_dword(123216) + saved_b0);
        }
    }
    g113_write_dword(123252, g113_read_dword(123252) - 1);
    if (g113_read_dword(123252) == 0) {
        g117_tpc_adjust(result);
        g113_write_dword(123252, (g113_read_dword(123264) >> 10) + 1);
    } else {
        g117_tpc_adjust_unsorted(result);
    }
    return result;
}

/* -- 117a model: trie rebuild ----------------------------------------------- */
/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap (once per session)
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked. */

static void g117_trie_rebuild_from_bitmap(void) {
    u32 bitpos = 0, tmp, node, slot_idx, child, lvl_pos, win_ptr;
    u8 winb;
    u32 carry_bit;
    int step, done;
    for (;;) {
        if ((u32)bitpos >= g113_read_dword(123280)) break;
        tmp = bitpos >> 3;
        if (g113_bit_test(15164368, tmp)) {
            win_ptr = tmp + 123856;
            lvl_pos = bitpos;
            node = 1795024;
            done = 0;
            while (!done) {
                /* one window byte per pass: eight trie frames, one bit each */
                win_ptr--;
                winb = g113_read_byte(win_ptr);
                for (step = 0; step < 8; step++) {
                    slot_idx = 0;
                    lvl_pos = lvl_pos - 1;
                    if ((s32)lvl_pos < 0) { lvl_pos = 0; done = 1; break; }
                    carry_bit = 0; winb = g113_rotate_left_carry8(winb, 1, &carry_bit);
                    slot_idx = g113_rotate_left_carry(slot_idx, 3, &carry_bit);
                    child = g113_read_dword(slot_idx + node);
                    if ((s32)child <= 0) { done = 1; break; }
                    node = child;
                }
            }
            child = slot_idx;
            lvl_pos = bitpos - lvl_pos;                          /* sub; neg -> depth */
            slot_idx = g113_read_dword(50840) + 0x20;
            slot_idx = g113_log2_floor(slot_idx) << 4;                 /* limit */
            if ((u32)lvl_pos > slot_idx) {
                if ((s32)g113_read_dword(child + node) <= 0) {
                    tmp = bitpos + g113_read_dword(child + node);
                    if ((u32)tmp >= 2048) {
                        tmp = (u32)(0 - bitpos);
                        g113_write_dword(child + node, tmp);
                    }
                }
            } else {
                if ((s32)g113_read_dword(child + node) <= 0) {
                    tmp = (u32)(0 - bitpos);
                    slot_idx = g113_read_dword(123196);
                    g113_write_dword(slot_idx, tmp);
                    g113_write_dword(slot_idx + 4, tmp);
                    g113_write_dword(child + node, slot_idx);
                    g113_write_dword(123196, slot_idx + 8);
                    g113_write_dword(50840, g113_read_dword(50840) + 1);
                }
            }
        }
        bitpos += 8;
    }
}

/* -- 117a engine session ---------------------------------------------------- */
/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1). */

static u32 g117_engine_session(u32 file_size) {
    u32 i, v, kxl = 0, dos_s, cfg[10];
    if (g113_read_dword(48824) != 0)
        g117_engine_vprintf(50908, file_size);
    g113_write_dword(123184, 113524);
    g113_write_dword(123192, 114976);
    if (g113_read_dword(50844) == 0)
        g113_write_dword(50844, g113_crc_reflected(1635, 40576));

    g113_write_dword(123216, 2048);
    for (i = 0; i < 256; i++) {
        g113_write_dword(111476 + 8 * i, 8);
        g113_write_dword(111476 + 8 * i + 4, i);
        g113_write_dword(110452 + 4 * i, 111476 + 8 * i);
    }
    g113_write_dword(123220, 256);
    for (i = 0; i < 256; i++) {
        g113_write_dword(108404 + 8 * i, 1);
        g113_write_dword(108404 + 8 * i + 4, i);
    }
    g113_memset_bytes(113524, (u32)-1, 1452);
    g113_memset_bytes(114976, (u32)-1, 8192);
    g113_write_dword(123188, 0);
    g113_write_dword(123180, 0);
    memcpy(cfg, g113_mem + 50868, sizeof(cfg));
    for (i = 0; i < 0xa; i++) {
        v = cfg[i];
        while (v) { g117_tpl_adjust(i); v--; }
    }
    g113_write_dword(123172, 4294967295);
    v = g113_stosd_zero_words(256, 105332);
    g113_write_dword(123168, v);
    g113_write_dword(123176, v);
    g113_write_dword(123276, v);
    g113_write_dword(123272, v);
    g113_write_dword(123268, 1280);
    g113_write_dword(123264, 3584);
    g113_write_dword(123260, 7168);
    g113_write_dword(123256, 16384);
    if (file_size > 1671168) {
        g113_write_dword(123212, 13369344);
        g113_write_dword(123204, 1795024);
    } else if (g113_read_dword(102828) != 0) {
        g113_write_dword(123212, file_size << 3);
        g113_write_dword(123204, file_size + 123856);
    } else if (g113_read_dword(50840) != 0) {
        g113_write_dword(123212, file_size << 3);
        g113_write_dword(123204, file_size + 123856);
    } else {
        g113_write_dword(123212, (file_size + 256) << 3);
        g113_write_dword(123204, file_size + 124112);
    }
    if (g113_read_dword(102828) != 0) {
        g113_stream_read(123856, g113_read_dword(123212) >> 3);
        g113_stosd_zero_words(2052, 40576);
    } else {
        v = g113_read_dword(123212) >> 2;
        if (v >= 8208) v = 8208;
        g113_stream_read(40576, v);
    }
    g113_stosd_zero_words(52224, 15164368);
    g113_write_dword(1795028, 0);
    g113_write_dword(1795024, 0);
    g113_write_dword(123280, 0);

    g113_write_dword(123196, 1795032);
    g113_write_dword(50840, 1);
    g113_write_dword(123252, 1);
    g113_write_dword(123308, 8);
    if (g113_read_dword(50844) != 1068272333)
        return 0;
    g113_write_dword(123284, g113_read_dword(123280));
    g113_write_dword(123208, (g113_read_dword(123280) >> 3) + 123856);
    kxl = g113_stosd_zero_words(0x40, 102980);
    g113_write_dword(102976, kxl);
    dos_s = g113_dos_clock_seconds(0);
    for (;;) {
        if (g113_read_dword(123280) != g113_read_dword(123212))
            g113_write_dword(123280,
                      g117_main_loop(&kxl, file_size, g113_read_dword(123280)));
        if ((g113_read_dword(123276) >> 3) >= file_size)
            break;
        if (g113_read_dword(102828) == 0) {
            if (g113_read_dword(123208) == 123856) {
                g113_stream_write(123856, 417792);
            } else if (g113_read_dword(123208) < 541648) {
                g113_stream_write(g113_read_dword(123208),
                           541648 - g113_read_dword(123208));
            }
        }
        v = g113_read_dword(123208) + 4294549504;
        if (v < 123856 || (s32)v < 0) v = 123856;
        g113_write_dword(123208, v);
        g113_move_dwords(313344, 541648, 123856);
        g113_move_dwords(39168, 15216592, 15164368);
        g113_stosd_zero_words(13056, 15321040);
        g113_write_dword(1795028, 0);
        g113_write_dword(1795024, 0);
        g113_write_dword(123196, 1795032);
        g113_write_dword(50840, 1);
        g113_write_dword(123280, 10027008);
        g117_trie_rebuild_from_bitmap();
        if (g113_read_dword(102828) != 0)
            g113_stream_read(1377232, 417792);
        v = file_size - (g113_read_dword(123276) >> 3);
        if (v < 417792) {
            v = file_size + 1253376 - (g113_read_dword(123276) >> 3);
            g113_write_dword(123212, v);
            g113_write_dword(123204, v + 123856);
            g113_write_dword(123212, v << 3);
        }
    }
    /* flush */
    kxl = g117_range_renormalize(kxl);
    g113_write_dword(123272, g113_read_dword(123272) + kxl);
    if (g113_read_dword(102828) != 0 && g113_read_dword(48824) != 0) {
        u32 den = (g113_read_dword(123276) - g113_read_dword(123284)) / 0x64;
        g117_engine_vprintf(50949,
                   (g113_read_dword(123272) >> 3)
                       + ((g113_read_dword(123272) & 7) ? 1 : 0),
                   g113_read_dword(123272) / den);
    }
    if (g113_read_dword(48824) != 0)
        g117_engine_vprintf(50978, g113_dos_clock_seconds(0) - dos_s);

    if (g113_read_dword(102828) != 0) {
        v = (kxl >> 3) + ((kxl & 7) ? 1 : 0);
        g113_stream_write(40576, v);
    } else {
        v = (g113_read_dword(123280) >> 3) + 123856 - g113_read_dword(123208);
        g113_stream_write(g113_read_dword(123208), v);
    }
    if (g113_read_dword(102828) != 0)
        return (g113_read_dword(123272) >> 3)
               + ((g113_read_dword(123272) & 7) ? 1 : 0);
    return file_size;
}

/* -- 117a public API (acb117_core_*) ---------------------------------------- */
/* role: (unlisted) state reset - zero the 117 trie count and the mode cell
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */

void acb117_core_reset_first_call(void) {
    g113_write_dword(50840, 0);              /* 117 trie count -> 0 (fresh-DEC) */
    g113_write_dword(102828, 0);             /* default DEC mode */
}
/* role: (unlisted) UI - set the 117 progress flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */
void acb117_core_set_progress(int on) {
    g113_write_dword(48824, on ? 1 : 0);
}
/* role: (unlisted) public API - 117 encode entry: seed, set ENC mode, run g117_engine_session
 * interface: data = input bytes [in]; size = input byte count [in]; stream_off = starting
 *            position of the shared input cursor [in]; out_len = out slot for the archive
 *            length [out]; returns the output accumulator (the encoded archive). */
u8 *acb117_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off,
                                 u32 *out_len) {
    g117_seed_image_blobs();
    g113_in = data; g113_inlen = size; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(102828, 1);
    if (g117_engine_session(size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - thin wrapper: encode with stream_off = 0
 * interface: data = input bytes [in]; size = input byte count [in]; out_len = out slot for
 *            the archive length [out]; returns the encoded archive. */
u8 *acb117_core_encode_stream(const u8 *data, u32 size, u32 *out_len) {
    return acb117_core_encode_stream_at(data, size, 0, out_len);
}
/* role: (unlisted) public API - 117 decode entry: seed, set DEC mode, run g117_engine_session
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; stream_off = starting position of the shared code
 *            cursor [in]; out_len = out slot for the decoded length [out]; returns the
 *            decoded buffer. */
u8 *acb117_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                                 u32 stream_off, u32 *out_len) {
    g117_seed_image_blobs();
    g113_in = code; g113_inlen = code_len; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(102828, 0);
    if (g117_engine_session(file_size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - thin wrapper: decode with stream_off = 0
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; out_len = out slot for the decoded length [out];
 *            returns the decoded buffer. */
u8 *acb117_core_decode_stream(const u8 *code, u32 code_len, u32 file_size,
                              u32 *out_len) {
    return acb117_core_decode_stream_at(code, code_len, file_size, 0, out_len);
}

/* ===================== 123c engine twin (p09..p10) ========================= */
/* role: seed_image_blobs (R37) - re-seed the image .data blobs at API entry
 * interface: no parameters; returns nothing; copies the two .data image blobs (code buffer at
 *            39840, config at 50132) back into the flat image at every API entry (R37). */
/* -- g123 seeding: island memcpy + caps + format ------------------------- */
/* was g123_seed_buffers */
static void g123_seed_image_blobs(void) {
    u32 sv = g113_read_dword(52528);       /* trie count: memcpy clobbers it */
    memcpy(g113_mem + 52224, acb_seed_123_data, sizeof acb_seed_123_data);
    g113_write_dword(52528, sv);
    g113_write_dword(50224, 24);           /* format marker: 24<<3 = 0xC0 */
    g113_write_dword(55184, 0x37);         /* coder cap (walkbuf budget) */
    g113_write_dword(55188, 7);
    g113_write_dword(55192, 0x1f);

}

/* The 2.00c seed tables, in the native .data layout (A_CONFIG 51580,
 * shifts 51796, progress format 51808):
 *   - config[23]  the template/LCP model's INITIAL FREQUENCY LADDER (23
 *                 classes, sum 4048): g200_session_init copies it out
 *                 and calls g200_length_model_update(i) cfg[i] times.
 *                 The SAME 23 values sit in the 1.23c island at +0x70
 *                 (that twin applies them with g123_tpl_adjust) --
 *                 one distribution, two carriers.  Each unit is applied
 *                 as +4 (the 0x93B0 class), so the seed leaves 4*cfg[i];
 *                 sum 4048 <= ring 4096, so init never evicts.  A_CONFIG
 *                 (51580 = 0xC97C) is the native 2.00c table address; the
 *                 92 bytes there are identical to the 1.29b table at
 *                 0xC95C (23 values, sum 4048).
 *   - shifts[3]   {10,6,4}: a depth-indexed shift ladder (index =
 *                 [A_DEPTH]>>5, applied as tmp >>= n in the coder's
 *                 estimate path).
 *   - ladfmt[]    "Passed... %-10u bytes\r": the encoder's progress line,
 *                 printed every 2048 output bits with the byte count. */

static const u32 acb_seed_200_config[23] = {
    2662, 633, 321, 185, 77, 40, 24, 22, 18, 15, 13, 10, 7, 5, 3, 3, 2, 2, 2, 1, 1, 1, 1
};
static const u32 acb_seed_200_shifts[3] = { 10, 6, 4 };

static const char acb_seed_200_ladfmt[] = "Passed... %-10u bytes\r";

/* the 2.00c DEC window's INITIAL CONTENT: DS:0xA110, the FULL 0x2010 bytes.
 * The native's DEC arm stages the archive's code into this FIXED buffer with
 * ONE read (flat 0x7f1d: push 0x2010 / push 0xa110 / call 0x3f16) and never
 * clears it, so on a code stream SHORTER than the window every byte past the
 * actual read count is the program's own static .data -- here the banner /
 * help pages.  That is the SAME mechanism measured on 1.08b (DS:0x95f0)
 * and on 1.29b (DS:0xA0F0); 2.00c is at DS:0xA110, which is exactly the
 * port's A_BITBUF offset 41232, so no address remap is involved here.  Leaving
 * A_BITBUF zero past the read makes a MIDDLE-volume hole (a
 * joined stream with a gap) decode zeros where the native decodes .data:
 * measured on the native 2.00c, `r ARCH.00B` with `del ARCH.02b` restores
 * IN.BIN `e578a683...`, the port `5ecb5cdc...`, first divergence at byte 2975.
 * MEASURED under the gdbstub: after the 542-byte catalogue read the tail equals
 * this image at 7666/7666 B, after the 8208-requested/2967-transferred data
 * read at 5241/5241 B.  Nothing here is a CRC source (2.00c's self-CRC is preset). */
static const u8 acb_seed_v200_window[0x2010] = {
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x41, 0x73, 0x73, 0x6f, 0x63, 0x69, 0x61,
    0x74, 0x69, 0x76, 0x65, 0x20, 0x43, 0x6f, 0x64, 0x65, 0x72, 0x20, 0x6f,
    0x66, 0x20, 0x42, 0x75, 0x79, 0x61, 0x6e, 0x6f, 0x76, 0x73, 0x6b, 0x79,
    0x0a, 0x41, 0x43, 0x42, 0x20, 0x76, 0x65, 0x72, 0x2e, 0x32, 0x2e, 0x30,
    0x30, 0x63, 0x20, 0x28, 0x53, 0x68, 0x61, 0x72, 0x65, 0x77, 0x61, 0x72,
    0x65, 0x29, 0x20, 0x43, 0x6f, 0x70, 0x79, 0x72, 0x69, 0x67, 0x68, 0x74,
    0x28, 0x43, 0x29, 0x20, 0x31, 0x39, 0x39, 0x34, 0x2d, 0x39, 0x37, 0x20,
    0x47, 0x65, 0x6f, 0x72, 0x67, 0x65, 0x20, 0x42, 0x75, 0x79, 0x61, 0x6e,
    0x6f, 0x76, 0x73, 0x6b, 0x79, 0x20, 0x30, 0x34, 0x2e, 0x32, 0x35, 0x2e,
    0x31, 0x39, 0x39, 0x37, 0x0a, 0x55, 0x73, 0x61, 0x67, 0x65, 0x3a, 0x20,
    0x41, 0x43, 0x42, 0x20, 0x3c, 0x63, 0x6f, 0x6d, 0x6d, 0x61, 0x6e, 0x64,
    0x3e, 0x20, 0x3c, 0x5b, 0x70, 0x61, 0x74, 0x68, 0x5c, 0x5d, 0x61, 0x72,
    0x63, 0x68, 0x69, 0x76, 0x65, 0x5f, 0x6e, 0x61, 0x6d, 0x65, 0x3e, 0x5b,
    0x22, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74, 0x5f, 0x6e, 0x61, 0x6d,
    0x65, 0x5d, 0x20, 0x5b, 0x3c, 0x5b, 0x70, 0x61, 0x74, 0x68, 0x5c, 0x5d,
    0x6d, 0x61, 0x73, 0x6b, 0x3e, 0x5d, 0x20, 0x5b, 0x2e, 0x2e, 0x2e, 0x5d,
    0x0a, 0x43, 0x6f, 0x6d, 0x6d, 0x61, 0x6e, 0x64, 0x3a, 0x0a, 0x20, 0x20,
    0x20, 0x62, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x2d, 0x42, 0x61,
    0x63, 0x6b, 0x75, 0x70, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x73, 0x20, 0x74,
    0x6f, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x77, 0x69,
    0x74, 0x68, 0x20, 0x72, 0x65, 0x63, 0x75, 0x72, 0x73, 0x65, 0x20, 0x73,
    0x75, 0x62, 0x64, 0x69, 0x72, 0x65, 0x63, 0x74, 0x6f, 0x72, 0x69, 0x65,
    0x73, 0x0a, 0x4e, 0x6f, 0x74, 0x65, 0x3a, 0x20, 0x63, 0x6f, 0x6d, 0x6d,
    0x61, 0x6e, 0x64, 0x20, 0x22, 0x62, 0x22, 0x20, 0x68, 0x61, 0x73, 0x20,
    0x33, 0x20, 0x6d, 0x6f, 0x64, 0x69, 0x66, 0x69, 0x63, 0x61, 0x74, 0x69,
    0x6f, 0x6e, 0x73, 0x20, 0x3a, 0x20, 0x22, 0x42, 0x22, 0x20, 0x46, 0x41,
    0x53, 0x54, 0x2c, 0x20, 0x22, 0x62, 0x22, 0x20, 0x4e, 0x4f, 0x52, 0x4d,
    0x41, 0x4c, 0x2c, 0x20, 0x22, 0x75, 0x22, 0x20, 0x4d, 0x41, 0x58, 0x2e,
    0x0a, 0x20, 0x20, 0x20, 0x62, 0x66, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x2d, 0x42, 0x61, 0x63, 0x6b, 0x75, 0x70, 0x20, 0x6f, 0x6e, 0x6c, 0x79,
    0x20, 0x66, 0x69, 0x6c, 0x65, 0x73, 0x20, 0x74, 0x6f, 0x20, 0x61, 0x72,
    0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x77, 0x69, 0x74, 0x68, 0x6f, 0x75,
    0x74, 0x20, 0x72, 0x65, 0x63, 0x75, 0x72, 0x73, 0x65, 0x20, 0x73, 0x75,
    0x62, 0x64, 0x69, 0x72, 0x65, 0x63, 0x74, 0x6f, 0x72, 0x69, 0x65, 0x73,
    0x0a, 0x62, 0x4e, 0x20, 0x7c, 0x20, 0x62, 0x66, 0x4e, 0x20, 0x20, 0x20,
    0x2d, 0x57, 0x68, 0x65, 0x72, 0x65, 0x20, 0x4e, 0x20, 0x69, 0x73, 0x20,
    0x73, 0x69, 0x7a, 0x65, 0x20, 0x28, 0x4b, 0x62, 0x29, 0x20, 0x6f, 0x66,
    0x20, 0x56, 0x6f, 0x6c, 0x75, 0x6d, 0x65, 0x73, 0x20, 0x28, 0x65, 0x6e,
    0x61, 0x62, 0x6c, 0x65, 0x20, 0x6d, 0x75, 0x6c, 0x74, 0x69, 0x70, 0x6c,
    0x65, 0x20, 0x56, 0x6f, 0x6c, 0x75, 0x6d, 0x65, 0x73, 0x29, 0x0a, 0x20,
    0x20, 0x20, 0x72, 0x5b, 0x50, 0x53, 0x57, 0x5d, 0x20, 0x20, 0x2d, 0x52,
    0x65, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x73,
    0x20, 0x66, 0x72, 0x6f, 0x6d, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76,
    0x65, 0x0a, 0x20, 0x20, 0x20, 0x6c, 0x5b, 0x50, 0x53, 0x57, 0x5d, 0x20,
    0x20, 0x2d, 0x4c, 0x69, 0x73, 0x74, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69,
    0x76, 0x65, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x6e, 0x74, 0x73, 0x20,
    0x20, 0x20, 0x20, 0x4e, 0x6f, 0x74, 0x65, 0x3a, 0x20, 0x50, 0x53, 0x57,
    0x20, 0x2d, 0x70, 0x61, 0x73, 0x73, 0x77, 0x6f, 0x72, 0x64, 0x20, 0x28,
    0x6c, 0x65, 0x6e, 0x3c, 0x31, 0x37, 0x29, 0x20, 0x63, 0x61, 0x6e, 0x20,
    0x62, 0x65, 0x20, 0x61, 0x62, 0x73, 0x65, 0x6e, 0x74, 0x0a, 0x20, 0x20,
    0x20, 0x70, 0x5b, 0x50, 0x53, 0x57, 0x5d, 0x20, 0x20, 0x2d, 0x45, 0x72,
    0x72, 0x6f, 0x72, 0x20, 0x50, 0x72, 0x6f, 0x74, 0x65, 0x63, 0x74, 0x69,
    0x6f, 0x6e, 0x20, 0x20, 0x2a, 0x2e, 0x61, 0x63, 0x62, 0x2d, 0x3e, 0x2a,
    0x2e, 0x61, 0x63, 0x70, 0x0a, 0x20, 0x20, 0x20, 0x63, 0x5b, 0x50, 0x53,
    0x57, 0x5d, 0x20, 0x20, 0x2d, 0x45, 0x72, 0x72, 0x6f, 0x72, 0x20, 0x43,
    0x6f, 0x72, 0x72, 0x65, 0x63, 0x74, 0x69, 0x6f, 0x6e, 0x0a, 0x20, 0x20,
    0x20, 0x64, 0x5b, 0x50, 0x53, 0x57, 0x5d, 0x20, 0x20, 0x2d, 0x44, 0x65,
    0x70, 0x72, 0x6f, 0x74, 0x65, 0x63, 0x74, 0x69, 0x6f, 0x6e, 0x20, 0x6f,
    0x66, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x20, 0x2a,
    0x2e, 0x61, 0x63, 0x70, 0x2d, 0x3e, 0x2a, 0x2e, 0x61, 0x63, 0x62, 0x0a,
    0x45, 0x58, 0x41, 0x4d, 0x50, 0x4c, 0x45, 0x53, 0x3a, 0x0a, 0x41, 0x43,
    0x42, 0x20, 0x62, 0x20, 0x77, 0x69, 0x6e, 0x20, 0x63, 0x3a, 0x5c, 0x77,
    0x69, 0x6e, 0x20, 0x20, 0x2d, 0x70, 0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67,
    0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x61, 0x74, 0x61,
    0x6c, 0x6f, 0x67, 0x75, 0x65, 0x20, 0x57, 0x49, 0x4e, 0x20, 0x77, 0x69,
    0x74, 0x68, 0x20, 0x73, 0x75, 0x62, 0x64, 0x69, 0x72, 0x65, 0x63, 0x74,
    0x6f, 0x72, 0x69, 0x65, 0x73, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x42, 0x33,
    0x36, 0x30, 0x20, 0x64, 0x3a, 0x5c, 0x61, 0x77, 0x69, 0x6e, 0x20, 0x63,
    0x3a, 0x5c, 0x77, 0x69, 0x6e, 0x5c, 0x2a, 0x2e, 0x2a, 0x20, 0x2d, 0x46,
    0x41, 0x53, 0x54, 0x20, 0x70, 0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67, 0x20,
    0x69, 0x6e, 0x20, 0x6d, 0x75, 0x6c, 0x74, 0x69, 0x76, 0x6f, 0x6c, 0x75,
    0x6d, 0x65, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x28,
    0x33, 0x36, 0x30, 0x20, 0x4b, 0x62, 0x2e, 0x29, 0x0a, 0x41, 0x43, 0x42,
    0x20, 0x72, 0x20, 0x64, 0x3a, 0x5c, 0x61, 0x77, 0x69, 0x6e, 0x20, 0x65,
    0x3a, 0x5c, 0x77, 0x69, 0x6e, 0x33, 0x20, 0x20, 0x20, 0x20, 0x2d, 0x69,
    0x6e, 0x20, 0x63, 0x61, 0x74, 0x61, 0x6c, 0x6f, 0x67, 0x75, 0x65, 0x20,
    0x57, 0x49, 0x4e, 0x33, 0x20, 0x63, 0x6f, 0x70, 0x79, 0x20, 0x63, 0x3a,
    0x5c, 0x77, 0x69, 0x6e, 0x5c, 0x2a, 0x2e, 0x2a, 0x20, 0x77, 0x69, 0x74,
    0x68, 0x20, 0x73, 0x75, 0x62, 0x64, 0x69, 0x72, 0x65, 0x63, 0x74, 0x6f,
    0x72, 0x69, 0x65, 0x73, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x75, 0x66, 0x35,
    0x33, 0x70, 0x4b, 0x55, 0x4b, 0x20, 0x77, 0x72, 0x63, 0x20, 0x63, 0x3a,
    0x5c, 0x77, 0x69, 0x6e, 0x5c, 0x2a, 0x2e, 0x72, 0x63, 0x20, 0x2d, 0x4d,
    0x41, 0x58, 0x2e, 0x70, 0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67, 0x20, 0x6f,
    0x66, 0x20, 0x6f, 0x6e, 0x6c, 0x79, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x73,
    0x20, 0x2a, 0x2e, 0x72, 0x63, 0x20, 0x66, 0x72, 0x6f, 0x6d, 0x20, 0x63,
    0x61, 0x74, 0x61, 0x6c, 0x6f, 0x67, 0x75, 0x65, 0x20, 0x57, 0x49, 0x4e,
    0x0a, 0x69, 0x6e, 0x20, 0x6d, 0x75, 0x6c, 0x74, 0x69, 0x76, 0x6f, 0x6c,
    0x75, 0x6d, 0x65, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20,
    0x28, 0x35, 0x33, 0x4b, 0x62, 0x29, 0x20, 0x77, 0x69, 0x74, 0x68, 0x20,
    0x73, 0x65, 0x74, 0x74, 0x69, 0x6e, 0x67, 0x20, 0x6f, 0x66, 0x20, 0x70,
    0x72, 0x6f, 0x74, 0x65, 0x63, 0x74, 0x69, 0x6f, 0x6e, 0x20, 0x6d, 0x6f,
    0x64, 0x65, 0x20, 0x77, 0x69, 0x74, 0x68, 0x20, 0x70, 0x61, 0x73, 0x73,
    0x77, 0x6f, 0x72, 0x64, 0x3d, 0x4b, 0x55, 0x4b, 0x0a, 0x41, 0x43, 0x42,
    0x20, 0x6c, 0x4b, 0x55, 0x4b, 0x20, 0x20, 0x77, 0x72, 0x63, 0x20, 0x2d,
    0x63, 0x6f, 0x6e, 0x74, 0x65, 0x6e, 0x74, 0x73, 0x20, 0x6f, 0x66, 0x20,
    0x77, 0x72, 0x63, 0x2e, 0x3f, 0x3f, 0x70, 0x20, 0x20, 0x20, 0x20, 0x4e,
    0x6f, 0x74, 0x65, 0x3a, 0x20, 0x41, 0x66, 0x74, 0x65, 0x72, 0x20, 0x72,
    0x2d, 0x6f, 0x70, 0x65, 0x72, 0x61, 0x74, 0x69, 0x6f, 0x6e, 0x20, 0x77,
    0x72, 0x63, 0x2e, 0x3f, 0x3f, 0x70, 0x2d, 0x3e, 0x77, 0x72, 0x63, 0x2e,
    0x3f, 0x3f, 0x62, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x72, 0x4b, 0x55, 0x4b,
    0x20, 0x20, 0x77, 0x72, 0x63, 0x20, 0x2d, 0x72, 0x65, 0x73, 0x74, 0x6f,
    0x72, 0x65, 0x20, 0x61, 0x6c, 0x6c, 0x20, 0x64, 0x61, 0x74, 0x61, 0x20,
    0x66, 0x72, 0x6f, 0x6d, 0x20, 0x77, 0x72, 0x63, 0x2e, 0x3f, 0x3f, 0x70,
    0x20, 0x69, 0x6e, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x75, 0x72, 0x72,
    0x65, 0x6e, 0x74, 0x20, 0x63, 0x61, 0x74, 0x61, 0x6c, 0x6f, 0x67, 0x75,
    0x65, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x70, 0x41, 0x4c, 0x6d, 0x41, 0x20,
    0x77, 0x72, 0x63, 0x20, 0x2d, 0x73, 0x65, 0x74, 0x74, 0x69, 0x6e, 0x67,
    0x20, 0x6f, 0x66, 0x20, 0x70, 0x72, 0x6f, 0x74, 0x65, 0x63, 0x74, 0x69,
    0x6f, 0x6e, 0x20, 0x6d, 0x6f, 0x64, 0x65, 0x20, 0x77, 0x69, 0x74, 0x68,
    0x20, 0x70, 0x61, 0x73, 0x73, 0x77, 0x6f, 0x72, 0x64, 0x3d, 0x41, 0x4c,
    0x6d, 0x41, 0x20, 0x20, 0x77, 0x72, 0x63, 0x2e, 0x3f, 0x3f, 0x62, 0x2d,
    0x3e, 0x77, 0x72, 0x63, 0x2e, 0x3f, 0x3f, 0x70, 0x0a, 0x41, 0x43, 0x42,
    0x20, 0x63, 0x41, 0x4c, 0x6d, 0x41, 0x20, 0x77, 0x72, 0x63, 0x20, 0x2d,
    0x74, 0x65, 0x73, 0x74, 0x69, 0x6e, 0x67, 0x20, 0x61, 0x6e, 0x64, 0x20,
    0x63, 0x6f, 0x72, 0x72, 0x65, 0x63, 0x74, 0x69, 0x6e, 0x67, 0x20, 0x6f,
    0x66, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x77, 0x72,
    0x63, 0x2e, 0x3f, 0x3f, 0x70, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x64, 0x41,
    0x4c, 0x6d, 0x41, 0x20, 0x77, 0x72, 0x63, 0x20, 0x2d, 0x64, 0x65, 0x70,
    0x72, 0x6f, 0x74, 0x65, 0x63, 0x74, 0x65, 0x64, 0x20, 0x77, 0x72, 0x63,
    0x2e, 0x3f, 0x3f, 0x70, 0x2d, 0x3e, 0x77, 0x72, 0x63, 0x2e, 0x3f, 0x3f,
    0x62, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x50, 0x72, 0x65,
    0x73, 0x73, 0x20, 0x61, 0x6e, 0x79, 0x20, 0x6b, 0x65, 0x79, 0x20, 0x74,
    0x6f, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x69, 0x6e, 0x75, 0x65, 0x20, 0x2e,
    0x2e, 0x2e, 0x2e, 0x2e, 0x2e, 0x00, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x22, 0x54, 0x52, 0x41, 0x49,
    0x4e, 0x41, 0x42, 0x4c, 0x45, 0x20, 0x43, 0x48, 0x41, 0x4e, 0x4e, 0x45,
    0x4c, 0x22, 0x20, 0x2d, 0x20, 0x4d, 0x4f, 0x44, 0x45, 0x3a, 0x0a, 0x22,
    0x54, 0x52, 0x41, 0x49, 0x4e, 0x41, 0x42, 0x4c, 0x45, 0x20, 0x43, 0x48,
    0x41, 0x4e, 0x4e, 0x45, 0x4c, 0x22, 0x20, 0x2d, 0x20, 0x63, 0x6f, 0x6d,
    0x70, 0x72, 0x65, 0x73, 0x73, 0x69, 0x6f, 0x6e, 0x20, 0x6f, 0x66, 0x20,
    0x61, 0x6e, 0x6f, 0x74, 0x68, 0x65, 0x72, 0x20, 0x70, 0x6f, 0x72, 0x74,
    0x69, 0x6f, 0x6e, 0x20, 0x6f, 0x66, 0x20, 0x69, 0x6e, 0x66, 0x6f, 0x72,
    0x6d, 0x61, 0x74, 0x69, 0x6f, 0x6e, 0x20, 0x74, 0x61, 0x6b, 0x69, 0x6e,
    0x67, 0x20, 0x69, 0x6e, 0x74, 0x6f, 0x0a, 0x61, 0x63, 0x63, 0x6f, 0x75,
    0x6e, 0x74, 0x20, 0x61, 0x6c, 0x6c, 0x20, 0x65, 0x61, 0x72, 0x6c, 0x69,
    0x65, 0x72, 0x20, 0x63, 0x6f, 0x6d, 0x70, 0x72, 0x65, 0x73, 0x73, 0x65,
    0x64, 0x20, 0x69, 0x6e, 0x66, 0x6f, 0x72, 0x6d, 0x61, 0x74, 0x69, 0x6f,
    0x6e, 0x20, 0x2d, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74, 0x2e, 0x20,
    0x46, 0x6f, 0x72, 0x20, 0x65, 0x78, 0x61, 0x6d, 0x70, 0x6c, 0x65, 0x3a,
    0x20, 0x79, 0x6f, 0x75, 0x20, 0x74, 0x72, 0x61, 0x6e, 0x73, 0x6d, 0x69,
    0x74, 0x0a, 0x62, 0x79, 0x20, 0x6d, 0x6f, 0x64, 0x65, 0x6d, 0x20, 0x61,
    0x20, 0x63, 0x6f, 0x72, 0x72, 0x65, 0x63, 0x74, 0x65, 0x64, 0x20, 0x76,
    0x65, 0x72, 0x73, 0x69, 0x6f, 0x6e, 0x20, 0x6f, 0x66, 0x20, 0x74, 0x68,
    0x65, 0x20, 0x74, 0x65, 0x78, 0x74, 0x20, 0x74, 0x72, 0x61, 0x6e, 0x73,
    0x6d, 0x69, 0x74, 0x74, 0x65, 0x64, 0x20, 0x79, 0x65, 0x73, 0x74, 0x65,
    0x72, 0x64, 0x61, 0x79, 0x2e, 0x20, 0x49, 0x6e, 0x20, 0x74, 0x68, 0x69,
    0x73, 0x20, 0x63, 0x61, 0x73, 0x65, 0x0a, 0x69, 0x74, 0x27, 0x73, 0x20,
    0x70, 0x6f, 0x73, 0x73, 0x69, 0x62, 0x6c, 0x65, 0x20, 0x74, 0x6f, 0x20,
    0x65, 0x78, 0x70, 0x65, 0x63, 0x74, 0x20, 0x31, 0x30, 0x30, 0x2d, 0x74,
    0x69, 0x6d, 0x65, 0x20, 0x63, 0x6f, 0x6d, 0x70, 0x72, 0x65, 0x73, 0x73,
    0x69, 0x6f, 0x6e, 0x2c, 0x20, 0x69, 0x6e, 0x20, 0x6f, 0x74, 0x68, 0x65,
    0x72, 0x20, 0x77, 0x6f, 0x72, 0x64, 0x73, 0x2c, 0x20, 0x6f, 0x6e, 0x6c,
    0x79, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6c, 0x61, 0x74, 0x65, 0x73, 0x74,
    0x0a, 0x69, 0x6e, 0x66, 0x6f, 0x72, 0x6d, 0x61, 0x74, 0x69, 0x6f, 0x6e,
    0x20, 0x77, 0x61, 0x73, 0x20, 0x74, 0x72, 0x61, 0x6e, 0x73, 0x6d, 0x69,
    0x74, 0x74, 0x65, 0x64, 0x2e, 0x20, 0x42, 0x65, 0x73, 0x69, 0x64, 0x65,
    0x73, 0x2c, 0x20, 0x74, 0x68, 0x65, 0x72, 0x65, 0x27, 0x73, 0x20, 0x61,
    0x20, 0x70, 0x6f, 0x73, 0x73, 0x69, 0x62, 0x69, 0x6c, 0x69, 0x74, 0x79,
    0x20, 0x74, 0x6f, 0x20, 0x6d, 0x61, 0x78, 0x69, 0x6d, 0x69, 0x7a, 0x65,
    0x0a, 0x63, 0x6f, 0x6d, 0x70, 0x72, 0x65, 0x73, 0x73, 0x69, 0x6f, 0x6e,
    0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65, 0x20, 0x64, 0x61, 0x74, 0x61,
    0x20, 0x6f, 0x66, 0x20, 0x61, 0x20, 0x63, 0x65, 0x72, 0x74, 0x61, 0x69,
    0x6e, 0x20, 0x74, 0x79, 0x70, 0x65, 0x2e, 0x20, 0x46, 0x6f, 0x72, 0x20,
    0x65, 0x78, 0x61, 0x6d, 0x70, 0x6c, 0x65, 0x2c, 0x20, 0x63, 0x72, 0x65,
    0x61, 0x74, 0x65, 0x20, 0x61, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78,
    0x74, 0x20, 0x66, 0x72, 0x6f, 0x6d, 0x0a, 0x74, 0x68, 0x65, 0x20, 0x66,
    0x69, 0x6c, 0x65, 0x73, 0x20, 0x2a, 0x2e, 0x74, 0x78, 0x74, 0x20, 0x61,
    0x6e, 0x64, 0x20, 0x75, 0x73, 0x65, 0x20, 0x74, 0x68, 0x69, 0x73, 0x20,
    0x74, 0x78, 0x74, 0x2d, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74, 0x20,
    0x74, 0x6f, 0x20, 0x63, 0x6f, 0x6d, 0x70, 0x72, 0x65, 0x73, 0x73, 0x20,
    0x74, 0x78, 0x74, 0x2d, 0x66, 0x69, 0x6c, 0x65, 0x73, 0x2e, 0x20, 0x49,
    0x6e, 0x20, 0x61, 0x64, 0x64, 0x69, 0x74, 0x69, 0x6f, 0x6e, 0x2c, 0x0a,
    0x73, 0x75, 0x63, 0x68, 0x20, 0x61, 0x6e, 0x20, 0x61, 0x70, 0x70, 0x72,
    0x6f, 0x61, 0x63, 0x68, 0x20, 0x65, 0x6e, 0x73, 0x75, 0x72, 0x65, 0x73,
    0x20, 0x61, 0x64, 0x64, 0x69, 0x74, 0x69, 0x6f, 0x6e, 0x61, 0x6c, 0x20,
    0x64, 0x61, 0x74, 0x61, 0x20, 0x70, 0x72, 0x6f, 0x74, 0x65, 0x63, 0x74,
    0x69, 0x6f, 0x6e, 0x20, 0x61, 0x67, 0x61, 0x69, 0x6e, 0x73, 0x74, 0x20,
    0x6e, 0x6f, 0x6e, 0x2d, 0x61, 0x75, 0x74, 0x68, 0x6f, 0x72, 0x69, 0x73,
    0x65, 0x64, 0x0a, 0x61, 0x63, 0x63, 0x65, 0x73, 0x73, 0x20, 0x2d, 0x69,
    0x74, 0x27, 0x73, 0x20, 0x69, 0x6d, 0x70, 0x6f, 0x73, 0x73, 0x69, 0x62,
    0x6c, 0x65, 0x20, 0x69, 0x6e, 0x20, 0x70, 0x72, 0x69, 0x6e, 0x63, 0x69,
    0x70, 0x6c, 0x65, 0x20, 0x77, 0x69, 0x74, 0x68, 0x6f, 0x75, 0x74, 0x20,
    0x6b, 0x6e, 0x6f, 0x77, 0x6c, 0x65, 0x64, 0x67, 0x65, 0x20, 0x6f, 0x66,
    0x20, 0x74, 0x68, 0x65, 0x20, 0x77, 0x68, 0x6f, 0x6c, 0x65, 0x20, 0x62,
    0x61, 0x63, 0x6b, 0x67, 0x72, 0x6f, 0x75, 0x6e, 0x64, 0x0a, 0x64, 0x61,
    0x74, 0x61, 0x20, 0x62, 0x65, 0x69, 0x6e, 0x67, 0x20, 0x64, 0x65, 0x63,
    0x6f, 0x64, 0x65, 0x64, 0x2e, 0x20, 0x49, 0x6e, 0x20, 0x75, 0x6e, 0x70,
    0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63,
    0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74, 0x20, 0x73, 0x68, 0x6f, 0x75, 0x6c,
    0x64, 0x20, 0x62, 0x65, 0x20, 0x74, 0x68, 0x65, 0x20, 0x73, 0x61, 0x6d,
    0x65, 0x20, 0x61, 0x73, 0x20, 0x69, 0x6e, 0x20, 0x70, 0x61, 0x63, 0x6b,
    0x69, 0x6e, 0x67, 0x2e, 0x0a, 0x54, 0x68, 0x65, 0x20, 0x63, 0x6f, 0x6e,
    0x74, 0x65, 0x78, 0x74, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x20, 0x69, 0x73,
    0x20, 0x72, 0x65, 0x6e, 0x65, 0x77, 0x65, 0x64, 0x20, 0x65, 0x61, 0x63,
    0x68, 0x20, 0x74, 0x69, 0x6d, 0x65, 0x20, 0x69, 0x74, 0x20, 0x69, 0x73,
    0x20, 0x75, 0x73, 0x65, 0x64, 0x2e, 0x20, 0x46, 0x6f, 0x72, 0x20, 0x65,
    0x78, 0x61, 0x6d, 0x70, 0x6c, 0x65, 0x3a, 0x20, 0x79, 0x6f, 0x75, 0x20,
    0x70, 0x61, 0x63, 0x6b, 0x65, 0x64, 0x20, 0x74, 0x68, 0x65, 0x0a, 0x74,
    0x65, 0x78, 0x74, 0x20, 0x6f, 0x66, 0x20, 0x61, 0x6e, 0x20, 0x61, 0x67,
    0x72, 0x65, 0x65, 0x6d, 0x65, 0x6e, 0x74, 0x20, 0x75, 0x73, 0x69, 0x6e,
    0x67, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78,
    0x74, 0x2c, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65,
    0x78, 0x74, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x20, 0x77, 0x61, 0x73, 0x20,
    0x72, 0x65, 0x6e, 0x65, 0x77, 0x65, 0x64, 0x20, 0x61, 0x6e, 0x64, 0x20,
    0x63, 0x61, 0x6e, 0x27, 0x74, 0x0a, 0x62, 0x65, 0x20, 0x75, 0x73, 0x65,
    0x64, 0x20, 0x74, 0x6f, 0x20, 0x75, 0x6e, 0x70, 0x61, 0x63, 0x6b, 0x20,
    0x74, 0x68, 0x65, 0x20, 0x72, 0x65, 0x63, 0x65, 0x69, 0x76, 0x65, 0x64,
    0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x62, 0x75, 0x74,
    0x20, 0x74, 0x68, 0x65, 0x20, 0x72, 0x65, 0x63, 0x65, 0x69, 0x76, 0x69,
    0x6e, 0x67, 0x20, 0x70, 0x61, 0x72, 0x74, 0x79, 0x20, 0x28, 0x69, 0x6e,
    0x20, 0x6f, 0x75, 0x72, 0x20, 0x65, 0x78, 0x61, 0x6d, 0x70, 0x6c, 0x65,
    0x0a, 0x22, 0x6f, 0x66, 0x66, 0x69, 0x63, 0x65, 0x22, 0x29, 0x20, 0x68,
    0x61, 0x73, 0x20, 0x61, 0x20, 0x79, 0x65, 0x73, 0x74, 0x65, 0x72, 0x64,
    0x61, 0x79, 0x27, 0x73, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74,
    0x20, 0x69, 0x64, 0x65, 0x6e, 0x74, 0x69, 0x63, 0x61, 0x6c, 0x20, 0x74,
    0x6f, 0x20, 0x79, 0x6f, 0x75, 0x72, 0x73, 0x20, 0x75, 0x70, 0x20, 0x74,
    0x6f, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6c, 0x61, 0x74, 0x65, 0x73, 0x74,
    0x0a, 0x70, 0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67, 0x2c, 0x20, 0x74, 0x68,
    0x61, 0x74, 0x20, 0x69, 0x73, 0x20, 0x77, 0x68, 0x79, 0x20, 0x74, 0x68,
    0x65, 0x20, 0x74, 0x72, 0x61, 0x6e, 0x73, 0x6d, 0x69, 0x74, 0x74, 0x65,
    0x64, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x69, 0x6e,
    0x20, 0x74, 0x68, 0x65, 0x20, 0x6f, 0x66, 0x66, 0x69, 0x63, 0x65, 0x20,
    0x77, 0x69, 0x6c, 0x6c, 0x20, 0x62, 0x65, 0x20, 0x75, 0x6e, 0x70, 0x61,
    0x63, 0x6b, 0x65, 0x64, 0x0a, 0x61, 0x6e, 0x64, 0x20, 0x74, 0x68, 0x65,
    0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74, 0x20, 0x66, 0x69, 0x6c,
    0x65, 0x20, 0x77, 0x69, 0x6c, 0x6c, 0x20, 0x62, 0x65, 0x20, 0x72, 0x65,
    0x6e, 0x65, 0x77, 0x65, 0x64, 0x20, 0x61, 0x6e, 0x64, 0x20, 0x69, 0x64,
    0x65, 0x6e, 0x74, 0x69, 0x63, 0x61, 0x6c, 0x20, 0x74, 0x6f, 0x20, 0x79,
    0x6f, 0x75, 0x72, 0x73, 0x2e, 0x20, 0x49, 0x66, 0x20, 0x79, 0x6f, 0x75,
    0x20, 0x77, 0x61, 0x6e, 0x74, 0x20, 0x74, 0x6f, 0x0a, 0x62, 0x61, 0x6e,
    0x20, 0x72, 0x65, 0x6e, 0x65, 0x77, 0x61, 0x6c, 0x20, 0x6f, 0x66, 0x20,
    0x74, 0x68, 0x65, 0x20, 0x63, 0x6f, 0x6e, 0x74, 0x65, 0x78, 0x74, 0x20,
    0x66, 0x69, 0x6c, 0x65, 0x20, 0x73, 0x65, 0x74, 0x20, 0x69, 0x74, 0x20,
    0x69, 0x6e, 0x20, 0x52, 0x65, 0x61, 0x64, 0x5f, 0x4f, 0x6e, 0x6c, 0x79,
    0x2e, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x45, 0x58, 0x41, 0x4d, 0x50, 0x4c, 0x45, 0x3a, 0x0a, 0x41,
    0x43, 0x42, 0x20, 0x62, 0x20, 0x6a, 0x6f, 0x68, 0x6e, 0x22, 0x6f, 0x66,
    0x66, 0x69, 0x63, 0x65, 0x2e, 0x6a, 0x6f, 0x6e, 0x20, 0x6a, 0x6f, 0x68,
    0x6e, 0x2e, 0x74, 0x78, 0x74, 0x20, 0x2d, 0x20, 0x4a, 0x6f, 0x68, 0x6e,
    0x20, 0x74, 0x72, 0x61, 0x6e, 0x73, 0x6d, 0x69, 0x74, 0x74, 0x65, 0x64,
    0x20, 0x74, 0x6f, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6f, 0x66, 0x66, 0x69,
    0x63, 0x65, 0x20, 0x61, 0x20, 0x72, 0x65, 0x6e, 0x65, 0x77, 0x65, 0x64,
    0x20, 0x74, 0x65, 0x78, 0x74, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x72, 0x20,
    0x6a, 0x6f, 0x68, 0x6e, 0x22, 0x6a, 0x6f, 0x68, 0x6e, 0x2e, 0x6f, 0x66,
    0x73, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x2d, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6f, 0x66, 0x66, 0x69, 0x63,
    0x65, 0x20, 0x75, 0x6e, 0x70, 0x61, 0x63, 0x6b, 0x65, 0x64, 0x20, 0x74,
    0x68, 0x65, 0x20, 0x74, 0x72, 0x61, 0x6e, 0x73, 0x6d, 0x69, 0x74, 0x74,
    0x65, 0x64, 0x20, 0x74, 0x65, 0x78, 0x74, 0x2e, 0x0a, 0x49, 0x6e, 0x20,
    0x74, 0x68, 0x65, 0x20, 0x67, 0x69, 0x76, 0x65, 0x6e, 0x20, 0x65, 0x78,
    0x61, 0x6d, 0x70, 0x6c, 0x65, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6e, 0x61,
    0x6d, 0x65, 0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x6f,
    0x6e, 0x74, 0x65, 0x78, 0x74, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x20, 0x69,
    0x73, 0x20, 0x63, 0x6f, 0x6e, 0x76, 0x65, 0x6e, 0x69, 0x65, 0x6e, 0x74,
    0x20, 0x74, 0x6f, 0x20, 0x62, 0x65, 0x0a, 0x69, 0x6e, 0x74, 0x65, 0x72,
    0x70, 0x72, 0x65, 0x74, 0x65, 0x64, 0x20, 0x61, 0x73, 0x20, 0x61, 0x64,
    0x64, 0x72, 0x65, 0x73, 0x73, 0x2c, 0x20, 0x66, 0x6f, 0x72, 0x20, 0x4a,
    0x6f, 0x68, 0x6e, 0x20, 0x69, 0x74, 0x20, 0x68, 0x61, 0x73, 0x20, 0x74,
    0x68, 0x65, 0x20, 0x6e, 0x61, 0x6d, 0x65, 0x20, 0x22, 0x6f, 0x66, 0x66,
    0x69, 0x63, 0x65, 0x2e, 0x6a, 0x6f, 0x6e, 0x22, 0x20, 0x61, 0x6e, 0x64,
    0x20, 0x69, 0x6e, 0x20, 0x74, 0x68, 0x65, 0x0a, 0x6f, 0x66, 0x66, 0x69,
    0x63, 0x65, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6e, 0x61, 0x6d, 0x65, 0x20,
    0x22, 0x6a, 0x6f, 0x68, 0x6e, 0x2e, 0x6f, 0x66, 0x73, 0x22, 0x2e, 0x0a,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x50, 0x72, 0x65, 0x73, 0x73,
    0x20, 0x61, 0x6e, 0x79, 0x20, 0x6b, 0x65, 0x79, 0x20, 0x74, 0x6f, 0x20,
    0x63, 0x6f, 0x6e, 0x74, 0x69, 0x6e, 0x75, 0x65, 0x20, 0x2e, 0x2e, 0x2e,
    0x2e, 0x2e, 0x2e, 0x00, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x41, 0x47, 0x52, 0x45, 0x45, 0x4d, 0x45,
    0x4e, 0x54, 0x53, 0x3a, 0x0a, 0x41, 0x43, 0x42, 0x20, 0x2d, 0x20, 0x64,
    0x6f, 0x65, 0x73, 0x20, 0x6e, 0x6f, 0x74, 0x20, 0x68, 0x61, 0x76, 0x65,
    0x20, 0x61, 0x20, 0x70, 0x6f, 0x73, 0x73, 0x69, 0x62, 0x69, 0x6c, 0x69,
    0x74, 0x79, 0x20, 0x74, 0x6f, 0x20, 0x61, 0x64, 0x64, 0x2f, 0x74, 0x61,
    0x6b, 0x65, 0x20, 0x6f, 0x75, 0x74, 0x20, 0x6f, 0x6e, 0x65, 0x20, 0x6f,
    0x72, 0x20, 0x73, 0x65, 0x76, 0x65, 0x72, 0x61, 0x6c, 0x20, 0x66, 0x69,
    0x6c, 0x65, 0x73, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x69, 0x6e,
    0x2f, 0x6f, 0x75, 0x74, 0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65, 0x20,
    0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x2d, 0x20, 0x6f, 0x6e,
    0x6c, 0x79, 0x20, 0x61, 0x6c, 0x6c, 0x20, 0x74, 0x68, 0x65, 0x20, 0x64,
    0x61, 0x74, 0x61, 0x2e, 0x0a, 0x2d, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x73,
    0x20, 0x77, 0x69, 0x74, 0x68, 0x20, 0x61, 0x74, 0x74, 0x72, 0x69, 0x62,
    0x75, 0x74, 0x65, 0x73, 0x3a, 0x20, 0x68, 0x69, 0x64, 0x64, 0x65, 0x6e,
    0x2c, 0x20, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x2c, 0x20, 0x72, 0x65,
    0x61, 0x64, 0x5f, 0x6f, 0x6e, 0x6c, 0x79, 0x20, 0x61, 0x72, 0x65, 0x20,
    0x70, 0x6c, 0x61, 0x63, 0x65, 0x64, 0x20, 0x74, 0x6f, 0x20, 0x61, 0x72,
    0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x74, 0x6f, 0x6f, 0x0a, 0x2d, 0x20,
    0x43, 0x6f, 0x6d, 0x6d, 0x61, 0x6e, 0x64, 0x73, 0x3a, 0x20, 0x6c, 0x2c,
    0x70, 0x2c, 0x63, 0x2c, 0x64, 0x20, 0x63, 0x61, 0x6e, 0x20, 0x62, 0x65,
    0x20, 0x75, 0x73, 0x65, 0x64, 0x20, 0x69, 0x6e, 0x20, 0x74, 0x68, 0x65,
    0x20, 0x22, 0x54, 0x52, 0x41, 0x49, 0x4e, 0x41, 0x42, 0x4c, 0x45, 0x20,
    0x43, 0x48, 0x41, 0x4e, 0x4e, 0x45, 0x4c, 0x22, 0x2d, 0x6d, 0x6f, 0x64,
    0x65, 0x0a, 0x2d, 0x20, 0x73, 0x69, 0x7a, 0x65, 0x73, 0x20, 0x6f, 0x66,
    0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x6f, 0x6d, 0x70, 0x72, 0x65, 0x73,
    0x73, 0x65, 0x64, 0x20, 0x64, 0x61, 0x74, 0x61, 0x20, 0x61, 0x72, 0x65,
    0x20, 0x6e, 0x6f, 0x74, 0x20, 0x6c, 0x69, 0x6d, 0x69, 0x74, 0x65, 0x64,
    0x2c, 0x20, 0x62, 0x75, 0x74, 0x20, 0x74, 0x68, 0x65, 0x20, 0x6d, 0x61,
    0x78, 0x69, 0x6d, 0x75, 0x6d, 0x20, 0x73, 0x65, 0x70, 0x61, 0x72, 0x61,
    0x74, 0x65, 0x20, 0x66, 0x69, 0x6c, 0x65, 0x0a, 0x20, 0x20, 0x73, 0x69,
    0x7a, 0x65, 0x20, 0x69, 0x73, 0x20, 0x36, 0x34, 0x20, 0x4d, 0x62, 0x2e,
    0x0a, 0x2d, 0x20, 0x6d, 0x61, 0x78, 0x69, 0x6d, 0x75, 0x6d, 0x20, 0x6e,
    0x75, 0x6d, 0x62, 0x65, 0x72, 0x20, 0x6f, 0x66, 0x20, 0x66, 0x69, 0x6c,
    0x65, 0x73, 0x20, 0x69, 0x6e, 0x20, 0x74, 0x68, 0x65, 0x20, 0x61, 0x72,
    0x63, 0x68, 0x69, 0x76, 0x65, 0x20, 0x69, 0x73, 0x20, 0x34, 0x30, 0x39,
    0x36, 0x2e, 0x0a, 0x2d, 0x20, 0x6d, 0x61, 0x78, 0x69, 0x6d, 0x75, 0x6d,
    0x20, 0x73, 0x69, 0x7a, 0x65, 0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65,
    0x20, 0x74, 0x69, 0x74, 0x6c, 0x65, 0x20, 0x69, 0x73, 0x20, 0x32, 0x35,
    0x36, 0x20, 0x4b, 0x62, 0x20, 0x28, 0x50, 0x41, 0x54, 0x48, 0x28, 0x73,
    0x29, 0x5c, 0x4e, 0x41, 0x4d, 0x45, 0x28, 0x73, 0x29, 0x2e, 0x45, 0x58,
    0x54, 0x28, 0x73, 0x29, 0x5c, 0x41, 0x54, 0x54, 0x52, 0x49, 0x42, 0x55,
    0x54, 0x45, 0x28, 0x73, 0x29, 0x29, 0x2e, 0x0a, 0x2d, 0x20, 0x49, 0x66,
    0x20, 0x74, 0x68, 0x65, 0x72, 0x65, 0x20, 0x69, 0x73, 0x20, 0x6e, 0x6f,
    0x74, 0x20, 0x65, 0x6e, 0x6f, 0x75, 0x67, 0x68, 0x20, 0x64, 0x69, 0x73,
    0x6b, 0x20, 0x73, 0x70, 0x61, 0x63, 0x65, 0x20, 0x6d, 0x75, 0x6c, 0x74,
    0x69, 0x76, 0x6f, 0x6c, 0x75, 0x6d, 0x65, 0x20, 0x61, 0x72, 0x63, 0x68,
    0x69, 0x76, 0x65, 0x20, 0x69, 0x73, 0x20, 0x63, 0x72, 0x65, 0x61, 0x74,
    0x65, 0x64, 0x0a, 0x20, 0x20, 0x61, 0x75, 0x74, 0x6f, 0x6d, 0x61, 0x74,
    0x69, 0x63, 0x61, 0x6c, 0x6c, 0x79, 0x21, 0x20, 0x20, 0x28, 0x31, 0x20,
    0x4b, 0x62, 0x20, 0x3d, 0x3d, 0x20, 0x31, 0x30, 0x32, 0x34, 0x20, 0x62,
    0x79, 0x74, 0x65, 0x73, 0x29, 0x0a, 0x2d, 0x20, 0x6e, 0x61, 0x6d, 0x65,
    0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65, 0x20, 0x66, 0x69, 0x72, 0x73,
    0x74, 0x20, 0x76, 0x6f, 0x6c, 0x75, 0x6d, 0x65, 0x20, 0x2a, 0x2e, 0x30,
    0x30, 0x62, 0x2e, 0x2e, 0x2e, 0x73, 0x65, 0x63, 0x6f, 0x6e, 0x64, 0x20,
    0x2a, 0x2e, 0x30, 0x31, 0x62, 0x2e, 0x2e, 0x2e, 0x65, 0x6c, 0x65, 0x76,
    0x65, 0x6e, 0x74, 0x68, 0x20, 0x2a, 0x2e, 0x30, 0x61, 0x62, 0x2e, 0x2e,
    0x2e, 0x6c, 0x61, 0x73, 0x74, 0x20, 0x2a, 0x2e, 0x61, 0x63, 0x62, 0x0a,
    0x2d, 0x20, 0x75, 0x6e, 0x70, 0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67, 0x20,
    0x62, 0x65, 0x67, 0x69, 0x6e, 0x73, 0x20, 0x77, 0x69, 0x74, 0x68, 0x20,
    0x2a, 0x2e, 0x30, 0x30, 0x62, 0x0a, 0x2d, 0x20, 0x66, 0x6f, 0x72, 0x20,
    0x45, 0x50, 0x2d, 0x6d, 0x6f, 0x64, 0x65, 0x20, 0x28, 0x45, 0x72, 0x72,
    0x6f, 0x72, 0x73, 0x20, 0x50, 0x72, 0x6f, 0x74, 0x65, 0x63, 0x74, 0x69,
    0x6f, 0x6e, 0x29, 0x20, 0x6e, 0x61, 0x6d, 0x65, 0x73, 0x20, 0x2a, 0x2e,
    0x3f, 0x3f, 0x62, 0x20, 0x61, 0x72, 0x65, 0x20, 0x72, 0x65, 0x6e, 0x61,
    0x6d, 0x65, 0x64, 0x20, 0x2a, 0x2e, 0x3f, 0x3f, 0x70, 0x0a, 0x2d, 0x20,
    0x66, 0x6f, 0x72, 0x20, 0x45, 0x50, 0x2d, 0x6d, 0x6f, 0x64, 0x65, 0x20,
    0x61, 0x6c, 0x77, 0x61, 0x79, 0x73, 0x20, 0x22, 0x6d, 0x75, 0x6c, 0x74,
    0x69, 0x76, 0x6f, 0x6c, 0x75, 0x6d, 0x65, 0x20, 0x61, 0x72, 0x63, 0x68,
    0x69, 0x76, 0x65, 0x22, 0x20, 0x6d, 0x6f, 0x64, 0x65, 0x20, 0x69, 0x73,
    0x20, 0x73, 0x65, 0x74, 0x20, 0x28, 0x62, 0x79, 0x20, 0x64, 0x65, 0x66,
    0x61, 0x75, 0x6c, 0x74, 0x20, 0x73, 0x69, 0x7a, 0x65, 0x20, 0x6f, 0x66,
    0x0a, 0x20, 0x20, 0x76, 0x6f, 0x6c, 0x75, 0x6d, 0x65, 0x20, 0x69, 0x73,
    0x20, 0x31, 0x33, 0x20, 0x4d, 0x62, 0x2c, 0x20, 0x69, 0x66, 0x20, 0x6e,
    0x6f, 0x74, 0x68, 0x69, 0x6e, 0x67, 0x20, 0x65, 0x6c, 0x73, 0x65, 0x20,
    0x6f, 0x72, 0x20, 0x6d, 0x6f, 0x72, 0x65, 0x20, 0x74, 0x68, 0x61, 0x6e,
    0x20, 0x31, 0x33, 0x20, 0x4d, 0x62, 0x20, 0x69, 0x73, 0x20, 0x73, 0x65,
    0x74, 0x29, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x54, 0x45, 0x43, 0x48, 0x4e, 0x49, 0x43, 0x41, 0x4c,
    0x20, 0x52, 0x45, 0x51, 0x55, 0x49, 0x52, 0x45, 0x4d, 0x45, 0x4e, 0x54,
    0x53, 0x3a, 0x0a, 0x46, 0x6f, 0x72, 0x20, 0x77, 0x6f, 0x72, 0x6b, 0x20,
    0x6f, 0x66, 0x20, 0x41, 0x43, 0x42, 0x20, 0x74, 0x68, 0x65, 0x20, 0x66,
    0x6f, 0x6c, 0x6c, 0x6f, 0x77, 0x69, 0x6e, 0x67, 0x20, 0x74, 0x65, 0x63,
    0x68, 0x6e, 0x69, 0x63, 0x61, 0x6c, 0x20, 0x6d, 0x65, 0x61, 0x6e, 0x73,
    0x20, 0x61, 0x72, 0x65, 0x20, 0x6e, 0x65, 0x63, 0x65, 0x73, 0x73, 0x61,
    0x72, 0x79, 0x3a, 0x0a, 0x72, 0x65, 0x63, 0x6f, 0x6d, 0x6d, 0x65, 0x6e,
    0x64, 0x65, 0x64, 0x20, 0x2d, 0x20, 0x50, 0x65, 0x6e, 0x74, 0x69, 0x75,
    0x6d, 0x2d, 0x31, 0x33, 0x33, 0x20, 0x52, 0x41, 0x4d, 0x20, 0x31, 0x36,
    0x20, 0x4d, 0x62, 0x3b, 0x20, 0x20, 0x6d, 0x69, 0x6e, 0x69, 0x6d, 0x75,
    0x6d, 0x20, 0x2d, 0x20, 0x69, 0x34, 0x38, 0x36, 0x53, 0x58, 0x2d, 0x33,
    0x33, 0x20, 0x52, 0x41, 0x4d, 0x20, 0x31, 0x36, 0x20, 0x4d, 0x62, 0x3b,
    0x0a, 0x4f, 0x70, 0x65, 0x72, 0x61, 0x74, 0x69, 0x6f, 0x6e, 0x61, 0x6c,
    0x20, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x73, 0x20, 0x61, 0x72, 0x65,
    0x3a, 0x20, 0x4d, 0x53, 0x2d, 0x44, 0x4f, 0x53, 0x20, 0x36, 0x2e, 0x2b,
    0x2c, 0x44, 0x4f, 0x53, 0x20, 0x73, 0x65, 0x73, 0x73, 0x69, 0x6f, 0x6e,
    0x20, 0x69, 0x6e, 0x20, 0x57, 0x49, 0x4e, 0x5f, 0x39, 0x35, 0x20, 0x26,
    0x20, 0x4f, 0x53, 0x2f, 0x32, 0x20, 0x26, 0x20, 0x57, 0x49, 0x4e, 0x5f,
    0x4e, 0x54, 0x2d, 0x34, 0x2e, 0x30, 0x0a, 0x20, 0x20, 0x2d, 0x20, 0x6d,
    0x69, 0x6e, 0x69, 0x6d, 0x75, 0x6d, 0x20, 0x73, 0x69, 0x7a, 0x65, 0x20,
    0x6f, 0x66, 0x20, 0x73, 0x77, 0x61, 0x70, 0x70, 0x69, 0x6e, 0x67, 0x20,
    0x38, 0x20, 0x4d, 0x62, 0x3b, 0x20, 0x20, 0x20, 0x20, 0x6d, 0x61, 0x78,
    0x69, 0x6d, 0x75, 0x6d, 0x20, 0x6e, 0x6f, 0x74, 0x20, 0x6c, 0x65, 0x73,
    0x73, 0x20, 0x74, 0x68, 0x61, 0x6e, 0x20, 0x31, 0x36, 0x20, 0x4d, 0x62,
    0x3b, 0x0a, 0x20, 0x20, 0x2d, 0x20, 0x73, 0x69, 0x7a, 0x65, 0x20, 0x44,
    0x50, 0x4d, 0x49, 0x20, 0x6d, 0x75, 0x73, 0x74, 0x20, 0x62, 0x65, 0x20,
    0x31, 0x36, 0x20, 0x4d, 0x62, 0x20, 0x28, 0x73, 0x6f, 0x6d, 0x65, 0x74,
    0x69, 0x6d, 0x65, 0x73, 0x20, 0x69, 0x74, 0x20, 0x69, 0x73, 0x20, 0x73,
    0x75, 0x66, 0x66, 0x69, 0x63, 0x69, 0x65, 0x6e, 0x74, 0x20, 0x74, 0x6f,
    0x20, 0x68, 0x61, 0x76, 0x65, 0x20, 0x31, 0x35, 0x20, 0x4d, 0x62, 0x29,
    0x0a, 0x4e, 0x6f, 0x74, 0x65, 0x3a, 0x20, 0x55, 0x73, 0x61, 0x67, 0x65,
    0x20, 0x6f, 0x66, 0x20, 0x61, 0x72, 0x63, 0x68, 0x69, 0x76, 0x65, 0x73,
    0x20, 0x69, 0x6e, 0x20, 0x74, 0x68, 0x65, 0x20, 0x62, 0x61, 0x63, 0x6b,
    0x67, 0x72, 0x6f, 0x75, 0x6e, 0x64, 0x20, 0x6d, 0x6f, 0x64, 0x65, 0x20,
    0x75, 0x6e, 0x64, 0x65, 0x72, 0x20, 0x57, 0x49, 0x4e, 0x44, 0x4f, 0x57,
    0x53, 0x20, 0x69, 0x73, 0x20, 0x65, 0x66, 0x66, 0x65, 0x63, 0x74, 0x69,
    0x76, 0x65, 0x2e, 0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x49, 0x74,
    0x20, 0x63, 0x61, 0x6e, 0x20, 0x62, 0x65, 0x20, 0x72, 0x65, 0x63, 0x6f,
    0x6d, 0x6d, 0x65, 0x6e, 0x64, 0x65, 0x64, 0x20, 0x66, 0x6f, 0x72, 0x20,
    0x63, 0x6f, 0x6d, 0x70, 0x75, 0x74, 0x65, 0x72, 0x73, 0x20, 0x77, 0x69,
    0x74, 0x68, 0x20, 0x32, 0x30, 0x20, 0x4d, 0x62, 0x20, 0x52, 0x41, 0x4d,
    0x20, 0x61, 0x6e, 0x64, 0x20, 0x6d, 0x6f, 0x72, 0x65, 0x2e, 0x0a, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x50, 0x72, 0x65, 0x73, 0x73, 0x20,
    0x61, 0x6e, 0x79, 0x20, 0x6b, 0x65, 0x79, 0x20, 0x74, 0x6f, 0x20, 0x63,
    0x6f, 0x6e, 0x74, 0x69, 0x6e, 0x75, 0x65, 0x20, 0x2e, 0x2e, 0x2e, 0x2e,
    0x2e, 0x2e, 0x00, 0x0d, 0x46, 0x6f, 0x72, 0x20, 0x74, 0x68, 0x65, 0x20,
    0x41, 0x43, 0x42, 0x2d, 0x61, 0x6c, 0x67, 0x6f, 0x72, 0x69, 0x74, 0x68,
    0x6d, 0x20, 0x69, 0x74, 0x27, 0x73, 0x20, 0x6e, 0x65, 0x63, 0x65, 0x73,
    0x73, 0x61, 0x72, 0x79, 0x20, 0x74, 0x6f, 0x20, 0x68, 0x61, 0x76, 0x65,
    0x20, 0x31, 0x35, 0x35, 0x30, 0x20, 0x4b, 0x62, 0x79, 0x74, 0x65, 0x73,
    0x20, 0x6f, 0x66, 0x20, 0x46, 0x52, 0x45, 0x45, 0x20, 0x52, 0x41, 0x4d,
    0x20, 0x28, 0x43, 0x6e, 0x76, 0x2b, 0x45, 0x78, 0x74, 0x29, 0x2c, 0x0a,
    0x6f, 0x72, 0x20, 0x69, 0x66, 0x20, 0x66, 0x72, 0x65, 0x65, 0x20, 0x6d,
    0x65, 0x6d, 0x6f, 0x72, 0x79, 0x20, 0x69, 0x73, 0x20, 0x6c, 0x65, 0x73,
    0x73, 0x2c, 0x20, 0x74, 0x68, 0x65, 0x20, 0x70, 0x72, 0x6f, 0x67, 0x72,
    0x61, 0x6d, 0x20, 0x63, 0x61, 0x6e, 0x20, 0x62, 0x65, 0x20, 0x65, 0x78,
    0x65, 0x63, 0x75, 0x74, 0x65, 0x64, 0x20, 0x75, 0x6e, 0x64, 0x65, 0x72,
    0x20, 0x57, 0x49, 0x4e, 0x44, 0x4f, 0x57, 0x53, 0x5f, 0x39, 0x35, 0x2c,
    0x20, 0x4f, 0x53, 0x2f, 0x32, 0x0a, 0x57, 0x49, 0x4e, 0x5f, 0x4e, 0x54,
    0x2d, 0x34, 0x2e, 0x30, 0x2c, 0x20, 0x61, 0x73, 0x20, 0x74, 0x68, 0x65,
    0x20, 0x70, 0x72, 0x6f, 0x67, 0x72, 0x61, 0x6d, 0x20, 0x75, 0x73, 0x65,
    0x73, 0x20, 0x69, 0x74, 0x73, 0x20, 0x73, 0x77, 0x61, 0x70, 0x70, 0x69,
    0x6e, 0x67, 0x2c, 0x20, 0x74, 0x68, 0x61, 0x74, 0x20, 0x72, 0x65, 0x73,
    0x75, 0x6c, 0x74, 0x73, 0x20, 0x69, 0x6e, 0x20, 0x64, 0x72, 0x61, 0x6d,
    0x61, 0x74, 0x69, 0x63, 0x20, 0x73, 0x6c, 0x6f, 0x77, 0x65, 0x72, 0x0a,
    0x70, 0x61, 0x63, 0x6b, 0x69, 0x6e, 0x67, 0x2f, 0x75, 0x6e, 0x70, 0x61,
    0x63, 0x6b, 0x69, 0x6e, 0x67, 0x20, 0x69, 0x6e, 0x20, 0x62, 0x69, 0x67,
    0x20, 0x73, 0x69, 0x7a, 0x65, 0x73, 0x20, 0x6f, 0x66, 0x20, 0x64, 0x61,
    0x74, 0x61, 0x20, 0x28, 0x77, 0x69, 0x74, 0x68, 0x20, 0x33, 0x4d, 0x62,
    0x20, 0x66, 0x72, 0x65, 0x65, 0x20, 0x52, 0x41, 0x4d, 0x2c, 0x20, 0x73,
    0x6c, 0x6f, 0x77, 0x69, 0x6e, 0x67, 0x20, 0x64, 0x6f, 0x77, 0x6e, 0x20,
    0x74, 0x61, 0x6b, 0x65, 0x73, 0x0a, 0x70, 0x6c, 0x61, 0x63, 0x65, 0x20,
    0x77, 0x69, 0x74, 0x68, 0x20, 0x31, 0x30, 0x30, 0x20, 0x4b, 0x62, 0x20,
    0x28, 0x6f, 0x72, 0x20, 0x6d, 0x6f, 0x72, 0x65, 0x29, 0x20, 0x6f, 0x66,
    0x20, 0x6e, 0x6f, 0x6e, 0x70, 0x61, 0x63, 0x6b, 0x65, 0x64, 0x20, 0x64,
    0x61, 0x74, 0x61, 0x29, 0x2e, 0x0a, 0x0a, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x0a, 0x54, 0x68, 0x65, 0x20, 0x52, 0x65, 0x67, 0x69, 0x73,
    0x74, 0x65, 0x72, 0x65, 0x64, 0x20, 0x56, 0x65, 0x72, 0x73, 0x69, 0x6f,
    0x6e, 0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x69, 0x73, 0x20, 0x70, 0x72,
    0x6f, 0x67, 0x72, 0x61, 0x6d, 0x20, 0x63, 0x61, 0x6e, 0x20, 0x62, 0x65,
    0x20, 0x70, 0x75, 0x72, 0x63, 0x68, 0x61, 0x73, 0x65, 0x64, 0x20, 0x61,
    0x6e, 0x64, 0x20, 0x72, 0x65, 0x63, 0x65, 0x69, 0x76, 0x65, 0x64, 0x0a,
    0x69, 0x6d, 0x6d, 0x65, 0x64, 0x69, 0x61, 0x74, 0x65, 0x6c, 0x79, 0x20,
    0x6f, 0x6e, 0x20, 0x74, 0x68, 0x65, 0x20, 0x49, 0x6e, 0x74, 0x65, 0x72,
    0x6e, 0x65, 0x74, 0x20, 0x61, 0x74, 0x20, 0x41, 0x6c, 0x62, 0x65, 0x72,
    0x74, 0x27, 0x73, 0x20, 0x41, 0x6d, 0x62, 0x72, 0x79, 0x2e, 0x20, 0x20,
    0x52, 0x65, 0x67, 0x69, 0x73, 0x74, 0x72, 0x61, 0x74, 0x69, 0x6f, 0x6e,
    0x20, 0x61, 0x74, 0x20, 0x41, 0x6c, 0x62, 0x65, 0x72, 0x74, 0x27, 0x73,
    0x0a, 0x61, 0x6c, 0x73, 0x6f, 0x20, 0x65, 0x6c, 0x69, 0x6d, 0x69, 0x6e,
    0x61, 0x74, 0x65, 0x73, 0x20, 0x73, 0x68, 0x69, 0x70, 0x70, 0x69, 0x6e,
    0x67, 0x20, 0x61, 0x6e, 0x64, 0x20, 0x68, 0x61, 0x6e, 0x64, 0x6c, 0x69,
    0x6e, 0x67, 0x20, 0x63, 0x6f, 0x73, 0x74, 0x73, 0x2e, 0x20, 0x20, 0x50,
    0x6c, 0x65, 0x61, 0x73, 0x65, 0x20, 0x67, 0x6f, 0x20, 0x74, 0x6f, 0x3a,
    0x0a, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x68, 0x74, 0x74, 0x70, 0x3a,
    0x2f, 0x2f, 0x77, 0x77, 0x77, 0x2e, 0x61, 0x6c, 0x62, 0x65, 0x72, 0x74,
    0x73, 0x2e, 0x63, 0x6f, 0x6d, 0x0a, 0x20, 0x20, 0x53, 0x65, 0x61, 0x72,
    0x63, 0x68, 0x20, 0x6f, 0x6e, 0x3a, 0x20, 0x61, 0x63, 0x62, 0x5f, 0x32,
    0x30, 0x30, 0x63, 0x2e, 0x7a, 0x69, 0x70, 0x0a, 0x20, 0x20, 0x43, 0x6c,
    0x69, 0x63, 0x6b, 0x20, 0x6f, 0x6e, 0x20, 0x74, 0x68, 0x65, 0x20, 0x22,
    0x42, 0x75, 0x79, 0x20, 0x49, 0x74, 0x22, 0x20, 0x48, 0x6f, 0x74, 0x6c,
    0x69, 0x6e, 0x6b, 0x20, 0x74, 0x6f, 0x20, 0x72, 0x65, 0x67, 0x69, 0x73,
    0x74, 0x65, 0x72, 0x20, 0x74, 0x68, 0x69, 0x73, 0x20, 0x73, 0x6f, 0x66,
    0x74, 0x77, 0x61, 0x72, 0x65, 0x2e, 0x0a, 0x20, 0x20, 0x54, 0x68, 0x61,
    0x6e, 0x6b, 0x20, 0x79, 0x6f, 0x75, 0x20, 0x66, 0x6f, 0x72, 0x20, 0x72,
    0x65, 0x67, 0x69, 0x73, 0x74, 0x65, 0x72, 0x69, 0x6e, 0x67, 0x20, 0x74,
    0x68, 0x69, 0x73, 0x20, 0x70, 0x72, 0x6f, 0x67, 0x72, 0x61, 0x6d, 0x2e,
    0x0a, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
    0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x0a, 0x47, 0x65, 0x6f,
    0x72, 0x67, 0x65, 0x20, 0x42, 0x75, 0x79, 0x61, 0x6e, 0x6f, 0x76, 0x73,
    0x6b, 0x79, 0x0a, 0x49, 0x6e, 0x74, 0x65, 0x72, 0x6e, 0x65, 0x74, 0x20,
    0x65, 0x2d, 0x6d, 0x61, 0x69, 0x6c, 0x3a, 0x20, 0x3c, 0x20, 0x61, 0x63,
    0x62, 0x40, 0x6f, 0x6e, 0x6c, 0x69, 0x6e, 0x65, 0x2e, 0x72, 0x75, 0x20,
    0x3e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* role: (unlisted) seed_config_2hundredc_apply - install the 2.00c seed tables into the flat image
 * interface: no parameters; returns nothing; copies the two .data image blobs (code buffer at
 *            39840, config at 50132) back into the flat image at every API entry (R37). */
/* was g200_seed_buffers */
static void g200_seed_image_blobs(void) {
    memcpy(g113_mem + 51580, acb_seed_200_config, sizeof acb_seed_200_config);
    memcpy(g113_mem + 51796, acb_seed_200_shifts, sizeof acb_seed_200_shifts);
    memcpy(g113_mem + 51808, acb_seed_200_ladfmt, sizeof acb_seed_200_ladfmt);
    /* A_BITBUF (41232 = DS:0xA110, the native 2.00c window): the DEC window's
     * initial .data, so a read SHORTER than 0x2010 leaves the native's tail,
     * not zeros.  Nothing else seeds this range. */
    memcpy(g113_mem + 41232, acb_seed_v200_window, sizeof(acb_seed_v200_window));
    /* THE PROGRESS FLAG IS DELIBERATELY NOT WRITTEN HERE.  Setting it to 1
     * unconditionally is right for `b` and wrong for `l`: the native prints
     * no "Passed..." rung and no " Data size=" for `l` (Data size present in
     * 19/19 `r` captures and 41/52 `c` captures, ABSENT from 0/15 `l` captures
   * and 0/16 list captures). The writer of the flag is acb200_core_set_progress, which
     * is called per command, and a seed that overwrites it after the call
     * makes the per-command setting dead.  Seeded data and seeded flags are
     * different things. */
}

/* -- 123 abort trio (flag model, mirrors the g117 idiom) ------------------ */
/* was g123_abort */
static int g123_ctx_aborted;

/* role: walk_frame_save (R15) - frame save for the unwinder
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */

static void g123_walk_frame_save(void) { g123_ctx_aborted = 0; }

/* role: walk_unwind (R16) - walk/DFS unwinder
 * interface: no parameters; returns nothing; sets the abort flag (ctx_aborted) so the walk/DFS
 *            unwinds at its next checkpoint (R16). */

static void g123_walk_unwind(void) { g123_ctx_aborted = 1; }

/* role: funnel_epilogue (R17) - funnel exhausted entry: the common tail, not an entry point
 * interface: no parameters; returns nothing.  Sets the walk-list used-slot count (0x14864) to the full slot
 *            capacity of the selected tier (0xD790) so the walk stops at once, and raises the C-level abort
 *            mirror - the shared tail the funnel scan jumps to when its slot budget is exhausted. */

static void g123_funnel_epilogue(void) {
    g113_write_dword(84068, g113_read_dword(55184));
    g123_ctx_aborted = 1;
}

/* -- 123c coder core: renorm ------------------------------------------------- */
/* role: range_renormalize (R6) - renormalise the range and emit the carry bit
 * interface: codepos = code bit cursor [in]; returns the code bit cursor after the carry bits
 *            of the refilled window are emitted. */

static u32 g123_range_renormalize(u32 codepos) {
    u32 bc, c_low = 1, c_high = 1;
    bc = g113_read_dword(84012);
    g113_write_dword(84004, g113_read_dword(84004) << 1);   /* low <<= 1 */
    g113_write_dword(84008, g113_read_dword(84008) << 1);   /* high <<= 1 */
    for (;;) {                                    /* loop1 */
        if (bc == 0) break;
        bc--;
        c_low++;
        if ((s32)g113_read_dword(84004) >= 0) break;
        g113_write_dword(84004, g113_read_dword(84004) << 1);
    }
    bc = g113_read_dword(84012);                       /* reload */
    for (;;) {                                    /* loop2 */
        if (bc == 0) break;
        bc--;
        c_high++;
        if ((s32)g113_read_dword(84008) < 0) break;
        g113_write_dword(84008, g113_read_dword(84008) << 1);
    }
    g113_write_dword(84004, 2147483647);
    if (c_low > c_high) {
        c_low = c_high;
        g113_write_dword(84004, 2147483648);
    }
    for (;;) {                                    /* loop3 */
        if (c_low == 0) break;
        c_low--;
        if ((s32)g113_read_dword(84004) < 0)
            g113_bit_toggle(41968, codepos);
        codepos++;
        g113_write_dword(84004, g113_read_dword(84004) << 1);
        g113_write_dword(84012, g113_read_dword(84012) - 1);
    }
    g113_write_dword(84004, 0);
    g113_write_dword(84008, 4294967295);
    return codepos;
}

/* -- 123c model: LCP/byte weights + trie ------------------------------------ */
/* role: tpl_adjust (R25) - adjust the LCP weight and its ring
 * interface: sym = the match-length symbol whose LCP weight is bumped [in]; returns nothing;
 *            the bump is balanced against the SL step ring (evicted symbol loses the same weight). */

static void g123_tpl_adjust(u32 sym) {
    g113_write_word(sym * 8 + 60528, (u16)(g113_read_word(sym * 8 + 60528) + 3));
    u32 idx = g113_read_dword(84024);
    u32 e = (idx + 1) & 4095;
    g113_write_dword(84024, e);
    u32 slot = g113_read_dword(84028) + idx * 4;
    u32 old = g113_read_dword(slot);
    g113_write_dword(slot, sym);
    if ((s32)old >= 0)
        g113_write_word(old * 8 + 60528, (u16)(g113_read_word(old * 8 + 60528) - 3));
    else
        g113_write_dword(84056, g113_read_dword(84056) + 3);
}

/* -- 123c coder core: chunk transfer ---------------------------------------- */
/* role: code_chunk_transfer (R7) - transfer the bit cursor across the 0x10000-bit chunk edge
 * interface: bitpos = code bit cursor just past the 0x10000-bit chunk edge [in]; returns the
 *            cursor shifted down by 0x10000 after the chunk is flushed/refilled. */
static u32 g123_code_chunk_transfer(u32 bitpos) {
    if (g113_read_dword(55212) != 0) {
        g113_stream_write(41968, 8192);
        g113_move_dwords(4, 50160, 41968);
        g113_stosd_zero_words(2048, 41984);
    } else {
        g113_move_dwords(4, 50160, 41968);
        g113_stream_read(41984, 8192);
    }
    return bitpos + 4294901760;
}

/* -- 123c model: trie rebuild + range insert -------------------------------- */
/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap (once per session)
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked. */

static void g123_trie_rebuild_from_bitmap(void) {
    u32 pos;
    for (pos = 0; pos < g113_read_dword(84116); pos += 8) {
        if (!g113_bit_test(15125216, pos >> 3))
            continue;
        u32 node = 1755872, edge = 0, carry = pos;
        u32 p = 84704 + (pos >> 3);
        for (;;) {
            p--;
            u8 b = g113_read_byte(p);
            int lvl;
            for (lvl = 0; lvl < 8; lvl++) {
                carry--;
                if ((s32)carry < 0) { carry++; break; }
                edge = (b & 0x80) ? 4294967295u : 0;
                b <<= 1;
                u32 child = g113_read_dword(node + 4 + 4 * edge);
                if ((s32)child <= 0) break;
                node = child;
            }
            if (lvl < 8) break;                         /* inner break */
        }
        /* depth = pos - carry (carry = 0 at the jl exit) */
        u32 depth = pos - carry;
        u32 limit = g113_log2_floor(g113_read_dword(52528) + 0x20) << 4;
        u32 slot = g113_read_dword(node + 4 + 4 * edge);
        if (depth > limit) {
            if ((s32)slot > 0) continue;
            if (pos + slot < 2048) continue;
            g113_write_dword(node + 4 + 4 * edge, 0u - pos);
        } else {
            if ((s32)slot > 0) continue;
            u32 a = g113_read_dword(84032);
            g113_write_dword(a, 0u - pos);
            g113_write_dword(a + 4, 0u - pos);
            g113_write_dword(node + 4 + 4 * edge, a);
            g113_write_dword(84032, a + 8);
            g113_write_dword(52528, g113_read_dword(52528) + 1);
        }
    }
}

/* role: trie_insert_range (R23) - insert over a position range (match extender)
 * interface: run_len = the run length bounding the insert loop [in]; text_bitpos = text bit
 *            position base of the first insert, +8 per step [in]; returns nothing; extends the
 *            trie over the range.  The walk depth is the derived local
 *            iters = min(bsr(run_len + run_len/2 + 1) + 1, run_len).
 *            (R23; native 0x84ec, two args [ebp+8]=A [ebp+0xc]=B). */

static void g123_trie_insert_range(u32 run_len, u32 text_bitpos) {
    u32 n, node, edge, depth, i;
    n = g113_log2_floor(run_len + (run_len >> 1) + 1) + 1;
    if (n > run_len) n = run_len;
    for (i = 0; i < n; i++) {
        if (i == 0) {

            node = g113_read_dword(84136);
            edge = g113_read_dword(84140);
            depth = text_bitpos - g113_read_dword(84132);
        } else {

            u32 carry = text_bitpos, p = 84704 + (text_bitpos >> 3), b;
            node = 1755872;
            edge = 0;
            for (;;) {
                int walk_done = 0;
                p--;
                b = g113_read_byte(p);
                int lvl;
                for (lvl = 0; lvl < 8; lvl++) {
                    carry--;
                    if ((s32)carry < 0) { carry++; walk_done = 1; break; }
                    edge = (b & 0x80) ? 4294967295u : 0;
                    b <<= 1;
                    u32 child = g113_read_dword(node + 4 + 4 * edge);
                    if ((s32)child <= 0) { walk_done = 1; break; }
                    node = child;
                }
                if (walk_done) break;
            }
            depth = text_bitpos - carry;
        }

        u32 limit = g113_log2_floor(g113_read_dword(52528) + 0x20) << 4;
        u32 slot = g113_read_dword(node + 4 + 4 * edge);
        u32 value = (u32)(0 - ((text_bitpos >> 3) << 3));   /* -(text_bitpos & ~7) */
        if (depth > limit) {
            /* deep position: reuse the slot in place unless it must be relocated */
            if ((s32)slot <= 0 && text_bitpos + slot >= 2048) {
                g113_bit_toggle(15125216, text_bitpos >> 3);
                g113_write_dword(node + 4 + 4 * edge, value);
            }
        } else {
            /* shallow position: always append a fresh pair to the pool */
            if ((s32)slot <= 0) {
                g113_bit_toggle(15125216, text_bitpos >> 3);
                u32 a = g113_read_dword(84032);
                g113_write_dword(a, value);
                g113_write_dword(a + 4, value);
                g113_write_dword(node + 4 + 4 * edge, a);
                g113_write_dword(84032, a + 8);
                g113_write_dword(52528, g113_read_dword(52528) + 1);
            }
        }
        text_bitpos += 8;
    }
}

/* -- 123c model emit + tree walks (funnel/leaf/context) --------------------- */
/* role: emit_funnel_slot_dec (R12) - write one funnel slot with byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = funnel row pointer, advanced by 8 and returned - or returned UNCHANGED when
 *            the row is deduped away [in/out]; marker = the row marker dword written at slot
 *            [in]; value = the row value dword written at slot+4, the index into the text
 *            window for the dedup test [in]; budget = remaining row budget cell, decremented -
 *            reaching 0 runs the funnel epilogue [in/out]; window_base = flat-image byte base
 *            of the text window, read to dedup the row [in]; returns the (possibly unadvanced)
 *            row pointer.
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.17a twin (budget pointer 4th
 *            here, 2nd there); the enc/dec suffix is a ladder label, not a direction
 *            (port/v113b_acb/LABEL_ROLES.md). */

/* was g123_Fa319_emit */
static u32 g123_emit_funnel_slot_dec(u32 slot, u32 marker, u32 value, u32 *budget, u32 window_base)
{
    g113_write_dword(slot + 4, value);
    if (g113_read_byte(((0u - value) >> 3) + window_base) == g113_read_dword(84148))
        return slot;
    g113_write_dword(slot, marker);
    slot += 8;
    (*budget)--;
    if (*budget == 0) g123_funnel_epilogue();
    return slot;
}

/* role: emit_funnel_slot_enc (R13) - write one funnel slot, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = funnel row pointer, advanced by 8 and returned [in/out]; marker = the row
 *            marker dword written at slot [in]; value = the row value dword written at
 *            slot+stride [in]; budget = remaining row budget cell, decremented - reaching 0
 *            runs the funnel epilogue [in/out]; stride = byte distance from the marker dword
 *            to the value dword [in]; returns the advanced row pointer.
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.17a twin (budget pointer 4th
 *            here, 2nd there); the enc/dec suffix is a ladder label, not a direction
 *            (port/v113b_acb/LABEL_ROLES.md). */

/* was g123_Fa198_emit */
static u32 g123_emit_funnel_slot_enc(u32 slot, u32 marker, u32 value, u32 *budget, u32 stride)
{
    g113_write_dword(slot, marker);
    g113_write_dword(slot + stride, value);
    slot += 8;
    (*budget)--;
    if (*budget == 0) g123_funnel_epilogue();
    return slot;
}

/* role: collect_leaf_rows (R10) - recursive in-order DFS of the funnel, with dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; window_base =
 *            flat-image byte base of the text window (118912) [in]; slot = funnel write cursor
 *            [in/out]; budget = remaining row budget cell [in/out]; marker = the row marker
 *            dword [in]; returns the advanced funnel write cursor (R10). */

static u32 g123_collect_leaf_rows(u32 node, u32 window_base, u32 slot, u32 *budget, u32 marker)
{
    u32 n, c, l, r;
    if (g123_ctx_aborted) return window_base;
    n = node;
    l = g113_read_dword(n);
    if ((s32)l <= 0) {
        window_base = g123_emit_funnel_slot_dec(window_base, slot, l, budget, marker);
        if (g123_ctx_aborted) return window_base;
    } else {
        c = l;
        l = g113_read_dword(c);
        if ((s32)l <= 0) {
            window_base = g123_emit_funnel_slot_dec(window_base, slot, l, budget, marker);
            if (g123_ctx_aborted) return window_base;
            r = g113_read_dword(c + 4);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c) {
                    window_base = g123_emit_funnel_slot_dec(window_base, slot, r, budget, marker);
                    if (g123_ctx_aborted) return window_base;
                }
            } else {
                window_base = g123_collect_leaf_rows(r, window_base, slot, budget, marker);
                if (g123_ctx_aborted) return window_base;
            }
        } else {
            window_base = g123_collect_leaf_rows(l, window_base, slot, budget, marker);
            if (g123_ctx_aborted) return window_base;
            r = g113_read_dword(c + 4);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c) {
                    window_base = g123_emit_funnel_slot_dec(window_base, slot, r, budget, marker);
                    if (g123_ctx_aborted) return window_base;
                }
            } else {
                window_base = g123_collect_leaf_rows(r, window_base, slot, budget, marker);
                if (g123_ctx_aborted) return window_base;
            }
        }

    }
    r = g113_read_dword(n + 4);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(n) > (s32)n) {
            window_base = g123_emit_funnel_slot_dec(window_base, slot, r, budget, marker);
            if (g123_ctx_aborted) return window_base;
        }
        return window_base;
    }

    c = r;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        window_base = g123_emit_funnel_slot_dec(window_base, slot, l, budget, marker);
        if (g123_ctx_aborted) return window_base;
        r = g113_read_dword(c + 4);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(c) > (s32)c) {
                window_base = g123_emit_funnel_slot_dec(window_base, slot, r, budget, marker);
                if (g123_ctx_aborted) return window_base;
            }
            return window_base;
        }
        window_base = g123_collect_leaf_rows(r, window_base, slot, budget, marker);
        return window_base;
    }
    window_base = g123_collect_leaf_rows(l, window_base, slot, budget, marker);
    if (g123_ctx_aborted) return window_base;
    r = g113_read_dword(c + 4);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(c) > (s32)c) {
            window_base = g123_emit_funnel_slot_dec(window_base, slot, r, budget, marker);
            if (g123_ctx_aborted) return window_base;
        }
        return window_base;
    }
    window_base = g123_collect_leaf_rows(r, window_base, slot, budget, marker);
    return window_base;
}

/* role: collect_leaf_rows_enc (R11) - recursive in-order DFS of the funnel, without dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; buf = funnel write
 *            cursor [in/out]; marker = the row marker dword [in]; budget = remaining row budget cell
 *            [in/out]; stride = the byte distance from a node's key to its value [in]; returns
 *            the advanced funnel write cursor. */

static u32 g123_collect_leaf_rows_enc(u32 node, u32 buf, u32 marker, u32 *budget, u32 stride)
{
    u32 n, c, l, r;
    if (g123_ctx_aborted) return buf;
    n = node;
    l = g113_read_dword(n);
    if ((s32)l <= 0) {
        buf = g123_emit_funnel_slot_enc(buf, marker, l, budget, stride);
        if (g123_ctx_aborted) return buf;
    } else {
        c = l;
        l = g113_read_dword(c);
        if ((s32)l <= 0) {
            buf = g123_emit_funnel_slot_enc(buf, marker, l, budget, stride);
            if (g123_ctx_aborted) return buf;
            r = g113_read_dword(c + stride);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c) {
                    buf = g123_emit_funnel_slot_enc(buf, marker, r, budget, stride);
                    if (g123_ctx_aborted) return buf;
                }
            } else {
                buf = g123_collect_leaf_rows_enc(r, buf, marker, budget, stride);
                if (g123_ctx_aborted) return buf;
            }
        } else {
            buf = g123_collect_leaf_rows_enc(l, buf, marker, budget, stride);
            if (g123_ctx_aborted) return buf;
            r = g113_read_dword(c + stride);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c) {
                    buf = g123_emit_funnel_slot_enc(buf, marker, r, budget, stride);
                    if (g123_ctx_aborted) return buf;
                }
            } else {
                buf = g123_collect_leaf_rows_enc(r, buf, marker, budget, stride);
                if (g123_ctx_aborted) return buf;
            }
        }

    }
    r = g113_read_dword(n + stride);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(n) > (s32)n) {
            buf = g123_emit_funnel_slot_enc(buf, marker, r, budget, stride);
            if (g123_ctx_aborted) return buf;
        }
        return buf;
    }

    c = r;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        buf = g123_emit_funnel_slot_enc(buf, marker, l, budget, stride);
        if (g123_ctx_aborted) return buf;
        r = g113_read_dword(c + stride);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(c) > (s32)c) {
                buf = g123_emit_funnel_slot_enc(buf, marker, r, budget, stride);
                if (g123_ctx_aborted) return buf;
            }
            return buf;
        }
        buf = g123_collect_leaf_rows_enc(r, buf, marker, budget, stride);
        return buf;
    }
    buf = g123_collect_leaf_rows_enc(l, buf, marker, budget, stride);
    if (g123_ctx_aborted) return buf;
    r = g113_read_dword(c + stride);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(c) > (s32)c) {
            buf = g123_emit_funnel_slot_enc(buf, marker, r, budget, stride);
            if (g123_ctx_aborted) return buf;
        }
        return buf;
    }
    buf = g123_collect_leaf_rows_enc(r, buf, marker, budget, stride);
    return buf;
}

/* role: collect_context_rows (R8) - context-row walk, dedup branch (last cell >= 0) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = trie node pool byte offset to descend from [in]; returns nothing;
 *            consumes one text bit per frame and appends context rows to the global ctx_table. */

/* was g123_DECHELPER_8ab2 */
static void g123_collect_context_rows(u32 node_off)
{
    u32 nd, wbuf, tmp, cnt = 0, aux, slot_sel, bitpos, fend;
    u8 winb;
    int frame, leaf_stop;

    nd = node_off;
    wbuf = 56160;
    bitpos = g113_read_dword(84064);
    tmp = (bitpos >> 3) + 84704;
    slot_sel = 0;
    g113_write_dword(84132, tmp);

    /* one window byte per pass: eight trie frames, one bit each */
    for (;;) {
        g113_write_dword(84132, g113_read_dword(84132) - 1);
        winb = g113_read_byte(g113_read_dword(84132));
        slot_sel = 0;
        if ((s32)(--bitpos) < 0) {
            /* depth exhausted: the left slot of this node is the last row */
            tmp = bitpos + 1;
            cnt = g113_read_dword(nd);
            aux = g113_read_dword(nd + 4);
            g113_write_dword(wbuf, aux);
            break;
        }
        leaf_stop = 0;
        for (frame = 0; frame < 8; frame++) {
            slot_sel = (winb & 0x80) ? 4294967295u : 0;
            winb <<= 1;
            if ((frame & 1) == 0) {
                /* odd frame: descend from nd, the pair lands in cnt */
                cnt = g113_read_dword(nd + 4 + 4 * slot_sel);
                slot_sel = ~slot_sel;
                aux = g113_read_dword(nd + 4 + 4 * slot_sel);
                g113_write_dword(wbuf, aux);
                if ((s32)cnt <= 0) { tmp = bitpos; leaf_stop = 1; break; }
            } else {
                /* even frame: descend from cnt, the pair lands in nd */
                nd = g113_read_dword(cnt + 4 + 4 * slot_sel);
                slot_sel = ~slot_sel;
                aux = g113_read_dword(cnt + 4 + 4 * slot_sel);
                g113_write_dword(wbuf, aux);
                if ((s32)nd <= 0) {
                    { u32 t = cnt; cnt = nd; nd = t; }   /* the orphan is the 0/negative word */
                    tmp = bitpos;
                    leaf_stop = 1;
                    break;
                }
            }
            wbuf += 4;
            if (frame < 7) bitpos--;
        }
        if (leaf_stop) break;
    }

    if (cnt == aux && wbuf != 56160)
        wbuf -= 4;

    fend = wbuf;
    wbuf = ((wbuf - 56160) >> 2) + 1;
    g113_write_dword(84072, wbuf);
    g113_write_dword(84132, tmp);
    g113_write_dword(84136, nd);
    slot_sel = ~slot_sel;
    g113_write_dword(84140, slot_sel);

    if ((s32)cnt <= 0) {
        tmp = g113_read_dword(84036);                            /* K */
        if ((u32)tmp < wbuf) {
            tmp = (u32)(0 - (s32)cnt) >> 3;
            if (g113_read_byte(tmp + 84704) != g113_read_dword(84148)) {
                g113_write_dword(55364, cnt);
                tmp = wbuf - g113_read_dword(84036);
                cnt = g113_read_dword(84060);
                tmp <<= (cnt & 31);
                g113_write_dword(84060, cnt - 1);
                g113_write_dword(84068, g113_read_dword(84068) + 1);
                g113_write_dword(55360, tmp);
            }
        }
    }

    /* walk the saved context rows back: positive = subtree, negative = leaf byte */
    for (;;) {
        if ((u32)g113_read_dword(84072) <= g113_read_dword(84036)) return;
        tmp = fend;
        fend -= 4;
        aux = g113_read_dword(tmp);
        if ((s32)aux > 0) {
            /* positive funnel: DFS into the leaf walker */
            wbuf = g113_read_dword(84072) - g113_read_dword(84036);
            cnt = g113_read_dword(84060);
            if (cnt != 0) {
                g113_write_dword(84060, cnt - 1);
                cnt >>= 1;
                wbuf <<= (cnt & 31);
            }
            slot_sel = g113_read_dword(55184) - g113_read_dword(84068);
            cnt = 55360 + 8 * g113_read_dword(84068);
            nd = aux;
            {   u32 db = slot_sel;
                cnt = g123_collect_leaf_rows(nd, cnt, wbuf, &db, 84704);
                if (g123_ctx_aborted) return;             /* unwound in real asm */
            }
            cnt = (cnt - 55360) >> 3;
            g113_write_dword(84068, cnt);
            g113_write_dword(84072, g113_read_dword(84072) - 1);
            continue;
        }
        /* leaf funnel entry */
        tmp = (u32)(0 - (s32)aux) >> 3;
        if (g113_read_byte(tmp + 84704) != g113_read_dword(84148)) {
            tmp = g113_read_dword(84072) - g113_read_dword(84036);
            cnt = g113_read_dword(84060);
            tmp <<= (cnt & 31);
            cnt = g113_read_dword(84068);
            g113_write_dword(55360 + 8 * cnt, tmp);
            g113_write_dword(55364 + 8 * cnt, aux);
            cnt++;
            g113_write_dword(84068, cnt);
            if (cnt == g113_read_dword(55184)) {
                g123_walk_unwind();
                return;                                   /* unwound in real asm */
            }
        }
        g113_write_dword(84072, g113_read_dword(84072) - 1);
    }
}

/* role: collect_context_rows_enc (R9) - context-row walk, plain branch (no dedup) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: root = flat-image byte offset of the trie root (939136) to descend from [in];
 *            returns nothing; consumes one text bit per frame and appends context rows to the
 *            walk buffer (R9). */

/* was g123_ENCHELPER_9217 */
static void g123_collect_context_rows_enc(u32 root)
{
    u32 nd, wbuf, tmp, cnt = 0, aux, slot_sel, bitpos, fend;
    u8 winb;
    int frame, leaf_stop;

    nd = root;
    wbuf = 56160;
    bitpos = g113_read_dword(84064);
    tmp = (bitpos >> 3) + 84704;
    slot_sel = 0;
    g113_write_dword(84132, tmp);

    /* one window byte per pass: eight trie frames, one bit each */
    for (;;) {
        g113_write_dword(84132, g113_read_dword(84132) - 1);
        winb = g113_read_byte(g113_read_dword(84132));
        slot_sel = 0;
        if ((s32)(--bitpos) < 0) {
            /* depth exhausted: the left slot of this node is the last row */
            tmp = bitpos + 1;
            cnt = g113_read_dword(nd);
            aux = g113_read_dword(nd + 4);
            g113_write_dword(wbuf, aux);
            break;
        }
        leaf_stop = 0;
        for (frame = 0; frame < 8; frame++) {
            slot_sel = (winb & 0x80) ? 4294967295u : 0;
            winb <<= 1;
            if ((frame & 1) == 0) {
                /* odd frame: descend from nd, the pair lands in cnt */
                cnt = g113_read_dword(nd + 4 + 4 * slot_sel);
                slot_sel = ~slot_sel;
                aux = g113_read_dword(nd + 4 + 4 * slot_sel);
                g113_write_dword(wbuf, aux);
                if ((s32)cnt <= 0) { tmp = bitpos; leaf_stop = 1; break; }
            } else {
                /* even frame: descend from cnt, the pair lands in nd */
                nd = g113_read_dword(cnt + 4 + 4 * slot_sel);
                slot_sel = ~slot_sel;
                aux = g113_read_dword(cnt + 4 + 4 * slot_sel);
                g113_write_dword(wbuf, aux);
                if ((s32)nd <= 0) {
                    { u32 t = cnt; cnt = nd; nd = t; }   /* the orphan is the 0/negative word */
                    tmp = bitpos;
                    leaf_stop = 1;
                    break;
                }
            }
            wbuf += 4;
            if (frame < 7) bitpos--;
        }
        if (leaf_stop) break;
    }

    if (cnt == aux && wbuf != 56160)
        wbuf -= 4;

    fend = wbuf;
    wbuf = ((wbuf - 56160) >> 2) + 1;
    g113_write_dword(84072, wbuf);
    g113_write_dword(84132, tmp);
    g113_write_dword(84136, nd);
    slot_sel = ~slot_sel;
    g113_write_dword(84140, slot_sel);

    if ((u32)g113_read_dword(84100) > 4094) {
        g123_walk_unwind();
        return;                                           /* unwound in real asm */
    }
    if ((s32)cnt <= 0) {
        tmp = g113_read_dword(84036);                            /* K */
        if ((u32)tmp < wbuf) {
            g113_write_dword(55364, cnt);
            tmp = wbuf - g113_read_dword(84036);
            cnt = g113_read_dword(84060);
            tmp <<= (cnt & 31);
            g113_write_dword(84060, cnt - 1);
            g113_write_dword(84068, g113_read_dword(84068) + 1);
            g113_write_dword(55360, tmp);
        }
    }

    /* walk the saved context rows back: positive = subtree, negative = leaf byte */
    for (;;) {
        if ((u32)g113_read_dword(84072) <= g113_read_dword(84036)) return;
        tmp = fend;
        fend -= 4;
        aux = g113_read_dword(tmp);
        if ((s32)aux > 0) {
            /* positive funnel: DFS into the leaf walker */
            wbuf = g113_read_dword(84072) - g113_read_dword(84036);
            cnt = g113_read_dword(84060);
            if (cnt != 0) {
                g113_write_dword(84060, cnt - 1);
                cnt >>= 1;
                wbuf <<= (cnt & 31);
            }
            slot_sel = g113_read_dword(55184) - g113_read_dword(84068);
            cnt = 55360 + 8 * g113_read_dword(84068);
            nd = aux;
            {   u32 db = slot_sel;
                cnt = g123_collect_leaf_rows_enc(nd, cnt, wbuf, &db, 4);
                if (g123_ctx_aborted) return;             /* unwound in real asm */
            }
            cnt = (cnt - 55360) >> 3;
            g113_write_dword(84068, cnt);
            g113_write_dword(84072, g113_read_dword(84072) - 1);
            continue;
        }
        /* leaf funnel entry */
        tmp = (u32)(0 - (s32)aux) >> 3;
        if (1) {
            tmp = g113_read_dword(84072) - g113_read_dword(84036);
            cnt = g113_read_dword(84060);
            tmp <<= (cnt & 31);
            cnt = g113_read_dword(84068);
            g113_write_dword(55360 + 8 * cnt, tmp);
            g113_write_dword(55364 + 8 * cnt, aux);
            cnt++;
            g113_write_dword(84068, cnt);
            if (cnt == g113_read_dword(55184)) {
                g123_walk_unwind();
                return;                                   /* unwound in real asm */
            }
        }
        g113_write_dword(84072, g113_read_dword(84072) - 1);
    }
}

/* -- 123c coder core: range step + symbol coders ---------------------------- */
/* role: measure_match_run (R20) - match-length measurement
 * interface: max_match = cap on the measured length (window-1) [in]; out_byte = out slot:
 *            the first differing source byte, or -1 on a full match [out]; src_pos = source
 *            window position [in]; returns the matched run length. */

static u32 g123_measure_match_run(u32 max_match, u32 *out_byte, u32 src_pos)
{
    u32 lcp = 0, m = max_match, s = src_pos;
    u32 d = g113_read_dword(84080);
    for (;;) {
        u8 c = g113_read_byte(s);
        if (c != g113_read_byte(d + lcp)) {
            *out_byte = c;

            return lcp;
        }
        lcp++; s++;
        m--;
        if (m != 0) continue;
        *out_byte = 4294967295;
        return max_match;
    }
}

/* role: copy_match_run (R21) - restored-run copying
 * interface: run_len = the countdown budget the native's arg1 carries (the decoded symbol the
 *            preceding range step returned) [in]; space = the run/window space left [in];
 *            cell = out slot: the byte past the run, or -1 when the space ran out [out];
 *            src = source window position [in]; returns run_len.
 *      MEASURED (the rung's flat image, identity addressing): the
 *            native reads this budget from arg1 at EVERY rung -- 1.17a 0x936e and 1.23c 0x98bc
 *            as `mov eax,[ebp+8]` then `dec eax; js` with `mov eax,[ebp+8]` on both exits, and
 *            1.29b / 2.00c INLINED at 0x9284-0x92af with the budget = eax = the return of the
 *            preceding `call 0x93fc` (range_step), those two rungs byte-identical there but
 *            for the documented 0x20 data-bank shift.  The budget comes from arg1, as it
 *            does at every rung, and the live g129/g200 paths and the 1.13b/1.17a/1.23c
 *            twins all read arg1; taking it from cnt (arg2) is a transcription error. */

static u32 g123_copy_match_run(u32 run_len, u32 space, u32 *cell, u32 src)
{
    u32 d = g113_read_dword(84080);
    u32 s = src, m = space, budget = run_len;
    u8 c;

    for (;;) {
        c = g113_read_byte(s);
        budget--;
        if ((s32)budget < 0) {
            *cell = c;
            return run_len;
        }
        g113_write_byte(d, c);
        d++; s++;
        m--;
        if (m != 0) continue;
        *cell = 4294967295;
        return run_len;
    }
}

/* role: range_step (R5) - arithmetic coder step over the table
 * interface: model_total = model total weight [in]; codepos_out = pointer to the code bit cursor
 *            [in/out]; symbol = symbol to encode (>= 0) or -1 to decode [in]; table = pointer to
 *            the interleaved {weight, value} model table [in]; returns the value field of the
 *            selected entry (the coded symbol).  NOTE: the total-weight parameter is named
 *            model_total here because this function declares a local `total` = cum + entry.weight. */

static u32 g123_range_step(u32 model_total, u32 *codepos_out, u32 symbol, u32 table)
{
    u32 bitpos, range, entry, tmp, nbits, bc, ts, tbl, entry_ptr, carry_bit, q;

    bitpos = *codepos_out;
    range = g113_read_dword(84008) - g113_read_dword(84004);
    if ((model_total << 1) > range) {
        bitpos = g123_range_renormalize(bitpos);
        range = 4294967295;
    }
    if ((s32)symbol >= 0) {
    /* ---- ENCODE: locate symbol in the table, split [LO,HI) ---- */
    ts = 0;
    entry_ptr = table;
    for (;;) {
        if (g113_read_dword(entry_ptr + 4) == symbol) break;
        ts += g113_read_dword(entry_ptr);
        entry_ptr += 8;
    }
    nbits = ts;
    entry = entry_ptr;                            /* parked for the tail return */
    ts += g113_read_dword(entry_ptr);
    tmp = range + 1;
    if (tmp != 0)
        tmp = (u32)(((u64)tmp * ts) / model_total);
    else if (ts != model_total)
        tmp = (u32)(((u64)ts << 32) / model_total);
    tmp--;
    g113_write_dword(84008, tmp + g113_read_dword(84004));
    tmp = range + 1;
    if (tmp != 0)
        tmp = (u32)(((u64)tmp * nbits) / model_total);
    else if (nbits != model_total)
        tmp = (u32)(((u64)nbits << 32) / model_total);
    g113_write_dword(84004, g113_read_dword(84004) + tmp);
    } else {
    /* ---- DECODE: refill the carry word, then scan ---- */
    bc = g113_read_dword(84012);                /* bc */
    tmp = bitpos + bc;
    bc = 0x21 - bc;
    ts = g113_read_dword(84084);
    for (;;) {
        bc--;
        if (bc == 0) break;
        carry_bit = g113_bit_test(41968, tmp);
        ts = g113_rotate_left_carry(ts, 1, &carry_bit);
        tmp++;
    }
    g113_write_dword(84084, ts);
    g113_write_dword(84012, bc);
    /* target q = ((acc - LO + 1) * model_total) / (range + 1), 2^32-straddle-safe */
    {   u32 acc = ts;                      /* pre-sub acc for the CF */
        u32 range_low = g113_read_dword(84004);
        u32 hi_t, lo_t;
        ts = acc - range_low;
        entry_ptr = range;
        tmp = ts + 1;
        if (tmp == 0) {
            carry_bit = (acc < range_low) ? 1 : 0;
            hi_t = model_total - 1;
            lo_t = (u32)0 - 1 - carry_bit;
            if (range == 4294967295)
                q = hi_t;
            else
                q = (u32)((((u64)hi_t << 32) | lo_t) / (u32)(range + 1));
        } else {
            u64 product = (u64)tmp * model_total;
            hi_t = (u32)(product >> 32);
            u32 lo_or = (u32)product;
            carry_bit = (hi_t != 0) ? 1 : 0;
            if (lo_or < (u32)(1 + carry_bit)) hi_t--;
            lo_t = lo_or - 1 - carry_bit;
            if (range == 4294967295)
                q = hi_t;
            else
                q = (u32)((((u64)hi_t << 32) | lo_t) / (u32)(range + 1));
        }
        /* decode scan: first cum strictly greater than q; check-before-add */
        tbl = table;
        entry_ptr = tbl;
        ts = 0;
        for (;;) {
            if (ts > q) break;
            entry_ptr = tbl;
            ts += g113_read_dword(tbl);
            tbl += 8;
        }
    }

    /* ---- DECODE tail: shrink the interval around the scanned entry ---- */
    entry = entry_ptr;
    nbits = ts;
    tmp = range + 1;
    if (tmp != 0)
        tmp = (u32)(((u64)tmp * nbits) / model_total);
    else if (nbits != model_total)
        tmp = (u32)(((u64)nbits << 32) / model_total);
    tmp--;
    g113_write_dword(84008, tmp + g113_read_dword(84004));
    nbits -= g113_read_dword(entry_ptr);
    tmp = range + 1;
    if (tmp != 0)
        tmp = (u32)(((u64)tmp * nbits) / model_total);
    else if (nbits != model_total)
        tmp = (u32)(((u64)nbits << 32) / model_total);
    g113_write_dword(84004, g113_read_dword(84004) + tmp);
    }

    /* ---- shared tail: carry renormalisation ---- */
    nbits = 0x20;
    ts = g113_read_dword(84008);
    entry_ptr = ts;
    ts ^= g113_read_dword(84004);
    if ((s32)ts >= 0) {
    tmp = bitpos;
    tbl = g113_read_dword(84004);
    for (;;) {
        if ((s32)tbl < 0)
            g113_bit_toggle(41968, tmp);
        nbits--;
        tmp++;
        tbl += tbl;
        entry_ptr = (entry_ptr << 1) | 1;
        ts += ts;
        if ((s32)ts >= 0) continue;
        break;
    }
    bitpos = tmp;
    g113_write_dword(84004, tbl);
    g113_write_dword(84008, entry_ptr);
    }
    g113_write_dword(84012, nbits);
    *codepos_out = bitpos;
    return g113_read_dword(entry + 4);
}

/* role: ctx_encode_decode (R3) - match-length symbol coder (funnel, transient, LCP, rollback)
 * interface: codepos_out = code bit cursor [in/out]; symbol_out = out slot for the match
 *            length written by the run helper [out]; text_bitpos = current text bit position
 *            [in]; returns the coded match length (0 means a literal byte follows). */

static u32 g123_ctx_encode_decode(u32 *codepos_out, u32 *symbol_out, u32 text_bitpos)
{
    u32 mode, orig_lcp0, maxlen, mstart, cur, tot, recount, hist_hit;
    u32 saved_total, a1, result;

    if (g113_read_dword(84068) == 0) {
        *symbol_out = 4294967295;
        return 0;
    }

    orig_lcp0 = g113_read_dword(60528);
    g113_write_dword(84056, g113_read_dword(84056) - orig_lcp0);
    {   u32 e5 = 5 * orig_lcp0;
        u32 derived_limit = g113_read_dword(84152);
        u32 t = (derived_limit + 1) + ((derived_limit + 1) >> 3);
        u32 nb = e5 / t;
        g113_write_dword(60528, nb);
        g113_write_dword(84056, g113_read_dword(84056) + nb);
    }
    hist_hit = 0;
    recount = 0;
    maxlen = 256;
    {   u32 v = g113_read_dword(55364);
        mstart = 84704 + (u32)(((s32)(0u - v)) >> 3);
    }
    cur = 84704 + (text_bitpos >> 3);
    g113_write_dword(84080, cur);
    {   u32 dd = cur - mstart + 1;
        if (dd < maxlen) maxlen = dd;
        dd = g113_read_dword(84040) - cur + 1;
        if (dd < maxlen) maxlen = dd;
    }
    {   u8 b = g113_read_byte(mstart);
        u32 cb = g113_read_dword(83484);
        if (g113_read_byte(83492 + cb) == b) {

            hist_hit++;
            cb = g113_read_dword(83488);
            if (g113_read_byte(83492 + cb) == b)
                hist_hit++;
        }
    }
    /* ---- walk loop: match every walker entry against the current run ---- */
    tot = 0;
    {   u32 slotptr = 58480;
        u32 walkptr = 55368;
        u8 count = g113_read_byte(84068);
        u8 i = 1;
        while (i < count) {
            u32 wstart, matched = 0;
            wstart = 84704 + ((u32)(0u - g113_read_dword(walkptr + 4)) >> 3);
            if (g113_read_byte(wstart) == g113_read_byte(mstart)) {
                u32 cand, walk_pos = wstart, match_pos = mstart;
                if (match_pos <= walk_pos)
                    cand = cur - walk_pos;
                else
                    cand = cur - match_pos;
                if (cand > 0xff) cand = 0xff;
                {   u8 rem = (u8)cand;
                    for (;;) {
                        rem = (u8)(rem - 1);
                        if (rem == 0) { matched = cand; break; }
                        walk_pos++; match_pos++;
                        if (g113_read_byte(walk_pos) != g113_read_byte(match_pos)) {
                            matched = (u8)(cand - rem);
                            break;
                        }
                    }
                }
            }
            if (matched >= maxlen) {
                walkptr += 8;
                i++;
                continue;
            }
            {   u32 head = g113_read_dword(57456 + matched * 4);
                if (head != 0) {
                    u32 off = g113_read_dword(walkptr);
                    g113_write_dword(head, g113_read_dword(head) + off);
                    tot += off;
                } else {
                    g113_write_dword(57456 + matched * 4, slotptr);
                    g113_write_dword(slotptr + 4, matched);
                    {   u32 off = g113_read_dword(walkptr);
                        u32 sc = (u32)((u8)(count - i) >> 1) + off;
                        g113_write_dword(slotptr, sc);
                        tot += sc;
                        slotptr += 8;
                    }
                }
                walkptr += 8;
                i++;
            }
        }
        recount = (slotptr - 58480) >> 3;
    }
    /* ---- head[0] histogram, thottle ladder, slot weight distribution ---- */
    if (recount != 0) {
        {   u32 h0 = g113_read_dword(57456);
            if (h0 != 0 && hist_hit != 0) {
                u32 c0 = g113_read_dword(h0);
                u32 t = ((3 * c0) >> 2) + 1;
                if (hist_hit == 2)
                    t = ((7 * t) >> 3) + 1;
                g113_write_dword(h0, t);
            }
        }
        saved_total = g113_read_dword(84056);
        {   u32 total = saved_total;
            u32 base = 4 * total;
            u32 thr = g113_read_dword(84104);
            if (thr < 1100) {
                base = 6 * total;
                if (thr < 900)
                    base = 9 * total;
            }
            {   u32 s1 = (u32)(((u64)base * (g113_read_dword(84068) + g113_read_dword(55188)))
                               / g113_read_dword(55192)) >> 1;
                u32 derived_limit = g113_read_dword(84152);
                u32 s2 = (9 * s1 + 21 * (derived_limit << 9)) >> 4;
                u32 cnt = (g113_log2_floor(tot) + 6) & 31;
                u32 w = (u32)(((u64)s2 << cnt) / tot);
                u8 k = (u8)recount;
                u32 srec = 58472;
                do {
                    srec += 8;
                    {   u32 sc = g113_read_dword(srec);
                        u32 sym = g113_read_dword(srec + 4);
                        u32 delta = (u32)(((u64)sc * w) >> cnt);
                        g113_write_dword(84056, g113_read_dword(84056) + delta);
                        g113_write_dword(57456 + sym * 4,
                                  g113_read_dword(57456 + sym * 4) - srec);
                        {   u32 old = g113_read_dword(60528 + sym * 8);
                            g113_write_dword(srec, old);
                            g113_write_dword(60528 + sym * 8, old + delta);
                        }
                    }
                    k = (u8)(k - 1);
                } while (k != 0);
            }
        }
    }
    /* ---- leftover mass beyond maxlen, then the coder dispatch ---- */
    if (maxlen < 256) {
        u32 t2 = g113_read_dword(84056);
        u32 lp = 60528 + maxlen * 8;
        u32 k3 = 256 - maxlen;
        do {
            t2 -= g113_read_dword(lp);
            lp += 8;
            k3--;
        } while (k3 != 0);
        a1 = t2;
    } else
        a1 = g113_read_dword(84056);
    mode = g113_read_dword(55212);
    if (mode != 0) {
        u32 lcp = g123_measure_match_run(maxlen - 1, symbol_out, mstart);
        result = g123_range_step(a1, codepos_out, lcp, 60528);
    } else {

        u32 s = g123_range_step(a1, codepos_out, 4294967295, 60528);

        result = g123_copy_match_run(s, maxlen - 1, symbol_out, mstart);
    }
    /* ---- revert slot deltas (recount != 0), LCP[0] restore (always) ---- */
    if (recount != 0) {
        g113_write_dword(84056, saved_total);
        {   u32 k2 = recount;
            u32 srec2 = 58480;
            do {
                u32 sym2 = g113_read_dword(srec2 + 4);
                g113_write_dword(60528 + sym2 * 8, g113_read_dword(srec2));
                srec2 += 8;
                k2--;
            } while (k2 != 0);
        }
    }
    {   u32 cur0 = g113_read_dword(60528);
        u32 nb = orig_lcp0;
        g113_write_dword(84056, g113_read_dword(84056) - cur0 + nb);
        g113_write_dword(60528, nb);
    }

    g123_tpl_adjust(result);
    return result;
}

/* role: process_symbol (R4) - literal-byte coder (byte model, EWMA, threshold ladder)
 * interface: symbol = literal byte to encode, or -1 to decode [in]; codepos_ptr = code bit
 *            cursor [in/out]; text_bitpos = text bit position of the byte being coded [in];
 *            returns the coded literal byte.
 *            NOTE: the parameter is named symbol rather than the twin's sym because this body
 *            declares a local `sym` of its own; a positional carry would make the two collide. */

static u32 g123_process_symbol(u32 symbol, u32 *codepos_ptr, u32 text_bitpos)
{
    u32 e, recount, tot, result, saved_total;
    u32 saved_count0, saved_count1, old_bp;

    e = 0x34;
    {   u32 ew = (g113_read_dword(84092) >> 0xb) + 1;
        e -= ew; e -= ew >> 1;
    }
    {   u32 ew = (g113_read_dword(84096) >> 0xa) + 1;
        e -= ew; e -= ew >> 1;
    }
    {   u32 ew = (g113_read_dword(84100) >> 0x9) + 1;
        e -= ew; e -= ew >> 1;
    }
    {   u32 ew = (g113_read_dword(84104) >> 0x8) + 1;
        e -= ew; e -= ew >> 1;
    }
    if ((u32)e <= 3)
        g113_write_dword(84068, 0);

    {   u32 th = g113_read_dword(84104);
        u32 la = 1;
        if (th >= 748) la <<= 1;
        if (th >= 895) la <<= 1;
        if (th >= 1161) la <<= 1;
        if (th >= 1391) la <<= 1;
        if (th >= 1599) la <<= 1;
        if (th >= 1807) {
            la <<= 2;
            g113_write_dword(84100, 4096);
            g113_write_dword(84096, 8192);
            g113_write_dword(84092, 16384);
        }
        if (th >= 1884) la <<= 2;
        if (la != g113_read_dword(84144)) {
            u32 delta = la - g113_read_dword(84144);
            g113_write_dword(84144, la);
            {   u32 t2 = g113_read_dword(84052);
                u32 p = 63600;
                u32 k = 256;
                do {
                    t2 += delta;
                    g113_write_dword(p, g113_read_dword(p) + delta);
                    p += 8;
                    k--;
                } while (k != 0);
                g113_write_dword(84052, t2);
            }
        }
    }

    saved_count0 = 0; saved_count1 = 0;
    if ((s32)symbol >= 0) {
        u32 ms0 = g113_read_dword(62576 + symbol * 4);
        saved_count0 = g113_read_dword(ms0);
        g113_write_dword(ms0, 0);
        g113_write_dword(84052, g113_read_dword(84052) - saved_count0);
    }
    if ((s32)symbol < 0 || symbol != g113_read_dword(84148)) {
        u32 b4 = g113_read_dword(84148);
        if ((s32)b4 >= 0) {
            u32 ms1 = g113_read_dword(62576 + b4 * 4);
            saved_count1 = g113_read_dword(ms1);
            g113_write_dword(ms1, 0);
            g113_write_dword(84052, g113_read_dword(84052) - saved_count1);
        }
    }

    recount = 0;
    tot = 0;
    if (g113_read_dword(84068) != 0) {
        u32 slotptr = 58480;
        u32 walk = 55360;
        u8 rem = (u8)g113_read_dword(84068);
        u8 hits = 0;
        do {
            u32 v = g113_read_dword(walk + 4);
            u32 idx = (u32)(0u - v) >> 3;
            u32 byte = g113_read_byte(84704 + idx);
            if (byte == symbol) {
                walk += 8;
                hits = (u8)(hits + 1);
            } else {
                u32 head = g113_read_dword(57456 + byte * 4);
                if (head != 0) {
                    u32 off = g113_read_dword(walk);
                    g113_write_dword(head, g113_read_dword(head) + off);
                    tot += off;
                    walk += 8;
                } else {
                    g113_write_dword(57456 + byte * 4, slotptr);
                    g113_write_dword(slotptr + 4, byte);
                    {   u32 off = g113_read_dword(walk);
                        g113_write_dword(slotptr, off);
                        tot += off;
                    }
                    slotptr += 8;
                    walk += 8;
                }
            }
            rem = (u8)(rem - 1);
        } while (rem != 0);
        recount = (slotptr - 58480) >> 3;
        if (hits != 0)
            g113_write_dword(84068, g113_read_dword(84068) - 1);
    }

    if (recount != 0) {
        u32 tmc, est, cnt2, cnt3, clx, derived_limit;
        u32 t1 = g113_read_dword(84068);                 /* walk counter, maybe dec'd */
        tmc = (u32)((u64)tot * t1);
        derived_limit = g113_read_dword(84152);
        {   u32 derived_quarter = derived_limit >> 2;
            est = (5 * (derived_limit + derived_quarter) + 3 * e) >> 3;
        }
        {   u32 cd = t1 - recount;
            u32 p1 = (u32)((u64)est * cd);
            u32 p2 = (u32)(((u64)p1 * g113_read_dword(84052)) >> 3);
            cnt2 = p2;
        }
        g113_write_dword(84068, cnt2);
        saved_total = g113_read_dword(84052);
        clx = (g113_log2_floor(tmc) + 6) & 31;
        cnt3 = (u32)(((u64)cnt2 << clx) / tmc);
        g113_write_dword(84068, cnt3);

        {   u32 hb = g113_read_byte(83492 + g113_read_dword(83484));
            u32 cell = 57456 + hb * 4;
            if (g113_read_dword(cell) != 0) {
                u32 slot = g113_read_dword(cell);
                u32 c = g113_read_dword(slot);
                g113_write_dword(slot, ((c << 3) - c) >> 2);
            }
        }

        {   u32 hb = g113_read_byte(83748 + g113_read_dword(83488));
            u32 cell = 57456 + hb * 4;
            if (g113_read_dword(cell) != 0) {
                u32 slot = g113_read_dword(cell);
                u32 c = g113_read_dword(slot);
                g113_write_dword(slot, ((c << 1) + c) >> 1);
            }
        }

        {   u8 rem = (u8)recount;
            u32 srec = 58472;
            u32 cnt3v = g113_read_dword(84068);
            do {
                u32 delta, sym, ms, old;
                srec += 8;
                {   u32 sc = g113_read_dword(srec);
                    delta = (u32)(((u64)sc * cnt3v) >> clx);
                    g113_write_dword(84052, g113_read_dword(84052) + delta);
                }
                sym = g113_read_dword(srec + 4);
                ms = g113_read_dword(62576 + sym * 4);
                g113_write_dword(57456 + sym * 4, g113_read_dword(57456 + sym * 4) - srec);
                old = g113_read_dword(ms);
                g113_write_dword(srec, old);
                g113_write_dword(ms, old + delta);
                rem = (u8)(rem - 1);
            } while (rem != 0);
        }
    } else
        saved_total = 0;                            /* unreachable path value */

    old_bp = *codepos_ptr;
    if (g113_read_dword(55212) != 0) {
        result = g123_range_step(g113_read_dword(84052), codepos_ptr,
                            g113_read_byte(84704 + (text_bitpos >> 3)), 63600);

    } else {
        result = g123_range_step(g113_read_dword(84052), codepos_ptr,
                            4294967295u, 63600);
    }

    {   u32 d = *codepos_ptr - old_bp;
        {   u32 v = g113_read_dword(84104);
            g113_write_dword(84104, ((v << 8) + (d << 8) - v) >> 8);
        }
        {   u32 v = g113_read_dword(84100);
            g113_write_dword(84100, ((v << 9) + (d << 9) - v) >> 9);
        }
        {   u32 v = g113_read_dword(84096);
            g113_write_dword(84096, ((v << 10) + (d << 10) - v) >> 10);
        }
        {   u32 v = g113_read_dword(84092);
            g113_write_dword(84092, ((v << 11) + (d << 11) - v) >> 11);
        }
    }

    if (recount != 0) {
        g113_write_dword(84052, saved_total);
        {   u32 k2 = recount;
            u32 srec2 = 58480;
            do {
                u32 sym2 = g113_read_dword(srec2 + 4);
                u32 cnt = g113_read_dword(srec2);
                g113_write_dword(g113_read_dword(62576 + sym2 * 4), cnt);
                srec2 += 8;
                k2--;
            } while (k2 != 0);
        }
    }

    if ((s32)symbol >= 0) {
        g113_write_dword(g113_read_dword(62576 + symbol * 4), saved_count0);
        g113_write_dword(84052, g113_read_dword(84052) + saved_count0);
    }
    if ((s32)symbol < 0 || symbol != g113_read_dword(84148)) {
        u32 b4 = g113_read_dword(84148);
        if ((s32)b4 >= 0) {
            g113_write_dword(g113_read_dword(62576 + b4 * 4), saved_count1);
            g113_write_dword(84052, g113_read_dword(84052) + saved_count1);
        }
    }

    g113_write_dword(84088, g113_read_dword(84088) - 1);
    if (g113_read_dword(84088) == 0) {
        u8 thb = (u8)(((g113_read_dword(84104) >> 8) & 0xff) + 1);
        g113_write_byte(84088, thb);
        {   u32 slot = g113_read_dword(62576 + result * 4);
            u32 prev = slot - 8;
            g113_write_dword(slot, g113_read_dword(slot) + 0x13);
            {   u32 c1 = g113_read_dword(slot);
                u32 c2 = g113_read_dword(prev);
                if (c1 > c2) {
                    do {
                        if (slot <= 63600) break;
                        {   u32 s1 = g113_read_dword(slot + 4);
                            u32 s2 = g113_read_dword(prev + 4);
                            g113_write_dword(slot, c2);
                            g113_write_dword(prev, c1);
                            g113_write_dword(slot + 4, s2);
                            g113_write_dword(prev + 4, s1);
                            g113_write_dword(62576 + s2 * 4, slot);
                            g113_write_dword(62576 + s1 * 4, prev);
                        }
                        slot -= 8;
                        prev -= 8;
                        c1 = g113_read_dword(slot);
                        c2 = g113_read_dword(prev);
                    } while (c1 > c2);
                }
            }

            {   u32 idx = g113_read_dword(84016);
                u32 ring = g113_read_dword(84020);
                u32 old = g113_read_dword(ring + idx * 4);
                g113_write_dword(ring + idx * 4, result);
                idx++;
                if (idx == 363) idx = 0;
                g113_write_dword(84016, idx);
                if ((s32)old < 0) {
                    g113_write_dword(84052, g113_read_dword(84052) + 0x13);
                } else {
                    u32 slot = g113_read_dword(62576 + old * 4);
                    u32 next = slot + 8;
                    g113_write_dword(slot, g113_read_dword(slot) - 0x13);
                    {   u32 c1 = g113_read_dword(slot);
                        u32 c2 = g113_read_dword(next);
                        if (c1 < c2) {
                            do {
                                if (next >= 65648) break;
                                {   u32 s1 = g113_read_dword(slot + 4);
                                    u32 s2 = g113_read_dword(next + 4);
                                    g113_write_dword(slot, c2);
                                    g113_write_dword(next, c1);
                                    g113_write_dword(slot + 4, s2);
                                    g113_write_dword(next + 4, s1);
                                    g113_write_dword(62576 + s2 * 4, slot);
                                    g113_write_dword(62576 + s1 * 4, next);
                                }
                                slot += 8;
                                next += 8;
                                c1 = g113_read_dword(slot);
                                c2 = g113_read_dword(next);
                            } while (c1 < c2);
                        }
                    }
                }
            }
        }
        return result;
    } else {

        {   u32 slot = g113_read_dword(62576 + result * 4);
            g113_write_dword(slot, g113_read_dword(slot) + 0x13);
        }
        {   u32 idx0 = g113_read_dword(84016);
            u32 nidx = idx0 + 1;
            if (nidx == 363) nidx = 0;
            g113_write_dword(84016, nidx);
            {   u32 ring = g113_read_dword(84020);
                u32 cell = ring + idx0 * 4;
                u32 old = g113_read_dword(cell);
                g113_write_dword(cell, result);
                if ((s32)old < 0) {
                    g113_write_dword(84052, g113_read_dword(84052) + 0x13);
                } else {
                    g113_write_dword(g113_read_dword(62576 + old * 4),
                              g113_read_dword(g113_read_dword(62576 + old * 4)) - 0x13);
                }
            }
        }
        return result;
    }
}

/* -- 123c engine: progress, main loop, session ------------------------------ */
/* role: progress_report (R42) - progress report stitching (UI only)
 * interface: cell = flat-image byte offset of the progress cell (a 16 MB arena offset, NOT a host
 *            pointer) [in]; count = the numeric quantity the report is about (a byte count or a
 *            size) [in]; ... = further printf arguments [in]; returns 0 unconditionally - the
 *            report stitching itself is not transcribed (UI only). */

static u32 g123_progress_report(u32 cell, u32 count, ...)
{
    (void)cell; (void)count;
    return 0;
}

/* role: main_loop (R2) - walk loop: walk_prep, length/literal, trie insert, chunk tail
 * interface: codepos_ptr = code bit cursor [in/out]; total_bits = total input text bits (the
 *            progress denominator) [in]; text_bitpos = text bit position to start the walk
 *            loop at [in]; returns the finished text bit position. */

static u32 g123_main_loop(u32 *codepos_ptr, u32 total_bits, u32 text_bitpos)
{
    u32 pos;            /* -0x10 */
    u32 cnt = 0;        /* -0x8 */
    u32 run_len;        /* -0xc */
    u32 result;         /* -0x4 */
    u32 b, v, slotaddr, tslot, d, thr, wp, n, v0, t;
    int first;

    (void)total_bits;

    pos = *codepos_ptr;
    result = 4294967295u;
    first = 1;

    /* one pass per coded symbol; the first pass skips the secondary history byte
     * (83748 / 83488 are only refreshed from the second pass on) and the progress
     * report, which the native reaches only through the loop-back leg. */
    for (;;) {
        if ((u32)text_bitpos >= g113_read_dword(84048))
            break;

        g113_write_dword(84148, result);
        g113_write_dword(84064, text_bitpos);
        g113_write_dword(84072, 0);
        g113_write_dword(84068, 0);
        g113_write_dword(84060, 4);
        g113_write_dword(84036,
            (g113_log2_floor(g113_read_dword(52528) + 4) * 307u) >> 9);
        if ((s32)g113_read_dword(84148) < 0) {
            g123_walk_frame_save();
            g123_collect_context_rows_enc(1755872);
        } else {
            g123_walk_frame_save();
            g123_collect_context_rows(1755872);
        }
        g113_write_dword(84152,
            g113_read_dword(55360) / g113_log2_floor(g113_read_dword(52528) * 2));
        if (g113_read_dword(84068) >= 2) {
            wp = 55368;
            n = g113_read_dword(84068) - 1;
            v0 = g113_read_dword(55360);
            do {
                if (g113_read_dword(wp) != v0) break;
                if ((s32)g113_read_dword(55364) >=
                    (s32)g113_read_dword(wp + 4)) {
                    t = g113_read_dword(55364);
                    g113_write_dword(55364, g113_read_dword(wp + 4));
                    g113_write_dword(wp + 4, t);
                }
                wp += 8;
            } while (--n != 0);
        }

        run_len = g123_ctx_encode_decode(&pos, &result, text_bitpos);
        if (run_len == 0) {
            /* ---- single symbol ---- */
            b = g123_process_symbol(result, &pos, text_bitpos);
            g113_write_byte(84704 + (text_bitpos >> 3), (u8)b);
            g113_write_byte(83492 + g113_read_dword(83484), (u8)b);
            if (!first)
                g113_write_byte(83748 + g113_read_dword(83488), (u8)b);
            d = (u32)(text_bitpos - g113_read_dword(84132));
            thr = g113_log2_floor(g113_read_dword(52528) + 0x20) << 4;
            slotaddr = g113_read_dword(84136) + g113_read_dword(84140) * 4 + 4;
            if ((u32)d <= thr) {
                /* shallow position: always append a fresh pair to the pool */
                if ((s32)g113_read_dword(slotaddr) <= 0) {
                    v = 0u - ((text_bitpos >> 3) << 3);
                    g113_bit_toggle(15125216, text_bitpos >> 3);
                    tslot = g113_read_dword(84032);
                    g113_write_dword(tslot, v);
                    g113_write_dword(tslot + 4, v);
                    g113_write_dword(slotaddr, tslot);
                    g113_write_dword(84032, tslot + 8);
                    g113_write_dword(52528, g113_read_dword(52528) + 1);
                }
            } else {
                /* deep position: reuse the slot in place unless it must be relocated */
                if ((s32)g113_read_dword(slotaddr) <= 0) {
                    if ((u32)(text_bitpos + g113_read_dword(slotaddr)) >= 2048) {
                        v = 0u - ((text_bitpos >> 3) << 3);
                        g113_bit_toggle(15125216, text_bitpos >> 3);
                        g113_write_dword(slotaddr, v);
                    }
                }
            }
            result = 4294967295u;
            if ((u32)text_bitpos < g113_read_dword(84048)) {
                text_bitpos += 8;
                cnt++;
            }
        } else {
            /* ---- match run ---- */
            b = g113_read_byte(84704 + (text_bitpos >> 3));
            g113_write_byte(83492 + g113_read_dword(83484), (u8)b);
            if (!first)
                g113_write_byte(83748 + g113_read_dword(83488), (u8)b);
            if ((s32)result >= 0 ||
                (u32)g113_read_dword(84152) < 0x2a)
                g123_trie_insert_range(run_len, text_bitpos);
            cnt += run_len;
            text_bitpos += run_len << 3;
        }

        /* ---- shared iteration tail ---- */
        g113_write_dword(83484, g113_read_byte(84703 + (text_bitpos >> 3)));
        if (!first)
            g113_write_dword(83488, g113_read_byte(84702 + (text_bitpos >> 3)));
        if ((u32)pos >= 65536) {
            pos = g123_code_chunk_transfer(pos);
            g113_write_dword(84108, g113_read_dword(84108) + 65536);
        }
        if (!first &&
            (cnt & 2047) == 0 && g113_read_dword(50216) != 0)
            g123_progress_report(52536,
                ((g113_read_dword(84112) - g113_read_dword(84120)) >> 3) + cnt);
        first = 0;
    }

    *codepos_ptr = pos;
    g113_write_dword(84112, g113_read_dword(84112) + (cnt << 3));
    return text_bitpos;
}

/* role: config_gate (R44) - configuration and abort gate
 * interface: sizep = out slot the native fills with the configured size [in, IGNORED here]; returns 0 =
 *            "continue" unconditionally - this port transcribes no configuration gate, so the caller always
 *            proceeds. */

static u32 g123_config_gate(u32 *sizep)
{
    (void)sizep;
    return 0;
}

/* role: progress_dump (R43) - progress and console dump
 * interface: no parameters; returns nothing; a deliberately EMPTY stub - the native console progress dump is
 *            not transcribed (the harness must never depend on it). */

static void g123_progress_dump(void) { }

/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1). */

static u32 g123_engine_session(u32 file_size)
{
    u32 i, v, kxl = 0, dos_s, cfg[0x17];
    if (g113_read_dword(50216) != 0)
        g123_progress_report(52428, file_size);
    g113_write_dword(84020, 65648);
    g113_write_dword(84028, 67100);
    if (g113_read_dword(52532) == 0) {

        g113_write_dword(52532, 223766375);
    }
    if (g113_read_dword(55224) != 0) {
        if (g123_config_gate(&file_size) != 0)
            return 0;
    }
    g113_write_dword(84052, 2048);
    for (i = 0; i < 256; i++) {
        g113_write_dword(63600 + 8 * i, 8);
        g113_write_dword(63600 + 8 * i + 4, i);
        g113_write_dword(62576 + 4 * i, 63600 + 8 * i);
    }
    g113_write_dword(84056, 256);
    for (i = 0; i < 256; i++) {

        g113_write_dword(60528 + 8 * i, 1);
        g113_write_dword(60528 + 8 * i + 4, i);
    }
    g113_memset_bytes(65648, (u32)-1, 1452);
    g113_memset_bytes(67100, (u32)-1, 16384);
    g113_write_dword(84024, 0);
    g113_write_dword(84016, 0);
    memcpy(cfg, g113_mem + 52336, sizeof(cfg));
    for (i = 0; i < 0x17; i++) {                          /* sym = [-0x8]:
                                                           * 0 after rep */
        v = cfg[i];
        while (v) { g123_tpl_adjust(i); v--; }
    }
    g113_write_dword(84008, 4294967295);
    v = g113_stosd_zero_words(256, 57456);
    g113_write_dword(84004, v);
    g113_write_dword(84012, v);
    g113_write_dword(84112, v);
    g113_write_dword(84108, v);
    g113_write_dword(84104, 1280);
    g113_write_dword(84100, 3584);
    g113_write_dword(84096, 7168);
    g113_write_dword(84092, 16384);
    if (file_size > 1671168) {
        g113_write_dword(84048, 13369344);
        g113_write_dword(84040, 1755872);
    } else if (g113_read_dword(55212) != 0) {
        g113_write_dword(84048, file_size << 3);
        g113_write_dword(84040, 84704 + file_size);
    } else if (g113_read_dword(52528) == 0) {
        g113_write_dword(84048, (file_size + 256) << 3);
        g113_write_dword(84040, file_size + 84960);
    } else {
        g113_write_dword(84048, file_size << 3);
        g113_write_dword(84040, 84704 + file_size);
    }
    if (g113_read_dword(55212) != 0) {
        g113_stream_read(84704, g113_read_dword(84048) >> 3);
        g113_stosd_zero_words(2052, 41968);
    } else {
        v = g113_read_dword(84048) >> 2;
        if (v >= 8208) v = 8208;
        g113_stream_read(41968, v);
    }
    g113_stosd_zero_words(52224, 15125216);
    g113_write_dword(1755876, 0);
    g113_write_dword(1755872, 0);
    g113_write_dword(84116, 0);
    g113_write_dword(84032, 1755880);
    g113_write_dword(52528, 1);
    g113_write_dword(84088, 1);
    g113_write_dword(84144, 8);
    v = g113_stosd_zero_words(0x40, 83492);
    g113_write_dword(83484, v);
    g113_write_dword(83488, v);
    g113_stosd_zero_words(0x40, 83748);
    if (g113_read_dword(52532) != 223766375)
        return 0;
    g113_write_dword(84120, g113_read_dword(84116));
    g113_write_dword(84044, 84704 + (g113_read_dword(84116) >> 3));
    kxl = 0;
    dos_s = g113_dos_clock_seconds(0);
    for (;;) {
        if (g113_read_dword(84116) != g113_read_dword(84048))
            g113_write_dword(84116,
                      g123_main_loop(&kxl, file_size, g113_read_dword(84116)));
        if ((g113_read_dword(84112) >> 3) >= file_size)
            break;
        if (g113_read_dword(55212) == 0) {
            if (g113_read_dword(84044) == 84704) {
                g113_stream_write(84704, 417792);
            } else if (g113_read_dword(84044) < 502496) {
                g113_stream_write(g113_read_dword(84044),
                           502496 - g113_read_dword(84044));
            }
        }
        v = g113_read_dword(84044) + 4294549504;
        if (v < 84704 || (s32)v < 0) v = 84704;
        g113_write_dword(84044, v);
        g113_move_dwords(313344, 502496, 84704);
        g113_move_dwords(39168, 15177440, 15125216);
        g113_stosd_zero_words(13056, 15281888);
        g113_write_dword(1755876, 0);
        g113_write_dword(1755872, 0);
        g113_write_dword(84032, 1755880);
        g113_write_dword(52528, 1);
        g113_write_dword(84116, 10027008);
        g123_trie_rebuild_from_bitmap();
        if (g113_read_dword(55212) != 0)
            g113_stream_read(1338080, 417792);
        v = file_size - (g113_read_dword(84112) >> 3);
        if (v < 417792) {
        v = file_size + 1253376 - (g113_read_dword(84112) >> 3);
        g113_write_dword(84048, v);
        g113_write_dword(84040, v + 84704);
        g113_write_dword(84048, v << 3);
        }
    }
    kxl = g123_range_renormalize(kxl);
    g113_write_dword(84108, g113_read_dword(84108) + kxl);
    if (g113_read_dword(55212) != 0 && g113_read_dword(50216) != 0) {
        u32 den = (g113_read_dword(84112) - g113_read_dword(84120)) / 0x64;
        g123_progress_report(52469,
                   (g113_read_dword(84108) >> 3)
                       + ((g113_read_dword(84108) & 7) ? 1 : 0),
                   g113_read_dword(84108) / den);
    }
    if (g113_read_dword(50216) != 0)
        g123_progress_report(52498, g113_dos_clock_seconds(0) - dos_s);
    if (g113_read_dword(50216) != 0 && g113_read_dword(55224) != 0)
        g123_progress_dump();
    if (g113_read_dword(55212) != 0) {
        v = (kxl >> 3) + ((kxl & 7) ? 1 : 0);
        g113_stream_write(41968, v);
    } else {
        v = (g113_read_dword(84116) >> 3) + 84704
            - g113_read_dword(84044);
        g113_stream_write(g113_read_dword(84044), v);
    }
    if (g113_read_dword(55212) != 0)
        return (g113_read_dword(84108) >> 3)
               + ((g113_read_dword(84108) & 7) ? 1 : 0);
    return file_size;
}

/* -- 123c engine: fresh-state reset ----------------------------------------- */
/* role: reset_fresh_state (R45) - fresh-state reset before the first decode
 * interface: no parameters; returns nothing.  Zeroes the whole mutable model state - walk buffer + head area
 *            (0xD840, 512 B), the funnel stack (0xDB60, 512 B), the trie arena (0x1ACA60..0xE6D4C0), the
 *            heads + recount slots (0xE070, 1792 B), the work area (0x14AE0, 417792 B) and the staged input
 *            buffer (0xA3F0, 8192 B), ~13.2 MiB of memset - then clears the coder bit position (0x14860),
 *            walk-list count (0x14864), walkcnt (0x14868), window write pos (0x14870), acc/timer (0x14874),
 *            K / walk depth (0x14844), shift (0x1485C), trie tail depth (0x148E4), trie node (0x148E8),
 *            ladder u (0x14918) and the abort counter (0x1CE3C), sets the two sentinel cells (0x148EC,
 *            0x148F4) to 0xFFFFFFFF, and clears both abort mirrors (g113_ctx_aborted, g123_ctx_aborted). */

static void g123_reset_fresh_state(void) {
    memset(g113_mem + 55360, 0, 512);        /* walkbuf + head area */
    memset(g113_mem + 56160, 0, 512);        /* funnel stack */
    memset(g113_mem + 1755872, 0, 15125216 - 1755872); /* trie arena */
    memset(g113_mem + 57456, 0, 1792);        /* heads + recount slots */
    memset(g113_mem + 84704, 0, 417792);

    memset(g113_mem + 41968, 0, 8192);       /* staged input buffer */
    g113_write_dword(84064, 0);                      /* coder bit position */
    g113_write_dword(84068, 0);                      /* walk list count */
    g113_write_dword(84072, 0);                      /* walkcnt */
    g113_write_dword(84080, 0);                      /* cur (window write pos) */
    g113_write_dword(84084, 0);                      /* acc / timer */
    g113_write_dword(84036, 0);                      /* K (walk depth) */
    g113_write_dword(84060, 0);                      /* shift */
    g113_write_dword(84132, 0);                      /* trie tail depth */
    g113_write_dword(84136, 0);                      /* trie node */
    g113_write_dword(84140, 4294967295);
    g113_write_dword(84148, 4294967295);             /* lane skip byte (native */
                                               /* shows wb4=ffffffff) */
    g113_write_dword(84152, 0);                      /* ladder u */
    g113_write_dword(118268, 0);                      /* abort count cell */
    g113_ctx_aborted = 0;                             /* C-level abort mirror */
    g123_ctx_aborted = 0;
}

/* -- 123c public API (acb123_core_*) ---------------------------------------- */
/* role: (unlisted) state reset - run the 123c fresh-state reset, then seed the trie count and clear the mode cell (fresh-DEC)
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */
void acb123_core_reset_first_call(void) {
    g123_reset_fresh_state();

    g113_write_dword(52528, 1);
    g113_write_dword(55212, 0);              /* default DEC mode */
}
/* role: (unlisted) UI - set the 123 progress flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */
void acb123_core_set_progress(int on) {
    g113_write_dword(50216, on ? 1 : 0);
}
/* role: (unlisted) public API - 123 encode entry: seed, set ENC mode, run g123_engine_session
 * interface: data = input bytes [in]; size = input byte count [in]; stream_off = starting
 *            position of the shared input cursor [in]; out_len = out slot for the archive
 *            length [out]; returns the output accumulator (the encoded archive). */
u8 *acb123_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off,
                                 u32 *out_len) {
    g123_seed_image_blobs();
    g113_in = data; g113_inlen = size; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(55212, 1);
    if (g123_engine_session(size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - thin wrapper: encode with stream_off = 0
 * interface: data = input bytes [in]; size = input byte count [in]; out_len = out slot for
 *            the archive length [out]; returns the encoded archive. */
u8 *acb123_core_encode_stream(const u8 *data, u32 size, u32 *out_len) {
    return acb123_core_encode_stream_at(data, size, 0, out_len);
}
/* role: (unlisted) public API - 123 decode entry: seed, set DEC mode, run g123_engine_session
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; stream_off = starting position of the shared code
 *            cursor [in]; out_len = out slot for the decoded length [out]; returns the
 *            decoded buffer. */
u8 *acb123_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                                 u32 stream_off, u32 *out_len) {
    g123_seed_image_blobs();
    g113_in = code; g113_inlen = code_len; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(55212, 0);
    if (g123_engine_session(file_size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - thin wrapper: decode with stream_off = 0
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; out_len = out slot for the decoded length [out];
 *            returns the decoded buffer. */
u8 *acb123_core_decode_stream(const u8 *code, u32 code_len, u32 file_size,
                              u32 *out_len) {
    return acb123_core_decode_stream_at(code, code_len, file_size, 0, out_len);
}

static u32 g200_last_bits;
/* was g200_abort */
static int  g200_ctx_aborted;

/* role: walk_unwind (R16) - walk/DFS unwinder */

/* role: walk_unwind (R16) - frame save/restore pair; EQUIVALENCE PROVEN
 * interface: no parameters; returns nothing; sets the abort flag (ctx_aborted) so the walk/DFS
 *            unwinds at its next checkpoint (R16). */

static void g200_walk_unwind(void) { g200_ctx_aborted = 1; }

/* ---- 2.00c cell map (RUNTIME addresses, indexed into g113_mem) ----------- */
#define A_MODE      54468
#define A_PROTECT   54480
#define A_DEPTH     54448   /* context depth 31/55/95, set by the GATE */
                             /* (and by the ENCODE-side selector, flat */

#define A_FMT       49488

#define A_TRIE_CNT  51788
#define A_WINDOW    51792
#define A_PROGRESS  49480
#define A_CODER_SEED 49424  /* the 4 dwords copied into the bit buffer */
#define A_CONFIG    51580

#define A_RANGE_LOW        91148
#define A_RANGE_HIGH        91152
#define A_RENORM_COUNT       91156

#define A_ARENA1    91164
#define A_ARENA2    91172
#define A_ARENA3    91180
#define A_EVIDX     91160
#define A_RINGP     91168
#define A_RINGB     91172
#define A_CTXIDX    91176  /* context-ring index (NEW in 2.00c) */
#define A_CTXBASE   91180  /* context-ring base (NEW in 2.00c) */
#define A_ROOT      91184
#define A_WEND      91196
#define A_BITLIM    91204
#define A_TOTAL     91216
#define A_WALK      91220
#define A_WCUR      91228

#define A_WSTK      91220  /* walker stack depth, a COUNT */
#define A_ACC       91232
#define A_LOCNT     91236
#define A_LOTOT     91240
#define A_OUTPOS    91244
#define A_OUTEND    91248  /* output end snapshot (NEW) */
#define A_WRITEPOS  91200  /* decode write cursor (NEW) */

#define A_NODECUR   91264  /* the current node pointer (child pair) */
#define A_NODELEN   91268
#define A_TAILIDX   91188

#define A_WALKBASE  91192  /* the walk base, recomputed every iteration */
#define A_WALKSH    91208  /* the walk shift, a constant 4 */
#define A_SAVEPOS   91212  /* the saved bit position */
#define A_STARTCUR  91260

#define A_ARENA     15132400

#define A_NODEHD    91272
#define A_DERIVED_LIMIT   91276
#define A_MODEL_ORDER     91280
#define A_THRESHOLD_A     91288
#define A_THRESHOLD_B     91292
#define A_THRESHOLD_C     91296
#define A_THRESHOLD_D     91300
#define A_FLAG_A    91304

#define A_LANE      91308

#define A_M0        91312
#define A_M1        91316
#define A_M2        91320  /* model accumulator 2 (NEW) */
#define A_M3        91324
#define A_EVIDENCE_DECAY     91332  /* decayed/aging term, shr 1 per call (NEW) */
#define A_GEOM      91336

#define A_OUTBUF    91328
#define A_WALKPOS   91888
#define A_BITBUF    41232
#define A_WINDOWBUF 41248
#define A_MODEL_HEAD       65632
#define A_MODEL_CELL      66656
#define A_SLOT      63584
#define A_SYMPTR    60512
#define A_TRIECLR   15132400
#define A_NODEBASE  61536
#define A_LANE2     90636
#define A_LANE3     90892
#define A_CTXBYTE    15439600

#define A_TRIESTART 1763056
#define A_TRIENEXT  1763060
#define A_CLOCK     91284

#define A_TRIEBODY  1763064
/* (unlisted) named cell accessors - the flat-image cells by their ROLE,
 * not by their address.
 * The port addresses the native image as g113_mem + OFFSET, so a read is
 * g113_read_dword(A_X) and a write is g113_write_dword(A_X, v).  That is exact, but it
 * hides what the cell IS: 2229 reads and 990 writes of opaque offsets.
 * These name the 22 hottest cells by their role in the model instead.
 * Each body is the single call it replaces, so each body is a pure rename -
 * the proof is the build md5, which must not move.  Indexed uses
 * (A_SLOT + 8*i and the like) are deliberately NOT converted: they are
 * not the plain cell. */
/* role: (unlisted) cell_accessor - the model running total the coders scale by
 * interface: no parameters; returns the value of the flat-image cell A_M3 [out] - the model running total the coders scale by. */
static u32 acb_m3(void) { return g113_read_dword(A_M3); }

/* role: (unlisted) cell_accessor - write the model running total the coders scale by
 * interface: value = the value to store into the flat-image cell A_M3 [in] - model running total the coders scale by; returns nothing. */
static void acb_m3_w(u32 value) { g113_write_dword(A_M3, value); }

/* role: (unlisted) cell_accessor - range coder low bound
 * interface: no parameters; returns the value of the flat-image cell A_RANGE_LOW [out] - range coder low bound. */
static u32 acb_range_low(void) { return g113_read_dword(A_RANGE_LOW); }

/* role: (unlisted) cell_accessor - write the range coder low bound
 * interface: value = the value to store into the flat-image cell A_RANGE_LOW [in] - range coder low bound; returns nothing. */
static void acb_lo_w(u32 value) { g113_write_dword(A_RANGE_LOW, value); }

/* role: (unlisted) cell_accessor - lane count produced by the walk
 * interface: no parameters; returns the value of the flat-image cell A_TOTAL [out] - lane count produced by the walk. */
static u32 acb_total(void) { return g113_read_dword(A_TOTAL); }

/* role: (unlisted) cell_accessor - write the lane count produced by the walk
 * interface: value = the value to store into the flat-image cell A_TOTAL [in] - lane count produced by the walk; returns nothing. */
static void acb_total_w(u32 value) { g113_write_dword(A_TOTAL, value); }

/* role: (unlisted) cell_accessor - accumulated output weight, the coder denominator
 * interface: no parameters; returns the value of the flat-image cell A_OUTBUF [out] - accumulated output weight, the coder denominator. */
static u32 acb_outbuf(void) { return g113_read_dword(A_OUTBUF); }

/* role: (unlisted) cell_accessor - write the accumulated output weight, the coder denominator
 * interface: value = the value to store into the flat-image cell A_OUTBUF [in] - accumulated output weight, the coder denominator; returns nothing. */
static void acb_outbuf_w(u32 value) { g113_write_dword(A_OUTBUF, value); }

/* role: (unlisted) cell_accessor - trie tail index, the walk-base operand
 * interface: no parameters; returns the value of the flat-image cell A_TAILIDX [out] - trie tail index, the walk-base operand. */
static u32 acb_tailidx(void) { return g113_read_dword(A_TAILIDX); }

/* role: (unlisted) cell_accessor - write the trie tail index, the walk-base operand
 * interface: value = the value to store into the flat-image cell A_TAILIDX [in] - trie tail index, the walk-base operand; returns nothing. */
static void acb_tailidx_w(u32 value) { g113_write_dword(A_TAILIDX, value); }

/* role: (unlisted) cell_accessor - walk stack depth
 * interface: no parameters; returns the value of the flat-image cell A_WSTK [out] - walk stack depth. */
static u32 acb_wstk(void) { return g113_read_dword(A_WSTK); }

/* role: (unlisted) cell_accessor - write the walk stack depth
 * interface: value = the value to store into the flat-image cell A_WSTK [in] - walk stack depth; returns nothing. */
static void acb_wstk_w(u32 value) { g113_write_dword(A_WSTK, value); }

/* role: (unlisted) cell_accessor - range coder high bound
 * interface: no parameters; returns the value of the flat-image cell A_RANGE_HIGH [out] - range coder high bound. */
static u32 acb_range_high(void) { return g113_read_dword(A_RANGE_HIGH); }

/* role: (unlisted) cell_accessor - write the range coder high bound
 * interface: value = the value to store into the flat-image cell A_RANGE_HIGH [in] - range coder high bound; returns nothing. */
static void acb_hi_w(u32 value) { g113_write_dword(A_RANGE_HIGH, value); }

/* role: (unlisted) cell_accessor - per-symbol head table
 * interface: no parameters; returns the value of the flat-image cell A_SYMPTR [out] - per-symbol head table. */
static u32 acb_symptr(void) { return g113_read_dword(A_SYMPTR); }

/* role: (unlisted) cell_accessor - trie free-list cursor
 * interface: no parameters; returns the value of the flat-image cell A_ROOT [out] - trie free-list cursor. */
static u32 acb_root(void) { return g113_read_dword(A_ROOT); }

/* role: (unlisted) cell_accessor - write the trie free-list cursor
 * interface: value = the value to store into the flat-image cell A_ROOT [in] - trie free-list cursor; returns nothing. */
static void acb_root_w(u32 value) { g113_write_dword(A_ROOT, value); }

/* role: (unlisted) cell_accessor - bit limit for this run
 * interface: no parameters; returns the value of the flat-image cell A_BITLIM [out] - bit limit for this run. */
static u32 acb_bitlim(void) { return g113_read_dword(A_BITLIM); }

/* role: (unlisted) cell_accessor - write the bit limit for this run
 * interface: value = the value to store into the flat-image cell A_BITLIM [in] - bit limit for this run; returns nothing. */
static void acb_bitlim_w(u32 value) { g113_write_dword(A_BITLIM, value); }

/* role: (unlisted) cell_accessor - trie node count
 * interface: no parameters; returns the value of the flat-image cell A_TRIE_CNT [out] - trie node count. */
static u32 acb_triecnt(void) { return g113_read_dword(A_TRIE_CNT); }

/* role: (unlisted) cell_accessor - write the trie node count
 * interface: value = the value to store into the flat-image cell A_TRIE_CNT [in] - trie node count; returns nothing. */
static void acb_triecnt_w(u32 value) { g113_write_dword(A_TRIE_CNT, value); }

/* role: (unlisted) cell_accessor - cached derived limit
 * interface: no parameters; returns the value of the flat-image cell A_DERIVED_LIMIT [out] - cached derived limit. */
static u32 acb_derived_limit(void) { return g113_read_dword(A_DERIVED_LIMIT); }

/* role: (unlisted) cell_accessor - write the cached derived limit
 * interface: value = the value to store into the flat-image cell A_DERIVED_LIMIT [in] - cached derived limit; returns nothing. */
static void acb_derived_w(u32 value) { g113_write_dword(A_DERIVED_LIMIT, value); }

/* role: (unlisted) cell_accessor - walk base, recomputed every iteration
 * interface: no parameters; returns the value of the flat-image cell A_WALKBASE [out] - walk base, recomputed every iteration. */
static u32 acb_walkbase(void) { return g113_read_dword(A_WALKBASE); }

/* role: (unlisted) cell_accessor - write the walk base, recomputed every iteration
 * interface: value = the value to store into the flat-image cell A_WALKBASE [in] - walk base, recomputed every iteration; returns nothing. */
static void acb_walkbase_w(u32 value) { g113_write_dword(A_WALKBASE, value); }

/* role: (unlisted) cell_accessor - ladder threshold D
 * interface: no parameters; returns the value of the flat-image cell A_THRESHOLD_D [out] - ladder threshold D. */
static u32 acb_threshold_d(void) { return g113_read_dword(A_THRESHOLD_D); }

/* role: (unlisted) cell_accessor - write the ladder threshold D
 * interface: value = the value to store into the flat-image cell A_THRESHOLD_D [in] - ladder threshold D; returns nothing. */
static void acb_thrd_w(u32 value) { g113_write_dword(A_THRESHOLD_D, value); }

/* role: (unlisted) cell_accessor - start-of-stream cursor the literal arm measures
 * interface: no parameters; returns the value of the flat-image cell A_STARTCUR [out] - start-of-stream cursor the literal arm measures. */
static u32 acb_startcur(void) { return g113_read_dword(A_STARTCUR); }

/* role: (unlisted) cell_accessor - write the start-of-stream cursor the literal arm measures
 * interface: value = the value to store into the flat-image cell A_STARTCUR [in] - start-of-stream cursor the literal arm measures; returns nothing. */
static void acb_startcur_w(u32 value) { g113_write_dword(A_STARTCUR, value); }

/* role: (unlisted) cell_accessor - range coder scale (bits outstanding)
 * interface: no parameters; returns the value of the flat-image cell A_RENORM_COUNT [out] - range coder scale (bits outstanding). */
static u32 acb_renorm_count(void) { return g113_read_dword(A_RENORM_COUNT); }

/* role: (unlisted) cell_accessor - write the range coder scale (bits outstanding)
 * interface: value = the value to store into the flat-image cell A_RENORM_COUNT [in] - range coder scale (bits outstanding); returns nothing. */
static void acb_sbt_w(u32 value) { g113_write_dword(A_RENORM_COUNT, value); }

/* role: (unlisted) cell_accessor - 0 = decode, otherwise encode
 * interface: no parameters; returns the value of the flat-image cell A_MODE [out] - 0 = decode, otherwise encode. */
static u32 acb_mode(void) { return g113_read_dword(A_MODE); }

/* role: (unlisted) cell_accessor - write 0 = decode, otherwise encode
 * interface: value = the value to store into the flat-image cell A_MODE [in] - write 0 = decode, otherwise encode; returns nothing. */
static void acb_mode_w(u32 value) { g113_write_dword(A_MODE, value); }

/* role: (unlisted) cell_accessor - last lane count / 4
 * interface: no parameters; returns the value of the flat-image cell A_EVIDENCE_DECAY [out] - last lane count / 4. */
static u32 acb_evidence_decay(void) { return g113_read_dword(A_EVIDENCE_DECAY); }

/* role: (unlisted) cell_accessor - write the last lane count / 4
 * interface: value = the value to store into the flat-image cell A_EVIDENCE_DECAY [in] - last lane count / 4; returns nothing. */
static void acb_decay_w(u32 value) { g113_write_dword(A_EVIDENCE_DECAY, value); }

/* role: (unlisted) cell_accessor - walk shift
 * interface: no parameters; returns the value of the flat-image cell A_WALKSH [out] - walk shift. */
static u32 acb_walksh(void) { return g113_read_dword(A_WALKSH); }

/* role: (unlisted) cell_accessor - write the walk shift
 * interface: value = the value to store into the flat-image cell A_WALKSH [in] - walk shift; returns nothing. */
static void acb_walksh_w(u32 value) { g113_write_dword(A_WALKSH, value); }

/* role: (unlisted) cell_accessor - output bit position
 * interface: no parameters; returns the value of the flat-image cell A_OUTPOS [out] - output bit position. */
static u32 acb_outpos(void) { return g113_read_dword(A_OUTPOS); }

/* role: (unlisted) cell_accessor - write the output bit position
 * interface: value = the value to store into the flat-image cell A_OUTPOS [in] - output bit position; returns nothing. */
static void acb_outpos_w(u32 value) { g113_write_dword(A_OUTPOS, value); }

/* role: (unlisted) cell_accessor - the rebase denominator cell
 * interface: no parameters; returns the value of the flat-image cell A_M2 [out] - the rebase denominator cell. */
static u32 acb_m2(void) { return g113_read_dword(A_M2); }

/* role: (unlisted) cell_accessor - write the rebase denominator cell
 * interface: value = the value to store into the flat-image cell A_M2 [in] - rebase denominator cell; returns nothing. */
static void acb_m2_w(u32 value) { g113_write_dword(A_M2, value); }

#ifdef ACB200_TRACE
#include <stdarg.h>
static FILE *g200_tracef;
static const char *g200_trace_from = "?";   /* the label of the current call site */
static u32 g200_trace_n;
/* open the trace file once, from the first event */
/* role: (unlisted) debug - open the ACB200_TRACE event log on first use
 * interface: no parameters; returns nothing; when the ACB200_TRACE environment variable names a
 *            path, opens that file for writing as the shared event log, otherwise does nothing. */
static void g200_trace_open(void) {
    const char *p = getenv("ACB200_TRACE");
    if (!p || !*p) return;
    g200_tracef = fopen(p, "w");
}

/* role: (unlisted) debug - append one labelled engine event to the ACB200_TRACE log
 * interface: site = the short event label printed on every line [in]; fmt = printf format for the
 *            event payload [in]; ... = the format arguments [in]; returns nothing; appends one
 *            flushed line '#NN site <payload>' to the ACB200_TRACE log, opened lazily; a no-op
 *            when no log is open. */
static void g200_trace(const char *site, const char *fmt, ...) {
    va_list ap;
    if (!g200_tracef) g200_trace_open();
    if (!g200_tracef) return;
    fprintf(g200_tracef, "#%02d %-6s ", ++g200_trace_n, site);
    va_start(ap, fmt);
    vfprintf(g200_tracef, fmt, ap);
    va_end(ap);
    fputc('\n', g200_tracef);
    fflush(g200_tracef);
}
/* the cell set the native trace prints at every event, in the same order */
#define T200_CELLS "OUTBUF=%08x OUTPOS=%08x BITLIM=%08x LOTOT=%08x " \
                   "TOTLANE=%08x DERIVED=%08x M3=%08x SBT=%08x " \
                   "LO=%08x HI=%08x TAIL=%08x WSTK=%08x WBASE=%08x DECAY=%08x " \
                   "AR1=%08x AR2=%08x AR3=%08x U94=%08x"
#define T200_CELLARGS acb_outbuf(), acb_outpos(), \
                      acb_bitlim(), g113_read_dword(A_LOTOT),   \
                      acb_total(), acb_derived_limit(),  \
                      acb_m3(), acb_renorm_count(),          \
                      acb_range_low(), acb_range_high(),           \
                      acb_tailidx(), acb_wstk(),    \
                      acb_walkbase(), acb_evidence_decay(),  \
                      g113_read_dword(A_ARENA1), g113_read_dword(A_ARENA2),   \
                      g113_read_dword(A_ARENA3), g113_read_dword(91284)
#define T200(site, ...) g200_trace(site, __VA_ARGS__)
/* label the site the coder is being called FROM, so a coder event names its
 * caller the way the native trace names it by return address */
#define T200_FROM(x) do { g200_trace_from = (x); } while (0)
#else
#define T200(site, ...) do { } while (0)
#define T200_FROM(x) do { } while (0)
#endif

/* ---- 2.00c memory helpers ---------------------------------------------- */

/* role: movsd_words (R32) - copy a run of dwords forward; the counter is in dwords
 * interface: dst = destination flat-image byte offset [out]; src = source flat-image byte offset [in];
 *            nwords = dword count [in]; returns nothing (R32).
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.13b/1.23c twin (g113_movsd_words:
 *            ndwords, src, dst - the native stack order), so this record is authored in 2.00c order. */
static void g200_copy_dwords(u32 dst, u32 src, u32 nwords) {
    u32 i;
    for (i = 0; i < nwords; i++) g113_write_dword(dst + 4 * i, g113_read_dword(src + 4 * i));
}

/* role: stosd_zero_words (R33) - store zeroes; the counter is in dwords
 * interface: dst = destination flat-image byte offset [out]; nwords = dword count [in]; returns 0 (R33).
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.13b/1.23c twin
 *            (g113_stosd_zero_words: ndwords, dst), so this record is authored in 2.00c order. */
static u32 g200_zero_dwords(u32 dst, u32 nwords) {
    memset(g113_mem + dst, 0, (size_t)nwords * 4u);
    return 0;
}
/* role: memset_bytes (R34) - byte fill (memset) with 0xff
 * interface: base = destination flat-image byte offset [out]; nbytes = byte count [in]; returns
 *            nothing; fills the range with 0xff (R34 with the fill value pinned to 0xff). */

static void g200_fill_ff_bytes(u32 base, u32 nbytes) {
    memset(g113_mem + base, 0xff, (size_t)nbytes);
}

/* -- g200 coder core: chunk transfer + renorm (200c) ------------------------ */
/* role: code_chunk_transfer (R7) - transfer the bit cursor across the 0x10000-bit chunk edge
 * interface: bitpos = code bit cursor just past the 0x10000-bit chunk edge [in]; returns the
 *            cursor shifted down by 0x10000 after the chunk is flushed/refilled. */
static u32 g200_code_chunk_transfer(u32 bitpos) {
    if (acb_mode() != 0) {
        g113_stream_write(A_BITBUF, 8192);
        g200_copy_dwords(A_BITBUF, A_CODER_SEED, 4);
        g200_zero_dwords(A_WINDOWBUF, 2048);
    } else {
        g200_copy_dwords(A_BITBUF, A_CODER_SEED, 4);
        g113_stream_read(A_WINDOWBUF, 8192);
    }
    return bitpos + 4294901760u;
}

/* role: range_renormalize (R6) - renormalise the range and emit the carry bit
 * interface: codepos = code bit cursor [in]; returns the code bit cursor after the carry bits
 *            of the refilled window are emitted. */

static u32 g200_range_renormalize(u32 codepos) {
    u32 bc, c_low = 1, c_high = 1;
    bc = acb_renorm_count();
    acb_lo_w( acb_range_low() << 1);
    acb_hi_w( acb_range_high() << 1);
    for (;;) {
        if (bc == 0) break;
        bc--;
        c_low++;
        if ((s32)acb_range_low() >= 0) break;
        acb_lo_w( acb_range_low() << 1);
    }
    bc = acb_renorm_count();
    for (;;) {
        if (bc == 0) break;
        bc--;
        c_high++;
        if ((s32)acb_range_high() < 0) break;
        acb_hi_w( acb_range_high() << 1);
    }
    acb_lo_w( 2147483647u);
    if (c_low > c_high) {
        c_low = c_high;
        acb_lo_w( 2147483648u);
    }
    for (;;) {
        if (c_low == 0) break;
        c_low--;
        if ((s32)acb_range_low() < 0)
            g113_bit_toggle(A_BITBUF, codepos);
        codepos++;
        acb_lo_w( acb_range_low() << 1);
        acb_sbt_w( acb_renorm_count() - 1);
    }
    acb_lo_w( 0);
    acb_hi_w( 4294967295u);
    return codepos;
}

/* role: tpl_adjust (R25) - adjust the LCP weight and its ring
 * interface: sym = the match-length symbol whose LCP weight is bumped [in]; returns nothing;
 *            the bump is balanced against the SL step ring (evicted symbol loses the same weight). */

static void g200_length_model_update(u32 sym) {
    g113_write_word(A_SLOT + 8 * sym, (u16)(g113_read_word(A_SLOT + 8 * sym) + 5));
    {   u32 ring = g113_read_dword(A_RINGP);
        g113_write_dword(A_RINGP, (ring + 1) & 4095);

        {   u32 *p = (u32 *)(g113_mem + g113_read_dword(A_RINGB) + 4 * ring);
            u32 old = *p;
            *p = sym;
            if ((s32)old < 0) {
                acb_outbuf_w( acb_outbuf() + 5);
                return;
            }
            g113_write_word(A_SLOT + 8 * old,
                      (u16)(g113_read_word(A_SLOT + 8 * old) - 5));
        }
    }
}

static int g200_dump_on = -1;

static u32 g200_sym_ord;          /* the symbol ordinal, from 0 == symbol 1 */
/* role: (unlisted) debug - dump per-symbol model state to stderr when ACB200_DUMP is set
 * interface: tag = the line label for this dump [in]; sym0 = the literal byte just coded, or -1
 *            on the decode side [in]; bit_cursor = the code bit cursor to report [in]; bitpos =
 *            the text bit position [in]; nwalk = the walk-list length [in]; sum = the model total
 *            [in]; cl_shift = the context/shift value [in]; returns nothing; prints one state
 *            line to stderr when ACB200_DUMP is set (a no-op otherwise). */
static void g200_dump(const char *tag, u32 sym0, u32 *bit_cursor, u32 bitpos,
                      u32 nwalk, u32 sum, u32 cl_shift) {
    if (g200_dump_on < 0) {
        const char *e = getenv("ACB200_DUMP");
        g200_dump_on = (e && *e && *e != '0') ? 1 : 0;
    }
    if (!g200_dump_on) return;

    fprintf(stderr,
            "M %-6s ord=%-6u sym0=%-4d acc=%-10u bits=%-8u "
            "total=%-6u order=%-5u ladder=%-6u derived=%-6u m2=%-5d decay=%-6u "
            "nwalk=%-4u sum=%-10u cl=%-3u geo=%-3u lotot=%-10u sbt=%-3u "
            "lo=%-10u hi=%-10u\n",
            tag, g200_sym_ord, (int)(s32)sym0, *bit_cursor, bitpos,
            acb_total(), g113_read_dword(A_MODEL_ORDER), acb_threshold_d(),
            acb_derived_limit(), (int)(s32)acb_m2(), (int)(s32)acb_evidence_decay(),
            nwalk, sum, cl_shift, g113_read_byte(A_GEOM),
            g113_read_dword(A_LOTOT), acb_renorm_count(), acb_range_low(), acb_range_high());
    g200_sym_ord++;
}

/* role: (unlisted) guard - refuse loudly when a kernel function is not transcribed
 * interface: what = the name of the kernel function that is not transcribed [in]; at = its native
 *            flat-image offset [in]; returns nothing; prints a refusal line to stderr and exits
 *            with status 3 (never returns). */
/* declared here so the model below can refuse honestly instead of calling an
 * untranscribed function deep inside a loop */
static void g200_missing(const char *what, u32 at) {
    fprintf(stderr, "v200c_acb: %s not transcribed yet (native flat "
                    "0x%04x) - refusing to produce a stream\n",
            what, at);
    exit(3);
}
static u32 g200_range_step(u32 tot, u32 *slot, u32 sym, u32 live_entry_count);
static void g200_funnel_epilogue(void);
static u32 g200_emit_funnel_slot_enc(u32 buf, u32 off, u32 value, u32 *pbudget, u32 stride);
static u32 g200_collect_leaf_rows_enc(u32 node, u32 buf, u32 off, u32 *pbudget, u32 stride);
static u32 g200_collect_leaf_rows(u32 node, u32 buf, u32 off, u32 *pbudget, u32 winbase);

/* -- g200 model: ladder, weight update, sifts (200c) ------------------------ */
/* role: (unlisted) threshold ladder - weight transform for a threshold cell at or above 0x13
 * interface: weight = the threshold-cell weight [in]; selector = the ladder selector 0..5 [in];
 *            returns the transformed weight for a threshold cell at or above 0x13: /16, /2, x1,
 *            x1.5, x2, x2.5. */

static u32 g200_ladder_hi(u32 weight, u8 selector) {
    switch (selector) {
    case 0:  return weight >> 4;
    case 1:  return weight >> 1;
    case 2:  return weight;
    case 3:  return (weight >> 1) + weight;
    case 4:  return weight << 1;
    default: return (weight >> 1) + weight + weight;
    }
}
/* role: (unlisted) threshold ladder - weight transform for a threshold cell below 0x13
 * interface: weight = the threshold-cell weight [in]; selector = the ladder selector 0..7 [in];
 *            returns the transformed weight for a threshold cell below 0x13: /8, x2, x3, x4, x5,
 *            x5, x5, x8. */
static u32 g200_ladder_lo(u32 weight, u8 selector) {
    switch (selector) {
    case 0:  return weight >> 3;
    case 1:  return weight << 1;
    case 2:  return (weight << 1) + weight;
    case 3:  return weight << 2;

    case 4: case 5: case 6:  return (weight << 2) + weight;
    default: return weight << 3;
    }
}

/* role: (unlisted) context ladder - rebuild the context order from the threshold cell
 * interface: no parameters; returns nothing; re-derives the model context order from the ladder
 *            threshold cell and, when it changed, adds the delta to every per-symbol weight cell
 *            and to the model total. */

static void g200_ladder(void) {
    u32 thr = acb_threshold_d(), ord = 1, i, delta, tot;

    /* Every rung tests the same (unchanging) threshold, so the ladder is a set of
     * independent doublings rather than a chain of jumps. */
    if (thr >= 748) ord += ord;
    if (thr >= 895) ord += ord;
    if (thr >= 1161) ord += ord;
    if (thr >= 1391) ord += ord;
    if (thr >= 1599) ord += ord;
    if (thr >= 1807) {
        ord <<= 2;                                        /* 1.23c: <<= 2 */
        g113_write_dword(A_THRESHOLD_C, 4096);
        g113_write_dword(A_THRESHOLD_B, 8192);
        g113_write_dword(A_THRESHOLD_A, 16384);
        if (thr >= 1884) ord <<= 3;
    }
    if (g113_read_dword(A_MODEL_ORDER) == ord) return;
    delta = ord - g113_read_dword(A_MODEL_ORDER);
    g113_write_dword(A_MODEL_ORDER, g113_read_dword(A_MODEL_ORDER) + delta);
    tot = acb_m3();
    for (i = 0; i < 256; i++)
        g113_write_dword(A_MODEL_CELL + 8 * i, g113_read_dword(A_MODEL_CELL + 8 * i) + delta);

    acb_m3_w( tot + 256u * delta);
}

/* role: tpc_adjust (R26) - byte-model weight adjustment: sift the entry toward index 0
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing; adds 0x10
 *            to that symbol's weight and bubbles the entry toward index 0 of the ordered list (down to
 *            the model-cell base); the 2.00c eviction arm is the separate g200_sift_up, so the native's
 *            single tpc_adjust (bump + step-ring balance) is split across the two. */

static void g200_sift_down(u32 sym) {
    u32 lo = g113_read_dword(A_MODEL_HEAD + 4 * sym), hi, lw, hw;
    g113_write_dword(lo, g113_read_dword(lo) + 0x10);
    hi = lo - 8;
    for (;;) {
        lw = g113_read_dword(lo); hw = g113_read_dword(hi);
        if (lw <= hw) break;
        if (lo <= A_MODEL_CELL) break;
        g113_write_dword(lo, hw); g113_write_dword(hi, lw);
        {   u32 a2 = g113_read_dword(lo + 4), d2 = g113_read_dword(hi + 4);
            g113_write_dword(lo + 4, d2); g113_write_dword(hi + 4, a2);
            g113_write_dword(A_MODEL_HEAD + 4 * d2, lo);
            g113_write_dword(A_MODEL_HEAD + 4 * a2, hi);
        }
        lo -= 8; hi -= 8;
    }
}
/* role: tpc_adjust (R26) - byte-model weight adjustment: sift the entry toward the tail
 * interface: sym = the symbol evicted from the 363-entry evidence ring, whose byte-model weight is
 *            reduced [in]; returns nothing; subtracts 0x10 from that symbol's weight and bubbles the
 *            entry toward the tail of the ordered list; the 2.00c bump arm is the separate
 *            g200_sift_down. */
static void g200_sift_up(u32 sym) {
    u32 lo = g113_read_dword(A_MODEL_HEAD + 4 * sym), hi, lw, hw;
    g113_write_dword(lo, g113_read_dword(lo) - 0x10);
    hi = lo + 8;
    for (;;) {
        lw = g113_read_dword(lo); hw = g113_read_dword(hi);
        if (lw >= hw) break;

        if (hi >= 68704u) break;
        g113_write_dword(lo, hw); g113_write_dword(hi, lw);
        {   u32 a2 = g113_read_dword(lo + 4), d2 = g113_read_dword(hi + 4);
            g113_write_dword(lo + 4, d2); g113_write_dword(hi + 4, a2);
            g113_write_dword(A_MODEL_HEAD + 4 * d2, lo);
            g113_write_dword(A_MODEL_HEAD + 4 * a2, hi);
        }
        lo += 8; hi += 8;
    }
}
/* role: process_symbol (R4) - literal-byte coder: byte model, EWMA, threshold ladder
 * interface: symbol = literal byte to encode, or -1 to decode [in]; codepos_ptr = code bit
 *            cursor [in/out]; text_bitpos = text bit position of the byte being coded [in];
 *            returns the coded literal byte.
 *            NOTE: the parameter is named symbol rather than the twin's sym because this body
 *            declares a local `sym` of its own; a positional carry would make the two collide. */
static u32 g200_process_symbol(u32 symbol, u32 *codepos_ptr, u32 text_bitpos) {
    u32 tmp, ts, cnt, ptr, wp, hp;
    u32 saved1 = 0, saved2 = 0, nwalk = 0, sum = 0, tot_save, old_val, delta;
    u32 coder_ret, cl_sh, i, retired = 0, ctx;
    u8 nlanes, trip;

    /* R1 instrument: the model ENTRY, before anything is touched.  This is
     * the same program point as a native breakpoint at the model's first
     * instruction, so the two traces join by symbol ordinal. */
    g200_dump("entry", symbol, codepos_ptr, text_bitpos, 0, 0, 0);

    acb_decay_w( acb_evidence_decay() >> 1);

    tmp = (acb_derived_limit() >> 4) + 0x36u;
    ts = g113_read_dword(A_THRESHOLD_A) >> 0xb; ts++;
    ptr = g113_read_dword(A_THRESHOLD_B) >> 0xa; ptr++;
    cnt = g113_read_dword(A_THRESHOLD_C) >> 0x9; cnt++;
    wp = acb_threshold_d() >> 0x8; wp++;
    hp = acb_threshold_d() >> 0x3; hp++;
    tmp -= ts; tmp -= ptr; tmp -= cnt; tmp -= wp;
    tmp -= g113_log2_floor(hp);
    tmp -= (ts >> 1); tmp -= (ptr >> 1); tmp -= (cnt >> 1); tmp -= (wp >> 1);
    acb_m2_w( tmp);

    if ((s32)tmp <= 0) {
        acb_m2_w( 0);
        if ((s32)acb_derived_limit() <= 4) {
            acb_total_w( 0);
            g113_write_dword(A_THRESHOLD_C, 4096);
            g113_write_dword(A_THRESHOLD_B, 8192);
            g113_write_dword(A_THRESHOLD_A, 16384);
        }
    }

    g200_ladder();

    if ((s32)symbol >= 0) {
        hp = g113_read_dword(A_MODEL_HEAD + 4 * symbol);
        ts = g113_read_dword(hp);
        g113_write_dword(hp, 0);
        saved1 = ts;
        acb_m3_w( acb_m3() - ts);
    }
    if ((s32)symbol != (s32)g113_read_dword(A_NODEHD)) {
        tmp = g113_read_dword(A_NODEHD);
        if ((s32)tmp >= 0) {
            hp = g113_read_dword(A_MODEL_HEAD + 4 * tmp);
            ts = g113_read_dword(hp);
            g113_write_dword(hp, 0);
            saved2 = ts;
            acb_m3_w( acb_m3() - ts);
        }
    }

    nwalk = 0;
    if (acb_total() != 0) {
        ptr = A_NODEBASE;
        wp = 54616;
        trip = (u8)acb_total();

        retired = (u8)(acb_total() >> 8);
        do {
            tmp = g113_read_byte(wp + 4);
            if (tmp == symbol) {
                wp += 8;

                retired++;
                if (--trip) continue;
                break;
            }
            hp = g113_read_dword(A_SYMPTR + 4 * tmp);
            if (hp == 0) {
                g113_write_dword(A_SYMPTR + 4 * tmp, ptr);
                g113_write_byte(A_GEOM, (u8)tmp);
                g113_write_dword(ptr + 4, tmp);
                tmp = g113_read_dword(wp);
                if ((s32)acb_derived_limit() >= 0x13)
                    tmp = g200_ladder_hi(tmp, g113_read_byte(A_CTXBYTE + g113_read_dword(A_GEOM)));
                else
                    tmp = g200_ladder_lo(tmp, g113_read_byte(A_CTXBYTE + g113_read_dword(A_GEOM)));
                tmp += g113_read_dword(wp);
                tmp -= acb_evidence_decay();
                g113_write_dword(ptr, tmp);
                sum += tmp;
                ptr += 8;
            } else {
                tmp = g113_read_dword(wp);
                tmp -= acb_evidence_decay();
                g113_write_dword(hp, g113_read_dword(hp) + tmp);
                sum += tmp;

            }
            wp += 8;
            if (--trip) continue;
            break;
        } while (1);
        nwalk = (ptr - A_NODEBASE) >> 3;
        if (retired) acb_total_w( acb_total() - 1);
    }

    /* R1 instrument: the post-walk join.  nwalk, sum and cl_sh are the three
     * values the walk produces and the scale then consumes, so they are where
     * a transcription error shows up first. */
    g200_dump("walked", symbol, codepos_ptr, text_bitpos, nwalk, sum, 0);

    cl_sh = 0;
    if (nwalk != 0) {
        tmp = (u32)((u64)sum * (u64)acb_total());
        ts = tmp;
        tmp = acb_derived_limit();
        cnt = tmp >> 2;
        tmp += cnt;                                 /* c + c/4 */
        cnt = tmp;
        tmp <<= 2;
        tmp += cnt;                                 /* 5*(c + c/4) */
        cnt = acb_m2();
        cnt += cnt;
        cnt += acb_m2();
        tmp += cnt;
        tmp >>= 3;
        ptr = acb_total() - nwalk;

        {
            u64 pr = (u64)tmp * (u64)ptr;
            pr = pr * (u64)acb_m3();

            tmp = (u32)(pr >> 3);
        }
        tot_save = acb_m3();
        ptr = tmp;
        cnt = g113_read_dword(A_DEPTH) >> 5;
        cnt = g113_read_dword(51796 + 4 * cnt);
        ptr >>= (cnt & 31);
        tmp -= ptr;
        cnt = (0x30u - acb_m2()) >> 3;
        cnt -= 4;
        if ((s32)cnt >= 0) ptr >>= (cnt & 31);
        else               ptr <<= ((u32)(-(s32)cnt) & 31);
        tmp += ptr;
        ptr = g113_log2_floor(tmp);
        ptr -= 0x1f;
        ptr = (u32)(-(s32)ptr);
        cnt = g113_log2_floor(ts) + ptr;
        cl_sh = cnt & 31;                           /* the surviving low byte */

        ptr = 0;
        {   u64 v = (u64)tmp << cl_sh;
            if (ts == 0 || (v / ts) > 4294967295u) {
                /* the native divides here and traps on a zero divisor or a
                 * quotient overflow.  Refusing is the honest behaviour for a
                 * port: silently substituting a value would fabricate a
                 * stream.  nwalk!=0 normally implies sum!=0, so this is a
                 * guard, not an expected path. */
                g200_missing("0x9a88 div-by-zero/overflow in the scale", 39560);
            }
            acb_total_w( (u32)(v / ts));
        }

    {   u32 p = g113_read_dword(A_M0);
        tmp = g113_read_byte(p + 90636);
        tmp = A_SYMPTR + 4 * tmp;
        if (g113_read_dword(tmp) != 0) {
            tmp = g113_read_dword(tmp);
            ts = g113_read_dword(tmp);
            g113_write_dword(tmp, g113_read_dword(tmp) << 3);
            g113_write_dword(tmp, g113_read_dword(tmp) - ts);
            g113_write_dword(tmp, g113_read_dword(tmp) >> 2);      /* x7/4 */
        }
    }
    {   u32 p = g113_read_dword(A_M1);
        tmp = g113_read_byte(p + 90892);
        tmp = A_SYMPTR + 4 * tmp;
        if (g113_read_dword(tmp) != 0) {
            tmp = g113_read_dword(tmp);
            ts = g113_read_dword(tmp);
            g113_write_dword(tmp, g113_read_dword(tmp) << 1);
            g113_write_dword(tmp, g113_read_dword(tmp) + ts);
            g113_write_dword(tmp, g113_read_dword(tmp) >> 1);      /* x3/2 */
        }
    }

    nlanes = (u8)nwalk;
    {
        wp = 61528;
        ts = acb_total();
        if (acb_threshold_d() >= 1737) {
            do {
                wp += 8;
                tmp = g113_read_dword(wp);
                tmp = (u32)(((u64)tmp * (u64)ts) >> cl_sh);
                acb_m3_w( acb_m3() + tmp);
                ptr = g113_read_dword(wp + 4);
                hp = g113_read_dword(A_MODEL_HEAD + 4 * ptr);
                g113_write_dword(A_SYMPTR + 4 * ptr,
                          g113_read_dword(A_SYMPTR + 4 * ptr) - wp);
                ptr = g113_read_dword(hp);
                g113_write_dword(wp, ptr);
                tmp += ptr;
                g113_write_dword(hp, tmp);
            } while (--nlanes);
        } else if (g113_read_dword(A_LANE) == 0) {
            do {
                wp += 8;
                tmp = g113_read_dword(wp);
                tmp = (u32)(((u64)tmp * (u64)ts) >> cl_sh);
                acb_m3_w( acb_m3() + tmp);
                ptr = g113_read_dword(wp + 4);
                g113_write_byte(A_GEOM, (u8)ptr);
                hp = g113_read_dword(A_MODEL_HEAD + 4 * ptr);
                g113_write_dword(A_SYMPTR + 4 * ptr,
                          g113_read_dword(A_SYMPTR + 4 * ptr) - wp);
                ptr = g113_read_dword(hp);
                g113_write_dword(wp, ptr);
                tmp += ptr;
                ptr >>= 2;
                tmp += ptr;
                acb_m3_w( acb_m3() + ptr);
                ptr = g113_read_byte(A_CTXBYTE + g113_read_dword(A_GEOM)) << 6;
                tmp += ptr;
                acb_m3_w( acb_m3() + ptr);
                g113_write_dword(hp, tmp);
            } while (--nlanes);
        } else {
            do {
                wp += 8;
                tmp = g113_read_dword(wp);
                tmp = (u32)(((u64)tmp * (u64)ts) >> cl_sh);
                acb_m3_w( acb_m3() + tmp);
                ptr = g113_read_dword(wp + 4);
                g113_write_byte(A_GEOM, (u8)ptr);
                hp = g113_read_dword(A_MODEL_HEAD + 4 * ptr);
                g113_write_dword(A_SYMPTR + 4 * ptr,
                          g113_read_dword(A_SYMPTR + 4 * ptr) - wp);
                ptr = g113_read_dword(hp);
                g113_write_dword(wp, ptr);
                tmp += ptr;
                ptr = g113_read_byte(A_CTXBYTE + g113_read_dword(A_GEOM)) << 6;
                tmp += ptr;
                acb_m3_w( acb_m3() + ptr);
                g113_write_dword(hp, tmp);
            } while (--nlanes);
        }
    }   /* the weight pass block */
    }

    old_val = *codepos_ptr;
    if (acb_mode() != 0) {
        u32 sym = g113_read_byte((text_bitpos >> 3) + A_WALKPOS);

        coder_ret = g200_range_step(acb_m3(), codepos_ptr, sym, A_MODEL_CELL);
    } else {
        coder_ret = g200_range_step(acb_m3(), codepos_ptr, 4294967295u, A_MODEL_CELL);
    }

    delta = *codepos_ptr - old_val;
    {   u32 e = delta << 8;
        u32 o;
        o = acb_threshold_d();  acb_thrd_w(  (((o << 8) + e) - o) >> 8); e <<= 1;
        o = g113_read_dword(A_THRESHOLD_C);  g113_write_dword(A_THRESHOLD_C,  (((o << 9) + e) - o) >> 9); e <<= 1;
        o = g113_read_dword(A_THRESHOLD_B);  g113_write_dword(A_THRESHOLD_B,  (((o << 10) + e) - o) >> 10); e <<= 1;
        o = g113_read_dword(A_THRESHOLD_A);  g113_write_dword(A_THRESHOLD_A,  (((o << 11) + e) - o) >> 11);
    }

    if (nwalk) {
        u32 base = A_NODEBASE;
        acb_m3_w( tot_save);
        for (i = 0; i < nwalk; i++) {
            u32 sy = g113_read_dword(base + 8 * i + 4);
            u32 w  = g113_read_dword(base + 8 * i);
            u32 pt = g113_read_dword(A_MODEL_HEAD + 4 * sy);
            g113_write_dword(pt, w);
        }
    }

    if ((s32)symbol >= 0) {
        hp = g113_read_dword(A_MODEL_HEAD + 4 * symbol);
        g113_write_dword(hp, saved1);
        acb_m3_w( acb_m3() + saved1);
    }
    if ((s32)symbol != (s32)g113_read_dword(A_NODEHD)) {
        tmp = g113_read_dword(A_NODEHD);
        if ((s32)tmp >= 0) {
            hp = g113_read_dword(A_MODEL_HEAD + 4 * tmp);
            g113_write_dword(hp, saved2);
            acb_m3_w( acb_m3() + saved2);
        }
    }

    g113_write_byte((text_bitpos >> 3) + A_WALKPOS, (u8)coder_ret);

    ctx = (g113_read_dword(A_GEOM) & 4294967040u) | (u32)(u8)coder_ret;
    {   if (g113_read_byte(A_CTXBYTE + ctx) != 0xff) {
            g113_write_dword(A_LANE, g113_read_dword(A_LANE) + 1);
            if (g113_read_byte(A_CTXBYTE + ctx) == 0)
                g113_write_dword(A_LANE, 0);
            g113_write_byte(A_CTXBYTE + ctx,
                     (u8)(g113_read_byte(A_CTXBYTE + ctx) + 1));
        }
    }

    {   u32 oldi = g113_read_dword(A_CTXIDX);
        u32 ni = (oldi + 1) & 1023;

        u32 *p = (u32 *)(g113_mem + g113_read_dword(A_CTXBASE) + 4 * oldi);
        u32 oldsym = *p;
        *p = ctx;
        g113_write_dword(A_CTXIDX, ni);
        if ((s32)oldsym >= 0 && g113_read_byte(A_CTXBYTE + oldsym) != 0)
            g113_write_byte(A_CTXBYTE + oldsym,
                     (u8)(g113_read_byte(A_CTXBYTE + oldsym) - 1));
    }

    g113_write_dword(A_CLOCK, g113_read_dword(A_CLOCK) - 1);
    if (g113_read_dword(A_CLOCK) != 0) {
        u32 oldi = g113_read_dword(A_EVIDX);
        u32 ni = oldi + 1; if (ni == 363) ni = 0;

        u32 *p = (u32 *)(g113_mem + g113_read_dword(A_ARENA1) + 4 * oldi);
        u32 oldsym = *p;
        *p = coder_ret;
        g113_write_dword(A_EVIDX, ni);
        g113_write_dword(g113_read_dword(A_MODEL_HEAD + 4 * coder_ret),
                  g113_read_dword(g113_read_dword(A_MODEL_HEAD + 4 * coder_ret)) + 0x10);
        if ((s32)oldsym >= 0)
            g113_write_dword(g113_read_dword(A_MODEL_HEAD + 4 * oldsym),
                      g113_read_dword(g113_read_dword(A_MODEL_HEAD + 4 * oldsym)) - 0x10);
        else
            acb_m3_w( acb_m3() + 0x10);
    } else {

        g113_write_byte(A_CLOCK, (u8)((acb_threshold_d() >> 8) & 0xff) + 1);
        g200_sift_down(coder_ret);
        {   u32 oldi = g113_read_dword(A_EVIDX);
            u32 ni = oldi + 1; if (ni == 363) ni = 0;

        u32 *p = (u32 *)(g113_mem + g113_read_dword(A_ARENA1) + 4 * oldi);
            u32 oldsym = *p;
            *p = coder_ret;
            g113_write_dword(A_EVIDX, ni);
            if ((s32)oldsym >= 0) g200_sift_up(oldsym);
            else acb_m3_w( acb_m3() + 0x10);
        }
    }
    return coder_ret;
}

/* role: (unlisted) coder scale - 2^32-straddle-safe (range+1)*cum/tot quotient
 * interface: range = the coder range [in]; cum = the cumulative count [in]; total = the model
 *            total [in]; returns floor((range+1)*cum/total) computed in u64, with the 2^32
 *            straddle case (range+1 == 0) taken as (cum<<32)/total, 0 when cum == total. */

static u32 g200_q(u32 range, u32 cum, u32 total) {
    if (range + 1u != 0u)                        /* the common case */
        return (u32)(((u64)(range + 1u) * (u64)cum) / (u64)total);
    if (cum == total) return 0;                       /* the div is skipped */

    return (u32)(((u64)cum << 32) / (u64)total);
}

/* role: (unlisted) model probe - find the encode-direction entry of a symbol, with its cumulative count
 * interface: sym = the literal byte whose entry is wanted [in]; base = flat-image byte offset of
 *            the entry-table base [in]; cum_out = out slot for the cumulative count below the
 *            entry [out]; returns the flat-image byte offset of the matching entry; the scan runs
 *            over 8-entry groups and never returns if the symbol is absent. */

static u32 g200_probe(u32 sym, u32 base, u32 *cum_out) {
    u32 cum = 0, i, g;
    for (g = 0; ; g++) {
        u32 p = base + 0x40u * g;
        for (i = 0; i < 8; i++) {
            if (g113_read_dword(p + 8 * i + 4) == sym) { *cum_out = cum; return p + 8 * i; }
            cum += g113_read_dword(p + 8 * i);
        }
    }
}
/* role: (unlisted) model probe - find the decode-direction entry where the running sum passes q
 * interface: quotient = the scaled value being located [in]; base = flat-image byte offset of the
 *            entry-table base [in]; cum_out = out slot for the running cumulative count at the
 *            landed entry [out]; returns the flat-image byte offset of the first entry whose
 *            running sum exceeds quotient. */

static u32 g200_probe_dec(u32 quotient, u32 base, u32 *cum_out) {
    u32 cum = 0, i, g;
    for (g = 0; ; g++) {
        u32 p = base + 0x40u * g;
        for (i = 0; i < 8; i++) {
            cum += g113_read_dword(p + 8 * i);
            if (cum > quotient) { *cum_out = cum; return p + 8 * i; }
        }
    }
}

/* -- g200 coder core: range step + symbol coders (200c) --------------------- */
/* role: range_step (R5) - one arithmetic-coder step from the model table
 * interface: model_total = model total weight [in]; codepos_out = pointer to the code bit cursor
 *            [in/out]; symbol = symbol to encode (>= 0) or -1 to decode [in]; table = pointer to
 *            the interleaved {weight, value} model table [in]; returns the value field of the
 *            selected entry (the coded symbol).  NOTE: the total-weight parameter is named
 *            model_total here because this function declares a local `total` = cum + entry.weight. */
static u32 g200_range_step(u32 model_total, u32 *codepos_out, u32 symbol, u32 table) {
    u32 bitpos = *codepos_out, range, entry, cum, acc, q, carry_bit;
    if (model_total == 0) g200_missing("0x93fc tot==0", 37884);
    T200("CODER", "from=%s tot=%08x sym=%08x live_entry_count=%08x slot=%08x " T200_CELLS,
         g200_trace_from, model_total, symbol, table,
         (u32)((const u8 *)codepos_out - g113_mem), T200_CELLARGS);

    range = acb_range_high() - acb_range_low();
    if ((model_total << 1) > range) {
        bitpos    = g200_range_renormalize(bitpos);
        range = 4294967295u;
    }

    if ((s32)symbol >= 0) {
        cum = 0;
        entry = g200_probe(symbol, table, &cum);
        acb_hi_w( acb_range_low() + g200_q(range, cum + g113_read_dword(entry), model_total) - 1);
        acb_lo_w( acb_range_low() + g200_q(range, cum, model_total));
    } else {
        u32 n = acb_renorm_count();
        acc = g113_read_dword(A_ACC);
        {   u32 cur = bitpos + n, bits = 0x21u - n;
            for (;;) {
                bits--;
                if (bits == 0) break;
                carry_bit = g113_bit_test(A_BITBUF, cur);
                acc = g113_rotate_left_carry(acc, 1, &carry_bit);
                cur++;
            }
            n = bits;                                   /* always 0 here */
        }
        g113_write_dword(A_ACC, acc);
        acb_sbt_w( n);
        acc -= acb_range_low();

        {

            u32 d  = acc;
            u32 hi, lo, carry_bit, t;
            if (d == 4294967295u) {

                hi = model_total; lo = 0u; carry_bit = ((u32)(d + acb_range_low()) < acb_range_low()) ? 1u : 0u;
            } else {

                u32 dd = d + 1u;
                u64 m = (u64)dd * (u64)model_total;
                hi = (u32)(m >> 32); lo = (u32)m;
                carry_bit = hi ? 1u : 0u;
            }
            t = lo - 1u - carry_bit;
            if (t > lo) hi -= 1u;

            {   u32 div_ = range + 1u;
                q = (div_ == 0u) ? hi
                                 : (u32)(((u64)hi << 32 | (u64)t) / (u64)div_);
            }
        }
        cum = 0;
        entry = g200_probe_dec(q, table, &cum);      /* cum = cum_AFTER */

        acb_hi_w( acb_range_low() + g200_q(range, cum, model_total) - 1);              /* AFTER */
        acb_lo_w( acb_range_low() + g200_q(range, cum - g113_read_dword(entry), model_total)); /* BEFORE */
    }

    {   u32 n = 0x20, ts = acb_range_high(), ent = acb_range_high();
        u32 ptr;

        ts ^= acb_range_low();
        if (!(ts & 2147483648u)) {

            ptr = acb_range_low();
            for (;;) {
                if (ptr & 2147483648u) g113_bit_toggle(A_BITBUF, bitpos);
                n--;
                bitpos++;
                ptr += ptr;
                ent += ent; ent++;
                ts += ts;
                if (ts & 2147483648u) break;
            }
            acb_lo_w( ptr);
            acb_hi_w( ent);
        }
        acb_sbt_w( n);
    }

    *codepos_out = bitpos;
    return g113_read_dword(entry + 4);
}

/* -- g200 model emit + tree walks (funnel/leaf/context) (200c) -------------- */
/* role: funnel_epilogue (R17) - funnel exhausted entry: the common tail, not an entry point
 * interface: no parameters; returns nothing.  Sets the walk-list used-slot count (0x14864) to the full slot
 *            capacity of the selected tier (0xD790) so the walk stops at once, and raises the C-level abort
 *            mirror - the shared tail the funnel scan jumps to when its slot budget is exhausted. */

static void g200_funnel_epilogue(void) {
    acb_total_w( g113_read_dword(A_DEPTH));
    g200_walk_unwind();
}

/* role: emit_funnel_slot_enc (R13) - write one funnel slot, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: buf = funnel row pointer, advanced by 8 and returned [in/out]; marker = the row marker dword
 *            written at buf [in]; value = the row value dword written at buf+stride [in]; budget =
 *            remaining row budget cell, decremented - reaching 0 runs the funnel epilogue [in/out];
 *            stride = byte distance from the marker dword to the value dword [in]; returns the advanced
 *            row pointer.
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.13b dedup twin (g113_emit_funnel_slot_dec:
 *            slot, budget, marker, value, window_base); this is the R13 no-dedup arm and carries no
 *            window base. */

/* was g200_emit */
static u32 g200_emit_funnel_slot_enc(u32 buf, u32 marker, u32 value, u32 *budget, u32 stride) {
    g113_write_dword(buf, marker);
    g113_write_dword(buf + stride, value);
    buf += 8;
    if (--(*budget) == 0) g200_funnel_epilogue();
    return buf;
}

/* role: collect_leaf_rows_enc (R11) - in-order DFS of the funnel, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; buf = funnel write
 *            cursor [in/out]; marker = the row marker dword [in]; budget = remaining row budget cell
 *            [in/out]; stride = the byte distance from a node's key to its value [in]; returns
 *            the advanced funnel write cursor. */
static u32 g200_collect_leaf_rows_enc(u32 node, u32 buf, u32 marker, u32 *budget, u32 stride) {
    u32 n, c, l, r;
    if (g200_ctx_aborted) return buf;
    n = node;
    l = g113_read_dword(n);
    if ((s32)l <= 0) {
        buf = g200_emit_funnel_slot_enc(buf, marker, l, budget, stride);
        if (g200_ctx_aborted) return buf;
    } else {
        c = l;
        l = g113_read_dword(c);
        if ((s32)l <= 0) {
            buf = g200_emit_funnel_slot_enc(buf, marker, l, budget, stride);
            if (g200_ctx_aborted) return buf;
            r = g113_read_dword(c + stride);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c)
                    buf = g200_emit_funnel_slot_enc(buf, marker, r, budget, stride);
                if (g200_ctx_aborted) return buf;
            } else {
                buf = g200_collect_leaf_rows_enc(r, buf, marker, budget, stride);
                if (g200_ctx_aborted) return buf;
            }
        } else {
            buf = g200_collect_leaf_rows_enc(l, buf, marker, budget, stride);
            if (g200_ctx_aborted) return buf;
            r = g113_read_dword(c + stride);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c)
                    buf = g200_emit_funnel_slot_enc(buf, marker, r, budget, stride);
                if (g200_ctx_aborted) return buf;
            } else {
                buf = g200_collect_leaf_rows_enc(r, buf, marker, budget, stride);
                if (g200_ctx_aborted) return buf;
            }
        }
    }
    r = g113_read_dword(n + stride);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(n) > (s32)n)
            buf = g200_emit_funnel_slot_enc(buf, marker, r, budget, stride);
        return buf;
    }
    c = r;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        buf = g200_emit_funnel_slot_enc(buf, marker, l, budget, stride);
        if (g200_ctx_aborted) return buf;
        r = g113_read_dword(c + stride);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(c) > (s32)c)
                buf = g200_emit_funnel_slot_enc(buf, marker, r, budget, stride);
        } else {
            buf = g200_collect_leaf_rows_enc(r, buf, marker, budget, stride);
        }
        return buf;
    }
    buf = g200_collect_leaf_rows_enc(l, buf, marker, budget, stride);
    if (g200_ctx_aborted) return buf;
    r = g113_read_dword(c + stride);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(c) > (s32)c)
            buf = g200_emit_funnel_slot_enc(buf, marker, r, budget, stride);
    } else {
        buf = g200_collect_leaf_rows_enc(r, buf, marker, budget, stride);
    }
    return buf;
}

/* role: emit_funnel_slot_dec (R12) - write one funnel slot with byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: buf = funnel row pointer, advanced by 8 and returned - or returned UNCHANGED when the row
 *            is deduped away [in/out]; marker = the row marker dword written at buf when the row survives
 *            the dedup test [in]; value = the row value dword written at buf+4, the index into the
 *            text window for the dedup test [in]; budget = remaining row budget cell, decremented -
 *            reaching 0 runs the funnel epilogue [in/out]; window_base = flat-image byte base of the text
 *            window, read to dedup the row [in]; returns the (possibly unadvanced) row pointer.
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.17a dedup twin
 *            (g117_emit_funnel_slot_dec: slot, budget, marker, value, window_base). */

/* was g200_emit_dec */
static u32 g200_emit_funnel_slot_dec(u32 buf, u32 marker, u32 value, u32 *budget,
                         u32 window_base) {
    g113_write_dword(buf + 4, value);
    if (g113_read_byte(((0u - value) >> 3) + window_base) == g113_read_dword(A_NODEHD))
        return buf;
    g113_write_dword(buf, marker);
    buf += 8;
    if (--(*budget) == 0) g200_funnel_epilogue();
    return buf;
}
/* role: collect_leaf_rows (R10) - in-order DFS of the funnel with byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node = flat-image byte offset of the funnel subtree root [in]; buf = funnel write cursor
 *            [in/out]; marker = the row marker dword [in]; budget = remaining row budget cell [in/out];
 *            window_base = flat-image byte base of the text window the dedup test reads [in]; returns the
 *            advanced funnel write cursor (R10).
 *            NOTE: the SOURCE ARGUMENT ORDER differs from the 1.23c twin (g123_collect_leaf_rows:
 *            node, window_base, slot, budget, marker), so this record is authored in 2.00c order. */
static u32 g200_collect_leaf_rows(u32 node, u32 buf, u32 marker, u32 *budget, u32 window_base) {
    u32 n, c, l, r;
    if (g200_ctx_aborted) return buf;
    n = node;
    l = g113_read_dword(n);
    if ((s32)l <= 0) {
        buf = g200_emit_funnel_slot_dec(buf, marker, l, budget, window_base);
        if (g200_ctx_aborted) return buf;
    } else {
        c = l;
        l = g113_read_dword(c);
        if ((s32)l <= 0) {
            buf = g200_emit_funnel_slot_dec(buf, marker, l, budget, window_base);
            if (g200_ctx_aborted) return buf;
            r = g113_read_dword(c + 4);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c)
                    buf = g200_emit_funnel_slot_dec(buf, marker, r, budget, window_base);
                if (g200_ctx_aborted) return buf;
            } else {
                buf = g200_collect_leaf_rows(r, buf, marker, budget, window_base);
                if (g200_ctx_aborted) return buf;
            }
        } else {
            buf = g200_collect_leaf_rows(l, buf, marker, budget, window_base);
            if (g200_ctx_aborted) return buf;
            r = g113_read_dword(c + 4);
            if ((s32)r <= 0) {
                if ((s32)g113_read_dword(c) > (s32)c)
                    buf = g200_emit_funnel_slot_dec(buf, marker, r, budget, window_base);
                if (g200_ctx_aborted) return buf;
            } else {
                buf = g200_collect_leaf_rows(r, buf, marker, budget, window_base);
                if (g200_ctx_aborted) return buf;
            }
        }
    }
    r = g113_read_dword(n + 4);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(n) > (s32)n)
            buf = g200_emit_funnel_slot_dec(buf, marker, r, budget, window_base);
        return buf;
    }
    c = r;
    l = g113_read_dword(c);
    if ((s32)l <= 0) {
        buf = g200_emit_funnel_slot_dec(buf, marker, l, budget, window_base);
        if (g200_ctx_aborted) return buf;
        r = g113_read_dword(c + 4);
        if ((s32)r <= 0) {
            if ((s32)g113_read_dword(c) > (s32)c)
                buf = g200_emit_funnel_slot_dec(buf, marker, r, budget, window_base);
        } else {
            buf = g200_collect_leaf_rows(r, buf, marker, budget, window_base);
        }
        return buf;
    }
    buf = g200_collect_leaf_rows(l, buf, marker, budget, window_base);
    if (g200_ctx_aborted) return buf;
    r = g113_read_dword(c + 4);
    if ((s32)r <= 0) {
        if ((s32)g113_read_dword(c) > (s32)c)
            buf = g200_emit_funnel_slot_dec(buf, marker, r, budget, window_base);
    } else {
        buf = g200_collect_leaf_rows(r, buf, marker, budget, window_base);
    }
    return buf;
}

/* ---- not-yet-transcribed kernel functions ------------------------------- *
 * Each one aborts LOUDLY.  A silent stub that returns 0 would let the port
 * emit a plausible-but-wrong stream, which is the failure mode this project
 * has already been bitten by (the "green on the whole corpus" lesson).      */
#define G200_MISSING(name, addr) \
    static void name(void) { g200_missing(#name, addr); }

static void g200_trie_rebuild_from_bitmap(void);
static void g200_collect_context_rows(u32 root);
static void g200_collect_context_rows_enc(u32 root);
static void g200_trie_insert_range(u32 len, u32 bitpos);
static u32 g200_ctx_encode_decode(u32 *bit_cursor, u32 *psym0, u32 bitpos);

/* -- g200 engine: main loop, walk, session (200c) --------------------------- */
/* role: walk_frame_save (R15) - frame save for the unwinder (no-op in the port)
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */
static void g200_frame_save(void) { (void)0; }

/* role: main_loop (R2) - the 2.00c engine walk loop (dispatch + per-symbol step)
 * interface: codepos_ptr = code bit cursor [in/out]; total_bits = total input text bits (the
 *            progress denominator) [in]; text_bitpos = text bit position to start the walk
 *            loop at [in]; returns the finished text bit position. */
static u32 g200_main_loop(u32 *codepos_ptr, u32 total_bits, u32 text_bitpos) {
    u32 sym0 = 4294967295u, outbits = 0, acc, matchlen, n;
    (void)total_bits;
    acc = *codepos_ptr;

    for (;;) {
        if (g200_ctx_aborted) { g200_ctx_aborted = 0; continue; }
        if (text_bitpos >= acb_bitlim()) {
            *codepos_ptr = acc;
            g113_write_dword(A_LOTOT, g113_read_dword(A_LOTOT) + (outbits << 3));
            return text_bitpos;
        }
        T200("DISP", "bitpos=%08x sym0=%08x outbits=%08x " T200_CELLS,
             text_bitpos, sym0, outbits, T200_CELLARGS);
        g113_write_dword(A_NODEHD, sym0);
        g113_write_dword(A_SAVEPOS, text_bitpos);
        g113_write_dword(A_WALK, 0);
        acb_total_w( 0);
        acb_decay_w( 0);
        acb_walksh_w( 4);
        acb_walkbase_w(
            (u32)((((u64)g113_log2_floor(acb_tailidx() + 4) * 276) >> 9)));
        if ((s32)sym0 >= 0) {
            g200_frame_save();
            T200("WALKA", "root=%08x " T200_CELLS, g113_read_dword(A_TRIESTART), T200_CELLARGS);
            g200_collect_context_rows(A_TRIESTART);
        } else {
            g200_frame_save();
            T200("WALKB", "root=%08x " T200_CELLS, g113_read_dword(A_TRIESTART), T200_CELLARGS);
            g200_collect_context_rows_enc(A_TRIESTART);
        }

        n = acb_total();

        if ((s32)(n - 1) > 0)
            acb_decay_w( g113_read_dword(54616 + 8 * (n - 1)) >> 2);

        n = acb_total();
        if ((s32)n >= 2) {
            u32 wp = 54624;
            n--;
            while (g113_read_dword(54616) == g113_read_dword(wp)) {
                u32 b = g113_read_dword(54620), c = g113_read_dword(wp + 4);
                if (!((s32)b < (s32)c)) {
                    g113_write_dword(54620, c);
                    g113_write_dword(wp + 4, b);
                }
                wp += 8;
                if (--n) continue;
                break;
            }
        }

        T200("DCALL", "bitpos=%08x " T200_CELLS, text_bitpos, T200_CELLARGS);
        T200_FROM("8e58");
        matchlen = g200_ctx_encode_decode(&acc, &sym0, text_bitpos);
        T200("DCALLR", "matchlen=%08x sym0=%08x " T200_CELLS,
             matchlen, sym0, T200_CELLARGS);
        if (matchlen != 0) {
            u8 lit = g113_read_byte((text_bitpos >> 3) + A_WALKPOS);
            g113_write_byte(g113_read_dword(A_M0) + 90636, lit);
            g113_write_byte(g113_read_dword(A_M1) + 90892, lit);

            if ((s32)sym0 >= 0 || acb_derived_limit() < 0x2a) {
                g200_trie_insert_range(matchlen, text_bitpos);
            }
            outbits += matchlen;
            text_bitpos += matchlen << 3;
        } else {
            T200("DBYTE", "sym0=%08x bitpos=%08x " T200_CELLS,
                 sym0, text_bitpos, T200_CELLARGS);
            T200_FROM("96c8");
            u8 sym = (u8)g200_process_symbol(sym0, &acc, text_bitpos);
            g113_write_byte(g113_read_dword(A_M0) + 90636, sym);
            g113_write_byte(g113_read_dword(A_M1) + 90892, sym);

            if ((s32)g113_read_dword(A_NODELEN) <= 0) {
                u32 reach = (u32)(-(s32)(acb_startcur() - text_bitpos));
                u32 lim = g113_log2_floor(acb_triecnt() + 0x20) << 6;
                u32 *node = (u32 *)(g113_mem + g113_read_dword(A_NODECUR));
                if (reach > lim) {
                    if (text_bitpos + g113_read_dword(A_NODELEN) >= 2048u) {
                        u32 e = text_bitpos >> 3;
                        g113_btc32(A_ARENA, e);
                        node[0] = (u32)(-(s32)((u32)e << 3));
                        acb_tailidx_w( acb_tailidx() + 1);
                    }
                } else {
                    u32 e = text_bitpos >> 3;
                    u32 *p;
                    g113_btc32(A_ARENA, e);
                    e = (u32)(-(s32)((u32)e << 3));
                    p = (u32 *)(g113_mem + acb_root());
                    p[0] = e; p[1] = e;
                    node[0] = acb_root();
                    /* the trie body OFFSET, never a host pointer: the native is 32-bit and every
 * address it handles is an offset into its own image, and the port models
 * that same space as g113_mem + OFFSET.  A host pointer stored here poisons
 * the emulated space - A_TRIESTART ends up holding a host address, the
 * walkers descend with it as a NODE, and the first
 * g113_read_dword(node + (bit ? 0 : 4)) reads outside g113_mem.  That is the bug
 * that produced the SIGSEGV in g200_ctx_encode_decode, via a garbage free-list node. */
                    acb_root_w( acb_root() + 8);
                    acb_triecnt_w( acb_triecnt() + 1);

                    if ((s32)g113_read_dword(g113_read_dword(A_NODECUR) ^ 4) > 0)
                        acb_tailidx_w( acb_tailidx() + 1);
                }
            }
            sym0 = 4294967295u;
            if (text_bitpos < acb_bitlim()) {
                text_bitpos += 8;
                outbits++;
            }
        }

        {   u32 e = text_bitpos >> 3;
            u32 v = g113_read_byte(e + A_WALKPOS - 1);
            g113_write_dword(A_M0, v);
            if (e - 1 != 0) v = g113_read_byte((e - 1) + A_WALKPOS - 1);
            g113_write_dword(A_M1, v);
        }

        if (acc >= 65536u) {
            acc = g200_code_chunk_transfer(acc);
            g113_write_dword(A_LOCNT, g113_read_dword(A_LOCNT) + 65536);
        }

        if ((outbits & 2047u) == 0 && g113_read_dword(A_PROGRESS) != 0) {
            g113_engine_vprintf(51808,
                ((g113_read_dword(A_LOTOT) - g113_read_dword(A_OUTEND)) >> 3) + outbits);
        }
    }
}

/* role: (unlisted) bit helper - test one bit at a flat-image offset
 * interface: bitmap = flat-image byte offset of the bit string base [in]; bitnum = bit index,
 *            WORD-SCALED as the native memory-form bit test does it
 *            (word = bitmap + 4*(bitnum>>5), bit = bitnum&31) [in]; returns the bit value 0/1.
 * This is the C extraction of the SINGLE native `bt dword [0xe6e6f0], ecx` at 0x8319 inside
 * trie_rebuild_from_bitmap (measured: `mov ecx,eax / shr ecx,3 / 0fa3 0d f0e6e600`), i.e. the
 * register holds pos>>3 and the CPU applies the implicit 4*(index/32) scaling.  Same defect and
 * same fix as g113_btc32 above.  This is the READ side, and it is reached on the primed path:
 * acb200_ctx_carry's 0x736b call runs the trie rebuild FROM the loaded bitmap, so an aliasing
 * read here corrupts every chained member's model.  The 1.13b twin g113_bit_test32 carried the
 * pre-fix body with ZERO call sites; it was dead and has been dropped from this tree. */
static int g200_bit_test(u32 bitmap, u32 bitnum) {
    u32 w, off = bitmap + 4u * (bitnum >> 5);
    memcpy(&w, g113_mem + off, 4);
    return (int)((w >> (bitnum & 31u)) & 1u);
}
/* role: (unlisted) trie walk - descend one trie level per symbol slice, return slot + value
 * interface: node = trie node offset to descend from [in]; bitpos = text bit position of the
 *            symbol slice to consume [in]; pslot = out slot for the trie slot the walk lands on
 *            [out]; pval = out slot for the slice value found there [out]; pbudget = in/out bit
 *            budget, consumed by the descent [in/out]; returns nothing; walks one bit per step,
 *            following the text window, until the budget is spent. */
static void g200_descend(u32 node, u32 bitpos, u32 *pslot, u32 *pval,
                         u32 *pbudget) {
    u32 wcur = (bitpos >> 3) + A_WALKPOS;
    u32 winb;
    wcur--;
    winb = g113_read_byte(wcur);

    u32 budget = bitpos, nd = node, prev, step, bit, done = 0;

    while ((s32)budget > 0) {
        for (step = 1; step <= 8; step++) {
            bit = (winb >> 7) & 1u;
            winb = (u8)(winb << 1);
            prev = nd;
            nd = g113_read_dword(nd + (bit ? 0u : 4u));

            if ((s32)nd <= 0) {
                *pval  = nd;                    /* the leaf stamp */

                *pslot = prev + (bit ? 0u : 4u);
                budget -= step;
                done = 1;
                break;
            }
        }
        if (done) break;
        wcur--;
        winb = g113_read_byte(wcur);
        budget -= 8;
    }
    if (!done) { *pval = g113_read_dword(nd); *pslot = nd; }
    *pbudget = budget;
}

/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap (once per session)
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked. */

static void g200_trie_rebuild_from_bitmap(void) {
    u32 pos = 0;
    for (;;) {
        u32 slot = 0, val = 0, budget = 0, lim, reach;
        pos += 8;
        if (pos >= acb_outpos()) break;
        if (!g200_bit_test(A_ARENA, pos >> 3)) continue;
        g200_descend(A_TRIESTART, pos, &slot, &val, &budget);
        reach = pos - budget;
        lim = g113_log2_floor(acb_triecnt() + 0x20) << 6;
        if (reach <= lim) {
            if ((s32)val <= 0) {
                u32 *p = (u32 *)(g113_mem + acb_root());
                p[0] = (u32)(-(s32)pos);
                p[1] = (u32)(-(s32)pos);
                g113_write_dword(slot, acb_root());
                acb_root_w( acb_root() + 8);
                acb_triecnt_w( acb_triecnt() + 1);
                if ((s32)g113_read_dword(slot ^ 4) > 0)
                    acb_tailidx_w( acb_tailidx() + 1);
            }
        } else {
            if ((s32)val <= 0) {
                if (pos + val >= 2048u) {
                    g113_write_dword(slot, (u32)(-(s32)pos));
                    acb_tailidx_w( acb_tailidx() + 1);
                }
            }
        }
    }
}

/* role: trie_insert_range (R23) - insert over a position range (match extender)
 * interface: run_len = the run length bounding the insert loop [in]; text_bitpos = text bit
 *            position base of the first insert, +8 per step [in]; returns nothing; extends the
 *            trie over the range.  The walk depth is the derived local
 *            iters = min(bsr(run_len + run_len/2 + 1) + 1, run_len).
 *            (R23; native 0x84ec, two args [ebp+8]=A [ebp+0xc]=B). */

static void g200_trie_insert_range(u32 run_len, u32 text_bitpos) {
    u32 cnt, bs, base, cur, node, slot, val, scanleft;

    cnt = g113_log2_floor(run_len + (run_len >> 1) + 1) + 1;
    if (cnt > run_len) cnt = run_len;
    bs   = text_bitpos;
    base = bs;
    cur  = acb_startcur();
    node = g113_read_dword(A_NODECUR);
    slot = node;
    val  = g113_read_dword(A_NODELEN);

    scanleft = cur;

    for (;;) {

        {   u32 reach = base - scanleft;
            u32 lim = g113_log2_floor(acb_triecnt() + 0x20) << 6;
            if (reach <= lim) {
                if ((s32)val <= 0) {
                    u32 e = base >> 3;
                    u32 *p;
                    g113_btc32(A_ARENA, e);
                    e = (u32)(-(s32)((u32)e << 3));
                    p = (u32 *)(g113_mem + acb_root());
                    p[0] = e; p[1] = e;
                    g113_write_dword(slot, acb_root());
                    acb_root_w( acb_root() + 8);
                    acb_triecnt_w( acb_triecnt() + 1);
                    if ((s32)g113_read_dword(slot ^ 4) > 0)
                        acb_tailidx_w( acb_tailidx() + 1);
                }
            } else {
                if ((s32)val <= 0) {
                    u32 e = base;
                    if (e + val >= 2048u) {
                        e >>= 3;
                        g113_btc32(A_ARENA, e);
                        e = (u32)(-(s32)((u32)e << 3));
                        g113_write_dword(slot, e);
                        acb_tailidx_w( acb_tailidx() + 1);
                    }
                }
            }
        }
        if (--cnt == 0) break;
        cur = base + 8;
        base = cur;
        node = A_TRIESTART;
        g200_descend(node, cur, &slot, &val, &scanleft);
        node = slot;
    }
}

/* role: ctx_encode_decode (R3) - match-length symbol coder (funnel, transient, LCP, rollback)
 * interface: codepos_out = code bit cursor [in/out]; symbol_out = out slot for the match
 *            length written by the run helper [out]; text_bitpos = current text bit position
 *            [in]; returns the coded match length (0 means a literal byte follows). */

static u32 g200_ctx_encode_decode(u32 *codepos_out, u32 *symbol_out, u32 text_bitpos) {
    u32 base_saved, headp, nlanes, lane_dw, nch;
    u32 limit, acc, matches, freelist, d, sh, i, unit, coder_ret, weight;
    u32 total_saved = 0;

    d = text_bitpos >> 3;

    g113_write_dword(A_GEOM, d ? (g113_read_byte((d - 1) + A_WALKPOS) << 8) : 0u);
    nlanes = acb_total();

    nch = (u8)nlanes;
    if (nlanes == 0) {
        *symbol_out = 4294967295u;
        acb_derived_w( 0);
        g113_write_dword(A_LANE, 0);
        g113_write_dword(A_FLAG_A, 0);
        T200("CEXIT", "nlanes=%08x " T200_CELLS, nlanes, T200_CELLARGS);
        return 0;
    }
    T200("CGO", "nlanes=%08x " T200_CELLS, nlanes, T200_CELLARGS);

    unit = g113_read_dword(A_SLOT);
    base_saved = unit;
    acb_outbuf_w( acb_outbuf() - unit);
    {   u32 den = (acb_m2() >> 2) + acb_derived_limit()
                 + g113_read_dword(A_LANE) * 9 + 1;
        den = den + (den >> 4);
        if (den == 0) g200_missing("0x8ee4 div-by-zero (rebase)", 36580);
        unit = (unit * 5) / den;
    }
    g113_write_dword(A_SLOT, unit);
    acb_outbuf_w( acb_outbuf() + unit);

    limit = 0xff;
    headp = g113_read_dword(54620);
    headp = (u32)(((s32)(0u - headp)) >> 3) + A_WALKPOS;
    {   u32 cur = (text_bitpos >> 3) + A_WALKPOS;
        g113_write_dword(A_WCUR, cur);
        d = cur - headp;
        if (d < limit) limit = d;
        d = g113_read_dword(A_WEND) - cur;
        if (d < limit) limit = d;
    }

    matches = 0;
    g113_write_dword(54620, g113_read_byte(headp));
    if (g113_read_byte(g113_read_dword(A_M0) + 90636) == g113_read_byte(headp)) {
        matches++;
        if (g113_read_byte(g113_read_dword(A_M1) + 90636) == g113_read_byte(headp))
            matches++;
    }

    acc = 0;
    freelist = A_NODEBASE;
    for (i = 1; i < nch; i++) {
        u32 lane  = 54616 + 8 * i;
        u32 sym   = g113_read_dword(lane + 4);
        u32 other = ((0u - sym) >> 3) + A_WALKPOS;
        u32 hb    = g113_read_byte(headp);
        u32 cmp_len = limit, rem = 0, mlen, node, idx8;
        u32 first_mismatch = (g113_read_byte(other) != hb);

        g113_write_dword(lane + 4, (headp & ~0xffu) | g113_read_byte(other));
        if (headp <= other) {
            d = g113_read_dword(A_WCUR) - other;
            if (cmp_len >= d) cmp_len = d;
        }
        rem = cmp_len;
        mlen = 0;

        for (;;) {
            u32 k;
            for (k = 1; k <= 5; k++) {
                rem--;
                if (rem == 0) break;
                if (g113_read_byte(headp + mlen + k) != g113_read_byte(other + mlen + k))
                    break;
            }
            if (k <= 5) break;   /* budget ran out, or a byte differed */
            mlen += 5;
        }

        mlen = cmp_len - rem;

        idx8 = first_mismatch ? 0u : (u8)mlen;
        node = g113_read_dword(A_SYMPTR + 4 * idx8);
        if (node != 0) {
            u32 w = g113_read_dword(lane) - acb_evidence_decay();
            g113_write_dword(node, g113_read_dword(node) + w);
            acc += w;
        } else {
            g113_write_dword(A_SYMPTR + 4 * idx8, freelist);
            g113_write_dword(freelist + 4, idx8);
            g113_write_dword(freelist, (((nch - i) & 0xff) >> 1) + g113_read_dword(lane)
                               - acb_evidence_decay());
            acc += g113_read_dword(freelist);
            freelist += 8;
        }
    }

    lane_dw = (freelist - A_NODEBASE) >> 3;

    if (lane_dw != 0) {
        u32 node = acb_symptr();
        if (node != 0) {
            u32 v, e, age;
            e = g113_read_dword(A_FLAG_A) >> g113_log2_floor(
                    ((0u - (acb_m2() - 0x30)) >> 3) + 1);
            v = g113_read_dword(node);
            if (matches != 0) {
                e = g113_read_dword(A_FLAG_A);
                v = (v * 3) / 4 + 1;
                if (matches != 1)
                    v = (v * 7) / 8 + 1;
            }
            v += v >> g113_log2_floor(e + 1);
            g113_write_dword(node, v);
            g113_write_byte(A_GEOM, g113_read_byte(54620));
            age = g113_read_byte(g113_read_dword(54620) + A_CTXBYTE);
            if (age == 0)      g113_write_dword(node, g113_read_dword(node) + (v >> 9));
            else if (age == 1) g113_write_dword(node, g113_read_dword(node) - (v >> 5));
            else if (age == 2) {
                u32 t2 = v >> 3;
                g113_write_dword(node, g113_read_dword(node) - t2);
                t2 >>= 2;
                g113_write_dword(node, g113_read_dword(node) - t2);
            } else if (age == 3 || age == 4
                       || age == 5) {

                u32 t2 = v >> 3;
                g113_write_dword(node, g113_read_dword(node) - t2);
                t2 >>= 1;
                g113_write_dword(node, g113_read_dword(node) - t2);
            } else {
                u32 t2 = v >> 2;
                g113_write_dword(node, g113_read_dword(node) - t2);
            }
        }

        total_saved = acb_outbuf();
        {   u32 tot = total_saved, num, div_, q;
            u32 sz = acb_threshold_d();

            num = tot * 4;
            if (sz < 1100) { num = num + tot; num = num + tot; }
            if (sz < 900) { num = num + tot; num = num + tot; num = num + tot; }
            div_ = (g113_read_dword(A_FLAG_A) + 1935 - sz);
            {   u32 m = (sz >> 6) + (acb_derived_limit() << 2)
                        + acb_total();
                q = (div_ / 8 + 1);
                if (q == 0) g200_missing("0x9197 div-by-zero (ring step)", 37271);
                tot = (u32)((u64)num * (u64)m);
                tot = tot / q;
            }

            sh = g113_log2_floor(acc) + 6;
            {   u64 hi = ((u64)tot << sh);
                if (acc == 0) g200_missing("0x91a7 div-by-zero (ladder)", 37287);
                q = (u32)(hi / acc);
            }

            {   u32 q0 = q;
            for (i = 0; i < lane_dw; i++) {
                u32 ri, idx, dst, qw;

                ri = A_NODEBASE + 8 * i;
                qw = (u32)(((u64)g113_read_dword(ri) * (u64)q0) >> sh);
                qw += acb_derived_limit();
                acb_outbuf_w( acb_outbuf() + qw);
                idx = g113_read_dword(ri + 4);
                dst = idx * 8 + A_SLOT;
                g113_write_dword(A_SYMPTR + 4 * idx,
                          g113_read_dword(A_SYMPTR + 4 * idx) - ri);
                {   u32 old = g113_read_dword(dst);
                    g113_write_dword(ri, old);
                    qw += old;
                    g113_write_dword(dst, qw);
                }
            }
            }
        }
    }

    if (limit < 0xffu) {
        weight = acb_outbuf();
        d = 0xffu - limit;

        {   u32 p = A_SLOT + 8 + 8 * limit;
            for (i = 0; i < d; i++) { weight -= g113_read_dword(p); p += 8; }
        }
    } else {
        weight = acb_outbuf();
    }
    if (acb_mode() != 0) {

        u32 cnt = limit, s = g113_read_dword(A_WCUR);
        u32 h = headp;

        do {
            if (g113_read_byte(h) != g113_read_byte(s)) break;
            s++; h++;
        } while (--cnt);
        if (cnt == 0) {
            *symbol_out = 4294967295u;
            coder_ret = g200_range_step(weight, codepos_out, limit, A_SLOT);
        } else {

            *symbol_out = g113_read_byte(headp + (limit - cnt));
            coder_ret = g200_range_step(weight, codepos_out, limit - cnt, A_SLOT);
        }
    } else {

        u32 n = g113_read_dword(A_WCUR), h = headp, cnt = limit, symb = 0, rem;
        coder_ret = g200_range_step(weight, codepos_out, 4294967295u, A_SLOT);
        rem = coder_ret;
        for (;;) {
            symb = g113_read_byte(h);
            rem--;
            if ((s32)rem < 0) { *symbol_out = symb; break; }
            g113_write_byte(n, symb);
            n++; h++; cnt--;
            if (cnt == 0) { *symbol_out = 4294967295u; break; }
        }
    }

    {   u32 a = g113_read_dword(A_FLAG_A);
        g113_write_dword(A_FLAG_A, (a * 63u + (coder_ret << 7)) >> 6);
    }

    if (lane_dw != 0) {
        u32 p = A_NODEBASE;
        acb_outbuf_w( total_saved);
        for (i = 0; i < lane_dw; i++) {
            g113_write_dword(A_SLOT + 8 * g113_read_dword(p + 4), g113_read_dword(p));
            p += 8;
        }
    }

    acb_outbuf_w( acb_outbuf() - g113_read_dword(A_SLOT)
                        + base_saved);
    g113_write_dword(A_SLOT, base_saved);
    g113_write_word(coder_ret * 8 + A_SLOT, g113_read_word(coder_ret * 8 + A_SLOT) + 5);
    {   u32 idx = g113_read_dword(A_RINGP);
        u32 slotp;
        g113_write_dword(A_RINGP, (idx + 1) & 4095);
        slotp = g113_read_dword(A_ARENA2) + idx * 4;
        d = g113_read_dword(slotp);
        g113_write_dword(slotp, coder_ret);
        if ((s32)d < 0) {
            acb_outbuf_w( acb_outbuf() + 5);
        } else {
            g113_write_word(d * 8 + A_SLOT, g113_read_word(d * 8 + A_SLOT) - 5);
        }
    }
    return coder_ret;
}

static u32 g200_engine_session(u32 size);
static u32 g200_process_symbol(u32 sym0, u32 *slot, u32 bitpos);
static u32 g200_main_loop(u32 *bit_cursor, u32 limit, u32 outpos);
static void g200_trie_rebuild_from_bitmap(void);
/* role: (unlisted) walk filter - test the last-symbol cell against the walk position
 * interface: value = the slice value to test [in]; returns 1 when the byte at the walk position
 *            for that value equals the current node-header cell, 0 otherwise. */

static int g200_walk_filter(u32 value) {
    return g113_read_byte(((0u - value) >> 3) + A_WALKPOS) == g113_read_dword(A_NODEHD);
}

/* role: (unlisted) walker - trie walk core, DEC and ENC variants in one body (entry test + unwind mode parameterised)
 * interface: root = trie root node offset to start from [in]; entry_ge0 = 1 selects the >= 0
 *            entry test, 0 the != 0 test [in]; has_thresh_unwind = 1 runs the threshold unwind
 *            arm, 0 skips it [in]; dec_side = 1 for the decode side, 0 for the encode side [in];
 *            returns nothing; consumes bits from the text window one trie level at a time and
 *            leaves the walk slot/budget cells updated in the flat image. */
static void g200_walk(u32 root, int entry_ge0, int has_thresh_unwind, int dec_side) {
    u32 node = root, sstk = 55376, ent, cur, winb, len, chld, step, bit, found = 0;

    cur = (g113_read_dword(A_SAVEPOS) >> 3) + A_WALKPOS;
    acb_startcur_w( cur);
    acb_startcur_w( acb_startcur() - 1);
    cur = acb_startcur();
    winb  = g113_read_byte(cur);
    ent = g113_read_dword(A_SAVEPOS);
    len = 0; chld = 0;

    while (entry_ge0 ? ((s32)ent >= 0) : (ent != 0)) {
        for (step = 1; step <= 8; step++) {
            bit = (winb >> 7) & 1u;
            winb = (u8)(winb << 1);
            chld = bit ? node : node + 4;
            g113_write_dword(sstk, chld);

            node = g113_read_dword(chld);
            len = node;                                     /* DELTA 2: always this */
            if ((s32)node <= 0) {
                ent -= step;
                found = 1;
                break;
            }
            sstk += 4;
        }
        if (found) break;
        acb_startcur_w( acb_startcur() - 1);
        cur = acb_startcur();
        winb = g113_read_byte(cur);
        ent -= 8;
    }
    if (!found) {                                            /* DELTA 3, item 3 */
        len = g113_read_dword(node);
        chld = node;
        g113_write_dword(sstk, node);
    }

    g113_write_dword(A_NODECUR, chld);
    if (len == g113_read_dword(chld ^ 4) && sstk != 55376)
        sstk -= 4;
    acb_wstk_w( ((sstk - 55376) >> 2) + 1);
    acb_startcur_w( ent);
    g113_write_dword(A_NODELEN, len);
    acb_derived_w( 0);
    /* DELTA 2: only B has the unwind threshold test. */
    if (has_thresh_unwind && g113_read_dword(A_THRESHOLD_C) > 4094u) g200_walk_unwind();

    if (g200_ctx_aborted) return;

    if ((s32)(acb_wstk() - acb_walkbase()) > 0) {

        u32 num = (acb_wstk() - acb_walkbase()) << 4;
        u32 raw = (acb_tailidx() << 3) - acb_tailidx()
                + acb_triecnt();
        u32 den = g113_log2_floor(raw);
        if (den == 0) g200_missing("A 0x8778 div-by-zero (derived limit)", 34680);
        acb_derived_w( den ? num / den : 0);
        {   u32 b = acb_walkbase();
            b = b + b + acb_wstk() + (acb_wstk() >> 3);
            acb_walkbase_w( b >> 2);
        }
    }

    if ((s32)g113_read_dword(A_NODELEN) <= 0 &&
        acb_walkbase() < acb_wstk()) {
        /* DELTA 3: A filters the lane open, B does not. */
        if (!(dec_side && g200_walk_filter(g113_read_dword(A_NODELEN)))) {
            u32 k = acb_wstk() - acb_walkbase();
            u32 sh = acb_walksh() & 31;
            g113_write_dword(54620, g113_read_dword(A_NODELEN));
            g113_write_dword(54616, k << sh);
            acb_walksh_w( acb_walksh() - 1);
            acb_total_w( acb_total() + 1);
        }
    }

    while (acb_wstk() > acb_walkbase()) {
        u32 child, right, n;
        child = g113_read_dword(sstk);
        right = g113_read_dword(child ^ 4);
        sstk -= 4;
        n = acb_total();
        if ((s32)right <= 0) {
            /* DELTA 3: A filters the subtree record, B does not.  Note that A's
             * filter jumps PAST the record but still decrements A_WSTK, so the
             * walk makes progress - it is a skip, not a break. */
            if (!(dec_side && g200_walk_filter(right))) {
                u32 k = acb_wstk() - acb_walkbase();
                g113_write_dword(54616 + 8 * n, k << (acb_walksh() & 31));
                g113_write_dword(54620 + 8 * n, right);
                n++;
                acb_total_w( n);
                if (n == g113_read_dword(A_DEPTH)) g200_walk_unwind();
                if (g200_ctx_aborted) return;
            }
            acb_wstk_w( acb_wstk() - 1);
            continue;
        }

        {   u32 k = acb_wstk() - acb_walkbase();
            u32 budget = g113_read_dword(A_DEPTH) - n;

            u32 sh = acb_walksh();
            if (sh != 0) {
                acb_walksh_w( sh - 1);
                k <<= (sh >> 1) & 31;
            }
            /* DELTA 4: A calls the DECODE funnel with the WINDOW BASE, B calls
             * the ENCODE funnel with the CHILD STRIDE.  Both re-derive the lane
             * count from the returned cursor. */
            if (dec_side)
                acb_total_w(
                    (g200_collect_leaf_rows(right, 54616 + 8 * n, k, &budget, A_WALKPOS)
                     - 54616) >> 3);
            else
                acb_total_w(
                    (g200_collect_leaf_rows_enc(right, 54616 + 8 * n, k, &budget, 4)
                     - 54616) >> 3);

            if (g200_ctx_aborted) return;                 /* before the wstk-1 */
        }
        acb_wstk_w( acb_wstk() - 1);
    }
}
/* role: collect_context_rows (R8) - walker branch wrapper, dedup branch (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: root = flat-image byte offset of the trie node the dedup-side walk starts from [in];
 *            returns nothing; runs the shared 2.00c walker g200_walk in its dedup (R8) arm
 *            (entry_ge0 = 1, no threshold unwind, dec_side = 1) - the row collection itself lives in
 *            g200_walk, not here. */
static void g200_collect_context_rows(u32 root) { g200_walk(root, 1, 0, 1); }
/* role: collect_context_rows_enc (R9) - walker branch wrapper, plain branch (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: root = flat-image byte offset of the trie node the plain-side walk starts from [in];
 *            returns nothing; runs the shared 2.00c walker g200_walk in its plain (R9) arm
 *            (entry_ge0 = 0, threshold unwind on, dec_side = 0) - the row collection itself lives in
 *            g200_walk, not here. */
static void g200_collect_context_rows_enc(u32 root) { g200_walk(root, 0, 1, 0); }
static void g200_trie_insert_range(u32 len, u32 bitpos);
static u32 g200_ctx_encode_decode(u32 *bit_cursor, u32 *psym0, u32 bitpos);

/* ==========================================================================
 * The v200c (ACB 2.00c) context CONTAINER: reader, renewal writer,
 * chained-session carry and the model-init skip.
 *
 * Spec: docs/CTX_CONTAINER.md sec.1 (identity), sec.2 (field table), sec.5
 * (renewal), sec.6 (reader), sec.8.6 (the 1.29b/2.00c rungs); the committed
 * bytes are the native 2.00c context captures{R1..R4}.CTX and the
 * independent re-derivation is the context-anatomy probe (GREEN,
 * 120 ok). FLAT convention for the 2.00c flat image: code
 * addresses are IDENTITY (flat[a] == the code byte at a), the data cell DS:x
 * lives at flat[0x3208 + x] (x <= 0xd297 on 2.00c; the bound is PER RUNG
 * and this one is 2.00c's own).
 *
 * THE GEOMETRY IS v200c's OWN, AND IT IS v129b's.  2.00c's writer is 0x6c0b and its
 * reader 0x6f28..0x7244 with the carry at 0x7275..0x7379; both carry FIFTEEN
 * stamp fields and the tail is 92140 bytes.  The field table below is read off
 * that writer's `push <len>; push <dest>; call 0x7475` rhythm and confirmed by
 * two independent facts on the committed containers: the XOR-of-fields stamp
 * law (reader 0x6f28 does fifteen crc70ad calls, one per field) and the length
 * identity 8 + (SZ>>3) + (SZ>>6) + 92140 == len (99592 / 107036 / 114481 /
 * 144466 for R1..R4).
 *
 * EVERY CELL BELOW IS 2.00c'S, AND IT IS THIS PORT'S.  The 1.29b bank of the
 * same roles sits 0x20 lower - its direction cell is DS:0xd4a4, its carried
 * cursor DS:0x1644c, its trie bitmap DS:0xe6e6d0, its first-pass margin cell
 * DS:0xc128 - while 2.00c uses 0xd4c4 / 0x1646c / 0xe6e6f0 / 0xc148.  The
 * port's A_* map has always been the 2.00c one, so every site named below is
 * read straight off the 2.00c flat image and no offset here is
 * computed from a difference.
 *
 * THE THREE POINTER FIELDS ARE CELLS, NOT ADDRESSES.  Tail rows 4, 6 and 12
 * live at the address READ FROM a cell, exactly as the native writer does it
 * (`push dword [0x16404]` / `[0x1640c]` / `[0x16414]`-class operands); the
 * port's own cells for those three are A_ARENA1 / A_ARENA2 / A_ARENA3 and its
 * values are 68704 / 74252 / 70156.  Every cell below is named, never
 * computed, so a future bank shift is a table edit and not a silent aliasing.
 *
 * WHAT THIS SECTION DOES NOT DO.  It does not wire the CLI (`name"context`,
 * the cmd_b/r/l sites), it does not implement the priming decode, and it does
 * not implement the `Read_Only` ban on the renewal (a separate measured
 * mechanism: the create-for-write failure, a later step).  It also needs no
 * place-member entry: 2.00c's reader PULLS the encode-side member out of the
 * input stream itself (0x72e8 call, dest = A_WALKPOS + SZ>>3), exactly as
 * 1.29b's does - a measured v123c->v129b change, not an omission here.
 * ========================================================================== */

/* 1 while a chained session runs with the model init SKIPPED: the native's
 * `0x7ccf call 0x6f28 / 0x7cd4 pop ecx / 0x7cd5 or eax,eax / 0x7cd7 jne
 * 0x7fa4` jumps over 0x7cdd..0x7fa4 when the reader returned success.  The
 * wrapper below keeps that range byte-for-byte identical to the fresh path;
 * everything before it (the three arena cells, the D2 session magic, the
 * protect gate) and everything after it (the integrity check 0x7fa4 and the
 * two window cells the load path still needs) stays OUTSIDE. */
static int g200_skip_init;

/* role: crc_reflected (R31) - the container's stamp polynomial and the image self-CRC (the native 0x7475)
 * interface: p = bytes [in]; n = byte count [in]; returns the 32-bit remainder.
 * MSB first, one bit at a time:  crc = 0; per byte, per bit from bit 7:
 *     c = bit ^ (crc >> 31); crc <<= 1; if (c) crc ^= 0xfffffff7.
 * The same law as 1.23c's 0x70ad (the polynomial is unchanged across the
 * ladder, and 2.00c's own image CRC uses it); the 2.00c code shape is
 * `add dl,dl / sbb esi,esi / adc esi,edi / and
 * esi,0xfffffff7 / xor eax,esi`.  Hand anchors: crc(00..) == 0 and
 * crc(80) == 0x640. */
u32 acb200_crc70ad(const u8 *p, u32 n)
{
    u32 crc = 0, i;
    int k;
    for (i = 0; i < n; i++) {
        u8 b = p[i];
        for (k = 7; k >= 0; k--) {
            u32 c = (u32)((b >> k) & 1u) ^ (crc >> 31);
            crc <<= 1;
            if (c) crc ^= 0xfffffff7u;
        }
    }
    return crc;
}

/* The v200c container's TWELVE fixed-length tail fields (rows 4..15 of the field
 * table; rows 1..3 are SZ, the member block and the index block).  Rows 4, 6
 * and 12 are pointer cells and are dereferenced through g200_ctx_tail_addr(),
 * exactly as the writer does.  Measured from the 2.00c writer, not copied from
 * the 1.29b rung; the sum is 92140. */
static const u32 g200_ctx_tail_cell[12] = {
    A_LANE2, A_LANE3, A_EVIDX, A_ARENA1, A_RINGP, A_ARENA2,
    A_MODEL_CELL, A_SLOT, A_MODEL_ORDER, A_CTXBYTE, A_CTXIDX, A_ARENA3
};
static const u32 g200_ctx_tail_len[12] = {
    0x100, 0x100, 4, 0x5ac, 4, 0x4000, 0x800, 0x800, 0x34, 0x10000, 4, 0x1000
};
#define G200_CTX_TAIL       92140u    /* == the sum of the table above */
#define G200_CTX_MEMBER_CAP 0x198000u /* the reader's gate (cmp ...,0x198000 / ja) */
#define G200_CTX_IDX_MAX    0x33000u  /* 0xcc00 words: the index workspace memset */

/* the three tail rows that name a DESTINATION through a cell */
/* role: (unlisted) container tail row - resolve one tail row's destination address */
static u32 g200_ctx_tail_addr(u32 i)
{
    if (g200_ctx_tail_cell[i] == A_ARENA1 || g200_ctx_tail_cell[i] == A_ARENA2 ||
        g200_ctx_tail_cell[i] == A_ARENA3)
        return g113_read_dword(g200_ctx_tail_cell[i]);
    return g200_ctx_tail_cell[i];
}

/* role: (unlisted) container reader - little-endian dword from four bytes */
static u32 g200_ctx_le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

/* role: (unlisted) container writer (the native writer 0x6c0b) - serialize the live model
 * interface: out = destination [out]; cap = its capacity [in]; returns the byte
 *            count written, or 0 when the buffer cannot hold the container.
 * Layout: [stamp:4 LE][SZ:4 LE][member: SZ>>3][idx: SZ>>6][tail: 92140].
 * The stamp is the XOR of crc70ad over the 15 NON-stamp fields in that order -
 * the native's rhythm (one `push <dest>; push <len>; call 0x7475; xor [ebp-4],
 * eax` per field, the real stamp written at 0x6efc, the close at 0x6f10 and
 * the message at 0x6f15) and the reader's check is the same 15 calls XORed and
 * compared at 0x7248. */
u32 acb200_ctx_write(u8 *out, u32 cap)
{
    u32 sz = g113_read_dword(A_OUTPOS), m = sz >> 3, il = sz >> 6;
    u32 need = 8u + m + il + G200_CTX_TAIL, i, p, stamp = 0;

    if (!out || cap < need) return 0;

    stamp ^= acb200_crc70ad(g113_mem + A_OUTPOS, 4);
    stamp ^= acb200_crc70ad(g113_mem + A_WALKPOS, m);
    stamp ^= acb200_crc70ad(g113_mem + A_TRIECLR, il);
    for (i = 0; i < 12; i++)
        stamp ^= acb200_crc70ad(g113_mem + g200_ctx_tail_addr(i),
                                g200_ctx_tail_len[i]);

    for (i = 0; i < 4; i++) out[i] = (u8)(stamp >> (8 * i));   /* LE */
    p = 4;
    for (i = 0; i < 4; i++) out[p + i] = (u8)(sz >> (8 * i));
    p += 4;
    memcpy(out + p, g113_mem + A_WALKPOS, m);   p += m;
    memcpy(out + p, g113_mem + A_TRIECLR, il);  p += il;
    for (i = 0; i < 12; i++) {
        memcpy(out + p, g113_mem + g200_ctx_tail_addr(i),
               g200_ctx_tail_len[i]);
        p += g200_ctx_tail_len[i];
    }
    return p;
}

/* role: (unlisted) container size - the container's byte length for the live model
 * interface: no parameters; returns 8 + (SZ>>3) + (SZ>>6) + 92140. */
u32 acb200_ctx_size(void)
{
    u32 sz = g113_read_dword(A_OUTPOS);
    return 8u + (sz >> 3) + (sz >> 6) + G200_CTX_TAIL;
}

/* role: (unlisted) container reader - install a carried container */
/* the native reader 0x6f28..0x7244: install a carried model from a
 * context container's bytes
 * interface: c = the container's bytes [in]; clen = their byte count [in];
 *            returns 1 when the native's read sequence can succeed on these
 *            bytes and the model is installed, 0 when it cannot (the native's
 *            own fallback: a 0 from the reader runs the ordinary fresh init).
 *
 * THE READ SEQUENCE, one native step per line (FLAT convention):
 *   0x6f2f  edi = [ebp+8]                        ; the caller's size argument cell:
 *                                                ;   the CURSOR lives there (see carry)
 *   0x6f32  push [0xd4d0] / 0x6f3a call 0x3502   ; open the container (read-only)
 *   0x6f4d  call 0x34b4                          ; lseek(handle,0,END) to esi = file size
 *   0x6f5d  cmp esi,0x100 / jbe fail             ; <= 256 bytes fails
 *   0x6f6b  read 4 to [ebp-4]                    ; the stamp
 *   0x6f7f  read 4 to [0x1646c]                  ; SZ, in BITS (the model cursor)
 *   0x6fa6  esi = crc70ad([0x1646c],4)           ; the accumulator STARTS here
 *   0x6fb6  cmp SZ>>3,0x198000 / ja fail         ; the member gate
 *   0x6fc8  [0x16448] = SZ                       ; the cumulative coded-byte cell
 *   0x6f..  read SZ>>3 to 0x166f0 ; crc ^=       ; the model window
 *   0x7002  memset(0xe6e6f0, 0, 0xcc00 words)    ; the index workspace
 *   0x...   read SZ>>6 to 0xe6e6f0 ; crc ^=      ; the index bitmap
 *   0x...   the 12 tail fields in table order, crc ^= each
 *   0x7248  cmp esi,[ebp-4] / je ok              ; XOR of the 15 field CRCs vs the stamp
 *   0x7259  the model map: for p in 0x10460..0x10c60 step 8,
 *           [0x10060 + [p+4]*4] = p
 *   0x7275..0x7379  the carry cells - installed by acb200_ctx_carry()
 *
 * THE VALIDITY PREDICATE.  The native decides "the read succeeded" from each
 * read's return, never from a length comparison; holding the bytes in a buffer
 * the port states the same thing directly - the buffer must supply every byte
 * the sequence asks for (`clen > 0x100` and `clen >= 8+SZ>>3+SZ>>6+92140`) and
 * the 15-CRC XOR must equal the stored stamp.  Extra trailing bytes are
 * ignored, exactly as the native's fixed-length reads ignore them.  Ten
 * committed containers agree with this predicate; its exactness on them is a
 * MEASURED property, not a native gate (docs/CTX_CONTAINER.md sec.6.2).
 *
 * ORDER NOTE.  Every failure path returns BEFORE writing.  The reordering is
 * sound because the caller's fallback is the full fresh init, which
 * re-establishes every cell the session reads - measured by the gate's D1
 * cell: a non-container context (the pristine 6605-byte staging file) leaves
 * the port's decode byte-identical to the plain archive's.
 *
 * THE THREE ARENA CELLS ARE THE CALLER'S (native 0x7c87 / 0x7c91 / 0x7c9b),
 * and they are written here because in the port's order this entry can run
 * before the session does; the session's own write is then idempotent.  They
 * are the destinations of tail rows 4 / 12 / 6 through g200_ctx_tail_addr(),
 * so without them those three blocks would land at flat 0 and every chained
 * member would diverge. */
int acb200_ctx_load(const u8 *c, u32 clen)
{
    u32 sz, m, il, stamp, p, i;

    if (!c || clen <= 0x100u) return 0;                  /* 0x6f5d / 0x6f64 */
    sz = g200_ctx_le32(c + 4);
    m = sz >> 3; il = sz >> 6;
    if (m > G200_CTX_MEMBER_CAP) return 0;               /* 0x6fb6 */
    if (clen < 8u + m + il + G200_CTX_TAIL) return 0;    /* every read must be satisfiable */

    stamp = acb200_crc70ad(c + 4, 4);                    /* 0x6fa6 */
    stamp ^= acb200_crc70ad(c + 8, m);
    stamp ^= acb200_crc70ad(c + 8 + m, il);
    p = 8u + m + il;
    for (i = 0; i < 12; i++) {
        stamp ^= acb200_crc70ad(c + p, g200_ctx_tail_len[i]);
        p += g200_ctx_tail_len[i];
    }
    if (stamp != g200_ctx_le32(c)) return 0;             /* 0x7248 */

    g113_write_dword(A_ARENA1, 68704);                   /* 0x7c87 */
    g113_write_dword(A_ARENA3, 70156);                   /* 0x7c91 */
    g113_write_dword(A_ARENA2, 74252);                   /* 0x7c9b */
    g113_write_dword(A_OUTPOS, sz);
    g113_write_dword(A_LOTOT, sz);                       /* 0x6fc8 */
    memcpy(g113_mem + A_WALKPOS, c + 8, m);
    g200_zero_dwords(A_TRIECLR, 0xcc00);                 /* 0x7002: dword count */
    memcpy(g113_mem + A_TRIECLR, c + 8 + m, il);
    p = 8u + m + il;
    for (i = 0; i < 12; i++) {
        memcpy(g113_mem + g200_ctx_tail_addr(i), c + p, g200_ctx_tail_len[i]);
        p += g200_ctx_tail_len[i];
    }
    for (p = A_MODEL_CELL; p < A_MODEL_CELL + 0x800u; p += 8)   /* 0x7259..0x7273 */
        g113_write_dword(A_MODEL_HEAD + g113_read_dword(p + 4) * 4, p);
    return 1;
}

/* role: (unlisted) container carry - append a member to the carried window */
/* role: (unlisted) container carry (the native reader's post-field block 0x7275..0x7379) - the
 *       resumed session's cells, including the two direction-dependent reads
 * interface: new_len = the incoming member's byte count [in] - the native's
 *            cursor cell is the session's own size argument ([edi] at 0x727d),
 *            so this is the same number; no_catalog = 1 while this run has NOT
 *            decoded a catalogue yet, i.e. the native's [0xc148]==0 [in];
 *            returns nothing.
 *
 * ONE STEP PER LINE (0x7275..0x7379):
 *   0x7275  eax = [0x1646c] (SZ) ; shr eax,3 ; cursor += m   ; SZ = the carried size, in bits
 *   0x727f  cmp [0xc148],0 / jne 0x728e          ; a catalogue already parsed: no margin
 *   0x7288  cursor += 0x100                      ; the reader's margin (first pass only)
 *   0x728e  cmp cursor,0x198000 / jbe 0x72ac / ja oversize
 *   0x7296  oversize: [0x16444]=0xcc0000 ; [0x1643c]=0x1ae6f0
 *   0x72ac  else:     [0x16444]=cursor<<3 ; [0x1643c]=cursor+0x166f0
 *   0x72c2  cmp [0xd4c4],0 / je 0x7301           ; the DIRECTION test
 *   0x72cb  ENC: read (dest=0x166f0+SZ>>3, count=(bitlim-SZ)>>3)
 *   0x72f0       zero 0x804 dwords at 0xa110     ; the staged code buffer
 *   0x7301  DEC: read (dest=0xa110, count=0x2010)
 *   0x7313  cmp [0xc148],0 / jne 0x7322 ; the +0x100 margin comes back off (symmetric)
 *   0x7322  [0x16410] = 0xffffffff               ; the range high
 *   0x732c  zero 0x100 dwords at 0xec60          ; the symbol pointers
 *   0x733b  [0x1640c] = [0x16464] = [0x16414] = 0
 *   0x734c  [0x1ae6f4] = [0x1ae6f0] = 0
 *   0x7356  [0x16430] = 0x1ae6f8                 ; the trie root
 *   0x7361  [0xca4c] = 1 ; 0x7366 [0x16434] = 1
 *   0x736b  call 0x8300                          ; the trie rebuild
 *
 * THE TWO READS ARE ON THE INPUT STREAM, NOT ON THE CONTAINER, and they are
 * why v200c needs no place-member entry: on the encode side the member's record
 * is APPENDED to the carried window by reading it out of the input (count =
 * bitlim - SZ = new_len<<3 on a post-catalogue run), and on the decode side
 * the member's code is staged into 0xa110 - a FIXED 0x2010 bytes, with no
 * clearing first.  The port's g113_stream_read clamps at the end of the
 * caller's buffer, so the staged tail keeps the previous member's bytes; that
 * is unobservable because the coder consumes exactly the payload's bits.
 *
 * THE MARGIN IS LOAD-BEARING, NOT COSMETIC - and it is why the caller states
 * the flag instead of the port deriving it: [0xc148] is the "a catalogue has
 * been parsed" cell, and this port's A_PROGRESS cell is the SAME address
 * (49480), written by acb200_core_set_progress and read by the progress
 * printer, so it must not be consulted for it.  The measured flow the gate
 * reproduces is the member pass, which runs AFTER the catalogue pass
 * (docs/CTX_CONTAINER.md sec.6.3), hence no_catalog = 0; a control runs the
 * same step with no_catalog = 1 and the bytes MUST change, which is how the
 * parameter is proven live rather than dead. */
void acb200_ctx_carry(u32 new_len, int no_catalog)
{
    u32 sz = g113_read_dword(A_OUTPOS);
    u32 m = sz >> 3;
    u32 cursor = m + new_len;
    u32 win = cursor + (no_catalog ? 0x100u : 0u);
    static u8 idx[G200_CTX_IDX_MAX];
    u32 il = sz >> 6;

    if (il > G200_CTX_IDX_MAX) il = G200_CTX_IDX_MAX;

    /* the carried index block is the reader's field 3; it is already in the
     * workspace here, so it is saved across the workspace zeroing that the
     * reader performs between the member and the index fields. */
    memcpy(idx, g113_mem + A_TRIECLR, il);
    g200_zero_dwords(A_TRIECLR, 0xcc00);
    memcpy(g113_mem + A_TRIECLR, idx, il);

    if (win > G200_CTX_MEMBER_CAP) {                     /* 0x728e / 0x7296 */
        g113_write_dword(A_BITLIM, 0xcc0000u);
        g113_write_dword(A_WEND, A_TRIESTART);
    } else {                                             /* 0x72ac */
        g113_write_dword(A_BITLIM, win << 3);
        g113_write_dword(A_WEND, win + A_WALKPOS);
    }

    if (g113_read_dword(A_MODE) != 0) {                   /* 0x72c2: the ENC arm */
        g113_stream_read(A_WALKPOS + m, ((win << 3) - sz) >> 3);
        g200_zero_dwords(A_BITBUF, 0x804);
    } else {                                             /* 0x7301: the DEC arm */
        g113_stream_read(A_BITBUF, 0x2010);
    }

    /* 0x7313 `cmp [0xc148],0 / jne / add dword [edi],0xffffff00`: the native
     * removes the +0x100 from the CALLER'S CURSOR CELL [edi].  It is symmetric
     * with the +0x100 above, so the cell ends at m+new_len either way; the port
     * passes that number by value and never writes it back, so there is nothing
     * to restore here - but A_PROGRESS MUST NOT BE READ as a substitute for
     * [0xc148] anywhere on this path (it is the same address and the port's own
     * UI progress flag; acb200_ctx_member() states the flag as a parameter). */
    g113_write_dword(A_RANGE_HIGH, 0xffffffffu);          /* 0x7322 */
    g200_zero_dwords(A_SYMPTR, 0x100);                    /* 0x732c (dword count) */
    g113_write_dword(A_RANGE_LOW, 0);                     /* 0x733b */
    g113_write_dword(A_LOCNT, 0);                         /* 0x7340 */
    g113_write_dword(A_RENORM_COUNT, 0);                  /* 0x7345 */
    g113_write_dword(A_TRIENEXT, 0);                      /* 0x734c */
    g113_write_dword(A_TRIESTART, 0);                     /* 0x7351 */
    g113_write_dword(A_ROOT, A_TRIEBODY);                 /* 0x7356 */
    g113_write_dword(A_TRIE_CNT, 1);                      /* 0x7361 */
    g113_write_dword(A_TAILIDX, 1);                       /* 0x7366 */
    g200_trie_rebuild_from_bitmap();                      /* 0x736b */
}

/* role: (unlisted) container session - open a renewal (the native's "context in hand" state)
 * interface: encode = 1 for the compression direction, 0 for the restore one
 *            [in]; returns nothing.
 * The v200c session's window branch (the port's init) selects three shapes:
 * file_size > 0x198000, then `mode==0 && triecnt==0` (the plain-archive
 * window, (size+0x100)<<3), then the carried one (size<<3).  For the FIRST
 * member of a chain the plain shape is the measured one - the capture's P0 ==
 * C1 == C5 == C6 payloads are identical, i.e. the context changes nothing
 * until a container exists - so nothing here may set the trie count: that
 * cell is what distinguishes "no context yet" (0) from "carried" (1), and the
 * init writes it AFTER its own window branch.  A chained member never reaches
 * that branch at all (the init is skipped, the carry installs the cells). */
void acb200_ctx_start(int encode)
{
    g113_write_dword(A_MODE, encode ? 1u : 0u);
}

/* role: (unlisted) container renewal - create-for-write, close and the "Context is saved." message (native writer 0x6c0b past serialization)
 * interface: path = the context container's path [in]; returns 1 when the file
 *            was written and the native's line was printed, 0 otherwise.
 * The native's writer is CREATE/TRUNCATE + rewrite, never append (its first
 * act is `mov ah,0x3c`), which is why a renewal's common prefix with the
 * previous container is 0.  The `Read_Only` ban the 1.23c/1.29b ports layer on
 * top of this entry is NOT implemented here: it is a separate measured
 * mechanism and a later step, and this entry therefore owns exactly what it
 * claims. */
int acb200_ctx_renew_file(const char *path)
{
    u32 cap, n;
    u8 *buf;
    FILE *f;

    if (!path) return 0;
    cap = acb200_ctx_size();
    buf = (u8 *)malloc(cap ? cap : 1u);
    if (!buf) return 0;
    n = acb200_ctx_write(buf, cap);
    if (n != cap) { free(buf); return 0; }

    f = fopen(path, "wb");                     /* the native's AH=3Ch */
    if (!f) { free(buf); return 0; }
    if (fwrite(buf, 1, n, f) != n) { fclose(f); free(buf); return 0; }
    if (fclose(f) != 0) { free(buf); return 0; }
    free(buf);

    printf("Context is saved.\r\r\n");         /* the native's line, DS:c878-class string */
    return 1;
}

/* role: (unlisted) container session - the reader's prologue + the session's memory seed
 * interface: encode = 1 to compress, 0 to restore [in]; in = the member's bytes
 *            (the record for encode, the archive payload for decode) [in]; n =
 *            their count [in]; returns nothing.
 * This is the part of acb200_ctx_member that MUST run before the carry: the
 * native's reader consumes the member's own input stream (0x72cb / 0x7301), so
 * g113_in has to point at it first.  The gate driver calls begin / carry / run
 * separately so its negative controls can perturb exactly one of them
 * (NOCARRY, DELTA, MARGIN); the production path is the composite below. */
void acb200_ctx_begin(int encode, const u8 *in, u32 n)
{
    u32 fmt = g113_read_dword(A_FMT), depth = g113_read_dword(A_DEPTH);

    /* THE GATE CELLS ARE SNAPSHOTTED ACROSS THE SEED, exactly as the engine
     * entry points do it: the 1.23c data island reaches A_DEPTH and would zero
     * the depth the caller published.  Reading before the seed and re-publishing
     * after is the measured order - acb200_core_encode_stream_at /
     * _decode_stream_at both do it. */
    g123_seed_image_blobs();
    g200_seed_image_blobs();
    g113_write_dword(A_FMT, fmt);
    g113_write_dword(A_DEPTH, depth);

    /* THE MEMBER SESSION IS THE POST-CATALOGUE ONE, and the window branch in
     * g200_session_init reads that history.  On 2.00c every command decodes the
     * catalogue first, in the same process; that session's init writes 1 to
     * A_TRIE_CNT at 0x7f59/0x7f5a (`inc eax` after the root store at 0x7f50,
     * then `mov [0xca4c],eax`), and it does so AFTER its own window branch at
     * 0x7e8e has already taken the first-pass margin shape for itself.  The
     * member session that follows therefore reaches 0x7e8e with the cell at 1
     * and takes the CLEAN branch at 0x7eb6 (bitlim = size<<3, wend =
     * size+0x166f0); the margin shape at 0x7e97 belongs to the catalogue pass
     * alone.  A process that starts at the member (this driver, and any future
     * one-shot caller) does not carry that history and would fall to 0x7e97:
     * measured on the 1.29b rung, the renewed SZ becomes 54984 instead of the
     * oracle's 52936 (+0x100 bits' worth), and the 2.00c gate's MARGIN control
     * reproduces exactly that shape.  The cell is therefore restored here,
     * where the native process would already hold it.  The ENCODE direction
     * cannot change: 0x7e85 tests the direction first, so a mode != 0 session
     * takes the same clean branch with or without this cell, and the init
     * writes 1 to it at 0x7f5a before the walk loop in either case. */
    g113_write_dword(A_TRIE_CNT, 1u);

    g113_in = in; g113_inlen = n; g113_inpos = 0;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(A_MODE, encode ? 1u : 0u);
}

/* role: (unlisted) container session runner - run the session after the reader (the init skipped when the
 *       container was carried)
 * interface: fsz = the session's size argument [in]; chained = 1 to resume the
 *            carried model, 0 to run the full model init [in]; out_len = out
 *            slot for the session's output length [out]; returns the session's
 *            output buffer. */
u8 *acb200_ctx_run(u32 fsz, int chained, u32 *out_len)
{
    u8 *r;
    g200_skip_init = chained;
    r = (g200_engine_session(fsz) == 0) ? NULL : g113_out;
    g200_skip_init = 0;
    *out_len = r ? g113_outlen : 0;
    return r;
}

/* role: (unlisted) container member - run one renewal session (one member of the container)
 * interface: encode = 1 to compress the member, 0 to restore it [in]; in = the
 *            member's bytes - the record for encode, the archive payload for
 *            decode [in]; n = their count [in]; fsz = the session's size
 *            argument (the record byte count for encode, the expected restored
 *            size for decode) [in]; chained = 1 to resume the carried model, 0
 *            to run the full model init [in]; out_len = out slot for the
 *            session's output length [out]; returns the session's output buffer.
 *
 * THE NATIVE ORDER IS: set the direction, run the reader (which pulls the
 * member out of the input stream on the encode side and stages the code into
 * 0xa110 on the decode side), THEN the session with the init skipped.  The
 * carried container is installed by acb200_ctx_load() BEFORE this call and the
 * carry is run here, with g113_in already pointing at this member's own bytes -
 * that is exactly the stream the native's 0x72cb / 0x7301 reads consume, so the
 * two entries must not be swapped. */
u8 *acb200_ctx_member(int encode, const u8 *in, u32 n, u32 fsz, int chained,
                      u32 *out_len)
{
    acb200_ctx_begin(encode, in, n);
    if (chained) acb200_ctx_carry(fsz, 0);
    return acb200_ctx_run(fsz, chained, out_len);
}

/* role: (unlisted) container session init (the native init block 0x7cdd..0x7fa4) - the model,
 *       config and window init a FRESH session runs
 * interface: file_size = the session's size argument, which selects the window
 *            shape [in]; returns nothing.
 * Extracted verbatim from g200_engine_session so the skip can be a single call:
 * the native jumps from 0x7cd7 straight to 0x7fa4 when the container reader
 * returned success, i.e. it skips exactly this range and nothing else.  Every
 * cell written before 0x7cdd (the three arena pointers, the D2 session magic,
 * the protect gate) and every cell written after 0x7fa4 (the integrity check,
 * A_OUTEND = the coded size, A_WRITEPOS = SZ>>3 + the window base) still runs
 * on the carried path - which is what the capture's R2..R4 need. */
static void g200_session_init(u32 file_size) {
    u32 i, v;
    acb_m3_w( 2048);
    for (i = 0; i < 256; i++) {
        g113_write_dword(A_MODEL_CELL + 8 * i, 8);
        g113_write_dword(A_MODEL_CELL + 8 * i + 4, i);
        g113_write_dword(A_MODEL_HEAD + 4 * i, A_MODEL_CELL + 8 * i);
    }
    acb_outbuf_w( 256);
    for (i = 0; i < 256; i++) {
        g113_write_dword(A_SLOT + 8 * i, 1);
        g113_write_dword(A_SLOT + 8 * i + 4, i);
    }
    T200("AFILL", "the three arena cells as the native reads them at 0x7d6a " T200_CELLS,
         T200_CELLARGS);

    g200_fill_ff_bytes(g113_read_dword(A_ARENA1), 1452);
    g200_fill_ff_bytes(g113_read_dword(A_ARENA3), 4096);
    g200_fill_ff_bytes(g113_read_dword(A_ARENA2), 16384);
    v = g200_zero_dwords(15439600, 16384);
    g113_write_dword(A_EVIDX, v);
    g113_write_dword(A_RINGP, v);
    g113_write_dword(A_CTXIDX, v);

    {   u32 cfg[0x17];
        memcpy(cfg, g113_mem + A_CONFIG, sizeof cfg);
        {   u32 i2, tot = 0; char b[256]; b[0] = 0;
            for (i2 = 0; i2 < 0x17; i2++) {
                tot += cfg[i2];
                sprintf(b + strlen(b), "%s%u", i2 ? " " : "", cfg[i2]);
            }
            T200("CFG", "table=%s sum=%u", b, tot);
        }
        for (i = 0; i < 0x17; i++) {
            v = cfg[i];
            while (v) { g200_length_model_update(i); v--; }
        }
    }
    acb_hi_w( 4294967295u);
    v = g200_zero_dwords(A_SYMPTR, 256);
    acb_lo_w( v);
    acb_sbt_w( v);
    g113_write_dword(A_LOTOT, v);
    g113_write_dword(A_LOCNT, v);
    acb_thrd_w( 1280);
    g113_write_dword(A_THRESHOLD_C, 3072);
    g113_write_dword(A_THRESHOLD_B, 7168);
    g113_write_dword(A_THRESHOLD_A, 16384);
    g113_write_dword(A_FLAG_A, 0);
    if (file_size > 1671168u) {
        acb_bitlim_w( 13369344);
        g113_write_dword(A_WEND, A_TRIESTART);
    } else if (acb_mode() == 0 && acb_triecnt() == 0) {
        acb_bitlim_w( (file_size + 256u) << 3);
        g113_write_dword(A_WEND, file_size + 92144u);
    } else {
        acb_bitlim_w( file_size << 3);
        g113_write_dword(A_WEND, file_size + 91888u);
    }

    if (acb_mode() != 0) {
        g113_stream_read(A_WALKPOS, acb_bitlim() >> 3);
        g200_zero_dwords(A_BITBUF, 2052);
    } else {
        v = acb_bitlim() >> 2;
        if (v >= 8208u) v = 8208u;
        g113_stream_read(A_BITBUF, v);
    }
    g200_zero_dwords(A_TRIECLR, 52224);
    g113_write_dword(A_TRIENEXT, 0);
    g113_write_dword(A_TRIESTART, 0);
    acb_outpos_w( 0);
    acb_root_w( A_TRIEBODY);
    v = 1;
    acb_triecnt_w( v);

    g113_write_dword(A_CLOCK, v);

    acb_tailidx_w( v);
    g113_write_dword(A_MODEL_ORDER, 8);

    v = g200_zero_dwords(A_LANE2, 0x40);
    g113_write_dword(A_M0, v);
    g113_write_dword(A_M1, v);
    g113_write_dword(A_LANE, v);
    acb_m2_w( v);
    g200_zero_dwords(A_LANE3, 0x40);
}

/* role: engine_session (R1) - 2.00c engine driver: config, window fill, walk loop, tail flush
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1). */
static u32 g200_engine_session(u32 file_size) {
    u32 i, v, bitpos = 0, kxl = 0, outbits;
    if (g113_read_dword(A_PROGRESS) != 0) {

    }
    g113_write_dword(A_ARENA1, 68704);
    g113_write_dword(A_ARENA3, 70156);
    g113_write_dword(A_ARENA2, 74252);

    if (g113_read_dword(A_WINDOW) == 0)
        g113_write_dword(A_WINDOW, 1692441103u);
    if (g113_read_dword(A_PROTECT) != 0) {

        g200_missing("0x6f28 (multivolume reader)", 28456);
    }

    if (!g200_skip_init) g200_session_init(file_size);
    if (g113_read_dword(A_WINDOW) != 1692441103u) {
        g200_missing("0x7fb0 (CRC-mismatch path)", 32688);
    }
    g113_write_dword(A_OUTEND, acb_outpos());
    g113_write_dword(A_WRITEPOS, (acb_outpos() >> 3) + A_WALKPOS);
    outbits = 0;
    kxl = 0;
    T200("SEED", "size=%08x " T200_CELLS, file_size, T200_CELLARGS);
    for (;;) {
        T200("MAIN", "size=%08x " T200_CELLS, file_size, T200_CELLARGS);
        if (acb_outpos() == acb_bitlim())
            break;

        acb_outpos_w( g200_main_loop(&outbits, acb_bitlim(),
                                       acb_outpos()));
        if ((g113_read_dword(A_LOTOT) >> 3) >= file_size)
            break;
        if (acb_mode() == 0) {

            u32 wp = g113_read_dword(A_WRITEPOS);
            if (wp == A_WALKPOS)
                g113_stream_write(wp, 417792);
            else if (wp < 509680u)
                g113_stream_write(wp, 509680u - wp);
        }
        g113_write_dword(A_WRITEPOS, g113_read_dword(A_WRITEPOS) + (u32)4294549504u);
        if (g113_read_dword(A_WRITEPOS) < A_WALKPOS ||
            (s32)g113_read_dword(A_WRITEPOS) < 0)
            g113_write_dword(A_WRITEPOS, A_WALKPOS);
        g200_copy_dwords(A_WALKPOS, 509680, 313344);
        g200_copy_dwords(A_TRIECLR, 15184624, 39168);
        g200_zero_dwords(15289072, 13056);
        g113_write_dword(A_TRIENEXT, 0);
        g113_write_dword(A_TRIESTART, 0);
        acb_root_w( A_TRIEBODY);
        acb_triecnt_w( 1);
        acb_outpos_w( 10027008);
        g200_trie_rebuild_from_bitmap();
        if (acb_mode() != 0)
            g113_stream_read(1345264, 417792);
        if ((u32)(file_size - (g113_read_dword(A_LOTOT) >> 3)) >= 417792u) continue;
        acb_bitlim_w( file_size + 1253376u - (g113_read_dword(A_LOTOT) >> 3));
        g113_write_dword(A_WEND, acb_bitlim() + A_WALKPOS);
        acb_bitlim_w( acb_bitlim() << 3);
    }
    outbits = g200_range_renormalize(outbits);
    g113_write_dword(A_LOCNT, g113_read_dword(A_LOCNT) + outbits);

    g200_last_bits = g113_read_dword(A_LOCNT);
    if (acb_mode() != 0) {
        u32 n = (outbits >> 3) + ((outbits & 7) ? 1u : 0u);

        g113_stream_write(A_BITBUF, n);

        return n;
    }

    {   u32 src = g113_read_dword(A_WRITEPOS);
        g113_stream_write(src, (acb_outpos() >> 3) + A_WALKPOS - src);
    }
    return file_size;
}

/* ---- 2.00c engine entry points (compiled AND reachable) ----
 * All 17 kernel functions have bodies and the acb200_core_* bodies call the
 * g200_* session directly.  The byte gate builds from this source and scores
 * TOTAL 90/0 with all 71 byte cells byte-exact against the committed native
 * oracles, and `make` builds with no warnings. */

static u32 g200_last_bits;
/* role: (unlisted) public API - return the bit count of the last encode
 * interface: no parameters; returns the bit count produced by the most recent encode (0 before
 *            the first encode). */
u32 acb200_core_last_bits(void) { return g200_last_bits; }

/* role: (unlisted) gate setter - write the format and the depth cells (the native writes both in one arm)
 * interface: fmt = the format code to publish [in]; depth = the context depth to publish [in];
 *            returns nothing; writes both the format cell (A_FMT) and the depth cell (A_DEPTH),
 *            as the native writes them in a single arm. */
void acb200_gate_set(u32 fmt, u32 depth) {
    g113_write_dword(A_FMT, fmt);              /* the native writes both in one arm */
    g113_write_dword(A_DEPTH, depth);
}

/* role: (unlisted) gate accessor - read the depth cell
 * interface: no parameters; returns the context depth currently published in the depth cell
 *            (A_DEPTH); a read accessor so the cell is observable without the console. */
/* read accessors: the cell has to be observable WITHOUT going through the
 * console, or a console that renders the mode from a constant masks it again
 * (that is exactly how this defect hid).  Same discipline as ACB200_DUMP. */
u32 acb200_gate_depth(void) { return g113_read_dword(A_DEPTH); }
/* role: (unlisted) gate accessor - read the format cell
 * interface: no parameters; returns the format code currently published in the format cell
 *            (A_FMT); a read accessor so the cell is observable without the console. */
u32 acb200_gate_fmt(void)   { return g113_read_dword(A_FMT); }

/* role: (unlisted) gate probe - append one CELLS record when ACB200_CELLPROBE is set
 * interface: site = the short call-site label for the record [in]; verb = the command letter being
 *            gated [in]; fmt = the format code passed in [in]; mode = the mode name to echo, or
 *            NULL [in]; returns nothing; appends one 'CELLS' line to the ACB200_CELLPROBE file
 *            when that environment variable is set (a no-op otherwise). */

void acb200_cell_probe(const char *site, const char *verb, u32 fmt,
                       const char *mode) {
    const char *p = getenv("ACB200_CELLPROBE");
    if (!p || !*p) return;
    FILE *f = fopen(p, "ab");
    if (!f) return;
    fprintf(f, "CELLS %-6s %-2s fmt=%u depth=%u cell_fmt=%u mode=%s\n",
            site, verb, fmt, g113_read_dword(A_DEPTH), g113_read_dword(A_FMT),
            mode ? mode : "-");
    fclose(f);
}
/* role: (unlisted) public API - thin forwarders to the 1.23c twin API (reset / set_progress)
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */
void acb200_core_reset_first_call(void) { acb123_core_reset_first_call(); }

static int g200_progress_want = 1;

/* role: (unlisted) UI - set the 2.00c progress flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */
void acb200_core_set_progress(int on) {
    g200_progress_want = on ? 1 : 0;
    g113_write_dword(A_PROGRESS, (u32)g200_progress_want);
}
/* role: (unlisted) public API - 2.00c encode entry (native g200_* session, wired)
 * interface: data = input bytes [in]; size = input byte count [in]; stream_off = starting
 *            position of the shared input cursor [in]; out_len = out slot for the archive
 *            length [out]; returns the output accumulator (the encoded archive). */
u8 *acb200_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off,
                                 u32 *out_len) {

    acb200_cell_probe("engine", "-", g113_read_dword(A_FMT), NULL);

    u32 fmt = g113_read_dword(A_FMT);
    u32 depth = g113_read_dword(A_DEPTH);
    g123_seed_image_blobs();
    g200_seed_image_blobs();
    acb200_gate_set(fmt, depth);
    g113_in = data; g113_inlen = size; g113_inpos = stream_off;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    acb_mode_w( 1);
    if (g200_engine_session(size) == 0) { *out_len = 0; return NULL; }
    *out_len = g113_outlen;
    return g113_out;
}
/* role: (unlisted) public API - 2.00c encode entry from cursor offset 0
 * interface: data = input bytes [in]; size = input byte count [in]; out_len = out slot for
 *            the archive length [out]; returns the encoded archive. */
u8 *acb200_core_encode_stream(const u8 *data, u32 size, u32 *out_len) {
    return acb200_core_encode_stream_at(data, size, 0, out_len);
}
/* role: (unlisted) public API - 2.00c decode entry at a cursor offset into the decoded text
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; stream_off = starting position of the shared code
 *            cursor [in]; out_len = out slot for the decoded length [out]; returns the
 *            decoded buffer. */
u8 *acb200_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                                 u32 stream_off, u32 *out_len) {

    { u32 fmt = g113_read_dword(A_FMT); u32 depth = g113_read_dword(A_DEPTH);
      g123_seed_image_blobs(); g200_seed_image_blobs(); acb200_gate_set(fmt, depth);
      g113_in = code; g113_inlen = code_len; g113_inpos = stream_off;
      g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
      acb_mode_w(0);
      g113_write_dword(49480, (u32)g200_progress_want); /* survives the image reset */
      g200_engine_session(file_size);
      acb200_cell_probe("engine", "-", fmt, NULL); /* KEPT: the gates read this */
      /* THE NATIVE RETURNS `size`, which is 0 on the catalogue phase, and still
       * emits the catalogue.  A 0 return is NOT a failure; treating it as one is
       * what produced "Error archive file" on every valid archive. */
      *out_len = g113_outlen;
      return g113_out; }
}
