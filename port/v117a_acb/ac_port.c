/* ac_core.c - ACB kernel, flat-memory port (v113b: 1.13b core; v117a: + 1.17a twin).
 * =========================================================================
 * p01..p06: the 1.13b engine, transcribed 1:1 from the native 1.13b image.
 * p07..p08: the 1.17a engine twin (g117_* symbols + acb117_core_* exports)
 * appended below, sharing the g113 arena/accessors and the p06 I/O pair
 * g113_stream_read/g113_stream_write.  The 1.17a engine is the ACTIVE one
 * in port/v117a_acb (acb.c calls acb117_core_*); the 1.13b engine stays in
 * the file as the version-ladder reference.
 *
 * Native data model kept: the 16 MiB flat image (grown from 8 MiB
 * for the 1.17a twin, whose maximum touch exceeds the 8 MiB bound) is
 * modelled by g113_mem[], indexed by the RUNTIME flat address the original
 * uses, so every byte the original touches lives at the same offset and
 * the port is structurally deterministic.  The .data blobs are re-seeded
 * on every API entry from acb_seed.h / acb_seed_117.h.
 *
 * Scope notes (conscious elisions, per project policy):
 *   - the magic CRC gate cell is satisfied by seeding, never recomputed;
 *   - the two structurally unreachable hooks are transcribed but never fire;
 *   - progress prints are cosmetic and kept;
 *   - the weight-adjustment rings are structural and kept;
 *   - aborts use the ctx_aborted flag plus the unwinding re-invoke.
 *
 * Provenance: the native addresses cited below are read from the 1.17a flat
 * image; the native-to-port correspondence, the addressing convention and the
 * image provenance are in port/v117a_acb/ENGINE_MAP_117a.md, not here.
 *
 * Built as: gcc -m32 -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable
 *           -DNDEBUG acb.c ac_port.c -lm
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

/* === 1.17a seeds: the two .data image blobs re-seeded at every API entry
 * (g113_seed_image_blobs), because both regions double as the twin's scratch.
 *
 * Both blobs are the 1.13b island CARRIED FORWARD, and that is measured, not
 * assumed: acb_seed_v117_code is byte-identical to acb_seed_v113_code and
 * occurs verbatim in NO 1.17a/1.23c/1.29b/2.00c image (only in the 1.13b image
 * at DS:0x9BA0, where it is the first 1745 bytes of the DEC window).
 * acb_seed_v117_config is treated as the 1.13b 138-byte block cut inside " Time "
 * (prefix v113_config[:100] == v117_config byte-verified against 108b/113b flat context in this repo).
 * **Not proven** as a native 1.17a on-disk block extracted separately (the 2352-B island is seeded independently).
 * This is an assumption/inheritance note.  The 1.17a .data moved: its "Invalid password"/"ACB.EXE CRC Error" strings sit at
 * DS:0xC649/0xC6EF, not at the 1.13b 0xC369/0xC3FF, so this blob cannot be
 * sourced from the 1.17a image -- it is the twin's snapshot (the self-CRC text
 * block whose CRC must be 0xC73F38D3, plus the 6 template weights {270,33,11,
 * 3,2,1}, sum 320, and the message strings).
 * Reference census on the 1.17a image (u32 and u16): DS:0x9BA0 and
 * DS:0xC3D4 have ZERO references; the native's own config is a 154-byte
 * block at DS:0xC6B4 (10 weights {1427,308,153,94,30,18,9,5,2,1}, sum 2047,
 * then five strings), and DS:0xC3D4 holds 1.17a listing text.  So this
 * 100-byte blob is a port-only snapshot for the retained g113 engine.
 * DYNAMIC (native 1.17a bf36f564..., one boot, -rtc 1997-04-25, -icount 10):
 * a real "r C:\ARCH.ACB C:\RT1" decode (7335 B -> 26639 B, md5 273640ac...)
 * wrote NOTHING to the 138-byte 1.13b block at DS:0xC3D4 -- 18 hardware Z2
 * write watchpoints (len 8, covering 0xC3D4..0xC464) had zero hits from
 * before the first stream read to the operation's " Time =" site, while a
 * decode-phase control on the model total DS:0x1E154 fired.  The 160 bytes
 * at DS:0xC3D4 are identical before and after and equal the 1.17a listing
 * text ("Size ... Date ... Time ... Attr ... Name"). === */
/* Provenance: byte-identical to acb_seed_v113_code (1.13b, first 1745B of 113b window flat slice). */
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
/* Provenance: byte-identical to materials/flat/113b_flat1409.bin [0x3208+0xC3D4 .. +100] (DS:0xC3D4, 100B, first 100B of 113b config block). NOT from 117a flat: 117a flat at DS:0xC3D4 contains different text; this is a carried-forward 113b snapshot (see notes above). */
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
 * at every API entry by the g117 seed section.  Byte-identical to the
 * 1.17a flat image (65912 B, md5 4eb64524155eab1f4d30d406730ee615, per
 * ENGINE_MAP_117a.md) at DS:0xC640 (= flat 0xf848); data md5
 * 89c8993083666516ae141c8e9d14c2e7. */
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
 * the length 43, and the slots are code, not help text.  Measured (runtime, 1.17a): see
 * Measured (runtime, 1.17a, QEMU/RSP instrumentation recorded in local worktree notes, not committed):
 * 0 Z3 read watchpoints on the table and on DS:0x6E40 in normal and forced-no-FPU boots; positive control
 * DS:0xC6B4 fired; body entered by a direct near call 0x6E52 from C-runtime startup (bypassing slots/table).
 * The stub check `sub edx,0x6E40; cmp edx,0x10` is value-provenance, not a table read.  Status:
 * orphaned RTL scaffolding (not read on observed paths).  The region mixes strings, pointers and
 * scalars, so it stays a raw snapshot: literals cannot preserve the non-string bytes, and this
 * array IS the native .data image at DS:0xC640. */
static const unsigned char acb_seed_117_data[2352] = {
    0x75,0x20,0x62,0x69,0x74,0x73,0x2E,0x0A,0x00,0x49,0x6E,0x76,0x61,0x6C,0x69,0x64,
    0x20,0x70,0x61,0x73,0x73,0x77,0x6F,0x72,0x64,0x20,0x21,0x21,0x00,0x46,0x6F,0x75,
    0x6E,0x64,0x20,0x45,0x72,0x72,0x6F,0x72,0x20,0x21,0x21,0x21,0x20,0x20,0x25,0x75,
    0x20,0x62,0x69,0x74,0x73,0x20,0x63,0x6F,0x72,0x72,0x65,0x63,0x74,0x65,0x64,0x20,
    0x21,0x21,0x21,0x0A,0x00,0x45,0x72,0x72,0x6F,0x72,0x20,0x6E,0x6F,0x74,0x20,0x66,
    0x6F,0x75,0x6E,0x64,0x2E,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x43,0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x69,0x73,0x20,0x73,0x61,0x76,0x65,0x64,
    0x2E,0x00,0x00,0x00,0x93,0x05,0x00,0x00,0x34,0x01,0x00,0x00,0x99,0x00,0x00,0x00,
    0x5E,0x00,0x00,0x00,0x1E,0x00,0x00,0x00,0x12,0x00,0x00,0x00,0x09,0x00,0x00,0x00,
    0x05,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x20,0x44,0x61,0x74,
    0x61,0x20,0x73,0x69,0x7A,0x65,0x3D,0x20,0x25,0x2D,0x31,0x30,0x75,0x0A,0x00,0x41,
    0x43,0x42,0x2E,0x45,0x58,0x45,0x20,0x43,0x52,0x43,0x20,0x45,0x72,0x72,0x6F,0x72,
    0x20,0x21,0x21,0x21,0x00,0x43,0x6F,0x64,0x65,0x20,0x73,0x69,0x7A,0x65,0x3D,0x20,
    0x25,0x75,0x20,0x20,0x52,0x61,0x74,0x69,0x6F,0x20,0x3D,0x20,0x25,0x75,0x25,0x25,
    0x20,0x00,0x20,0x54,0x69,0x6D,0x65,0x20,0x3D,0x20,0x25,0x64,0x20,0x73,0x65,0x63,
    0x2E,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x0A,0x00,0x50,0x61,0x73,0x73,0x65,0x64,
    0x2E,0x2E,0x2E,0x20,0x25,0x2D,0x32,0x75,0x20,0x25,0x25,0x20,0x0D,0x00,0x00,0x00,
    0x24,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x3F,
    0x13,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x3F,0x13,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,
    0x42,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,0x44,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,
    0x46,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,0x48,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,
    0x4A,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,0x4C,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,
    0x4E,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,0x50,0x6E,0x00,0x00,0x2B,0x00,0x00,0x00,
    0x71,0x02,0x00,0x00,0x70,0x00,0x1B,0x00,0x3E,0x26,0x00,0x00,0x78,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x46,0x6C,0x6F,0x61,0x74,0x69,0x6E,0x67,0x20,0x70,0x6F,0x69,0x6E,0x74,0x20,0x6E,
    0x6F,0x74,0x20,0x6C,0x6F,0x61,0x64,0x65,0x64,0x00,0x00,0x00,0x69,0x00,0x00,0x00,
    0x62,0x00,0x00,0x00,0x6F,0x00,0x00,0x00,0x64,0x00,0x00,0x00,0x75,0x00,0x00,0x00,
    0x78,0x00,0x00,0x00,0x70,0x00,0x00,0x00,0x58,0x00,0x00,0x00,0x73,0x00,0x00,0x00,
    0x63,0x00,0x00,0x00,0x65,0x00,0x00,0x00,0x45,0x00,0x00,0x00,0x66,0x00,0x00,0x00,
    0x67,0x00,0x00,0x00,0x47,0x00,0x00,0x00,0x5B,0x00,0x00,0x00,0x6E,0x00,0x00,0x00,
    0x25,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x4E,0x72,0x00,0x00,0xE7,0x72,0x00,0x00,
    0x15,0x73,0x00,0x00,0x43,0x73,0x00,0x00,0x67,0x73,0x00,0x00,0x71,0x73,0x00,0x00,
    0x71,0x73,0x00,0x00,0x71,0x73,0x00,0x00,0xAC,0x73,0x00,0x00,0x1B,0x74,0x00,0x00,
    0x9D,0x74,0x00,0x00,0x9D,0x74,0x00,0x00,0x9D,0x74,0x00,0x00,0x9D,0x74,0x00,0x00,
    0x9D,0x74,0x00,0x00,0xB1,0x74,0x00,0x00,0xE2,0x74,0x00,0x00,0xC8,0x75,0x00,0x00,
    0xD6,0x75,0x00,0x00,0x00,0x28,0x6E,0x75,0x6C,0x6C,0x29,0x00,0x30,0x00,0x30,0x78,
    0x00,0x30,0x58,0x00,0x46,0x6C,0x6F,0x61,0x74,0x69,0x6E,0x67,0x20,0x70,0x6F,0x69,
    0x6E,0x74,0x20,0x6E,0x6F,0x74,0x20,0x6C,0x6F,0x61,0x64,0x65,0x64,0x00,0x00,0x00,
    0x2D,0x00,0x00,0x00,0x2B,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x23,0x00,0x00,0x00,
    0x30,0x00,0x00,0x00,0x2A,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x78,0x00,0x00,
    0xF3,0x78,0x00,0x00,0xFA,0x78,0x00,0x00,0x01,0x79,0x00,0x00,0x08,0x79,0x00,0x00,
    0x0F,0x79,0x00,0x00,0x63,0x7E,0x00,0x00,0x6C,0x00,0x00,0x00,0x68,0x00,0x00,0x00,
    0x4C,0x00,0x00,0x00,0x4E,0x00,0x00,0x00,0x46,0x00,0x00,0x00,0xD9,0x79,0x00,0x00,
    0xE0,0x79,0x00,0x00,0xE7,0x79,0x00,0x00,0xEE,0x79,0x00,0x00,0xF5,0x79,0x00,0x00,
    0x73,0x00,0x00,0x00,0x25,0x00,0x00,0x00,0x63,0x00,0x00,0x00,0x64,0x00,0x00,0x00,
    0x69,0x00,0x00,0x00,0x62,0x00,0x00,0x00,0x6F,0x00,0x00,0x00,0x75,0x00,0x00,0x00,
    0x70,0x00,0x00,0x00,0x58,0x00,0x00,0x00,0x78,0x00,0x00,0x00,0x66,0x00,0x00,0x00,
    0x65,0x00,0x00,0x00,0x45,0x00,0x00,0x00,0x67,0x00,0x00,0x00,0x47,0x00,0x00,0x00,
    0x6E,0x00,0x00,0x00,0x25,0x7A,0x00,0x00,0x82,0x7A,0x00,0x00,0x88,0x7A,0x00,0x00,
    0xAD,0x7A,0x00,0x00,0xAD,0x7A,0x00,0x00,0xEF,0x7A,0x00,0x00,0xF8,0x7A,0x00,0x00,
    0x10,0x7B,0x00,0x00,0x2E,0x7B,0x00,0x00,0x5E,0x7B,0x00,0x00,0x63,0x7B,0x00,0x00,
    0xB8,0x7C,0x00,0x00,0xB8,0x7C,0x00,0x00,0xB8,0x7C,0x00,0x00,0xB8,0x7C,0x00,0x00,
    0xB8,0x7C,0x00,0x00,0xFD,0x7C,0x00,0x00,0x20,0x00,0x2B,0x00,0x2D,0x00,0x00,0x00,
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
    0x00,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x00,0x3A,0x5C,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x41,0x54,0x48,
    0x00,0x20,0x5C,0x00,0x5C,0x00,0x3A,0x00,0x2E,0x00,0x2E,0x2E,0x00,0x00,0x00,0x00,
    0x00,0x00,0x1F,0x00,0x3B,0x00,0x5A,0x00,0x78,0x00,0x97,0x00,0xB5,0x00,0xD4,0x00,
    0xF3,0x00,0x11,0x01,0x30,0x01,0x4E,0x01,0x6D,0x01,0x00,0x00,0xFC,0xCB,0x00,0x00,
    0x00,0x00,0x00,0x00,0xFC,0xCB,0x00,0x00,0x0A,0x48,0x65,0x61,0x70,0x20,0x69,0x73,
    0x20,0x63,0x6F,0x72,0x72,0x75,0x70,0x74,0x65,0x64,0x0A,0xD1,0x8F,0x00,0x00,0x00,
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
    0xC0,0x91,0x00,0x00,0x02,0x00,0x00,0x00,0x82,0x00,0x00,0x00,0x80,0x00,0x00,0x00,
    0x01,0x00,0x00,0x00,0x81,0x00,0x00,0x00,0x52,0x92,0x00,0x00,0x5E,0x92,0x00,0x00,
    0x5E,0x92,0x00,0x00,0x6B,0x92,0x00,0x00,0xC2,0x92,0x00,0x00,0x0D,0x0A,0x53,0x74,
    0x61,0x63,0x6B,0x20,0x4F,0x76,0x65,0x72,0x66,0x6C,0x6F,0x77,0x0D,0x0A,0x24,0x00,
    0x8D,0x9C,0x00,0x00,0xBC,0x9C,0x00,0x00,0xE6,0x9C,0x00,0x00,0xE2,0x91,0x00,0x00,
};

/* THE 1.17a DEC WINDOW (DS:0x9E80, 0x2010 bytes).
 *
 * The same class as the 1.23c DEC window, on an older rung: the native
 * stages the archive's code into this FIXED window with ONE read (flat
 * 0x8311 / 0x8325, i.e. the two DEC arms of the fresh-session setup) and NEVER
 * clears it on the decode path -- only the ENC path does, at flat 0x82f0 and
 * 0x7dc5 (`push 0x9e80; push 0x804; call 0x9f9c`, 0x804 Dwords = 0x2010 bytes).
 * So on a code stream shorter than the window every byte past the transferred
 * count is the program's OWN STATIC .data, and a TRUNCATED archive -- which
 * still declares its full `Data size` -- decodes that tail.
 *
 * A zero window restores df3e65be.. where the native restores ad25d884..
 * (first divergence at output byte 3915) and prints TWO progress rungs
 * (34 %, 68 %) where the native prints one.
 *
 * CONTENTS: the 1.17a flat image[0x3208+0x9E80 .. 0x3208+0xBE90),
 * i.e. DS:0x9E80..DS:0xBE8F.  MEASURED, not inferred
 * (the native 1.17a truncation dump, frozen -S -gdb, Z0 at the
 * return of BOTH DEC arms): after the 542-byte catalogue read the tail past the
 * read equals this image at 7666/7666 B, and after the 3997-byte data read at
 * 4211/4211 B.  The dumps are committed in that directory.
 *
 * INSTALLED IN THE FRESH-SESSION INIT ONLY (g117_session_init, the block
 * g117_skip_init skips), immediately before the session's own read: a CHAINED
 * context session must keep the carried window, which the native keeps by
 * jumping over the whole init block (0x8118 jne 0x8367).  The ENC branch zeroes
 * [40576,48784) right after the seed, so the seed is inert there.
 */
/* Restored from materials/flat/117a_flat1409.bin [0x3208+0x9E80 .. +0x2010] (DS:0x9E80, 8208B). Byte-identical. */
static const unsigned char acb_seed_v117_window[0x2010] = {
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x41,0x73,0x73,0x6F,0x63,0x69,0x61,0x74,0x69,0x76,0x65,0x20,0x43,0x6F,0x64,
    0x65,0x72,0x20,0x62,0x79,0x20,0x42,0x75,0x79,0x61,0x6E,0x6F,0x76,0x73,0x6B,0x79,
    0x0A,0x41,0x43,0x42,0x20,0x76,0x65,0x72,0x2E,0x31,0x2E,0x31,0x37,0x61,0x20,0x43,
    0x6F,0x70,0x79,0x72,0x69,0x67,0x68,0x74,0x20,0x28,0x63,0x29,0x20,0x31,0x39,0x39,
    0x34,0x2D,0x39,0x36,0x20,0x20,0x47,0x65,0x6F,0x72,0x67,0x65,0x20,0x42,0x75,0x79,
    0x61,0x6E,0x6F,0x76,0x73,0x6B,0x79,0x20,0x20,0x30,0x32,0x2E,0x31,0x35,0x2E,0x31,
    0x39,0x39,0x36,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x0A,0x55,0x73,0x61,
    0x67,0x65,0x3A,0x20,0x41,0x43,0x42,0x20,0x3C,0x63,0x6F,0x6D,0x6D,0x61,0x6E,0x64,
    0x3E,0x20,0x3C,0x5B,0x70,0x61,0x74,0x68,0x5C,0x5D,0x61,0x72,0x63,0x68,0x69,0x76,
    0x65,0x5F,0x6E,0x61,0x6D,0x65,0x3E,0x5B,0x22,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,
    0x5F,0x6E,0x61,0x6D,0x65,0x5D,0x20,0x5B,0x3C,0x5B,0x70,0x61,0x74,0x68,0x5C,0x5D,
    0x6D,0x61,0x73,0x6B,0x3E,0x5D,0x20,0x5B,0x2E,0x2E,0x2E,0x5D,0x0A,0x43,0x6F,0x6D,
    0x6D,0x61,0x6E,0x64,0x3A,0x20,0x62,0x20,0x2D,0x42,0x61,0x63,0x6B,0x75,0x70,0x20,
    0x66,0x69,0x6C,0x65,0x73,0x20,0x74,0x6F,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,
    0x20,0x77,0x69,0x74,0x68,0x20,0x72,0x65,0x63,0x75,0x72,0x73,0x65,0x20,0x73,0x75,
    0x62,0x64,0x69,0x72,0x65,0x63,0x74,0x6F,0x72,0x69,0x65,0x73,0x0A,0x4E,0x6F,0x74,
    0x65,0x3A,0x20,0x63,0x6F,0x6D,0x6D,0x61,0x6E,0x64,0x20,0x22,0x62,0x22,0x20,0x68,
    0x61,0x73,0x20,0x33,0x20,0x6D,0x6F,0x64,0x69,0x66,0x69,0x63,0x61,0x74,0x69,0x6F,
    0x6E,0x73,0x20,0x3A,0x20,0x22,0x42,0x22,0x20,0x46,0x41,0x53,0x54,0x2C,0x20,0x22,
    0x62,0x22,0x20,0x4E,0x4F,0x52,0x4D,0x41,0x4C,0x2C,0x20,0x22,0x75,0x22,0x20,0x4D,
    0x41,0x58,0x2E,0x0A,0x20,0x20,0x20,0x62,0x66,0x20,0x20,0x20,0x20,0x20,0x20,0x2D,
    0x42,0x61,0x63,0x6B,0x75,0x70,0x20,0x6F,0x6E,0x6C,0x79,0x20,0x66,0x69,0x6C,0x65,
    0x73,0x20,0x74,0x6F,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x20,0x77,0x69,0x74,
    0x68,0x6F,0x75,0x74,0x20,0x72,0x65,0x63,0x75,0x72,0x73,0x65,0x20,0x73,0x75,0x62,
    0x64,0x69,0x72,0x65,0x63,0x74,0x6F,0x72,0x69,0x65,0x73,0x0A,0x62,0x4E,0x20,0x7C,
    0x20,0x62,0x66,0x4E,0x20,0x20,0x20,0x2D,0x57,0x68,0x65,0x72,0x65,0x20,0x4E,0x20,
    0x69,0x73,0x20,0x73,0x69,0x7A,0x65,0x20,0x28,0x4B,0x62,0x29,0x20,0x6F,0x66,0x20,
    0x56,0x6F,0x6C,0x75,0x6D,0x65,0x73,0x20,0x28,0x65,0x6E,0x61,0x62,0x6C,0x65,0x20,
    0x6D,0x75,0x6C,0x74,0x69,0x70,0x6C,0x65,0x20,0x56,0x6F,0x6C,0x75,0x6D,0x65,0x73,
    0x29,0x0A,0x20,0x20,0x20,0x72,0x5B,0x50,0x53,0x57,0x5D,0x20,0x20,0x2D,0x52,0x65,
    0x73,0x74,0x6F,0x72,0x65,0x20,0x66,0x69,0x6C,0x65,0x73,0x20,0x66,0x72,0x6F,0x6D,
    0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x0A,0x20,0x20,0x20,0x6C,0x5B,0x50,0x53,
    0x57,0x5D,0x20,0x20,0x2D,0x4C,0x69,0x73,0x74,0x20,0x61,0x72,0x63,0x68,0x69,0x76,
    0x65,0x20,0x63,0x6F,0x6E,0x74,0x65,0x6E,0x74,0x73,0x20,0x20,0x20,0x20,0x4E,0x6F,
    0x74,0x65,0x3A,0x20,0x50,0x53,0x57,0x20,0x2D,0x70,0x61,0x73,0x73,0x77,0x6F,0x72,
    0x64,0x20,0x28,0x6C,0x65,0x6E,0x3C,0x31,0x37,0x29,0x20,0x63,0x61,0x6E,0x20,0x62,
    0x65,0x20,0x61,0x62,0x73,0x65,0x6E,0x74,0x0A,0x20,0x20,0x20,0x70,0x5B,0x50,0x53,
    0x57,0x5D,0x20,0x20,0x2D,0x45,0x72,0x72,0x6F,0x72,0x20,0x50,0x72,0x6F,0x74,0x65,
    0x63,0x74,0x69,0x6F,0x6E,0x20,0x20,0x2A,0x2E,0x61,0x63,0x62,0x2D,0x3E,0x2A,0x2E,
    0x61,0x63,0x70,0x0A,0x20,0x20,0x20,0x63,0x5B,0x50,0x53,0x57,0x5D,0x20,0x20,0x2D,
    0x45,0x72,0x72,0x6F,0x72,0x20,0x43,0x6F,0x72,0x72,0x65,0x63,0x74,0x69,0x6F,0x6E,
    0x0A,0x20,0x20,0x20,0x64,0x5B,0x50,0x53,0x57,0x5D,0x20,0x20,0x2D,0x44,0x65,0x70,
    0x72,0x6F,0x74,0x65,0x63,0x74,0x69,0x6F,0x6E,0x20,0x6F,0x66,0x20,0x61,0x72,0x63,
    0x68,0x69,0x76,0x65,0x20,0x20,0x2A,0x2E,0x61,0x63,0x70,0x2D,0x3E,0x2A,0x2E,0x61,
    0x63,0x62,0x0A,0x45,0x58,0x41,0x4D,0x50,0x4C,0x45,0x53,0x3A,0x20,0x41,0x43,0x42,
    0x20,0x62,0x20,0x77,0x69,0x6E,0x20,0x63,0x3A,0x5C,0x77,0x69,0x6E,0x20,0x20,0x2D,
    0x70,0x61,0x63,0x6B,0x69,0x6E,0x67,0x20,0x6F,0x66,0x20,0x74,0x68,0x65,0x20,0x63,
    0x61,0x74,0x61,0x6C,0x6F,0x67,0x75,0x65,0x20,0x57,0x49,0x4E,0x20,0x77,0x69,0x74,
    0x68,0x20,0x73,0x75,0x62,0x64,0x69,0x72,0x65,0x63,0x74,0x6F,0x72,0x69,0x65,0x73,
    0x0A,0x41,0x43,0x42,0x20,0x42,0x33,0x36,0x30,0x20,0x64,0x3A,0x5C,0x61,0x77,0x69,
    0x6E,0x20,0x63,0x3A,0x5C,0x77,0x69,0x6E,0x5C,0x2A,0x2E,0x2A,0x20,0x2D,0x46,0x41,
    0x53,0x54,0x20,0x70,0x61,0x63,0x6B,0x69,0x6E,0x67,0x20,0x69,0x6E,0x20,0x6D,0x75,
    0x6C,0x74,0x69,0x76,0x6F,0x6C,0x75,0x6D,0x65,0x20,0x61,0x72,0x63,0x68,0x69,0x76,
    0x65,0x20,0x28,0x33,0x36,0x30,0x20,0x4B,0x62,0x2E,0x29,0x0A,0x41,0x43,0x42,0x20,
    0x72,0x20,0x64,0x3A,0x5C,0x61,0x77,0x69,0x6E,0x20,0x65,0x3A,0x5C,0x77,0x69,0x6E,
    0x33,0x20,0x20,0x20,0x20,0x2D,0x69,0x6E,0x20,0x63,0x61,0x74,0x61,0x6C,0x6F,0x67,
    0x75,0x65,0x20,0x57,0x49,0x4E,0x33,0x20,0x63,0x6F,0x70,0x79,0x20,0x63,0x3A,0x5C,
    0x77,0x69,0x6E,0x5C,0x2A,0x2E,0x2A,0x20,0x77,0x69,0x74,0x68,0x20,0x73,0x75,0x62,
    0x64,0x69,0x72,0x65,0x63,0x74,0x6F,0x72,0x69,0x65,0x73,0x0A,0x41,0x43,0x42,0x20,
    0x75,0x66,0x35,0x33,0x70,0x4B,0x55,0x4B,0x20,0x77,0x72,0x63,0x20,0x63,0x3A,0x5C,
    0x77,0x69,0x6E,0x5C,0x2A,0x2E,0x72,0x63,0x20,0x2D,0x4D,0x41,0x58,0x2E,0x70,0x61,
    0x63,0x6B,0x69,0x6E,0x67,0x20,0x6F,0x66,0x20,0x6F,0x6E,0x6C,0x79,0x20,0x66,0x69,
    0x6C,0x65,0x73,0x20,0x2A,0x2E,0x72,0x63,0x20,0x66,0x72,0x6F,0x6D,0x20,0x63,0x61,
    0x74,0x61,0x6C,0x6F,0x67,0x75,0x65,0x20,0x57,0x49,0x4E,0x0A,0x69,0x6E,0x20,0x6D,
    0x75,0x6C,0x74,0x69,0x76,0x6F,0x6C,0x75,0x6D,0x65,0x20,0x61,0x72,0x63,0x68,0x69,
    0x76,0x65,0x20,0x28,0x35,0x33,0x4B,0x62,0x29,0x20,0x77,0x69,0x74,0x68,0x20,0x73,
    0x65,0x74,0x74,0x69,0x6E,0x67,0x20,0x6F,0x66,0x20,0x70,0x72,0x6F,0x74,0x65,0x63,
    0x74,0x69,0x6F,0x6E,0x20,0x6D,0x6F,0x64,0x65,0x20,0x77,0x69,0x74,0x68,0x20,0x70,
    0x61,0x73,0x73,0x77,0x6F,0x72,0x64,0x3D,0x4B,0x55,0x4B,0x0A,0x41,0x43,0x42,0x20,
    0x6C,0x4B,0x55,0x4B,0x20,0x20,0x77,0x72,0x63,0x20,0x2D,0x63,0x6F,0x6E,0x74,0x65,
    0x6E,0x74,0x73,0x20,0x6F,0x66,0x20,0x77,0x72,0x63,0x2E,0x3F,0x3F,0x70,0x20,0x20,
    0x20,0x20,0x4E,0x6F,0x74,0x65,0x3A,0x20,0x41,0x66,0x74,0x65,0x72,0x20,0x72,0x2D,
    0x6F,0x70,0x65,0x72,0x61,0x74,0x69,0x6F,0x6E,0x20,0x77,0x72,0x63,0x2E,0x3F,0x3F,
    0x70,0x2D,0x3E,0x77,0x72,0x63,0x2E,0x3F,0x3F,0x62,0x0A,0x41,0x43,0x42,0x20,0x72,
    0x4B,0x55,0x4B,0x20,0x20,0x77,0x72,0x63,0x20,0x2D,0x72,0x65,0x73,0x74,0x6F,0x72,
    0x65,0x20,0x61,0x6C,0x6C,0x20,0x64,0x61,0x74,0x61,0x20,0x66,0x72,0x6F,0x6D,0x20,
    0x77,0x72,0x63,0x2E,0x3F,0x3F,0x70,0x20,0x69,0x6E,0x20,0x74,0x68,0x65,0x20,0x63,
    0x75,0x72,0x72,0x65,0x6E,0x74,0x20,0x63,0x61,0x74,0x61,0x6C,0x6F,0x67,0x75,0x65,
    0x0A,0x41,0x43,0x42,0x20,0x70,0x41,0x4C,0x6D,0x41,0x20,0x77,0x72,0x63,0x20,0x2D,
    0x73,0x65,0x74,0x74,0x69,0x6E,0x67,0x20,0x6F,0x66,0x20,0x70,0x72,0x6F,0x74,0x65,
    0x63,0x74,0x69,0x6F,0x6E,0x20,0x6D,0x6F,0x64,0x65,0x20,0x77,0x69,0x74,0x68,0x20,
    0x70,0x61,0x73,0x73,0x77,0x6F,0x72,0x64,0x3D,0x41,0x4C,0x6D,0x41,0x20,0x20,0x77,
    0x72,0x63,0x2E,0x3F,0x3F,0x62,0x2D,0x3E,0x77,0x72,0x63,0x2E,0x3F,0x3F,0x70,0x0A,
    0x41,0x43,0x42,0x20,0x63,0x41,0x4C,0x6D,0x41,0x20,0x77,0x72,0x63,0x20,0x2D,0x74,
    0x65,0x73,0x74,0x69,0x6E,0x67,0x20,0x61,0x6E,0x64,0x20,0x63,0x6F,0x72,0x72,0x65,
    0x63,0x74,0x69,0x6E,0x67,0x20,0x6F,0x66,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,
    0x20,0x77,0x72,0x63,0x2E,0x3F,0x3F,0x70,0x0A,0x41,0x43,0x42,0x20,0x64,0x41,0x4C,
    0x6D,0x41,0x20,0x77,0x72,0x63,0x20,0x2D,0x64,0x65,0x70,0x72,0x6F,0x74,0x65,0x63,
    0x74,0x65,0x64,0x20,0x77,0x72,0x63,0x2E,0x3F,0x3F,0x70,0x2D,0x3E,0x77,0x72,0x63,
    0x2E,0x3F,0x3F,0x62,0x0A,0x49,0x66,0x20,0x79,0x6F,0x75,0x20,0x77,0x61,0x6E,0x74,
    0x20,0x74,0x6F,0x20,0x75,0x73,0x65,0x20,0x41,0x43,0x42,0x20,0x6F,0x6E,0x20,0x61,
    0x20,0x72,0x65,0x67,0x75,0x6C,0x61,0x72,0x20,0x62,0x61,0x73,0x69,0x73,0x2C,0x20,
    0x74,0x72,0x61,0x6E,0x73,0x66,0x65,0x72,0x20,0x55,0x53,0x20,0x24,0x35,0x30,0x20,
    0x6F,0x6E,0x20,0x74,0x68,0x65,0x20,0x61,0x63,0x63,0x6F,0x75,0x6E,0x74,0x3A,0x0A,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x53,0x2E,0x57,0x2E,0x49,0x2E,0x46,0x2E,
    0x54,0x3A,0x20,0x41,0x42,0x4B,0x5A,0x4B,0x5A,0x4B,0x58,0x2C,0x20,0x41,0x54,0x20,
    0x59,0x52,0x20,0x41,0x4C,0x4D,0x41,0x54,0x59,0x20,0x42,0x52,0x41,0x4E,0x43,0x48,
    0x20,0x41,0x43,0x43,0x4F,0x55,0x4E,0x54,0x20,0x30,0x31,0x35,0x31,0x31,0x37,0x30,
    0x31,0x38,0x0A,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x70,0x72,0x65,0x73,0x73,0x20,0x61,0x6E,0x79,0x20,0x6B,0x65,0x79,
    0x20,0x74,0x6F,0x20,0x63,0x6F,0x6E,0x74,0x69,0x6E,0x75,0x65,0x20,0x2E,0x2E,0x2E,
    0x2E,0x2E,0x2E,0x00,0x0A,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x22,0x54,0x41,0x55,0x47,
    0x48,0x54,0x20,0x43,0x48,0x41,0x4E,0x4E,0x45,0x4C,0x22,0x20,0x2D,0x20,0x4D,0x4F,
    0x44,0x45,0x3A,0x0A,0x22,0x54,0x61,0x75,0x67,0x68,0x74,0x20,0x43,0x68,0x61,0x6E,
    0x6E,0x65,0x6C,0x22,0x20,0x2D,0x20,0x63,0x6F,0x6D,0x70,0x72,0x65,0x73,0x73,0x69,
    0x6F,0x6E,0x20,0x6F,0x66,0x20,0x61,0x6E,0x6F,0x74,0x68,0x65,0x72,0x20,0x70,0x6F,
    0x72,0x74,0x69,0x6F,0x6E,0x20,0x6F,0x66,0x20,0x69,0x6E,0x66,0x6F,0x72,0x6D,0x61,
    0x74,0x69,0x6F,0x6E,0x20,0x74,0x61,0x6B,0x69,0x6E,0x67,0x20,0x69,0x6E,0x74,0x6F,
    0x0A,0x61,0x63,0x63,0x6F,0x75,0x6E,0x74,0x20,0x61,0x6C,0x6C,0x20,0x65,0x61,0x72,
    0x6C,0x69,0x65,0x72,0x20,0x63,0x6F,0x6D,0x70,0x72,0x65,0x73,0x73,0x65,0x64,0x20,
    0x69,0x6E,0x66,0x6F,0x72,0x6D,0x61,0x74,0x69,0x6F,0x6E,0x20,0x2D,0x63,0x6F,0x6E,
    0x74,0x65,0x78,0x74,0x2E,0x20,0x46,0x6F,0x72,0x20,0x65,0x78,0x61,0x6D,0x70,0x6C,
    0x65,0x3A,0x20,0x79,0x6F,0x75,0x20,0x74,0x72,0x61,0x6E,0x73,0x6D,0x69,0x74,0x0A,
    0x62,0x79,0x20,0x6D,0x6F,0x64,0x65,0x6D,0x20,0x61,0x20,0x63,0x6F,0x72,0x72,0x65,
    0x63,0x74,0x65,0x64,0x20,0x76,0x65,0x72,0x73,0x69,0x6F,0x6E,0x20,0x6F,0x66,0x20,
    0x74,0x68,0x65,0x20,0x74,0x65,0x78,0x74,0x20,0x74,0x72,0x61,0x6E,0x73,0x6D,0x69,
    0x74,0x74,0x65,0x64,0x20,0x79,0x65,0x73,0x74,0x65,0x72,0x64,0x61,0x79,0x2E,0x20,
    0x49,0x6E,0x20,0x74,0x68,0x69,0x73,0x20,0x63,0x61,0x73,0x65,0x0A,0x69,0x74,0x27,
    0x73,0x20,0x70,0x6F,0x73,0x73,0x69,0x62,0x6C,0x65,0x20,0x74,0x6F,0x20,0x65,0x78,
    0x70,0x65,0x63,0x74,0x20,0x31,0x30,0x30,0x2D,0x74,0x69,0x6D,0x65,0x20,0x63,0x6F,
    0x6D,0x70,0x72,0x65,0x73,0x73,0x69,0x6F,0x6E,0x2C,0x20,0x69,0x6E,0x20,0x6F,0x74,
    0x68,0x65,0x72,0x20,0x77,0x6F,0x72,0x64,0x73,0x2C,0x20,0x6F,0x6E,0x6C,0x79,0x20,
    0x74,0x68,0x65,0x20,0x6C,0x61,0x74,0x65,0x73,0x74,0x0A,0x69,0x6E,0x66,0x6F,0x72,
    0x6D,0x61,0x74,0x69,0x6F,0x6E,0x20,0x77,0x61,0x73,0x20,0x74,0x72,0x61,0x6E,0x73,
    0x6D,0x69,0x74,0x74,0x65,0x64,0x2E,0x20,0x42,0x65,0x73,0x69,0x64,0x65,0x73,0x2C,
    0x20,0x74,0x68,0x65,0x72,0x65,0x27,0x73,0x20,0x61,0x20,0x70,0x6F,0x73,0x73,0x69,
    0x62,0x69,0x6C,0x69,0x74,0x79,0x20,0x74,0x6F,0x20,0x6D,0x61,0x78,0x69,0x6D,0x69,
    0x7A,0x65,0x0A,0x63,0x6F,0x6D,0x70,0x72,0x65,0x73,0x73,0x69,0x6F,0x6E,0x20,0x6F,
    0x66,0x20,0x74,0x68,0x65,0x20,0x64,0x61,0x74,0x61,0x20,0x6F,0x66,0x20,0x61,0x20,
    0x63,0x65,0x72,0x74,0x61,0x69,0x6E,0x20,0x74,0x79,0x70,0x65,0x2E,0x20,0x46,0x6F,
    0x72,0x20,0x65,0x78,0x61,0x6D,0x70,0x6C,0x65,0x2C,0x20,0x63,0x72,0x65,0x61,0x74,
    0x65,0x20,0x61,0x20,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x66,0x72,0x6F,0x6D,
    0x0A,0x74,0x68,0x65,0x20,0x66,0x69,0x6C,0x65,0x73,0x20,0x2A,0x2E,0x74,0x78,0x74,
    0x20,0x61,0x6E,0x64,0x20,0x75,0x73,0x65,0x20,0x74,0x68,0x69,0x73,0x20,0x74,0x78,
    0x74,0x2D,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x74,0x6F,0x20,0x63,0x6F,0x6D,
    0x70,0x72,0x65,0x73,0x73,0x20,0x74,0x78,0x74,0x2D,0x66,0x69,0x6C,0x65,0x73,0x2E,
    0x20,0x49,0x6E,0x20,0x61,0x64,0x64,0x69,0x74,0x69,0x6F,0x6E,0x2C,0x0A,0x73,0x75,
    0x63,0x68,0x20,0x61,0x6E,0x20,0x61,0x70,0x70,0x72,0x6F,0x61,0x63,0x68,0x20,0x65,
    0x6E,0x73,0x75,0x72,0x65,0x73,0x20,0x61,0x64,0x64,0x69,0x74,0x69,0x6F,0x6E,0x61,
    0x6C,0x20,0x64,0x61,0x74,0x61,0x20,0x70,0x72,0x6F,0x74,0x65,0x63,0x74,0x69,0x6F,
    0x6E,0x20,0x61,0x67,0x61,0x69,0x6E,0x73,0x74,0x20,0x6E,0x6F,0x6E,0x2D,0x61,0x75,
    0x74,0x68,0x6F,0x72,0x69,0x73,0x65,0x64,0x0A,0x61,0x63,0x63,0x65,0x73,0x73,0x20,
    0x2D,0x69,0x74,0x27,0x73,0x20,0x69,0x6D,0x70,0x6F,0x73,0x73,0x69,0x62,0x6C,0x65,
    0x20,0x69,0x6E,0x20,0x70,0x72,0x69,0x6E,0x63,0x69,0x70,0x6C,0x65,0x20,0x77,0x69,
    0x74,0x68,0x6F,0x75,0x74,0x20,0x6B,0x6E,0x6F,0x77,0x6C,0x65,0x64,0x67,0x65,0x20,
    0x6F,0x66,0x20,0x74,0x68,0x65,0x20,0x77,0x68,0x6F,0x6C,0x65,0x20,0x62,0x61,0x63,
    0x6B,0x67,0x72,0x6F,0x75,0x6E,0x64,0x0A,0x64,0x61,0x74,0x61,0x20,0x62,0x65,0x69,
    0x6E,0x67,0x20,0x64,0x65,0x63,0x6F,0x64,0x65,0x64,0x2E,0x20,0x49,0x6E,0x20,0x75,
    0x6E,0x70,0x61,0x63,0x6B,0x69,0x6E,0x67,0x20,0x74,0x68,0x65,0x20,0x63,0x6F,0x6E,
    0x74,0x65,0x78,0x74,0x20,0x73,0x68,0x6F,0x75,0x6C,0x64,0x20,0x62,0x65,0x20,0x74,
    0x68,0x65,0x20,0x73,0x61,0x6D,0x65,0x20,0x61,0x73,0x20,0x69,0x6E,0x20,0x70,0x61,
    0x63,0x6B,0x69,0x6E,0x67,0x2E,0x0A,0x54,0x68,0x65,0x20,0x63,0x6F,0x6E,0x74,0x65,
    0x78,0x74,0x20,0x66,0x69,0x6C,0x65,0x20,0x69,0x73,0x20,0x72,0x65,0x6E,0x65,0x77,
    0x65,0x64,0x20,0x65,0x61,0x63,0x68,0x20,0x74,0x69,0x6D,0x65,0x20,0x69,0x74,0x20,
    0x69,0x73,0x20,0x75,0x73,0x65,0x64,0x2E,0x20,0x46,0x6F,0x72,0x20,0x65,0x78,0x61,
    0x6D,0x70,0x6C,0x65,0x3A,0x20,0x79,0x6F,0x75,0x20,0x70,0x61,0x63,0x6B,0x65,0x64,
    0x20,0x74,0x68,0x65,0x0A,0x74,0x65,0x78,0x74,0x20,0x6F,0x66,0x20,0x61,0x6E,0x20,
    0x61,0x67,0x72,0x65,0x65,0x6D,0x65,0x6E,0x74,0x20,0x75,0x73,0x69,0x6E,0x67,0x20,
    0x74,0x68,0x65,0x20,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,0x2C,0x20,0x74,0x68,0x65,
    0x20,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x66,0x69,0x6C,0x65,0x20,0x77,0x61,
    0x73,0x20,0x72,0x65,0x6E,0x65,0x77,0x65,0x64,0x20,0x61,0x6E,0x64,0x20,0x63,0x61,
    0x6E,0x27,0x74,0x0A,0x62,0x65,0x20,0x75,0x73,0x65,0x64,0x20,0x74,0x6F,0x20,0x75,
    0x6E,0x70,0x61,0x63,0x6B,0x20,0x74,0x68,0x65,0x20,0x72,0x65,0x63,0x65,0x69,0x76,
    0x65,0x64,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x20,0x62,0x75,0x74,0x20,0x74,
    0x68,0x65,0x20,0x72,0x65,0x63,0x65,0x69,0x76,0x69,0x6E,0x67,0x20,0x70,0x61,0x72,
    0x74,0x79,0x20,0x28,0x69,0x6E,0x20,0x6F,0x75,0x72,0x20,0x65,0x78,0x61,0x6D,0x70,
    0x6C,0x65,0x0A,0x22,0x6F,0x66,0x66,0x69,0x63,0x65,0x22,0x29,0x20,0x68,0x61,0x73,
    0x20,0x61,0x20,0x79,0x65,0x73,0x74,0x65,0x72,0x64,0x61,0x79,0x27,0x73,0x20,0x63,
    0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x69,0x64,0x65,0x6E,0x74,0x69,0x63,0x61,0x6C,
    0x20,0x74,0x6F,0x20,0x79,0x6F,0x75,0x72,0x73,0x20,0x75,0x70,0x20,0x74,0x6F,0x20,
    0x74,0x68,0x65,0x20,0x6C,0x61,0x74,0x65,0x73,0x74,0x0A,0x70,0x61,0x63,0x6B,0x69,
    0x6E,0x67,0x2C,0x20,0x74,0x68,0x61,0x74,0x20,0x69,0x73,0x20,0x77,0x68,0x79,0x20,
    0x74,0x68,0x65,0x20,0x74,0x72,0x61,0x6E,0x73,0x6D,0x69,0x74,0x74,0x65,0x64,0x20,
    0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x20,0x69,0x6E,0x20,0x74,0x68,0x65,0x20,0x6F,
    0x66,0x66,0x69,0x63,0x65,0x20,0x77,0x69,0x6C,0x6C,0x20,0x62,0x65,0x20,0x75,0x6E,
    0x70,0x61,0x63,0x6B,0x65,0x64,0x0A,0x61,0x6E,0x64,0x20,0x74,0x68,0x65,0x20,0x63,
    0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x66,0x69,0x6C,0x65,0x20,0x77,0x69,0x6C,0x6C,
    0x20,0x62,0x65,0x20,0x72,0x65,0x6E,0x65,0x77,0x65,0x64,0x20,0x61,0x6E,0x64,0x20,
    0x69,0x64,0x65,0x6E,0x74,0x69,0x63,0x61,0x6C,0x20,0x74,0x6F,0x20,0x79,0x6F,0x75,
    0x72,0x73,0x2E,0x20,0x49,0x66,0x20,0x79,0x6F,0x75,0x20,0x77,0x61,0x6E,0x74,0x20,
    0x74,0x6F,0x0A,0x62,0x61,0x6E,0x20,0x72,0x65,0x6E,0x65,0x77,0x61,0x6C,0x20,0x6F,
    0x66,0x20,0x74,0x68,0x65,0x20,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,0x66,0x69,
    0x6C,0x65,0x20,0x73,0x65,0x74,0x20,0x69,0x74,0x20,0x69,0x6E,0x20,0x52,0x65,0x61,
    0x64,0x5F,0x4F,0x6E,0x6C,0x79,0x2E,0x0A,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x45,0x58,0x41,0x4D,0x50,0x4C,0x45,0x3A,0x0A,0x41,0x43,0x42,0x20,0x62,0x20,0x6A,
    0x6F,0x68,0x6E,0x22,0x6F,0x66,0x66,0x69,0x63,0x65,0x2E,0x6A,0x6F,0x6E,0x20,0x6A,
    0x6F,0x68,0x6E,0x2E,0x74,0x78,0x74,0x20,0x2D,0x20,0x4A,0x6F,0x68,0x6E,0x20,0x74,
    0x72,0x61,0x6E,0x73,0x6D,0x69,0x74,0x74,0x65,0x64,0x20,0x74,0x6F,0x20,0x74,0x68,
    0x65,0x20,0x6F,0x66,0x66,0x69,0x63,0x65,0x20,0x61,0x20,0x72,0x65,0x6E,0x65,0x77,
    0x65,0x64,0x20,0x74,0x65,0x78,0x74,0x0A,0x41,0x43,0x42,0x20,0x72,0x20,0x6A,0x6F,
    0x68,0x6E,0x22,0x6A,0x6F,0x68,0x6E,0x2E,0x6F,0x66,0x73,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x2D,0x20,0x74,0x68,0x65,0x20,0x6F,0x66,0x66,
    0x69,0x63,0x65,0x20,0x75,0x6E,0x70,0x61,0x63,0x6B,0x65,0x64,0x20,0x74,0x68,0x65,
    0x20,0x74,0x72,0x61,0x6E,0x73,0x6D,0x69,0x74,0x74,0x65,0x64,0x20,0x74,0x65,0x78,
    0x74,0x2E,0x0A,0x49,0x6E,0x20,0x74,0x68,0x65,0x20,0x67,0x69,0x76,0x65,0x6E,0x20,
    0x65,0x78,0x61,0x6D,0x70,0x6C,0x65,0x20,0x74,0x68,0x65,0x20,0x6E,0x61,0x6D,0x65,
    0x20,0x6F,0x66,0x20,0x74,0x68,0x65,0x20,0x63,0x6F,0x6E,0x74,0x65,0x78,0x74,0x20,
    0x66,0x69,0x6C,0x65,0x20,0x69,0x73,0x20,0x63,0x6F,0x6E,0x76,0x65,0x6E,0x69,0x65,
    0x6E,0x74,0x20,0x74,0x6F,0x20,0x62,0x65,0x0A,0x69,0x6E,0x74,0x65,0x72,0x70,0x72,
    0x65,0x74,0x65,0x64,0x20,0x61,0x73,0x20,0x61,0x64,0x64,0x72,0x65,0x73,0x73,0x2C,
    0x20,0x66,0x6F,0x72,0x20,0x4A,0x6F,0x68,0x6E,0x20,0x69,0x74,0x20,0x68,0x61,0x73,
    0x20,0x74,0x68,0x65,0x20,0x6E,0x61,0x6D,0x65,0x20,0x22,0x6F,0x66,0x66,0x69,0x63,
    0x65,0x2E,0x6A,0x6F,0x6E,0x22,0x20,0x61,0x6E,0x64,0x20,0x69,0x6E,0x20,0x74,0x68,
    0x65,0x0A,0x6F,0x66,0x66,0x69,0x63,0x65,0x20,0x74,0x68,0x65,0x20,0x6E,0x61,0x6D,
    0x65,0x20,0x22,0x6A,0x6F,0x68,0x6E,0x2E,0x6F,0x66,0x73,0x22,0x2E,0x0A,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x50,0x72,0x65,0x73,0x73,0x20,0x61,0x6E,0x79,0x20,0x6B,0x65,0x79,0x20,0x74,
    0x6F,0x20,0x63,0x6F,0x6E,0x74,0x69,0x6E,0x75,0x65,0x20,0x2E,0x2E,0x2E,0x2E,0x2E,
    0x2E,0x00,0x0A,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x41,0x47,0x52,0x45,0x45,
    0x4D,0x45,0x4E,0x54,0x53,0x3A,0x0A,0x41,0x43,0x42,0x20,0x2D,0x20,0x64,0x6F,0x65,
    0x73,0x20,0x6E,0x6F,0x74,0x20,0x68,0x61,0x76,0x65,0x20,0x61,0x20,0x70,0x6F,0x73,
    0x73,0x69,0x62,0x69,0x6C,0x69,0x74,0x79,0x20,0x74,0x6F,0x20,0x61,0x64,0x64,0x2F,
    0x74,0x61,0x6B,0x65,0x20,0x6F,0x75,0x74,0x20,0x6F,0x6E,0x65,0x20,0x6F,0x72,0x20,
    0x73,0x65,0x76,0x65,0x72,0x61,0x6C,0x20,0x66,0x69,0x6C,0x65,0x73,0x0A,0x20,0x20,
    0x20,0x20,0x20,0x20,0x69,0x6E,0x2F,0x6F,0x75,0x74,0x20,0x6F,0x66,0x20,0x74,0x68,
    0x65,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x20,0x2D,0x20,0x6F,0x6E,0x6C,0x79,
    0x20,0x61,0x6C,0x6C,0x20,0x74,0x68,0x65,0x20,0x64,0x61,0x74,0x61,0x2E,0x0A,0x2D,
    0x20,0x66,0x69,0x6C,0x65,0x73,0x20,0x77,0x69,0x74,0x68,0x20,0x61,0x74,0x74,0x72,
    0x69,0x62,0x75,0x74,0x65,0x73,0x3A,0x20,0x68,0x69,0x64,0x64,0x65,0x6E,0x2C,0x20,
    0x73,0x79,0x73,0x74,0x65,0x6D,0x2C,0x20,0x72,0x65,0x61,0x64,0x5F,0x6F,0x6E,0x6C,
    0x79,0x20,0x61,0x72,0x65,0x20,0x70,0x6C,0x61,0x63,0x65,0x64,0x20,0x74,0x6F,0x20,
    0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x20,0x74,0x6F,0x6F,0x0A,0x2D,0x20,0x43,0x6F,
    0x6D,0x6D,0x61,0x6E,0x64,0x73,0x3A,0x20,0x6C,0x2C,0x70,0x2C,0x63,0x2C,0x64,0x20,
    0x63,0x61,0x6E,0x20,0x62,0x65,0x20,0x75,0x73,0x65,0x64,0x20,0x69,0x6E,0x20,0x74,
    0x68,0x65,0x20,0x22,0x54,0x6F,0x75,0x67,0x68,0x74,0x20,0x43,0x68,0x61,0x6E,0x6E,
    0x65,0x6C,0x22,0x2D,0x6D,0x6F,0x64,0x65,0x0A,0x2D,0x20,0x73,0x69,0x7A,0x65,0x73,
    0x20,0x6F,0x66,0x20,0x74,0x68,0x65,0x20,0x63,0x6F,0x6D,0x70,0x72,0x65,0x73,0x73,
    0x65,0x64,0x20,0x64,0x61,0x74,0x61,0x20,0x61,0x72,0x65,0x20,0x6E,0x6F,0x74,0x20,
    0x6C,0x69,0x6D,0x69,0x74,0x65,0x64,0x2C,0x20,0x62,0x75,0x74,0x20,0x74,0x68,0x65,
    0x20,0x6D,0x61,0x78,0x69,0x6D,0x75,0x6D,0x20,0x73,0x65,0x70,0x61,0x72,0x61,0x74,
    0x65,0x20,0x66,0x69,0x6C,0x65,0x0A,0x20,0x20,0x73,0x69,0x7A,0x65,0x20,0x69,0x73,
    0x20,0x36,0x34,0x20,0x4D,0x62,0x2E,0x0A,0x2D,0x20,0x49,0x66,0x20,0x74,0x68,0x65,
    0x72,0x65,0x20,0x69,0x73,0x20,0x6E,0x6F,0x74,0x20,0x65,0x6E,0x6F,0x75,0x67,0x68,
    0x20,0x64,0x69,0x73,0x6B,0x20,0x73,0x70,0x61,0x63,0x65,0x20,0x6D,0x75,0x6C,0x74,
    0x69,0x76,0x6F,0x6C,0x75,0x6D,0x65,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x20,
    0x69,0x73,0x20,0x63,0x72,0x65,0x61,0x74,0x65,0x64,0x0A,0x20,0x20,0x61,0x75,0x74,
    0x6F,0x6D,0x61,0x74,0x69,0x63,0x61,0x6C,0x6C,0x79,0x21,0x20,0x20,0x28,0x31,0x20,
    0x4B,0x62,0x20,0x3D,0x3D,0x20,0x31,0x30,0x32,0x34,0x20,0x62,0x79,0x74,0x65,0x73,
    0x29,0x0A,0x2D,0x20,0x6E,0x61,0x6D,0x65,0x20,0x6F,0x66,0x20,0x74,0x68,0x65,0x20,
    0x66,0x69,0x72,0x73,0x74,0x20,0x76,0x6F,0x6C,0x75,0x6D,0x65,0x20,0x2A,0x2E,0x30,
    0x30,0x62,0x2E,0x2E,0x2E,0x73,0x65,0x63,0x6F,0x6E,0x64,0x20,0x2A,0x2E,0x30,0x31,
    0x62,0x2E,0x2E,0x2E,0x65,0x6C,0x65,0x76,0x65,0x6E,0x74,0x68,0x20,0x2A,0x2E,0x30,
    0x61,0x62,0x2E,0x2E,0x2E,0x6C,0x61,0x73,0x74,0x20,0x2A,0x2E,0x61,0x63,0x62,0x0A,
    0x2D,0x20,0x75,0x6E,0x70,0x61,0x63,0x6B,0x69,0x6E,0x67,0x20,0x62,0x65,0x67,0x69,
    0x6E,0x73,0x20,0x77,0x69,0x74,0x68,0x20,0x2A,0x2E,0x30,0x30,0x62,0x0A,0x2D,0x20,
    0x66,0x6F,0x72,0x20,0x45,0x50,0x2D,0x6D,0x6F,0x64,0x65,0x20,0x28,0x45,0x72,0x72,
    0x6F,0x72,0x73,0x20,0x50,0x72,0x6F,0x74,0x65,0x63,0x74,0x69,0x6F,0x6E,0x29,0x20,
    0x6E,0x61,0x6D,0x65,0x73,0x20,0x2A,0x2E,0x3F,0x3F,0x62,0x20,0x61,0x72,0x65,0x20,
    0x72,0x65,0x6E,0x61,0x6D,0x65,0x64,0x20,0x2A,0x2E,0x3F,0x3F,0x70,0x0A,0x2D,0x20,
    0x66,0x6F,0x72,0x20,0x45,0x50,0x2D,0x6D,0x6F,0x64,0x65,0x20,0x61,0x6C,0x77,0x61,
    0x79,0x73,0x20,0x22,0x6D,0x75,0x6C,0x74,0x69,0x76,0x6F,0x6C,0x75,0x6D,0x65,0x20,
    0x61,0x72,0x63,0x68,0x69,0x76,0x65,0x22,0x20,0x6D,0x6F,0x64,0x65,0x20,0x69,0x73,
    0x20,0x73,0x65,0x74,0x20,0x28,0x62,0x79,0x20,0x64,0x65,0x66,0x61,0x75,0x6C,0x74,
    0x20,0x73,0x69,0x7A,0x65,0x20,0x6F,0x66,0x0A,0x20,0x20,0x76,0x6F,0x6C,0x75,0x6D,
    0x65,0x20,0x69,0x73,0x20,0x31,0x33,0x20,0x4D,0x62,0x2C,0x20,0x69,0x66,0x20,0x6E,
    0x6F,0x74,0x68,0x69,0x6E,0x67,0x20,0x65,0x6C,0x73,0x65,0x20,0x6F,0x72,0x20,0x6D,
    0x6F,0x72,0x65,0x20,0x74,0x68,0x61,0x6E,0x20,0x31,0x33,0x20,0x4D,0x62,0x20,0x69,
    0x73,0x20,0x73,0x65,0x74,0x29,0x0A,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x54,
    0x45,0x43,0x48,0x4E,0x49,0x43,0x41,0x4C,0x20,0x52,0x45,0x51,0x55,0x49,0x52,0x45,
    0x4D,0x45,0x4E,0x54,0x53,0x3A,0x0A,0x46,0x6F,0x72,0x20,0x77,0x6F,0x72,0x6B,0x20,
    0x6F,0x66,0x20,0x41,0x43,0x42,0x20,0x74,0x68,0x65,0x20,0x66,0x6F,0x6C,0x6C,0x6F,
    0x77,0x69,0x6E,0x67,0x20,0x74,0x65,0x63,0x68,0x6E,0x69,0x63,0x61,0x6C,0x20,0x6D,
    0x65,0x61,0x6E,0x73,0x20,0x61,0x72,0x65,0x20,0x6E,0x65,0x63,0x65,0x73,0x73,0x61,
    0x72,0x79,0x3A,0x0A,0x72,0x65,0x63,0x6F,0x6D,0x6D,0x65,0x6E,0x64,0x65,0x64,0x20,
    0x2D,0x20,0x50,0x65,0x6E,0x74,0x69,0x75,0x6D,0x2D,0x31,0x33,0x33,0x20,0x52,0x41,
    0x4D,0x20,0x31,0x36,0x20,0x4D,0x62,0x3B,0x20,0x20,0x6D,0x69,0x6E,0x69,0x6D,0x75,
    0x6D,0x20,0x2D,0x20,0x69,0x34,0x38,0x36,0x53,0x58,0x2D,0x33,0x33,0x20,0x52,0x41,
    0x4D,0x20,0x31,0x36,0x20,0x4D,0x62,0x3B,0x0A,0x4F,0x70,0x65,0x72,0x61,0x74,0x69,
    0x6F,0x6E,0x61,0x6C,0x20,0x73,0x79,0x73,0x74,0x65,0x6D,0x73,0x20,0x61,0x72,0x65,
    0x20,0x4D,0x53,0x2D,0x44,0x4F,0x53,0x20,0x36,0x2E,0x30,0x2B,0x2C,0x20,0x57,0x49,
    0x4E,0x44,0x4F,0x57,0x53,0x5F,0x39,0x35,0x2E,0x0A,0x4E,0x6F,0x74,0x65,0x3A,0x20,
    0x55,0x73,0x61,0x67,0x65,0x20,0x6F,0x66,0x20,0x61,0x72,0x63,0x68,0x69,0x76,0x65,
    0x73,0x20,0x69,0x6E,0x20,0x74,0x68,0x65,0x20,0x62,0x61,0x63,0x6B,0x67,0x72,0x6F,
    0x75,0x6E,0x64,0x20,0x6D,0x6F,0x64,0x65,0x20,0x75,0x6E,0x64,0x65,0x72,0x20,0x57,
    0x49,0x4E,0x44,0x4F,0x57,0x53,0x20,0x69,0x73,0x20,0x65,0x66,0x66,0x65,0x63,0x74,
    0x69,0x76,0x65,0x2E,0x20,0x46,0x6F,0x72,0x0A,0x20,0x74,0x68,0x65,0x20,0x41,0x43,
    0x42,0x2D,0x61,0x6C,0x67,0x6F,0x72,0x69,0x74,0x68,0x6D,0x20,0x69,0x74,0x27,0x73,
    0x20,0x6E,0x65,0x63,0x65,0x73,0x73,0x61,0x72,0x79,0x20,0x74,0x6F,0x20,0x68,0x61,
    0x76,0x65,0x20,0x31,0x35,0x33,0x35,0x30,0x30,0x30,0x30,0x20,0x62,0x79,0x74,0x65,
    0x73,0x20,0x6F,0x66,0x20,0x46,0x52,0x45,0x45,0x20,0x52,0x41,0x4D,0x20,0x28,0x43,
    0x6E,0x76,0x2B,0x45,0x78,0x74,0x29,0x2C,0x0A,0x20,0x6F,0x72,0x20,0x69,0x66,0x20,
    0x66,0x72,0x65,0x65,0x20,0x6D,0x65,0x6D,0x6F,0x72,0x79,0x20,0x69,0x73,0x20,0x6C,
    0x65,0x73,0x73,0x2C,0x20,0x74,0x68,0x65,0x20,0x70,0x72,0x6F,0x67,0x72,0x61,0x6D,
    0x20,0x63,0x61,0x6E,0x20,0x62,0x65,0x20,0x65,0x78,0x65,0x63,0x75,0x74,0x65,0x64,
    0x20,0x75,0x6E,0x64,0x65,0x72,0x20,0x57,0x49,0x4E,0x44,0x4F,0x57,0x53,0x5F,0x39,
    0x35,0x2C,0x0A,0x20,0x61,0x73,0x20,0x74,0x68,0x65,0x20,0x70,0x72,0x6F,0x67,0x72,
    0x61,0x6D,0x20,0x75,0x73,0x65,0x73,0x20,0x69,0x74,0x73,0x20,0x73,0x77,0x61,0x70,
    0x70,0x69,0x6E,0x67,0x2C,0x20,0x74,0x68,0x61,0x74,0x20,0x72,0x65,0x73,0x75,0x6C,
    0x74,0x73,0x20,0x69,0x6E,0x20,0x73,0x6C,0x6F,0x77,0x65,0x72,0x20,0x70,0x61,0x63,
    0x6B,0x69,0x6E,0x67,0x2F,0x75,0x6E,0x70,0x61,0x63,0x6B,0x69,0x6E,0x67,0x0A,0x20,
    0x69,0x6E,0x20,0x62,0x69,0x67,0x20,0x73,0x69,0x7A,0x65,0x73,0x20,0x6F,0x66,0x20,
    0x64,0x61,0x74,0x61,0x20,0x28,0x77,0x69,0x74,0x68,0x20,0x33,0x4D,0x62,0x20,0x66,
    0x72,0x65,0x65,0x20,0x52,0x41,0x4D,0x2C,0x20,0x73,0x6C,0x6F,0x77,0x69,0x6E,0x67,
    0x20,0x64,0x6F,0x77,0x6E,0x20,0x74,0x61,0x6B,0x65,0x73,0x20,0x70,0x6C,0x61,0x63,
    0x65,0x20,0x77,0x69,0x74,0x68,0x0A,0x20,0x33,0x30,0x30,0x20,0x4B,0x62,0x20,0x28,
    0x6F,0x72,0x20,0x6D,0x6F,0x72,0x65,0x29,0x20,0x6F,0x66,0x20,0x6E,0x6F,0x6E,0x70,
    0x61,0x63,0x6B,0x65,0x64,0x20,0x64,0x61,0x74,0x61,0x29,0x2E,0x0A,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x70,0x72,0x65,
    0x73,0x73,0x20,0x61,0x6E,0x79,0x20,0x6B,0x65,0x79,0x20,0x74,0x6F,0x20,0x63,0x6F,
    0x6E,0x74,0x69,0x6E,0x75,0x65,0x20,0x2E,0x2E,0x2E,0x2E,0x2E,0x2E,0x00,0x0D,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x54,0x65,0x72,0x6D,0x73,0x20,0x6F,0x66,0x20,
    0x75,0x73,0x69,0x6E,0x67,0x20,0x41,0x43,0x42,0x2E,0x45,0x58,0x45,0x20,0x56,0x65,
    0x72,0x2E,0x31,0x2E,0x31,0x37,0x61,0x0A,0x2D,0x20,0x54,0x68,0x69,0x73,0x20,0x43,
    0x4F,0x4D,0x4D,0x45,0x52,0x43,0x49,0x41,0x4C,0x20,0x70,0x72,0x6F,0x67,0x72,0x61,
    0x6D,0x20,0x69,0x73,0x20,0x4E,0x4F,0x54,0x20,0x52,0x45,0x47,0x49,0x53,0x54,0x45,
    0x52,0x45,0x44,0x20,0x66,0x6F,0x72,0x20,0x75,0x73,0x65,0x20,0x69,0x6E,0x20,0x61,
    0x20,0x62,0x75,0x73,0x69,0x6E,0x65,0x73,0x73,0x2C,0x20,0x63,0x6F,0x6D,0x6D,0x65,
    0x72,0x63,0x69,0x61,0x6C,0x2C,0x0A,0x20,0x20,0x67,0x6F,0x76,0x65,0x72,0x6E,0x6D,
    0x65,0x6E,0x74,0x2C,0x20,0x6F,0x72,0x20,0x69,0x6E,0x73,0x74,0x69,0x74,0x75,0x74,
    0x69,0x6F,0x6E,0x61,0x6C,0x20,0x65,0x6E,0x76,0x69,0x72,0x6F,0x6E,0x6D,0x65,0x6E,
    0x74,0x20,0x65,0x78,0x63,0x65,0x70,0x74,0x20,0x66,0x6F,0x72,0x20,0x65,0x76,0x61,
    0x6C,0x75,0x61,0x74,0x69,0x6F,0x6E,0x20,0x70,0x75,0x72,0x70,0x6F,0x73,0x65,0x73,
    0x2E,0x0A,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,
    0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,
    0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,
    0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,
    0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x0A,
    0x46,0x6F,0x72,0x20,0x6D,0x6F,0x72,0x65,0x20,0x69,0x6E,0x66,0x6F,0x2C,0x20,0x49,
    0x6E,0x74,0x65,0x72,0x6E,0x65,0x74,0x20,0x65,0x2D,0x6D,0x61,0x69,0x6C,0x3A,0x20,
    0x67,0x65,0x6F,0x72,0x67,0x65,0x40,0x61,0x63,0x62,0x2E,0x61,0x6C,0x6D,0x61,0x2D,
    0x61,0x74,0x61,0x2E,0x73,0x75,0x20,0x6F,0x72,0x20,0x74,0x65,0x6C,0x3A,0x37,0x5F,
    0x33,0x32,0x37,0x32,0x5F,0x32,0x37,0x31,0x33,0x31,0x37,0x00,0x00,0x00,0x00,0x00,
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

/* role: (unlisted) memory accessor - read one dword at a flat-image offset
 * interface: off = flat-image byte offset [in]; returns the little-endian dword stored there. */
/* was g113_m32 */
static u32 g113_read_dword(u32 off) { u32 v; memcpy(&v, g113_mem + off, 4); return v; }
/* role: (unlisted) memory accessor - write one dword at a flat-image offset
 * interface: off = flat-image byte offset [in]; value = the dword to store [in]; returns nothing. */
/* was g113_m32w */
static void g113_write_dword(u32 off, u32 value) { memcpy(g113_mem + off, &value, 4); }
/* role: (unlisted) memory accessor - read one word at a flat-image offset
 * interface: off = flat-image byte offset [in]; returns the little-endian word stored there. */
/* was g113_m16 */
static u16 g113_read_word(u32 off) { u16 v; memcpy(&v, g113_mem + off, 2); return v; }
/* role: (unlisted) memory accessor - write one word at a flat-image offset
 * interface: off = flat-image byte offset [in]; value = the word to store [in]; returns nothing. */
/* was g113_m16w */
static void g113_write_word(u32 off, u16 value) { memcpy(g113_mem + off, &value, 2); }
/* role: (unlisted) memory accessor - read one byte at a flat-image offset
 * interface: off = flat-image byte offset [in]; returns the byte stored there. */
/* was g113_m8 */
static u8 g113_read_byte(u32 off) { return g113_mem[off]; }
/* role: (unlisted) memory accessor - write one byte at a flat-image offset
 * interface: off = flat-image byte offset [in]; value = the byte to store [in]; returns nothing. */
/* was g113_m8w */
static void g113_write_byte(u32 off, u8 value) { g113_mem[off] = value; }

/* role: (unlisted) bit helper - test one bit at a flat-image offset
 * interface: bitmap = flat-image byte base of the bit map [in]; bitnum = bit index, LSB-first
 *            inside each byte [in]; returns the bit value 0/1. */

/* was g113_bt */
static int g113_bit_test(u32 bitmap, u32 bitnum) { return (g113_mem[bitmap + (bitnum >> 3)] >> (bitnum & 7)) & 1; }
/* role: (unlisted) bit helper - toggle one bit at a flat-image offset
 * interface: bitmap = flat-image byte base of the bit map [in]; bitnum = bit index, LSB-first
 *            inside each byte [in]; returns nothing; XORs that bit. */
/* was g113_btc */
static void g113_bit_toggle(u32 bitmap, u32 bitnum) {
    u32 a = bitmap + (bitnum >> 3);
    g113_mem[a] ^= (u8)(1u << (bitnum & 7));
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

/* role: stream_read (R35) - copy input stream bytes into the flat image
 * interface: buf = flat-image destination of the bytes [out]; count = byte count to attempt [in];
 *            returns nothing; advances the shared input cursor by the bytes actually transferred. */

/* -- stream I/O (flat image <-> code stream) -------------------------------- */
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

/* was g113_abort */
static int g113_ctx_aborted;
/* role: walk_unwind (R16) - walk/DFS unwinder: set the abort flag
 * interface: no parameters; returns nothing; sets the abort flag (ctx_aborted) so the walk/DFS
 *            unwinds at its next checkpoint (R16). */

/* -- walk frame helpers --------------------------------------------------- */
static void g113_walk_unwind(void) { g113_ctx_aborted = 1; }
/* role: walk_abort_clamp (R18) - abort entry: clamp the counter, raise the flag
 * interface: no parameters; returns nothing; clamps the funnel counter cell to 0x35 and raises
 *            the abort flag (R18). */
/* was g113_abort_099d4 */
static void g113_walk_abort_clamp(void) { g113_write_dword(118268, 0x35); g113_ctx_aborted = 1; }

/* role: walk_frame_save (R15) - frame save for the unwinder (no-op in port)
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */

static void g113_walk_frame_save(void) { }

/* role: seed_image_blobs (R37) - re-seed of the .data image blobs at API entry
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
static void g113_movsd_words(u32 ndwords, u32 src, u32 dst) {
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

static void g113_tpl_adjust(u32 sym) {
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

static void g113_tpc_adjust(u32 sym) {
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
        g113_movsd_words(4, 48032, 39840);
        g113_stosd_zero_words(2048, 39856);
    } else {
        g113_movsd_words(4, 48032, 39840);
        g113_stream_read(39856, 8192);
    }
    return bitpos - 65536u;
}

/* role: range_renormalize (R6) - renormalisation + carry bit emission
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
    g113_tpl_adjust(result);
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
        g113_tpc_adjust(result);
        g113_write_dword(118288, (g113_read_dword(118300) >> 0xa) + 1);
    }
    return result;
}

/* role: emit_funnel_slot_enc (R13) - write one funnel slot, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker
 *            dword [in]; value = the row value dword [in]; returns the advanced slot (R13). */
/* was g113_p05emit_dec */
/* -- model emit + tree walks (funnel/leaf/context collectors) -------------- */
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

/* role: collect_context_rows_enc (R9) - context-row walk, plain branch (no dedup) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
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

/* role: walk_prep (R14) - walk preparation: dispatcher symbol, counters, shift, depth limit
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

/* role: engine_vprintf (R39) - vprintf with a format string from the flat image
 * interface: fmt_off = flat-image byte offset of the NUL-terminated format string [in]; ... =
 *            the printf arguments [in]; returns nothing; prints through vprintf (R39). */

/* -- engine printing + session --------------------------------------------- */
static void g113_engine_vprintf(u32 fmt_off, ...) {
    va_list ap;
    va_start(ap, fmt_off);
    vprintf((const char *)(g113_mem + fmt_off), ap);
    va_end(ap);
}

/* role: dos_clock_seconds (R41) - read the DOS clock as seconds since 1980-01-01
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

/* role: engine_print_line (R40) - line print + newline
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
    u32 bitpos = text_bitpos;                      /* bitpos */
    u32 stat = 0;                       /* stat */
    u32 run;
    g113_write_dword(codepos_ptr + 4, 4294967295);
    while (bitpos < g113_read_dword(118248)) {
        g113_walk_prep(g113_read_dword(codepos_ptr + 4), bitpos);
        run = g113_ctx_encode_decode(codepos_ptr, codepos_ptr + 4, bitpos);
        if (run == 0) {
            g113_write_byte(118912 + (bitpos >> 3),
                     (u8)g113_process_symbol(g113_read_dword(codepos_ptr + 4), codepos_ptr, bitpos));
            g113_insert_trie_node(bitpos);
            g113_write_dword(codepos_ptr + 4, 4294967295);
            if (bitpos < g113_read_dword(118248)) {
                bitpos += 8;
                stat = stat + 1;
            }
        } else {
            if ((int)g113_read_dword(codepos_ptr + 4) >= 0 || g113_read_dword(118360) < 0x2a)
                g113_trie_insert_range(run, bitpos);
            stat += run;
            bitpos += run << 3;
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
    return bitpos;
}

/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1). */

static u32 g113_engine_session(u32 file_size) {
    u32 i, ci, cp, cell, t0;

    if (g113_read_dword(48088) != 0)
        {

        }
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
        while (cp != 0) { g113_tpl_adjust(ci); cp--; }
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

        g113_movsd_words(153792, 323968, 118912);            /* text slide */
        g113_movsd_words(19224, 7526560, 7500928);           /* bitmap slide */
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

/* role: (unlisted) state reset - zero the trie count so the session takes the fresh-DEC window path
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */

/* -- public API (acb_core_*) ----------------------------------------------- */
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
static u32 g117_gate_fmt = 18;         /* "own" until the gate says otherwise */
/* role: (unlisted) public API - select the 117a gate format (archive version) for the twin's seeder
 * interface: ver = the archive version byte the twin's seeder must emit [in]; returns nothing;
 *            stores it in the gate-format cell (18 = the twin's own format). */
void acb117_gate_select(u32 ver) { g117_gate_fmt = ver; }

static u32 g117_key_mode = 0;          /* 0 none/18-NORMAL, 1 FAST, 2 MAX */
/* role: (unlisted) public API - select the 117a key mode (0 none/NORMAL, 1 FAST, 2 MAX)
 * interface: mode = the key mode to select: 0 none/NORMAL, 1 FAST, 2 MAX [in]; returns nothing;
 *            stores it in the key-mode cell. */
void acb117_key_select(u32 mode) { g117_key_mode = mode; }

/* role: seed_image_blobs (R37) - re-seed the image .data blobs at API entry
 * interface: no parameters; returns nothing; copies the two .data image blobs (code buffer at
 *            39840, config at 50132) back into the flat image at every API entry (R37). */
/* was g117_seed_buffers */
/* -- 117a seeds ------------------------------------------------------------- */
static void g117_seed_image_blobs(void) {
    u32 sv = g113_read_dword(50840);         /* memcpy would clobber the trie count */
    u32 trio;
    memcpy(g113_mem + 50752, acb_seed_117_data, sizeof acb_seed_117_data);
    g113_write_dword(50840, sv);
    g113_write_dword(50844, 1068272333);
    g113_write_dword(48832, g117_gate_fmt);

    trio = g117_key_mode ? g117_key_mode
                         : (g117_gate_fmt == 17 ? 1u :
                            g117_gate_fmt == 19 ? 2u : 0u);
    switch (trio) {
    case 1:                            /* FAST / tolerated lower neighbour */
        g113_write_dword(53648, 0x10); g113_write_dword(53652, 5);  g113_write_dword(53656, 0x13);
        break;
    case 2:                            /* MAX / tolerated upper neighbour */
        g113_write_dword(53648, 0x64); g113_write_dword(53652, 8);  g113_write_dword(53656, 0x26);
        break;
    default:                            /* 18 = "own" */
        g113_write_dword(53648, 0x37); g113_write_dword(53652, 7);  g113_write_dword(53656, 0x1f);
        break;
    }
}

/* was g117_abort */
static int g117_ctx_aborted;

/* -- 117a walk frame helpers ------------------------------------------------ */
/* role: walk_unwind (R16) - walk/DFS unwinder: set the abort flag
 * interface: no parameters; returns nothing; sets the abort flag (ctx_aborted) so the walk/DFS
 *            unwinds at its next checkpoint (R16). */
static void g117_unwind_09d60(void) { g117_ctx_aborted = 1; }

/* role: walk_abort_clamp (R18) - abort entry: clamp the counter, raise the flag
 * interface: no parameters; returns nothing; clamps the funnel counter cell to 0x35 and raises
 *            the abort flag (R18). */
static void g117_walk_abort_clamp(void) {
    g113_write_dword(123232, g113_read_dword(53648));
    g117_unwind_09d60();
}

/* role: range_renormalize (R6) - renormalisation + carry bit emission
 * interface: codepos = code bit cursor [in]; returns the code bit cursor after the carry bits
 *            of the refilled window are emitted. */

/* -- 117a coder core: renorm, match measure/copy ---------------------------- */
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
 * interface: run_len = number of bytes to copy [in]; space = window space left after the run
 *            (window-1) [in]; out_byte = out slot: the byte past the run, or -1 when space
 *            reached 0 [out]; src_pos = source window position [in]; returns run_len. */

static u32 g117_copy_match_run(u32 run_len, u32 space, u32 *out_byte, u32 src_pos) {
    u32 d = g113_read_dword(123244);

    u32 s = src_pos;
    u32 m = space;
    u32 budget = run_len;
    for (;;) {
        u8 c = g113_read_byte(s);
        budget = budget - 1;
        if ((s32)budget < 0) {
            *out_byte = c;
            return run_len;
        }
        g113_write_byte(d, c);
        d++; s++;
        m--;
        if (m != 0) continue;
        *out_byte = 4294967295;
        return run_len;
    }
}

/* role: tpl_adjust (R25) - adjust the LCP weight and its ring
 * interface: sym = the match-length symbol whose LCP weight is bumped [in]; returns nothing;
 *            the bump is balanced against the SL step ring (evicted symbol loses the same weight). */

/* -- 117a model: LCP/byte weights + trie insert ----------------------------- */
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
        g113_movsd_words(4, 48768, 40576);
        g113_stosd_zero_words(2048, 40592);
    } else {
        g113_movsd_words(4, 48768, 40576);
        g113_stream_read(40592, 8192);
    }
    return bitpos + 4294901760;
}

/* role: tpc_adjust_unsorted (R27) - byte-model weight adjustment without resorting
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing;
 *            bumps the entry weight by 0xd and balances it against the SC step ring, with no
 *            list resorting (R27). */

/* was g117_THROTTLE_9ab3 */
/* -- 117a model: byte weights + trie range insert --------------------------- */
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

/* role: walk_frame_save (R15) - frame save for the unwinder (no-op in port)
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */

/* -- 117a walk frame helpers (frame save) ----------------------------------- */
static void g117_walk_frame_save(void)
{
    g117_ctx_aborted = 0;

}

/* role: emit_funnel_slot_dec (R12) - write one funnel slot with byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker
 *            dword [in]; value = the row value dword [in]; window_base = flat-image byte base of
 *            the text window, read to dedup the row [in]; returns the advanced slot (R12). */

/* was g117_p05emit_dec */
/* -- 117a model emit + tree walks ------------------------------------------- */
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

/* role: collect_leaf_rows (R10) - in-order DFS of the funnel, with dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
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
            /* the native abort (0x9d54) never returns to the emit site */
            if (g117_ctx_aborted) return window_base;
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
            /* the native abort (0x9d54) never returns to the emit site */
            if (g117_ctx_aborted) return window_base;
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

/* role: collect_leaf_rows_enc (R11) - in-order DFS of the funnel, no dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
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
            /* the native abort (0x9d54) never returns to the emit site */
            if (g117_ctx_aborted) return buf;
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
            /* the native abort (0x9d54) never returns to the emit site */
            if (g117_ctx_aborted) return buf;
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
                g117_unwind_09d60();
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
        g117_unwind_09d60();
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
            g117_unwind_09d60();
            return;                                    /* unwound in real asm */
        }
        g113_write_dword(123236, g113_read_dword(123236) - 1);
    }
}

/* role: engine_vprintf (R39) - vprintf with a format string from the flat image
 * interface: fmt_off = flat-image byte offset of the NUL-terminated format string [in]; ... =
 *            the printf arguments [in]; returns nothing; prints through vprintf (R39). */

/* -- 117a engine printing + session ----------------------------------------- */
static void g117_engine_vprintf(u32 fmt_off, ...) {
    va_list ap;
    va_start(ap, fmt_off);
    vprintf((const char *)(g113_mem + fmt_off), ap);
    va_end(ap);
}

static u32 g117_ctx_encode_decode(u32 *abp, u32 *last, u32 pos);
static u32 g117_process_symbol(u32 sym, u32 *abp, u32 pos);

/* role: main_loop (R2) - walk loop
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

/* role: range_step (R5) - arithmetic coder step over the table
 * interface: model_total = model total weight [in]; codepos_out = pointer to the code bit cursor
 *            [in/out]; symbol = symbol to encode (>= 0) or -1 to decode [in]; table = pointer to
 *            the interleaved {weight, value} model table [in]; returns the value field of the
 *            selected entry (the coded symbol).  NOTE: the total-weight parameter is named
 *            model_total here because this function declares a local `total` = cum + entry.weight. */


/* -- 117a coder core: range step + symbol coders ---------------------------- */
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

/* role: ctx_encode_decode (R3) - match-length symbol coder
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

/* role: process_symbol (R4) - literal-byte coder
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

/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked. */

/* -- 117a model: trie rebuild ----------------------------------------------- */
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

/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1). */


/* ==========================================================================
 * The v117a (ACB 1.17a) context CONTAINER: reader, renewal writer,
 * chained-session carry and the fresh-init skip.  The analogue of v113b's CORE
 * on the 1.17a twin engine.
 *
 * Spec: docs/CTX_CONTAINER.md (the v117a row of the field table) + the committed
 * bytes the native 1.17a context captures{R2.CTX,R3.CTX,Q2_PLAIN.ACB,
 * Q3_CTX.ACB}; the independent re-derivation is
 * the context-anatomy probe (reader census and writer table). FLAT convention
 * for the 1.17a flat image (65912 B, md5
 * 4eb64524155eab1f4d30d406730ee615): code addresses are IDENTITY, a data cell
 * DS:x lives at flat[0x3208 + x].
 *
 * THE GEOMETRY IS 1.17a'S OWN - not v123c/v129b's and not 1.13b's.  The writer is
 * 0x777b..0x7b07, the reader+carry 0x7b08..0x7e36.  The tail is 13780 B
 * (v113b: 12328, v117a: 10280, v200c: 22492, v129b/v200c: 92140) and the field table is
 * [4, SZ>>3, SZ>>6, 4, 0x5ac, 4, 0x2000, 0x800, 0x800, 4 x 8] - it differs
 * from 1.13b's at rows 1 and 3 (0x5ac/0x2000 vs 0x800/0x1000).  The length
 * identity 8 + (SZ>>3) + (SZ>>6) + 13780 == len is confirmed on both committed
 * containers (21232 / 28676).  SZ is read straight from cell 0x1e190, the
 * session's INPUT-bits total: it starts at 0 on the fresh path and the walk
 * ACCUMULATES it, so a fresh 6617-byte record leaves 6617<<3 = 52936 (R2) and
 * a member carried on top of R2 leaves 105872 (R3) - measured, not assumed
 * (a standalone probe printed sz=52936 / out=56 for the record; see the gate).
 *
 * THE STAMP IS NOT VERIFIED ON THIS RUNG.  1.17a's reader (0x7b08..0x7d3e)
 * performs ZERO crc70d1 calls - the whole window contains no `call 0x70d1`
 * (ctx_anatomy.py sec.H: ncrc=0, nbound=0, i.e. no stamp check AND no member
 * bound).  Stamp verification is a v123c innovation.  The reader's validity
 * predicate is the native's own: clen > 0x100 (0x7b41/0x7b47) and every one of
 * its seventeen fixed-length reads satisfiable (0x7b52 `read 4` then each
 * field read `or eax,eax / js fail`).  The writer still PRODUCES a stamp; the
 * reader simply never checks it.  There is no member-bound gate in this rung's
 * reader; its only cap is in the CARRY (0x7d59 `cmp [edi],0x198000`).
 *
 * TWO TAIL ROWS ARE POINTER CELLS.  Rows 1 and 3 (0x5ac at [0x1e130], 0x2000
 * at [0x1e138]) name their destination through a cell, exactly as the native
 * does it (`push dword [0x1e130]` / `push dword [0x1e138]`); 0x1bb74 / 0x1c120
 * are the values the session prologue installs at 0x80d0 / 0x80da.
 * g117_ctx_tail_addr() dereferences those two and nothing else.
 *
 * WHAT THIS SECTION DOES NOT DO.  It does not wire the CLI (the `"`-split,
 * cmd_b/r/l, the 4-byte tag in the archive header, the notice/Invalid/third
 * message and the Read_Only ban - all the next sub-step), and it does not read
 * the container from a path: acb117_ctx_load() takes the bytes, the same split
 * v113b's CORE chose.
 * ========================================================================== */

/* forward declaration: the session runner owns the fresh init and is defined
 * after this section, so the CORE can resume it. */
static u32 g117_engine_session(u32 file_size);

/* 1 while a chained session runs with the fresh model init SKIPPED: the native
 * `0x8118 jne 0x8367` jumps over 0x811e..0x8364 when the reader returned
 * success - exactly the range that is g117_session_init(). */
static int g117_skip_init;

/* the container's fourteen tail fields, in the writer's own order.  Rows 1/3
 * name their SOURCE through a cell (0x1e130 / 0x1e138); the rest are the cell
 * itself.  Sum == 13780 == the committed containers' (len - 8 - (SZ>>3) - (SZ>>6)). */
static const u32 g117_ctx_tail_len[14] = {
    4, 0x5ac, 4, 0x2000, 0x800, 0x800, 4, 4, 4, 4, 4, 4, 4, 4
};
static const u32 g117_ctx_tail_cell[14] = {
    123180, 123184, 123188, 123192, 111476, 108404, 123308,
    123252, 123256, 123260, 123264, 123268, 123216, 123220
};
#define G117_CTX_TAIL        13780u      /* the sum of g117_ctx_tail_len */
#define G117_CTX_CARRY_CAP   0x198000u   /* the CARRY's window cap (0x7d59) */
#define G117_CTX_SZ_CELL     123280u     /* 0x1e190: the input-bits total */
#define G117_CTX_MEMBER_BASE 123856u     /* 0x1e3d0: the member/window base */
#define G117_CTX_IDX_BASE    15164368u   /* 0xe763d0: the index workspace */
#define G117_CTX_IDX_DWORDS  0xcc00u     /* its zeroing count (0x7ba7) */
#define G117_CTX_SP_BASE     105332u     /* 0x19b74: the symbol-pointer table */
#define G117_CTX_MAP_BASE    110452u     /* 0x1af74: the model map */
#define G117_CTX_MAP_LO      111476u     /* 0x1b374 */
#define G117_CTX_MAP_HI      113524u     /* 0x1bb74 */
#define G117_CTX_STAGE_BASE  40576u      /* 0x9e80: the staged code buffer */

/* role: (unlisted) container reader - little-endian dword from four bytes */
static u32 g117_ctx_le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

/* role: (unlisted) container tail row - resolve one tail row's source address */
/* the two tail rows that name a SOURCE through a cell (native `push dword
 * [0x1e130]` / `push dword [0x1e138]`); every other row IS the cell. */
static u32 g117_ctx_tail_addr(u32 i)
{
    if (g117_ctx_tail_cell[i] == 123184u || g117_ctx_tail_cell[i] == 123192u)
        return g113_read_dword(g117_ctx_tail_cell[i]);
    return g117_ctx_tail_cell[i];
}

/* role: crc_reflected (R31) - the container's stamp polynomial and the image self-CRC (the native 0x70d1)
 * interface: p = bytes [in]; n = byte count [in]; returns the 32-bit remainder.
 * MSB first, one bit at a time: crc = 0; per byte, per bit from bit 7:
 *     c = bit ^ (crc >> 31); crc <<= 1; if (c) crc ^= 0xfffffff7.
 * Same law as 1.13b's 0x6ef1 / 1.23c's 0x70ad (ctx_anatomy.py uses ONE model
 * for every rung and the stamp law passes on R2/R3); hand anchors crc(b"") == 0
 * and crc(0x80) == 0x640.  The reader on this rung NEVER calls it (see the
 * block header); the writer calls it once per non-stamp field, in table order. */
u32 g117_crc70d1(const u8 *p, u32 n)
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

/* role: (unlisted) container writer (the native writer 0x777b) - serialize the live model
 * interface: out = destination [out]; cap = its capacity [in]; returns the byte
 *            count written, or 0 when the buffer cannot hold the container.
 * Layout: [stamp:4 LE][SZ:4 LE][member: SZ>>3][idx: SZ>>6][tail: 13780].
 * The native rhythm is `push <dest>; push <len>; call 0x3538` per field
 * interleaved with `push <dest>; push <len>; call 0x70d1; xor [ebp-4],eax`;
 * after the last field it rewinds to 0 (0x7ac8 call 0x34b4) and rewrites the
 * 4-byte accumulator (0x7ad8).  SZ is cell 0x1e190 (the session's input-bits
 * total), NOT a separate header dword - there is no 8-byte header. */
u32 acb117_ctx_write(u8 *out, u32 cap)
{
    u32 sz = g113_read_dword(G117_CTX_SZ_CELL);
    u32 m = sz >> 3, il = sz >> 6;
    u32 need = 8u + m + il + G117_CTX_TAIL, i, p, stamp = 0;

    if (!out || cap < need) return 0;

    stamp ^= g117_crc70d1(g113_mem + G117_CTX_SZ_CELL, 4);   /* 0x77dd */
    stamp ^= g117_crc70d1(g113_mem + G117_CTX_MEMBER_BASE, m);
    stamp ^= g117_crc70d1(g113_mem + G117_CTX_IDX_BASE, il);
    for (i = 0; i < 14; i++)
        stamp ^= g117_crc70d1(g113_mem + g117_ctx_tail_addr(i),
                              g117_ctx_tail_len[i]);

    for (i = 0; i < 4; i++) out[i] = (u8)(stamp >> (8 * i));
    p = 4;
    for (i = 0; i < 4; i++) out[p + i] = (u8)(sz >> (8 * i));
    p += 4;
    memcpy(out + p, g113_mem + G117_CTX_MEMBER_BASE, m);  p += m;
    memcpy(out + p, g113_mem + G117_CTX_IDX_BASE, il);    p += il;
    for (i = 0; i < 14; i++) {
        memcpy(out + p, g113_mem + g117_ctx_tail_addr(i),
               g117_ctx_tail_len[i]);
        p += g117_ctx_tail_len[i];
    }
    return p;
}

/* role: (unlisted) container size - the container's byte length for the live model interface:
 * no parameters; returns 8 + (SZ>>3) + (SZ>>6) + 13780. */
u32 acb117_ctx_size(void)
{
    u32 sz = g113_read_dword(G117_CTX_SZ_CELL);
    return 8u + (sz >> 3) + (sz >> 6) + G117_CTX_TAIL;
}

/* role: (unlisted) container prologue (native 0x80d0..0x80fc) - the session's two arena cells
 *       and the image self-CRC, which the reader's own call sits AFTER
 * interface: no parameters; returns nothing.
 *
 * WHY THIS IS A SEPARATE ENTRY.  The native session (0x80b0) runs its prologue
 * (the arena cells 0x1e130/0x1e138 at 0x80d0/0x80da and the code-blob CRC at
 * 0x80e4..0x80fc), THEN the reader (0x810a/0x810e, guarded by the context-name
 * cell [0x191b8]!=0), THEN - on reader success - jumps to the integrity gate
 * 0x8367, skipping the fresh init.  The CRC is taken over the PRISTINE 0x9e80
 * (the .data blob the DOS loader left there) and the carry's ENCODE arm ZEROES
 * 0x9e80 (0x7dbb..0x7dc5).  So the CRC must be taken before the carry, or the
 * gate at 0x8367 compares the CRC of 8208 zero bytes with 0x3fac8acd and every
 * carried run refuses.  g117_engine_session() still runs this block itself (so
 * the plain acb117_core_* path is unchanged); the block is idempotent (the
 * arena cells are written to the same values and the CRC is guarded by
 * `[0xc69c]==0`), so a caller that must interleave the reader calls it here
 * first and gets exactly the native order: prologue to reader to carry to
 * session.  The native CRC call is 0x70d1 over (0x9e80, 0x663); the port
 * expressed the same value as g113_crc_reflected(0x663, 0x9e80) before this
 * step - both are the SAME poly, and the probe's c69c == 0x3fac8acd is the
 * witness. */
void acb117_ctx_prologue(void)
{
    g113_write_dword(123184, 113524);                           /* 0x80d0 */
    g113_write_dword(123192, 114976);                           /* 0x80da */
    if (g113_read_dword(50844) == 0)                            /* 0x80e4 */
        g113_write_dword(50844, g113_crc_reflected(1635, 40576)); /* 0x80f7 */
}

/* role: (unlisted) container reader (the native reader 0x7b08..0x7d3e) - install a carried model
 *       from a context container's bytes
 * interface: c = the container's bytes [in]; clen = their byte count [in];
 *            returns 1 when the native's read sequence can succeed and the
 *            model is installed, 0 when it cannot (the native's own fallback:
 *            a 0 runs the ordinary fresh init).
 *
 * ONE STEP PER LINE (FLAT convention):
 *   0x7b0f  edi = [ebp+8]                        ; the caller's size-argument cell
 *   0x7b1e  call 0x3502                          ; open the container read-only
 *   0x7b31  call 0x34b4                          ; lseek(handle,0,END) to ebx = size
 *   0x7b38  cmp ebx,0xffffffff / je fail
 *   0x7b41  cmp ebx,0x100 / jbe fail             ; <= 256 bytes fails
 *   0x7b52  read 4 to [ebp-4]                    ; the stamp (read, NEVER verified)
 *   0x7b62  read 4 to 0x1e190                    ; SZ
 *   0x7b82  [0x1e18c] = [0x1e190]                ; the processed-bits seed
 *   0x7b92  read SZ>>3 to 0x1e3d0                ; the member/window block
 *   0x7ba7  memset(0xe763d0, 0xcc00 dwords)      ; the index workspace
 *   0x7bc2  read SZ>>6 to 0xe763d0               ; the index bitmap
 *   0x7bdb..0x7d09  the 14 tail fields in table order
 *   0x7d26  the model map: for p in 0x1b374..0x1bb74 step 8,
 *           [0x1af74 + [p+4]*4] = p
 *   0x7d36  return 1
 *
 * ORDER NOTE.  Every failure path returns BEFORE writing, and the caller's
 * fallback (the full g117_session_init) re-establishes every cell this entry
 * installs, so the nesting is sound.  The two arena cells the tail rows 1/3
 * point through are the caller's (native 0x80d0/0x80da) and are written here
 * because in the port's order this entry can run before the session does (the
 * driver loads the container, then begins the session); the prologue's own
 * write of them is then idempotent. */
int acb117_ctx_load(const u8 *c, u32 clen)
{
    u32 sz, m, il, p, i;

    if (!c || clen <= 0x100u) return 0;                  /* 0x7b38 / 0x7b41 */
    sz = g117_ctx_le32(c + 4);
    m = sz >> 3; il = sz >> 6;
    if (clen < 8u + m + il + G117_CTX_TAIL) return 0;    /* every read satisfiable */

    g113_write_dword(123184, 113524);                           /* 0x80d0 */
    g113_write_dword(123192, 114976);                           /* 0x80da */
    g113_write_dword(G117_CTX_SZ_CELL, sz);                     /* 0x7b62 */
    g113_write_dword(123276, sz);                               /* 0x7b82 */
    memcpy(g113_mem + G117_CTX_MEMBER_BASE, c + 8, m);   /* 0x7b92 */
    g113_stosd_zero_words(G117_CTX_IDX_DWORDS, G117_CTX_IDX_BASE); /* 0x7ba7 */
    memcpy(g113_mem + G117_CTX_IDX_BASE, c + 8 + m, il); /* 0x7bc2 */
    p = 8u + m + il;
    for (i = 0; i < 14; i++) {                           /* 0x7bdb..0x7d09 */
        memcpy(g113_mem + g117_ctx_tail_addr(i), c + p,
               g117_ctx_tail_len[i]);
        p += g117_ctx_tail_len[i];
    }
    for (p = G117_CTX_MAP_LO; p < G117_CTX_MAP_HI; p += 8)  /* 0x7d26 */
        g113_write_dword(G117_CTX_MAP_BASE + g113_read_dword(p + 4) * 4, p);
    return 1;
}

/* role: (unlisted) container carry (the native reader's post-field block 0x7d40..0x7e36) - the
 *       resumed session's window, input arms and coder cells
 * interface: fsz = the session's size argument; the native's cursor cell IS this
 *            argument, so it is read AND written [in/out]; no_catalog = 1 while
 *            this run has NOT parsed a catalogue yet, i.e. the native's
 *            [0xbeb8]==0 [in]; returns nothing.
 *
 * ONE STEP PER LINE:
 *   0x7d40  [fsz] += SZ>>3                       ; the new member joins the window
 *   0x7d4a  cmp [0xbeb8],0 / jne 0x7d59          ; a catalogue already parsed: no margin
 *   0x7d53  [fsz] += 0x100                       ; the reader's margin (first pass only)
 *   0x7d59  cmp [fsz],0x198000 / jbe 0x7d77
 *   0x7d61  oversize: [0x1e14c]=0xcc0000 ; [0x1e144]=0x1b63d0
 *   0x7d77  else:     [0x1e14c]=[fsz]<<3 ; [0x1e144]=[fsz]+0x1e3d0
 *   0x7d8d  cmp [0x191ac],0 / je 0x7dcc          ; the DIRECTION test
 *   0x7d96  ENC: read (dest=0x1e3d0+SZ>>3, count=([0x1e14c]-SZ)>>3)
 *   0x7dbb       memset(0x9e80, 0x804 dwords)    ; the staged code buffer
 *   0x7dcc  DEC: read (dest=0x9e80, count=0x2010)
 *   0x7dde  cmp [0xbeb8],0 / jne 0x7ded ; [fsz] -= 0x100   ; the margin comes back off
 *   0x7ded  [0x1e124] = -1                       ; the range high
 *   0x7df7  memset(0x19b74, 0x100 dwords)        ; the symbol pointers
 *   0x7e06  [0x1e120] = [0x1e188] = [0x1e128] = the memset's return
 *   0x7e17  [0x1b63d4] = [0x1b63d0] = 0          ; the trie cells
 *   0x7e21  [0x1e13c] = 0x1b63d8                 ; the trie root
 *   0x7e2c  [0xc698] = 1                         ; the trie counter
 *   0x7e31  call 0x7f7b                          ; the trie rebuild
 *
 * THE ENC READ IS ON THE INPUT STREAM, NOT ON THE CONTAINER: the member's own
 * record is APPENDED to the carried window by reading it out of the input
 * (count = [fsz] - SZ>>3 = the member's record length on a post-catalogue run).
 * The DEC arm stages the archive's code into 0x9e80 - a FIXED 0x2010 bytes,
 * with no clearing first (1.17a has no memset there; the port's stream_read
 * clamps at the end of the caller's buffer).
 *
 * THE MARGIN IS LOAD-BEARING AND MUST BE STATED BY THE CALLER.  [0xbeb8] is
 * this port's acb117_core_set_progress() cell; the native's own member path
 * runs AFTER the catalogue pass, so no_catalog = 0, and the measured R3 size
 * (28676 = 8 + 13234 + 1654 + 13780, i.e. bitlim = 13234<<3 with NO +0x100)
 * is the witness.  A control that passes no_catalog = 1 MUST move the bytes.
 * The port reads the SAME cell the native does, so no separate flag is needed. */
void acb117_ctx_carry(u32 *fsz, int no_catalog)
{
    u32 sz = g113_read_dword(G117_CTX_SZ_CELL);
    u32 m = sz >> 3;
    u32 cursor = *fsz + m;
    /* 0x7d4a/0x7d53: the margin applies when [0xbeb8] IS ZERO (no catalogue
     * parsed yet), so no_catalog = 1 is exactly the +0x100 case. */
    u32 win = cursor + (no_catalog ? 0x100u : 0u);
    u32 v;

    if (win > G117_CTX_CARRY_CAP) {                      /* 0x7d59 / 0x7d61 */
        g113_write_dword(123212, 0xcc0000u);                    /* 0x1e14c */
        g113_write_dword(123204, 0x1b63d0u);                    /* 0x1e144 */
    } else {                                             /* 0x7d77 */
        g113_write_dword(123212, win << 3);
        g113_write_dword(123204, win + G117_CTX_MEMBER_BASE);
    }

    if (g113_read_dword(102828) != 0) {                         /* 0x7d8d: the ENC arm */
        g113_stream_read(G117_CTX_MEMBER_BASE + m,
                         (g113_read_dword(123212) - sz) >> 3);  /* 0x7db3 */
        g113_stosd_zero_words(0x804u, G117_CTX_STAGE_BASE); /* 0x7dc5 */
    } else {                                             /* 0x7dcc: the DEC arm */
        g113_stream_read(G117_CTX_STAGE_BASE, 0x2010u);  /* 0x7dd6 */
    }

    *fsz = cursor;                                       /* 0x7de7: margin off */

    g113_write_dword(123172, 0xffffffffu);                      /* 0x7ded */
    v = g113_stosd_zero_words(0x100u, G117_CTX_SP_BASE); /* 0x7df7 */
    g113_write_dword(123168, v);                                /* 0x1e120 */
    g113_write_dword(123272, v);                                /* 0x1e188 */
    g113_write_dword(123176, v);                                /* 0x1e128 */
    g113_write_dword(1795028u, 0);                              /* 0x7e17 */
    g113_write_dword(1795024u, 0);                              /* 0x7e1c */
    g113_write_dword(123196, 1795032u);                         /* 0x7e21 */
    g113_write_dword(50840, 1);                                 /* 0x7e2c */
    g117_trie_rebuild_from_bitmap();                     /* 0x7e31 */
}

/* role: (unlisted) container session - the session prologue (seeds, the input/output streams, the
 *       direction) that must run BEFORE the carry
 * interface: encode = 1 to compress, 0 to restore [in]; in = the member's bytes
 *            (the record for encode, the archive payload for decode) [in]; n =
 *            their count [in]; returns nothing.
 * The carry consumes the member's own input stream (0x7d96 / 0x7dcc), so g113_in
 * has to point at it first.  The gate driver calls begin / carry / run
 * separately so its negative controls can perturb exactly one of them; the
 * production path is the composite acb117_ctx_member() below.
 *
 * begin() ALSO RUNS THE SESSION PROLOGUE (acb117_ctx_prologue), because the
 * native order is prologue to reader to carry to session and the carry must not
 * run before the code-blob CRC has been taken (see acb117_ctx_prologue). */
void acb117_ctx_begin(int encode, const u8 *in, u32 n)
{
    g117_seed_image_blobs();
    g113_in = in; g113_inlen = n; g113_inpos = 0;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(102828, encode ? 1u : 0u);
    acb117_ctx_prologue();
}

/* role: (unlisted) container session runner - run the session after the reader (the fresh init skipped when
 *       the container was carried)
 * interface: fsz = the session's size argument [in]; chained = 1 to resume the
 *            carried model, 0 to run the full model init [in]; out_len = out
 *            slot for the session's output length [out]; returns the session's
 *            output buffer. */
u8 *acb117_ctx_run(u32 fsz, int chained, u32 *out_len)
{
    u8 *r;
    g117_skip_init = chained;
    r = (g117_engine_session(fsz) == 0) ? NULL : g113_out;
    g117_skip_init = 0;
    *out_len = r ? g113_outlen : 0;
    return r;
}

/* role: (unlisted) container member - run ONE renewal session (one member of the container)
 * interface: encode = 1 to compress the member, 0 to restore it [in]; in = the
 *            member's bytes - the record for encode, the archive payload for
 *            decode [in]; n = their count [in]; fsz = the session's size
 *            argument (the record's byte count for encode, the expected restored
 *            size for decode) [in/out - the carry advances it by SZ>>3];
 *            chained = 1 to resume the carried model, 0 to run the full init
 *            [in]; out_len = out slot for the session's output length [out];
 *            returns the session's output buffer. */
u8 *acb117_ctx_member(int encode, const u8 *in, u32 n, u32 *fsz, int chained,
                      u32 *out_len)
{
    acb117_ctx_begin(encode, in, n);
    if (chained) acb117_ctx_carry(fsz, 0);
    return acb117_ctx_run(*fsz, chained, out_len);
}

/* role: (unlisted) container renewal - the native writer's create-for-write, close and message
 * interface: path = the context container's path [in]; returns 1 when the file
 *            was written and the native's line was printed, 0 otherwise.
 * The native creates/truncates (its first act at 0x7785 is `call 0x34e8`, an
 * AH=3Ch create), which is why a renewal's common prefix with the previous
 * container is 0.  The "Context is saved." line is the WRITER'S own output
 * (0x7af3 push 0xc6a0; 0x7af8 call the line printer), so it belongs here; the
 * caller-side gate (`if ([0x191b8]!=0 && ...) call 0x777b`) is the CLI seam and
 * is NOT part of this entry. */
int acb117_ctx_renew_file(const char *path)
{
    u32 cap, n;
    u8 *buf;
    FILE *f;

    if (!path) return 0;
    cap = acb117_ctx_size();
    buf = (u8 *)malloc(cap ? cap : 1u);
    if (!buf) return 0;
    n = acb117_ctx_write(buf, cap);
    if (n != cap) { free(buf); return 0; }

    f = fopen(path, "wb");
    if (!f) { free(buf); return 0; }
    if (fwrite(buf, 1, n, f) != n) { fclose(f); free(buf); return 0; }
    if (fclose(f) != 0) { free(buf); return 0; }
    free(buf);

    printf("Context is saved.\r\r\n");                   /* 0xc6a0 */
    return 1;
}

/* -- 117a engine session ---------------------------------------------------- */
/* role: (unlisted) session init - the model, config and window init a fresh session runs */
static void g117_session_init(u32 file_size) {
    u32 i, v, cfg[10];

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
    /* THE DEC WINDOW'S STATIC IMAGE (DS:0x9E80, 0x2010 B).  Inside the
     * FRESH-session init, NOT at every API entry: a chained session
     * (g117_skip_init) must keep the CARRIED window, which the native keeps by
     * jumping over this whole block.  A fresh process' window holds the
     * program's static .data; the session's own read then overwrites the front
     * min(bits>>2, 0x2010) bytes exactly as the native read does.  Measured:
   * the native 1.17a truncation captures, tail == this image at 7666/7666 and
     * 4211/4211 B.  The ENC branch below zeroes the whole window anyway. */
    memcpy(g113_mem + 40576, acb_seed_v117_window, sizeof acb_seed_v117_window);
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
}

/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size [in]; returns the session's
 *            output length (or 0 on the integrity-gate refusal).
 * acb117_ctx_prologue() is the native's pre-reader block 0x80d0..0x80fc; the reader itself is the
 * driver's call (acb117_ctx_load) so the CLI seam stays unwired, and on a carried run
 * g117_skip_init stands in for the native's `0x8118 jne 0x8367` (it jumps over 0x811e..0x8364 =
 * g117_session_init). */
static u32 g117_engine_session(u32 file_size) {
    u32 v, kxl = 0, dos_s;

    acb117_ctx_prologue();
    if (!g117_skip_init) g117_session_init(file_size);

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
        g113_movsd_words(313344, 541648, 123856);
        g113_movsd_words(39168, 15216592, 15164368);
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
        if (v >= 417792) continue;
        v = file_size + 1253376 - (g113_read_dword(123276) >> 3);
        g113_write_dword(123212, v);
        g113_write_dword(123204, v + 123856);
        g113_write_dword(123212, v << 3);
    }
    /* flush */
    kxl = g117_range_renormalize(kxl);
    g113_write_dword(123272, g113_read_dword(123272) + kxl);
        if (g113_read_dword(102828) != 0 && g113_read_dword(48824) != 0) {

        }
        if (g113_read_dword(48824) != 0)
          {

        }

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

/* role: (unlisted) state reset - zero the 117 trie count and the mode cell
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */

/* -- 117a public API (acb117_core_*) ---------------------------------------- */
void acb117_core_reset_first_call(void) {
    g113_write_dword(50840, 0);              /* 117 trie count -> 0 (fresh-DEC) */
    g113_write_dword(102828, 0);             /* default DEC mode */
}

/* role: (unlisted) UI - set the 117 progress-print flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */
void acb117_core_set_progress(int on) {
    g113_write_dword(48824, on ? 1 : 0);
}

/* role: (unlisted) public API - 117 encode entry: seed blobs, set ENC mode, run engine_session (R1)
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

/* role: (unlisted) public API - thin wrapper: 117 encode with stream_off = 0
 * interface: data = input bytes [in]; size = input byte count [in]; out_len = out slot for
 *            the archive length [out]; returns the encoded archive. */
u8 *acb117_core_encode_stream(const u8 *data, u32 size, u32 *out_len) {
    return acb117_core_encode_stream_at(data, size, 0, out_len);
}

/* role: (unlisted) public API - 117 decode entry: seed blobs, set DEC mode, run engine_session (R1)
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

/* role: (unlisted) public API - thin wrapper: 117 decode with stream_off = 0
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; out_len = out slot for the decoded length [out];
 *            returns the decoded buffer. */
u8 *acb117_core_decode_stream(const u8 *code, u32 code_len, u32 file_size,
                              u32 *out_len) {
    return acb117_core_decode_stream_at(code, code_len, file_size, 0, out_len);
}
