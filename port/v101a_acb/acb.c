/* acb.c - CLI wrapper for ac_port.c (ACB 1.01a byte-exact port), v101a CLI.
 *
 * Commands (mirror ACB 1.01a argv dispatch):
 *   acb b ARCH FILE   compress FILE into ARCH; catalog name = basename(FILE)
 *                     (FILE may be a glob; first match used; no match =
 *                     "Nothing do" - serial [COMP:EMPTY]/[COMP:RANDOM])
 *   acb l ARCH        list catalog record names (no banner, no progress,
 *                     serial [LIST:ABN] etc.)
 *   acb r ARCH [DIR]  restore archive into DIR (default ".") as
 *                     <catalog name>; banner + "Decompress : ..." + progress.
 *
 * stdout reproduced from the QEMU serial capture (byte-verified hexdumps):
 *   banner         "                 Associative Coder by Buyanovsky\n"
 *                  "ACB 1.01a Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 3.09.1995\n"
 *                  (2 lines = 125 B; NO address line; printed only on the
 *                   b/r success paths - never for LIST / too-small / errors)
 *   COMP           "Compress :  %s  Data size= %-10u" CRLF
 *                  + "Code size= %u  Ratio = %u%% " + " Time = %d sec.       " CRLF
 *   RT             "Decompress :  %s  Data size= %-10u" CRLF
 *                  + " Time = %d sec.       " CRLF
 *                  (%s = basename(ARCH) minus extension - serial
 *                   REPSRC512.ACB -> "Decompress :  REPSRC512")
 *   progress       "Passed... %-2u %% \r" (emitted by ac_port.c, gated by the
 *                  flag acb_core_set_progress controls)
 *   too small      "\r\r\nThese file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
 *   error          "Error archive file\nProcess aborted\n"
 *   marker fail    "For decompressing use ACB 1.00a\nProcess aborted\n"  (byte1 bit7)
 *   version fail   "Unknown version of ACB\nProcess aborted\n"           (byte2>>3 != 1)
 *   not found      "Nothing do\r\r\n"
 *
 * Header gate (native, byte-exact): the 3-byte header is validated BEFORE the
 * banner and before any coder call, so a rejected archive produces only the two
 * message lines - header_gate() below is the transcription.
 * Serial-parity normalization: strip ALL '\r' on both sides (the DOS device
 * driver turned the app's LF into CRLF, doubling CRs wherever the app wrote
 * CRLF); the port's lines + '\r'-terminated progress canonicalize equal.  NOTE: that
 * strip is why the refusal lines also match when they are LF-only; the native
 * writes CR CR LF, and the refusal gate compares them with NO normalization.
 *
 * Archive layout (1.01a):
 *   [3-byte LE header]: byte0 = strlen(name)+5 = catalog-record size;
 *                       bytes1..2 = 0x80 0x08 (what the ENCODER always
 *                       writes; on decode both bytes are validated - the
 *                       marker bit and the format number - see header_gate).
 *   payload            : range-coded stream of [ 0x00 name 0x00 size:LE24 file ]
 *                        in ONE coder pass (cat_len + file_size bytes;
 *                        cat_len = nlen+5).
 *
 * Decode mirrors the real R-path: TWO decode calls sharing one code cursor.
 *   call-1: file_size = cat_len  (trie_node_count==0 -> over-decode branch)
 *   call-2: file_size = cat_len + file_size, cursor continues at
 *           min((cat_len+0x100)*8>>2, 0x2010).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

/* -- includes, types & core API -------------------------------------------- */
typedef uint8_t  u8;
typedef uint32_t u32;
typedef int32_t  s32;

/* ac_port.c public API */
u8 *acb_core_encode_stream(const u8 *data, u32 size, u32 *out_len);
u8 *acb_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len);
u32 acb_core_last_bits(void);
u8 *acb_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                              u32 stream_off, u32 *out_len);
void acb_core_reset_first_call(void);
void acb_core_set_progress(int on);

/* -- file & console helpers (cli) ------------------------------------------ */
/* role: (unlisted) cli file input - read a whole file into a malloc'd buffer
 * interface: path = host path of the file to read [in]; len_out = out slot for the byte
 *            count [out]; returns a malloc'd buffer with the file contents (NULL on failure). */
static u8 *slurp(const char *path, u32 *len_out) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = malloc(n ? (size_t)n : 1);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    fclose(f); *len_out = (u32)n; return b;
}

/* role: (unlisted) cli file output - write a buffer to a path; 0 = ok, -1 = failure
 * interface: path = host destination path [in]; buf = bytes to write [in]; len = byte
 *            count [in]; returns 0 on success, -1 on failure. */
static int dump(const char *path, const u8 *buf, u32 len) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t w = fwrite(buf, 1, len, f);
    fclose(f);
    return (w == len) ? 0 : -1;
}

/* basename: whatever follows the last '/' (DOS-style name displayed in the
 * "Compress :"/"Decompress :" line is the argv name). */
/* role: (unlisted) cli name helper - basename after the last '/' (display/catalog name)
 * interface: path = a host path [in]; returns the pointer to the name after the last '/'
 *            (the display/catalog name). */
static const char *base_of(const char *path) {
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}
/* role: (unlisted) cli name helper - the DOS 8.3 catalogue spelling of a host basename
 * interface: dst = destination buffer [out]; cap = its capacity [in]; src = a host
 *            basename [in]; returns nothing; dst receives the UPPER-CASE 8.3 form:
 *            base<=8, ext<=3, split at the FIRST dot (DOS's own FCB parse), a
 *            trailing dot dropped.
 * DOS cannot hold a longer name, so THIS is what the native's DTA carries and what
 * the native writes into its catalogue: MEASURED, the native archives a
 * Canterbury file as `ALICE29.TXT`/`KENNEDY.XLS`, and the host name `cp.html` -- a
 * spelling DOS cannot create -- leaves the native's catalogue as `CP.HTM`
 * (the native `CP.HTM.ACB` corpus archive, d537b3c4...).  Uppercase alone is NOT
 * enough: it would store `CP.HTML` (6dd9ceb9...) against that oracle. */
static void dos_name(char *dst, size_t cap, const char *src) {
    size_t o = 0, i, blen;
    const char *dot = strchr(src, '.');
    if (dot == src) dot = NULL;             /* a leading dot is not a DOS extension */
    blen = dot ? (size_t)(dot - src) : strlen(src);
    if (blen > 8) blen = 8;
    for (i = 0; i < blen && o + 1 < cap; i++)
        dst[o++] = (src[i] >= 'a' && src[i] <= 'z') ? (char)(src[i] - 'a' + 'A') : src[i];
    if (dot && dot[1] && o + 1 < cap) {
        dst[o++] = '.';
        for (i = 1; dot[i] && i <= 3 && o + 1 < cap; i++)
            dst[o++] = (dot[i] >= 'a' && dot[i] <= 'z') ? (char)(dot[i] - 'a' + 'A') : dot[i];
    }
    dst[o] = 0;
}

/* Strip the final extension (.acb/.ACB/...) for the RT display name. */
/* role: (unlisted) cli name helper - basename minus the final extension (the RT display name)
 * interface: dst = destination buffer [out]; cap = its capacity [in]; name = source path
 *            [in]; returns nothing; dst receives the name without the final extension. */
static void strip_ext(char *dst, size_t cap, const char *name) {
    const char *b = base_of(name);
    const char *dot = strrchr(b, '.');
    size_t n = dot ? (size_t)(dot - b) : strlen(b);
    if (n >= cap) n = cap - 1;
    memcpy(dst, b, n);
    dst[n] = 0;
}

/* role: (unlisted) cli console - write the first of the banner's two lines (used by banner())
 * interface: no parameters; returns nothing; prints banner line 1. */
static void banner_line1(void) {
    /* The first line of the two-line banner().
     *
     * NOT the sink's output.  The native sink at flat 0x5231 pushes the
     * WHOLE 1709-byte USAGE literal (DS:0x6770 -> flat[0x9978]); its first 49
     * bytes merely ARE this line, so the sink is not a banner printer.  The
     * sink's real output is acb_sink_help().
     *
     * CR CR LF here is the port's standing convention for an app-written LF
     * under the DOS text device -- the same reason banner() below and every
     * other line use it. */
    printf("                 Associative Coder by Buyanovsky\r\r\n");
}

/* role: (unlisted) cli console - the 125-byte two-line banner (b/r success paths)
 * interface: no parameters; returns nothing; prints the two-line 125-byte banner (b/r success paths). */
static void banner(void) {
    /* 125 bytes, two lines; the capture's COMP/RT sections, byte-verified.
     *
     * A bare LF in the serial log is an artifact: the log was CR-stripped on the way in, and a
     * log that lost its carriage returns makes CR CR LF and a bare LF identical.
     * The native 1.01a LOGC console capture settles it: CR CR LF on ALL FOUR of its lines, as
     * on every other 101a capture checked (P00/P08/P10/P18/P68/P90/PC0/A101/A200, BAD01_101).
     * So the terminator is CR CR LF.
     */
    banner_line1();
    printf("ACB 1.01a Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 3.09.1995\r\r\n");
}

/* The native SINK's USAGE literal (1.01a: DS:0x6770, 1709 bytes; flat
 * 0x9978).  Rendered with the port's LF -> CR CR LF convention; the native's one
 * %%-escape is already collapsed to a single '%' here, matching the WriteFmt
 * expansion MEASURED in the native sink captures */
static const char ACB_SINK_HELP[] =
    "                 Associative Coder by Buyanovsky\r\r\n"
    "ACB 1.01a Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 3.09.1995\r\r\n"
    "480063 CIS,Republic of Kazakhstan Alma-Ata, Zhetisu-2, 56-9, tel 7_3272_271317\r\r\n"
    "Usage: ACB <command> <[path\\]archive_name> [<[path\\]mask>]\r\r\n"
    "Command: b     - Backup files to archive with recurse subdirectories\r\r\n"
    "         bf    - Backup only files to archive without recurse subdirectories\r\r\n"
    "      bN | bfN - Where N is size (Kb) of Volumes (enable multiple Volumes)\r\r\n"
    "         r     - Restore files from archive,  l - contents of archive\r\r\n"
    "In case of deficit of disk space multivolume archive is created authomatically.\r\r\n"
    "Examples: ACB b win c:\\win  -packing of the catalogue WIN with subdirectories\r\r\n"
    "ACB bf win c:\\win\\*.exe     -packing of files *.exe from catalogue WIN\r\r\n"
    "ACB b360 d:\\awin c:\\win\\*.* -packing in multivolume archive of all files and\r\r\n"
    "                             subdirectories of catalogue WIN (by 360 Kb.)\r\r\n"
    "ACB r d:\\awin e:\\win3       -in catalogue WIN3 copy c:\\win\\*.* with\r\r\n"
    "                             subordinated catalogues will be created.\r\r\n"
    "ACB l d:\\awin               -Contents of archive awin.acb\r\r\n"
    "For work of the program it is necessary to have 7.6 Mb of free RAM. The\r\r\n"
    "maximum effectiveness of archive is received on Pentium-100. Size of archives\r\r\n"
    "regarding PKZIP v_2.04g by 10-60% less, correspondingly your payments to\r\r\n"
    "telecommunications companies will decrease by this per cent. The stream\r\r\n"
    "algorithm, simple for hardware support, published in the magazine \"Monitor\",\r\r\n"
    "N 8 for 1994. If you think that work on improving the algorithm of associative\r\r\n"
    "coding should be continued, transfer US$ 50 on the account:\r\r\n"
    "        S.W.I.F.T: ABKZKZKX, AT YR ALMATY BRANCH ACCOUNT 015117018 ";

/* role: (unlisted) cli console - console SINK output: the whole native USAGE text (argv-reject path)
 * interface: no parameters; returns nothing; prints the 1709-byte native USAGE text. */
static void acb_sink_help(void) {
    /* The native sink (main's arg<3 / empty-argv[2] / unknown-command target,
     * flat 0x5231) is `push 0x6770 / call 0x6aaa` plus the common epilogue: it hands the
     * WHOLE 1709-byte literal at DS:0x6770 (flat 0x9978) to the TP WriteFmt wrapper.
     * The wrapper walks the format string to its NUL, emitting one character per
     * literal byte and expanding the single %% at offset 1312 into one '%'; its frame
     * counter counts 1708 OUTPUT characters, and main returns it straight to the
     * start-up's exit().  So the native stdout is the 1709-byte text with every LF
     * rendered CR CR LF (1754 bytes) and the %% collapsed to '%'.
     *
     * MEASURED, not inferred: the native sink captures -- the native 1.01a run with no
     * arguments and with an unknown command both print these 1754 bytes and return
     * 172 (= 1708 & 0xFF).  The 1.01a md5 is d49a936c93477d60e623ee87c35d4715.
     *
     * fputs, not printf, so the literal's own '%' is printed verbatim. */
    fputs(ACB_SINK_HELP, stdout);
}

/* role: (unlisted) cli console - "Error archive file" + "Process aborted" (pre-banner errors)
 * interface: no parameters; returns nothing; prints the pre-banner error pair. */
static void archive_error(void) {
    printf("Error archive file\r\r\nProcess aborted\r\r\n");
}

/* THE SECOND "Error archive file" LITERAL -- and there are two of them.
 *
 * The byte sequence "Error archive file" occurs TWICE in this image, and
 * the two sites are NOT interchangeable (the literal table and its
 * census):
 *
 *   site 1  pushed from the archive-open / header-read path, runs BEFORE
 *           the banner, and each of its call sites is followed by the
 *           abort call that pushes "Process aborted" and exits;
 *   site 2  pushed from main() AFTER the decode core has printed "Data
 *           size=" and " Time = "; there is NO abort call there, it
 *           falls through to the common epilogue.
 *
 * Using one helper for both prints "Process aborted" on a path
 * where the native does not.
 *
 * The gate at the call site of the second copy, transcribed:
 *
 *     handle != -1   <=>   (decode did not reach the end of the payload)
 *                          OR (the index cell is zero)
 *
 *   and a second, cheaper test: the member-name index is at most 1
 *   (at most one member was accounted for).
 *
 * The port implements the first disjunct, which is the one that fires
 * for a payload the 1.01a model cannot finish.  The index cell is a
 * volume/member-index cell the port does not model, so the second
 * disjunct is NOT represented here and is recorded rather than
 * approximated. */
/* role: (unlisted) cli console - post-gate "Error archive file" WITHOUT "Process aborted"
 * interface: no parameters; returns nothing; prints the post-gate archive error without the abort line. */
static void post_gate_archive_error(void) {
    /* Post-gate error line: NO "Process aborted" on this path. */
    printf("Error archive file\r\r\n");
}

/* ===================================================================
 * KEY DISPATCH -- native 1.01a.  The address-level transcription of
 * everything below (main's entry, the start-up's call frame, the four
 * arms in native order, the class table, the sink, the exit-code
 * derivation, the no-usage-text census) lives in port/v101a_acb/ALGORITHM.md.  Semantic model:
 *
 * WHERE THE DISPATCH IS.  main() is the entry the start-up calls with
 * [argc, argv]; main's return value IS the process exit code.
 *
 * THE FOUR ARMS, in the native's own order:
 *   1. argc < 3            -> SINK
 *   2. argv[2] empty       -> SINK
 *   3. upcase argv[1][0] through the 256-entry class table and WRITE
 *      IT BACK into argv[1]; MEASURED on the table: bit 1 is set for
 *      exactly the 26 indices 97..122 (a..z), so the rule is exactly
 *      `if (c >= 'a' && c <= 'z') c -= 0x20`;
 *   4. 'B' ('b' AND 'B' ARE ONE KEY); R arm: argv[1] is exactly one
 *      character AND that character is 'R' (BOTH tests, in that
 *      order); L arm: exactly one character AND 'L'; anything else
 *      -> SINK.
 *
 * THE SINK prints the WHOLE 1709-byte USAGE literal and exits with the
 * output wrapper's character count.  The sink's OWN argument is 0x5231
 * push DS:0x6770 -- the 24-line USAGE text, not the 49-byte banner line
 * (that line is merely its first 49 bytes).  The
 * wrapper counts OUTPUT characters (1708, after the %% -> one '%') and main
 * returns that count to the start-up's exit(); the epilogue does not touch
 * eax.  => process status 1708 & 0xFF = 172; stdout = the 1709-byte text
 * with every LF rendered CR CR LF (1754 bytes).  Both MEASURED
 * (the native sink captures).  The 125-byte banner the b/r arms print is a
 * SEPARATE loop (0x5085..0x50a2, one "%c" per char, bound 0x67ed) -- it is
 * NOT the sink.
 * =================================================================== */
/* The native sink returns the output wrapper's character count of the
 * 1709-byte USAGE literal (1708, after the %% -> one '%'); main returns it and
 * the start-up hands it to exit(), so the observable process status is 1708 &
 * 0xFF.  MEASURED (the native sink captures): the native 1.01a and 1.02c sinks
 * both return 172. */
#define ACB_SINK_RC 1708

typedef struct {
    unsigned char cmd;   /* 'B' | 'R' | 'L' | 0 = the sink */
    int   flat;          /* 1 = the 'f' tail was consumed */
    long  vol_kb;        /* volume size after the shift/default rules; -1 = auto */
} acb_key;

/* -- key dispatch: argv decode + native header gate (cli) ------------------ */
/* Parse a base-10 number, accumulating in 32 bits: place = 10^len
 * (mod 2^32) divided by 10 once, then one unsigned divide-by-10 per
 * character while accumulating `*out += (ch - '0') * place`.  ANY
 * byte outside '0'..'9' takes the failure arm, which returns 1 =
 * FAILURE.  There is no sign, no whitespace skip and no trailing-
 * garbage tolerance, so `b 12`, `b-4` and `b12x` all fail.
 * Return value mirrors the native: 1 = failure (caller goes to the sink). */
/* role: (unlisted) cli argv - base-10 parse into 32 bits; 1 = failure (any non-digit)
 * interface: text = the argv word to parse [in]; value_out = out slot for the parsed value
 *            [out]; returns 1 on failure (any non-digit), 0 on success. */
static int acb_parse_dec32(const char *text, u32 *value_out) {
    u32 place = 1u;
    size_t len = strlen(text), i;
    *value_out = 0u;
    for (i = 0; i < len; i++) place *= 10u;
    place /= 10u;
    for (i = 0; i < len; i++) {
        if (text[i] < '0' || text[i] > '9') return 1;
        *value_out += (u32)(text[i] - '0') * place;
        place /= 10u;
    }
    return 0;
}

/* role: (unlisted) cli argv - decode argv[1] into {cmd, flat, vol_kb}; the four dispatch arms
 * interface: arg1 = the first argument word [in]; argc = argument count [in]; returns the
 *            decoded key {command verb, flat flag, volume size} for the dispatch arms. */
static acb_key acb_parse_key(const char *arg1, int argc) {
    acb_key k;
    unsigned char c = (unsigned char)arg1[0];
    size_t len = strlen(arg1);
    size_t skip = 1;
    u32 n = 0;

    k.cmd = 0; k.flat = 0; k.vol_kb = 0;

    /* Upcase, then write back.  Only argv[1][0] is touched, so the
     * later R/L comparisons see the upcased byte while the bf test
     * still sees the RAW argv[1][1]. */
    if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 0x20);

    if (c == 'B') {
        k.cmd = 'B';
        /* ORDER MATTERS: the argc test sits BEFORE the bf test and
         * before the N parse.  So `acb bf ARCH` and `acb b12 ARCH`
         * (argc == 3) both leave through "Nothing do" + exit(0) and
         * never reach the tail at all.  main() performs that exit;
         * here the tail is simply not parsed. */
        if (argc < 4) return k;
        /* The flag-byte test: argv[1][1] may be 'f' or 'F', so a BARE `bf`
         * (a word of length 2) IS a key.  The native accepts it on EVERY rung
         * and writes the mode-b archive -- measured on the live natives: v117a
         * `bf` K04.ACB md5 == `b` K01.ACB md5 == the committed stair oracle
         * (5702.../91056d46e0f3ad664dffe1e446bef1fe); a `len > 2` guard would
         * reject `len == 2` on the false documented ground that "a word of
         * length 2 has no flag position".  `len >= 2` keeps the arg1[1] read
         * in bounds: for len < 2 the test short-circuits. */
        if (len >= 2 && (arg1[1] == 'f' || arg1[1] == 'F')) {
            k.flat = 1;
            skip  = 2;
        }
        /* The whole size-suffix parse is 32-bit and the overflow
         * compare is SIGNED, so 0xffffffff stays negative and is NOT
         * shifted. */
        if (arg1[skip] == 0) {
            k.vol_kb = -1;                     /* no suffix -> auto */
        } else if (acb_parse_dec32(arg1 + skip, &n)) {
            k.cmd = 0;                         /* bad suffix -> the sink */
            k.flat = 0; k.vol_kb = 0;
            return k;
        } else {
            s32 sv = (s32)n;
            if (sv > 0) sv = (s32)((u32)sv << 10);   /* KiB scaling */
            if (sv == 0) sv = 0x400;                /* default 1024  */
            k.vol_kb = (long)sv;
        }
        return k;
    }
    /* R and L both need strlen(argv[1]) == 1.  A tail therefore does
     * NOT fall back to the bare command: `acb rKUK x.ACB out` lands
     * on the sink, prints the first banner line and exits 49, and
     * never opens an archive.  That is the native behaviour at THIS
     * rung -- there is no password tail here at all (that is a 1.17a
     * feature). */
    if (len == 1) {
        if (c == 'R') k.cmd = 'R';
        else if (c == 'L') k.cmd = 'L';
    }
    return k;
}

/* Instrumentation points for the two `b`-tail facts the port does not act on.
 * See the two `b`-tail notes below. */
int acb_cmd_flat = 0;
long acb_cmd_vol_kb = -1;

/* -- native 1.01a header gate -----------------------------------------------
 * Oracle: the committed gate captures (version sweep + marker probe;
 * the run records and the full address-level transcription of the
 * gate, of its second copy and of the flag-mask construction are what
 * this block reproduces.
 *
 * Shape:
 *   - byte 1 must carry the archive marker (bit 7); the marker branch
 *     runs FIRST and has its own fixed "For decompressing use ACB
 *     1.00a" text, which is NOT the version-mismatch message;
 *   - byte 2 is read off the zero-extended byte and arithmetically
 *     shifted right by 3 (the low three flag bits cannot reach the
 *     comparison): the format value must equal 1, else the version-
 *     mismatch message "Unknown version of ACB".  The 1.01a version
 *     text does NOT name the archive's format. (1.02c prints "For
 *     decompressing use ACB 1.0%u?" and 1.13b/1.17a print "1.%02d.";
 *     1.01a says only "Unknown version of ACB".)  So a verifier must
 *     read the format number from byte2 itself, not out of this
 *     message.
 *
 * The gate runs before the banner: rejected archives print the two
 * message lines and nothing else (a committed capture is exactly
 * that, no banner).
 *
 * The gate covers every decode-path header consumer of the native
 * binary (it has two consumers with the same predicate and the same
 * two string pointers); the port's
 * two header consumers are the L and R paths, and both call this
 * helper.
 *
 * RECORDED, NOT MODELLED: the native ALSO builds a 14-bit mask from
 * the low three flag bits of byte 2 (writing it to a flag cell) and
 * tests the three flag bits against two more cells; this port models
 * only the format check. */
/* role: (unlisted) cli archive header - validate the 3-byte header (marker + format) before decode
 * interface: arch = the 3-byte archive header (marker + format) [in]; returns 1 when the
 *            marker and stream-format are accepted, 0 otherwise. */
static int header_gate(const u8 *arch) {
    if ((arch[1] & 0x80u) == 0) {
        printf("For decompressing use ACB 1.00a\r\r\n");
        printf("Process aborted\r\r\n");
        return 1;
    }
    /* An arithmetic shift on a zero-extended byte: the low three flag
     * bits of byte2 cannot influence the format value. */
    u32 fmt = (u32)(arch[2] >> 3);
    if (fmt != 1u) {
        printf("Unknown version of ACB\r\r\n");
        printf("Process aborted\r\r\n");
        return 1;
    }
    return 0;
}

/* Bounded NUL scan inside the decoded catalog window.
 * The native decoder always works on a fixed cat_len window, so a name that
 * decodes without a terminator inside that window is an archive error, not an
 * invitation to read past it. Needed because a foreign payload can pass the
 * gate: 2.00c archives also declare format 1 (byte2=0x08), so the 1.01a model
 * can be fed a stream it cannot decode. For well-formed 1.01a catalogs the
 * terminator is always inside the window, so this is behaviour-neutral on the
 * 1.01a self-gates. Returns the name length, or -1 if no NUL is present.
 */
/* role: (unlisted) cli catalog - bounded strlen inside the decoded catalog window (-1 if no NUL)
 * interface: cat = decoded catalog bytes [in]; cat_len = its length [in]; from = start
 *            offset of the name [in]; returns the name length, or -1 when no NUL is found
 *            inside the window. */
static long name_len_bounded(const u8 *cat, u32 cat_len, u32 from) {
    for (u32 i = from; i < cat_len; i++)
        if (cat[i] == 0) return (long)(i - from);
    return -1;
}

/* -- the catalog RECORD WALK --------------------------------------------------
 *
 * Transcription of the native's decode-side walk, which is where the
 * native gets BOTH its member names and its `Data size`.  The full
 * address-level loop body (cursor arithmetic, the guarded reads, the
 * latch, the stashed fields) is what the loop below implements.  Shape:
 *
 *     for every record, until the cursor reaches the catalog length:
 *       n0 = length of the first string (UNBOUNDED in the native),
 *            copy it, advance by n0 + 1;
 *       n1 = length of the second string (NOT +1 here),
 *            copy it, advance by n1;
 *       size = the next 4 bytes read as a little-endian dword, then
 *       ARITHMETICALLY shifted right by 8; advance by 4.
 *
 * THREE LOAD-BEARING FACTS:
 *
 * 1. THERE IS NO SHAPE TEST.  Nothing requires
 *    `cat_len == strlen(path)+1 + strlen(name)+1 + 3`.
 *    That equality is not a guard in the native -- it is only what this
 *    loop's cursor arithmetic happens to add up to for a well-formed
 *    catalog.  The native's loop condition is `cursor < cat_len` and
 *    nothing else, so a catalog whose names do not tile the window is
 *    walked, not refused.  (For a well-formed single-member catalog
 *    the two are identical -- mlen0+1+ilen+4 == cat_len -- so the
 *    1.01a self-gates are unaffected.)
 *
 * 2. `Data size` is NOT `cat_len + size_of_the_first_member`.  It is
 *    the catalog base plus the SUM of every member's size.
 *    The two agree
 *    whenever there is one member, and differ for a multi-member
 *    catalog.
 *
 * 3. THE NATIVE'S STRLEN IS UNBOUNDED (a bounded-scan primitive over
 *    a buffer malloc'd with exactly cat_len bytes).  A catalog whose
 *    name has no terminator inside the window therefore makes the
 *    native read PAST the buffer, into heap it never wrote.  That
 *    read is not reproducible and is not reproduced here:
 *    `name_len_bounded` returns -1 and the walk is reported as
 *    incomplete.  A record contributes its size only once BOTH of
 *    its names have been read, so an incomplete record contributes
 *    nothing.
 *
 * Returns the member count and accumulates the size sum.  `*incomplete`
 * is set when the walk could not finish inside the decoded window,
 * which is the port's stand-in for the native's out-of-window read.
 *
 * The shift class: the native shifts the size dword ARITHMETICALLY
 * (keeping bits 8..31); the port shifts a u32 LOGICALLY.  For
 * well-formed catalogs (4th size byte 0) the two are identical; the
 * divergent class (top byte >= 0x80) is recorded, NOT modelled. */
/* One decoded catalogue record.  The pointers alias the decoded catalogue
 * buffer, which is the engine's own `static u8 text_buf[]` (ac_port.c) -- it
 * must stay alive until every member has been written, and it is never freed. */
struct acb_dec_rec {
    const char *sub;    /* slot +0: the accumulated sub-directory path,
                         * "" at the top level -- NOT a mask                    */
    const char *name;   /* slot +1: the record's FILE NAME                     */
    u32         size;   /* the record's own size, (dword read) >> 8            */
};

/* role: (unlisted) cli catalog - walk the decoded records, collect names and the total Data size
 * interface: cat = decoded catalog bytes [in]; cat_len = its length [in]; avail = bytes
 *            available [in]; rec = out array of decoded records [out]; rec_max = its capacity
 *            [in]; size_sum = out slot for the summed member sizes [out]; incomplete = out
 *            flag set when the catalog is truncated [out]; returns the record count. */
static u32 catalog_record_walk(const u8 *cat, u32 cat_len, u32 avail,
                               struct acb_dec_rec *rec, u32 rec_max,
                               u32 *size_sum, int *incomplete) {
    u32 cur = 0, nrec = 0;
    *size_sum = 0;
    *incomplete = 0;
    if (cat_len == 0) return 0;
    for (;;) {
        long n0 = name_len_bounded(cat, avail, cur);
        if (n0 < 0) { *incomplete = 1; return nrec; }        /* out-of-window */
        const char *sub = (const char *)cat + cur;
        cur += (u32)n0 + 1;
        long n1 = name_len_bounded(cat, avail, cur);
        if (n1 < 0) { *incomplete = 1; return nrec; }
        /* slot +1 is the record's FILE NAME; slot +0 is FIELD 0, the
         * accumulated sub-directory path ("" at the top level) -- the
         * LIST path prints them as "%s\%s" and falls back to "%s\n"
         * when slot +0 is empty (the literal table and the backslash
         * rule: see cmd_l). */
        const char *nm = (const char *)cat + cur;
        cur += (u32)n1;
        if (cur + 4 > avail) { *incomplete = 1; return nrec; }/* out-of-window read guard */
        u32 sz = ((u32)cat[cur] | ((u32)cat[cur + 1] << 8) |
                  ((u32)cat[cur + 2] << 16) | ((u32)cat[cur + 3] << 24)) >> 8;
        cur += 4;
        /* RECORDS AT LEAST 5 BYTES LONG (empty field 0, empty name), so
         * cat_len/5 + 1 is a hard upper bound on the count.  cat_len on this
         * rung is 15 bits wide, so the bound is COMPUTED, not a constant. */
        if (nrec >= rec_max) { *incomplete = 1; return nrec; }
        rec[nrec].sub  = sub;
        rec[nrec].name = nm;
        rec[nrec].size = sz;
        nrec++;
        *size_sum += sz;
        if (cur >= cat_len) break;
    }
    return nrec;
}

/* -- b: compress ----------------------------------------------------------- */
/* MIN_SIZE = 257 - real 1.01a rejects any file < 257 with a two-line
 * message and does NOT create the .ACB (content-independent, serial
 * [COMP:SMALL]/[COMP:TINY]/[COMP:REP30]: a leading blank line, the two
 * messages, blank lines). Empty/absent inputs: absent = "Nothing do\r\r\n"
 * (serial [COMP:EMPTY]/[COMP:RANDOM]); present 0-byte = the too-small
 * message (EDGE B-run).
 *
 * The two too-small literals are NOT independently chosen: they are the
 * two NUL-terminated strings the native hands to its WriteLn (the
 * literal table); the leading LF of the first
 * belongs to the literal (the variant without it has zero references
 * in the image).  WriteLn appends one more LF to each.  The capture
 * harness renders every newline as CR CR LF (the console driver turns
 * the app's LF into CRLF and the app wrote CRLF), which is why the
 * native too-small notice measures 72 bytes here, not 62 -- and why
 * the port prints those 72 bytes, not the LF-only 62.
 *
 * The threshold is NOT this #define in the native: the native's own
 * bound is (Data size - catalog text length) > 256, NOT a bare 257.
 * For a single
 * file added under a name with no directory the catalog text is
 * name+NUL+name+NUL+4, which does not reduce to a constant, so the
 * port keeps the verified 257, and the constant is recorded as an
 * open item rather than silently approximated. */
#define ACB_MIN_SIZE 257u

/* ===================================================================
 * THE DIRECTORY SCANNER -- what the native's `b` does and what the
 * port intentionally does NOT have.  The full address-level
 * transcription (per-rung scanner/FindFirst/wrapper addresses, the
 * loop body, the limits, the comparator, the record layout, the
 * prefix frame, the traversal order) lives in port/v101a_acb/ALGORITHM.md.  Semantic model:
 *
 * THE SEARCH ATTRIBUTE IS NOT THE RECURSE CELL ALONE.  It
 * is what makes `b` and `bf` differ:
 *   101a/102c   the key parser writes 0x10 for `b` and 0x00 for `bf`
 *                RAW into the search-attribute cell
 *   113b..200c  the byte cell holds 0x27 in ALL FOUR rungs
 *                (MEASURED in the DS image: RO|HID|SYS|ARCHIVE) and
 *                the parser's value is ORed in, so
 *   => 101a/102c : `b` searches 0x10, `bf` searches 0x00
 *   => 113b..200c: `b` searches 0x37, `bf` searches 0x27
 * 0x37 has bit 4 (ATTR_DIRECTORY) set, so `b` returns files AND
 * directories; 0x27 does not, so `bf` returns files only.  That is
 * the whole of the difference and it lands exactly where the help
 * text says it does; the ONLY reader of the cell is the scanner,
 * which skips the two directory entries by comparing the SUFFIX of
 * each found name, right to left, against the "." and ".." literals.
 *
 * THE LOOP: the count limit is checked at the TOP of every iteration
 * (before the entry is classified; the limit differs by rung --
 * 2048 on the first four rungs, 4096 on the last two -- and the
 * message names it); a size limit on each entry (16 MB on the first
 * two rungs, 64 MB on the rest) skips the entry with a message;
 * directories are collected into the sub-directory list (a fixed
 * stride per entry: 13 bytes on 101a, wider on the later rungs) and
 * NEVER become records; files become records:
 *   +0     the parent path field, copied
 *   +4     the entry name
 *   +8     the entry size, little-endian dword
 *   +0xc   the attribute byte (later rungs)
 *   +0x10  the packed stamp
 *
 * THE TRAVERSAL ORDER: all files of a level are recorded before any
 * sub-directory's, and sub-directories are entered in discovery
 * order, each scanned recursively.
 *
 * THE ORDER INSIDE THE CATALOG is NOT the traversal order: the whole
 * array is sorted once after the walk (the qsort below), grouped by
 * extension (the extension after the FIRST '.', dot excluded; a
 * name with no dot yields an empty key) and ascending by size
 * inside a group; there is no name tiebreak.
 *
 * THE CATALOG BYTE LAYOUT.  MEASURED, not inferred: one record =
 *   <PATH bytes> 00 <DTA 8.3 name> <size LE24> [<stamp LE32>]
 * with the top-level PATH the hardcoded EMPTY literal the native
 * pushes right before the scanner call.  The single-file path in
 * this port already emits exactly this and is byte-identical to the
 * native archives (ENC 22/22), which is the cross-check on the
 * reading.
 *
 * FIELD 0 IS NOT A FILE MASK.  IT IS THE ACCUMULATED SUBDIRECTORY
 * PATH.  The field stores the accumulated subdirectory path, never a mask.
 * The proof is inside the
 * native's own help text: its line "maximum size of the title is 256 Kb
 * (PATH(s)\NAME(s).EXT(s)\ATTRIBUTE(s))" -- the field is PATH(s),
 * and "*.*" is a FindFirst TEMPLATE, which is a different cell
 * entirely.  For the four shapes that matter:
 *          root\F.TXT       -> ""        (top level: parent field is "")
 *          root\A\F.TXT     -> "A"
 *          root\A\B\F.TXT   -> "A\B"
 *          root\A\B\C\F.TXT -> "A\B\C"
 * ACCUMULATION: not replacement, and not truncation to the last
 * component.  A record from a sub-directory is exactly
 * len(prefix)+1 bytes longer than the same file at the top level,
 * and not one byte more.  THE PREFIX LIVES IN A FIXED STACK FRAME,
 * so its capacity is measurable and the port's buffer provably
 * cannot outgrow the native's (the smaller of the two rung frames,
 * 1804).
 *
 * The emitter advances the cursor by strlen(path)+1 for the PATH
 * field and by strlen(name) for the name field, then 4 for the size
 * and 4 for the stamp, and it writes the catalog for EVERY record
 * before a single file is opened.  So the model text is
 *      record_0 ++ ... ++ record_{n-1} ++ payload_0 ++ ... ++ payload_{n-1}
 * with both halves in the sorted order, and `Data size` =
 * cat_len + sum(sizes).
 *
 * KNOWN LIMITS, stated rather than hidden:
 *   - the native stores the DTA 8.3 SHORT name.  POSIX has no such
 *     name, so the port stores the literal basename.  For any name
 *     that is already a valid 8.3 name the two agree, and every
 *     committed corpus member is.
 *   - the native's pre-sort order is the DOS FindNext order, which
 *     is not reproducible off DOS.  The port sorts the readdir
 *     listing by name so the run is DETERMINISTIC; the qsort makes
 *     that invisible except for entries that tie on both extension
 *     and size, where the native's own order is whatever its DOS
 *     returned.
 * =================================================================== */
#define ACB_SCAN_MAX_RECS      2048u
#define ACB_SCAN_MAX_SIZE      0x01000000u
/* Capacity of record field 0 = the accumulated sub-directory path.
 * MEASURED off the walk's own stack frame, so this is the NATIVE's
 * bound and not a guess: the early rungs reserve 1804 bytes, the
 * later rungs 1808; the smaller, 1804, is used on every rung so the
 * port cannot emit a prefix the native's buffer could not hold. */
#define ACB_SCAN_PREFIX_MAX    1804u
#define ACB_SCAN_ATTR_BASE     0x00u
#define ACB_SCAN_STAMP_BYTES   0
#define ACB_SCAN_PACK_STAMP(d,t,a) 0((d),(t),(a))
/* the FindFirst search attribute the key selected: 0x27 | (0x10 for
 * `b`, 0 for `bf`) on this rung -- see the transcription block. */
static u32 acb_scan_attr = 0;
#define ACB_NOTHING_EOL  "\r\r\n"
#define ACB_TOO_SMALL_FMT "\r\r\nThese file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
/* -- scanner state (transcription block above) ---------------------------- */
struct acb_scan_rec {
    char path0[ACB_SCAN_PREFIX_MAX]; /* FIELD 0 = the native's strdup(arg2):  */
                       /* the ACCUMULATED SUBDIRECTORY path, "" at the top    */
                       /* level.  It is NOT a mask.                          */
    char name[16];     /* the DTA 8.3 name at offset 0x1e (13 bytes + NUL)   */
    u32  size;         /* dword at DTA offset 0x1a                            */
    char path[1024];   /* how the port reopens the member; the native keeps  */
                       /* the found DTA path and re-opens it when it appends  */
                       /* the payload                                           */
};
static struct acb_scan_rec acb_recs[ACB_SCAN_MAX_RECS];
static u32  acb_nrecs;
static char *acb_scan_paths[ACB_SCAN_MAX_RECS];  /* sub-directories, in order */
static u32  acb_scan_npaths;

/* DOS wildcard match for the FindFirst TEMPLATE the scanner was handed -- the
 * walk's arg1.  A pattern starting with '*' is not "match everything": for the
 * top level of `b <archive> <mask>` cmd_b_dir passes the CLI mask itself as
 * arg1 (the has_mask arm in cmd_b_dir), and the native hands that mask to INT
 * 21h/4Eh UNCHANGED, so the matching is the DOS KERNEL's -- measured natively
 * for THIS rung (guest QEMU+FreeDOS, the same kernel measured
 * 1.17a on): `*.BIN` ADMITS every file whose extension is exactly "BIN" (8.3,
 * alias view) and REJECTS "RUN.LOG", the no-extension "README", the 4-char
 * extension and the empty extension; `*.*` admits everything INCLUDING the
 * no-extension file.  Uppercase compare.  DOS field semantics (INT 21h/4Eh):
 *   - pattern and name are split at the LAST '.';  no dot -> empty extension;
 *   - within each 8.3 field: '*' matches the whole remainder and ends the
 *     pattern for that field; '?' matches one character or an absent one;
 *   - a field LONGER than the pattern (no '*') is REJECTED ("*.BIN" vs "BINX"),
 *     as is a field SHORTER than the pattern ("*.BIN" vs "");
 *   - compare is case-insensitive (the DOS API upper-cases the DTA name).  */
/* role: (unlisted) cli scanner - match one DOS 8.3 field component of a FindFirst template
 * interface: pat = one template field [in]; name = the candidate field [in]; returns 1 on a
 *            DOS 8.3 field match, 0 otherwise. */
static int acb_dos_field_match(const char *pat, const char *name) {
    while (*pat) {
        if (*pat == '*') return 1;
        if (*pat == '?') {
            if (*name) name++;
            pat++;
            continue;
        }
        {
            char cp = *pat, cn = *name;
            if (cp >= 'a' && cp <= 'z') cp = (char)(cp - 'a' + 'A');
            if (cn >= 'a' && cn <= 'z') cn = (char)(cn - 'a' + 'A');
            if (!cn || cp != cn) return 0;
        }
        pat++; name++;
    }
    return *name == 0;
}

/* role: (unlisted) cli scanner - pointer to the last '.' of a name (field split for the template)
 * interface: name = a name [in]; returns the pointer to its last '.', or NULL. */
static const char *acb_last_dot(const char *name) {
    const char *d = NULL, *p;
    for (p = name; *p; p++) if (*p == '.') d = p;
    return d;
}

/* role: (unlisted) cli scanner - full DOS wildcard match (split at the last dot, field-match each part)
 * interface: pat = the wildcard template [in]; name = the candidate name [in]; returns 1 on
 *            a match (template split at the last dot, each part field-matched). */
static int acb_dos_match(const char *pat, const char *name) {
    const char *pd, *nd;
    if (!pat[0]) return 1;                    /* "" template: match everything */
    pd = acb_last_dot(pat);
    nd = acb_last_dot(name);
    if (!pd) return acb_dos_field_match(pat, name)
                 ;                             /* no dot in pattern: base only   */
    if (!acb_dos_field_match(pat, nd ? name : name + strlen(name)))
        return 0;
    return acb_dos_field_match(pd + 1, nd ? nd + 1 : name + strlen(name));
}

/* The native skips "." and ".." by comparing the SUFFIX of the found
 * name against the two literals. */
/* role: (unlisted) cli scanner - suffix compare against a literal (the "."/".." entry skip)
 * interface: name = the entry name [in]; lit = the literal to compare [in]; returns 1 when
 *            the name equals the literal (the "."/".." entry skip), 0 otherwise. */
static int acb_tail_is(const char *name, const char *lit) {
    size_t ln = strlen(name), ll = strlen(lit);
    return ln >= ll && memcmp(name + ln - ll, lit, ll) == 0;
}

/* qsort comparator, transcribed from THIS rung's own flat 1.01a
 * (the 1.02c twin is byte-identical within the function).  Copies both records to
 * the frame; keys = the extension after the FIRST '.' (dot
 * excluded, empty key when no dot), a bounded byte scan gives the
 * key length + 1, and the compare covers THAT many bytes -- up to
 * AND INCLUDING b's NUL.  At this rung the record is 12 bytes
 * (three words -- 1.01a carries no date field) and the sizes are
 * the two size fields of the copies; the key scan, the
 * strlen(b_key)+1 compare and the +/-1 result pair are the same
 * code on the rungs that share the function.
 * The port compares n = strlen(b_key)+1 bytes, as the native does,
 * with a ZERO PAD beyond
 * a's key (the NUL semantics the native's extra byte implements).
 * It is byte-identical to the native for every pair with
 * strlen(a_key) >= strlen(b_key) -- every pair any committed
 * oracle contains -- and antisymmetric and transitive (a total
 * preorder: field lexicographic with NUL as the lowest character,
 * then size), so the partition scan always meets its stopper and
 * cannot leave the array.  For the remaining class -- a's key a
 * STRICT prefix of b's -- the native compares the bytes of its own
 * HEAP past the name string's terminator (unmodelled, run-shape
 * dependent); the port fixes them at 0x00.  No native
 * oracle pins that class.  Equal keys: return size_a - size_b;
 * the native returns the RAW difference but its qsort consumes
 * only its sign, which the sizes under the native's own 64 MB
 * ceiling always fit. */
/* The block above uses this port's own comparator, which is
 * defined below it, so a forward declaration is required here. */
static int acb_cat_cmp(const void *pa, const void *pb);

/* The NATIVE quicksort, copied from port/v200c_acb/acb.c.
 * libc qsort is a STABLE merge sort; the native's is not (it stops the scan on the
 * first zero compare, median-of-three).  The native's small-range threshold cell
 * MEASURES 7 in THIS image (exactly one reader and zero writers in the whole
 * image; the value and the read site are pinned in port/v101a_acb/ALGORITHM.md), so the insertion pass runs for ranges of AT
 * MOST 7 records and ACB_CAT_QSORT_THRESHOLD 7u below is the NATIVE value,
 * not a port-level choice.
 * On the pinned MASK oracle 20 of 23 records share a key (.BIN, 64 B, one stamp),
 * so libc and the native disagree completely in the resulting order -- the record
 * order differs from the native's on every mask archive.
 * Only the SORT is copied.  acb_cat_cmp stays this port's own, because the
 * comparator is transcribed per rung and must not be silently replaced by the
 * 2.00c one. */
#define ACB_CAT_QSORT_THRESHOLD 7u
struct acb_cat_range { u32 lo, hi; };
static struct acb_cat_range acb_cat_stack[ACB_SCAN_MAX_RECS];

/* role: (unlisted) cli sort - swap two scan records (quicksort primitive)
 * interface: rec_a = first scan record [in/out]; rec_b = second scan record [in/out];
 *            returns nothing; the two records are exchanged. */
static void acb_cat_swap(struct acb_scan_rec *rec_a, struct acb_scan_rec *rec_b) {
    struct acb_scan_rec t = *rec_a; *rec_a = *rec_b; *rec_b = t;
}

/* The native's quicksort range, plus the re-entry after each deferred range.
 * Iterative: the native's recursion IS the explicit stack, and there is no
 * call here.
 *
 * IT RETURNS THE SHRUNKEN RANGE, and that is not cosmetic: when the range is
 * small the native falls straight into the INSERTION pass, and that pass is
 * driven by the two pointers the partition left behind, NOT by the base and
 * cur this function was called with.  Keeping base/cur local
 * and handing the caller the originals would run the insertion pass over a LARGER
 * range; the two agree on every committed oracle while disagreeing on
 * random input (measured: 227 of 400 random catalogues with distinct keys,
 * smallest case n=11) because a wider insertion pass still sorts -- it just
 * sorts at the wrong time, and with equal keys it is a no-op, so an equal-
 * key oracle cannot see it either. */
/* role: (unlisted) cli sort - native quicksort range: median-of-three partition, defer the longer side
 * interface: records = the catalogue record array [in/out]; range_lo = low bound of the
 *            range to sort [in/out]; range_hi = past-the-end bound [in/out]; stack_top =
 *            deferred-range stack depth [in/out]; returns nothing; the shorter side is
 *            sorted in place and the longer one deferred. */
static void acb_cat_qsort_range(struct acb_scan_rec *records, u32 *range_lo, u32 *range_hi,
                                u32 *stack_top) {
    u32 base = *range_lo, cur = *range_hi, mid, p, last;
    for (;;) {
        if (cur - base <= ACB_CAT_QSORT_THRESHOLD) {
            *range_lo = base; *range_hi = cur;
            return;
        }
        /* --- median of three: base, base+(len/2), cur-1 --------------------- */
        mid = base + (cur - base) / 2;
        acb_cat_swap(&records[base], &records[mid]);
        p = base + 1;
        last = cur - 1;
        /* The median order is load-bearing: for each of the three
         * pairs the first argument is the one the native passes last. */
        if (acb_cat_cmp(&records[p], &records[last]) > 0) acb_cat_swap(&records[last], &records[p]);
        if (acb_cat_cmp(&records[base], &records[last]) > 0) acb_cat_swap(&records[base], &records[last]);
        if (acb_cat_cmp(&records[p], &records[base]) > 0) acb_cat_swap(&records[p], &records[base]);
        /* --- the partition scan --------------------------------------------- */
        for (;;) {
            do { p++; } while (acb_cat_cmp(&records[p], &records[base]) < 0);
            do { last--; } while (acb_cat_cmp(&records[last], &records[base]) > 0);
            if (p > last) break;
            acb_cat_swap(&records[last], &records[p]);
        }
        acb_cat_swap(&records[base], &records[last]);
        /* --- sort the SHORTER side now, defer the longer one -----------------
         * (the compare is the two half-lengths, exactly as the native's) */
        if ((last - base) <= (cur - p)) {
            acb_cat_stack[*stack_top].lo = p;  acb_cat_stack[*stack_top].hi = cur; (*stack_top)++;
            cur = last;
        } else {
            acb_cat_stack[*stack_top].lo = base; acb_cat_stack[*stack_top].hi = last; (*stack_top)++;
            base = p;
        }
    }
}

/* role: (unlisted) cli sort - native catalogue quicksort driver + the small-range insertion pass
 * interface: records = the catalogue record array [in/out]; count = record count [in];
 *            returns nothing; the range pass plus the small-range insertion pass. */
static void acb_cat_qsort(struct acb_scan_rec *records, u32 count) {
    u32 nsp = 0, base = 0, cur = count, p, last;
    acb_cat_qsort_range(records, &base, &cur, &nsp);
    for (;;) {
        p = base + 1;
        while (p < cur) {
            last = p;
            /* The insertion loop compares (last - 1) against (last) --
             * the address-level order of the two compares is
             * load-bearing; the other order still passes the
             * equal-key oracle. */
            while (last > base && acb_cat_cmp(&records[last - 1], &records[last]) > 0) {
                acb_cat_swap(&records[last], &records[last - 1]);
                last--;
            }
            p++;
        }
        if (nsp == 0) return;
        base = acb_cat_stack[nsp - 1].lo;
        cur  = acb_cat_stack[nsp - 1].hi;
        nsp--;
        acb_cat_qsort_range(records, &base, &cur, &nsp);
    }
}

/* The DOS attribute the port reports.  Only bit 4 is read by the walk
 * (the two read sites, one per rung); ARCHIVE
 * (0x20) is what makes 0x27 match a plain file, and 0x37 additionally
 * matches a directory. */

/* role: (unlisted) cli sort - record comparator: extension key first, then size (native order)
 * interface: pa = first record [in]; pb = second record [in]; returns <0/0/>0 with the
 *            native order: extension key first, then size. */
static int acb_cat_cmp(const void *pa, const void *pb) {
    const struct acb_scan_rec *a = (const struct acb_scan_rec *)pa;
    const struct acb_scan_rec *b = (const struct acb_scan_rec *)pb;
    const char *ea = strchr(a->name, '.');
    const char *eb = strchr(b->name, '.');
    ea = ea ? ea + 1 : a->name + strlen(a->name);
    eb = eb ? eb + 1 : b->name + strlen(b->name);
    size_t na, nb, n, i;
    na = strlen(ea); nb = strlen(eb); n = nb + 1;
    for (i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)(i <= na ? ea[i] : 0);
        unsigned char cb = (unsigned char)(i <= nb ? eb[i] : 0);
        if (ca != cb) return ca > cb ? 1 : -1;
    }
    return (a->size > b->size) - (a->size < b->size);
}

/* The DOS attribute the port reports.  Only bit 4 is read by the walk
 * (the two read sites, one per rung); ARCHIVE
 * (0x20) is what makes 0x27 match a plain file, and 0x37 additionally
 * matches a directory. */
/* role: (unlisted) cli scanner - read the DOS attribute of a path (0x10 dir, 0x20/0x21 file)
 * interface: path = a host path [in]; isdir = non-zero when it is a directory [in]; returns
 *            0x10 (dir) or 0x20/0x21 (file, writable/read-only). */
static u32 acb_dos_attr(const char *path, int isdir) {
    if (isdir) return 0x10u;
    return (access(path, W_OK) == 0) ? 0x20u : 0x21u;
}

/* role: (unlisted) cli scanner - free the collected sub-directory list
 * interface: list = array of sub-directory name strings [in/out]; count = its element count
 *            [in/out]; returns nothing; the strings are freed and the count zeroed. */
static void acb_scan_release(char **list, u32 *count) {
    u32 i;
    for (i = 0; i < *count; i++) free(list[i]);
    *count = 0;
}

/* role: (unlisted) cli scanner - reset the scan state (free subdirs, clear the record count)
 * interface: no parameters; returns nothing; frees the sub-directory list and clears the
 *            record count. */
static void acb_scan_reset(void) {
    acb_scan_release(acb_scan_paths, &acb_scan_npaths);
    acb_nrecs = 0;
}

/* One directory level.  Returns 1 when the count guard tripped.
 * The native prints the RECORD-LIMIT warning ("Too many files.\r\r\nCompress
 * only N files.\r\r\n") and then COMPRESSES the LIMIT records it collected -- the
 * warning is NOT an abort (measured on every rank:
 * the native `Too many files` capture, banner + `Code size=`
 * FOLLOW the message).  The recursion still stops (the guard TRUNCATES the walk);
 * cmd_b_dir ignores the return and builds the archive from the collected records. */
/* role: (unlisted) cli scanner - collect one directory level into the record array (+ subdirs)
 * interface: dirpath = directory to scan [in]; template = the DOS template [in]; prefix =
 *            the recursion prefix for names [in]; attr = the DOS attribute filter [in];
 *            returns 1 on success, 0 on failure. */
static int acb_scan_level(const char *dirpath, const char *template,
                          const char *prefix, u32 attr) {
    DIR *d;
    struct dirent *de;
    /* The entry lists are DYNAMIC.  The native caps RECORDS at the
     * rung's limit, not the number of DIRECTORY ENTRIES it reads, so in a flat
     * directory of >2048 files it reads every entry, reaches the record limit,
     * and warns.  Read every entry, cap the RECORDS. */
    char **names = NULL, **paths = NULL;
    u32 nent = 0, ent_cap = 0, i, j, rc = 0;

    d = opendir(dirpath);
    if (!d) return 0;
    while ((de = readdir(d)) != NULL) {
        size_t pl;
        if (nent == ent_cap) {
            u32 ncap = ent_cap ? ent_cap * 2u : 1024u;
            char **nn = (char **)realloc(names, ncap * sizeof *names);
            char **pp = (char **)realloc(paths, ncap * sizeof *paths);
            if (nn) names = nn;
            if (pp) paths = pp;
            if (!nn || !pp) break;
            ent_cap = ncap;
        }
        pl = strlen(dirpath) + 1 + strlen(de->d_name) + 1;
        paths[nent] = (char *)malloc(pl);
        if (!paths[nent]) break;
        snprintf(paths[nent], pl, "%s/%s", dirpath, de->d_name);
        names[nent] = strdup(de->d_name);
        if (!names[nent]) { free(paths[nent]); break; }
        nent++;
    }
    closedir(d);
    /* The native's order is the DOS FindNext order, not reproducible off DOS.
     * Sort by name so the port is deterministic; the qsort below makes that
     * invisible except for entries that tie on BOTH extension and size. */
    for (i = 1; i < nent; i++) {
        char *kn = names[i], *kp = paths[i];
        j = i;
        while (j > 0 && strcmp(names[j - 1], kn) > 0) {
            names[j] = names[j - 1]; paths[j] = paths[j - 1]; j--;
        }
        names[j] = kn; paths[j] = kp;
    }

    for (i = 0; i < nent; i++) {
        struct stat st;
        u32 eattr;
        if (stat(paths[i], &st) == 0) {
            int isdir = S_ISDIR(st.st_mode) ? 1 : 0;
            eattr = acb_dos_attr(paths[i], isdir);
            /* INT 21h/4Eh: attribute 0 matches everything, otherwise an entry
             * matches iff (entry_attr & search_attr) != 0. */
            if ((attr == 0 || (eattr & attr)) && acb_dos_match(template, names[i])) {
                /* Count guard: TOP of every iteration */
                if (acb_nrecs == ACB_SCAN_MAX_RECS) {
                    /* The native prints this through WriteLn, so each
                     * literal newline is CR CR LF -- MEASURED on every rank
                     * (the native `Too many files` capture: "Too many
                     * files.\r\r\nCompress only N files.\r\r\n", 45 bytes, the FIRST
                     * bytes of stdout).  It is a WARNING that TRUNCATES the walk: the
                     * native then compresses the LIMIT records it collected (the capture
                     * shows the banner and `Code size=` AFTER the message).  `return 1`
                     * still stops the recursion (the native unwinds), but cmd_b_dir no
                     * longer treats it as an abort. */
                    printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                           (unsigned)ACB_SCAN_MAX_RECS);
                    rc = 1;
                    break;
                }
                if (isdir) {
                    /* Bound the sub-directory list: a level can hand more
                     * entries than the native's own
                     * fixed array could hold (the native's list is an unchecked frame
                     * buffer, 13 bytes per entry; beyond it is native UB).  This bound
                     * moves no reachable case. */
                    if (!acb_tail_is(names[i], ".") && !acb_tail_is(names[i], "..")
                        && acb_scan_npaths < ACB_SCAN_MAX_RECS) {
                        acb_scan_paths[acb_scan_npaths++] = strdup(paths[i]);
                    }
                } else if ((unsigned long long)st.st_size > (unsigned long long)ACB_SCAN_MAX_SIZE) {
                    printf("File %s is too large\r\r\n", names[i]);
                } else {
                    struct acb_scan_rec *r = &acb_recs[acb_nrecs++];
                    /* FIELD 0 = the accumulated sub-directory path of
                     * THIS level, copied verbatim.  The FindFirst
                     * template is arg1 and is NOT written into the
                     * record. */
                    snprintf(r->path0, sizeof r->path0, "%s", prefix);
                    strncpy(r->name, names[i], sizeof r->name - 1);
                    r->name[sizeof r->name - 1] = 0;
                    /* the native stores the DTA name, and the DOS
                     * kernel upper-cases it -- measured on THIS rung: a
                     * directory entry laid down lowercase ("dmp03.bin" on the
                     * lane image) reaches the %s archive as "DMP03.BIN"
                     * (guest run work/%s_A).  r->path keeps the host spelling
                     * so the payload reopens; the comparator and the
                     * catalogue see the same case the native's do.  Every
                     * committed corpus name is already upper case, so no
                     * committed byte moves.                                                    */
                    {
                        /* One rule for both name sites -- the
                         * UPPER-CASE 8.3 spelling, never the host spelling.  The
                         * helper is a no-op on a name that is already upper 8.3,
                         * so every committed corpus byte stays put; it only bites
                         * a host name DOS could not have held (`cp.html`). */
                        char dosbuf[sizeof r->name];
                        dos_name(dosbuf, sizeof dosbuf, r->name);
                        snprintf(r->name, sizeof r->name, "%s", dosbuf);
                    }
                    r->size = (u32)st.st_size;
                    snprintf(r->path, sizeof r->path, "%s", paths[i]);
                }
            }
        }
        free(names[i]); free(paths[i]);
    }
    /* Free the entries the guard skipped, then the arrays themselves. */
    for (; i < nent; i++) { free(names[i]); free(paths[i]); }
    free(names); free(paths);
    return rc;
}

/* The whole walk: this level first, then every sub-directory in the
 * order it was discovered. */
/* role: (unlisted) cli scanner - recursive walk: this level first, then sub-directories in discovery order
 * interface: dirpath = directory to walk [in]; template = the DOS template [in]; prefix =
 *            the recursion prefix [in]; attr = the DOS attribute filter [in]; returns 1 on
 *            success; this level first, then sub-directories in discovery order. */
static int acb_scan_walk(const char *dirpath, const char *template,
                         const char *prefix, u32 attr) {
    /* `end` is the native's loop bound: read ONCE, after this level has
     * been collected and BEFORE any recursion.  It must be a local,
     * because the recursive call appends to acb_scan_npaths -- re-
     * reading that global as the loop bound
     * makes the bound grow under the loop and re-enters the same
     * sub-directory, which records 9 records for a 4-file tree.
     * MEASURED on every rung: the bound is a frame-local. */
    u32 base = acb_scan_npaths, end, i;
    if (acb_scan_level(dirpath, template, prefix, attr)) return 1;
    end = acb_scan_npaths;
    for (i = base; i < end; i++) {
        char next[ACB_SCAN_PREFIX_MAX];
        const char *leaf;
        /* THE DESCENT IS WHERE THE NEXT PREFIX IS BUILT, and what it does
         * is MUTATE A BUFFER -- it does not print:
         *   copy the parent field into the frame buffer;
         *   if the buffer is non-empty, append the separator (the
         *     length-0 guard, measured on every rung);
         *   append this sub-directory's name;
         *   recurse with the new prefix, template still the FindFirst
         *     template.
         * The native statement beside this block is a BUFFER APPEND, not an
         * output routine, so nothing is printed per descent: MEASURED on all
         * eight ranks over a two-descent nested `*.*` walk (the native `*.*`
         * walk captures `<tag>_STAR.LOG` carries ZERO backslashes). */
        /* The next prefix.  A sub-directory's DTA name is its basename, which
         * is what acb_scan_paths[i] ends in; the native reads it out of the DTA
         * at +0x1e, and for any name that is already 8.3 the basename IS the
         * DTA name -- the same caveat the record's name field already carries. */
        leaf = strrchr(acb_scan_paths[i], '/');
        leaf = leaf ? leaf + 1 : acb_scan_paths[i];
        /* Separator ONLY under a non-empty parent -- the length-0
         * guard, measured on every rung. */
        if (prefix[0]) snprintf(next, sizeof next, "%s\\%s", prefix, leaf);
        else           snprintf(next, sizeof next, "%s", leaf);
        if (acb_scan_walk(acb_scan_paths[i], "*.*", next, attr)) return 1;
    }
    return 0;
}

/* Build the model text for a scanned directory: every record in the sorted
 * order, then every payload in the SAME order (the native writes the whole
 * catalog before it opens a single file).  Returns NULL when nothing was
 * found. */
/* role: (unlisted) cli scanner - build the model text: sorted catalogue ++ payloads in the same order
 * interface: out_total_len = out slot for the model-text byte count (catalog + payloads)
 *            [out]; out_cat_len = out slot for the catalog byte count [out]; returns the
 *            model text: the sorted catalogue followed by the payloads in the same order. */
static u8 *acb_scan_build_text(u32 *out_total_len, u32 *out_cat_len) {
    u32 cat_len = 0, tot = 0, i;
    u8 *text, *p;
    if (acb_nrecs == 0) return NULL;
    acb_cat_qsort(acb_recs, (u32)(acb_nrecs));
    for (i = 0; i < acb_nrecs; i++)
        cat_len += (u32)(strlen(acb_recs[i].path0) + 1 + strlen(acb_recs[i].name)
                         + 1 + 3 + ACB_SCAN_STAMP_BYTES);
    for (i = 0; i < acb_nrecs; i++) tot += acb_recs[i].size;
    text = (u8 *)malloc(cat_len + tot);
    if (!text) return NULL;
    p = text;
    for (i = 0; i < acb_nrecs; i++) {
        size_t ml = strlen(acb_recs[i].path0), nl = strlen(acb_recs[i].name);
        memcpy(p, acb_recs[i].path0, ml); p += ml;
        *p++ = 0x00;
        memcpy(p, acb_recs[i].name, nl); p += nl;
        *p++ = 0x00;
        *p++ = (u8)( acb_recs[i].size        & 0xff);
        *p++ = (u8)((acb_recs[i].size >>  8) & 0xff);
        *p++ = (u8)((acb_recs[i].size >> 16) & 0xff);
#if ACB_SCAN_STAMP_BYTES
        {
            struct stat st;
            u16 dos_d = 0, dos_t = 0;
            u32 stamp;
            if (stat(acb_recs[i].path, &st) == 0) mtime_to_dos(&st, &dos_d, &dos_t);
            stamp = ACB_SCAN_PACK_STAMP(dos_d, dos_t, ACB_STAMP_ATTR_NORMAL);
            *p++ = (u8)( stamp        & 0xff);
            *p++ = (u8)((stamp >>  8) & 0xff);
            *p++ = (u8)((stamp >> 16) & 0xff);
            *p++ = (u8)((stamp >> 24) & 0xff);
        }
#endif
    }
    for (i = 0; i < acb_nrecs; i++) {
        FILE *f = fopen(acb_recs[i].path, "rb");
        if (!f) continue;
        (void)fread(p, 1, acb_recs[i].size, f);
        fclose(f);
        p += acb_recs[i].size;
    }
    *out_total_len = cat_len + tot;
    *out_cat_len = cat_len;
    return text;
}
/* `b` on a DIRECTORY.  The walk, the record array, the sort and the catalog
 * half are the transcription above; this is only the console + encode + write
 * half, copied from this port's own single-file cmd_b so the two paths cannot
 * drift.  It returns 1 when it wrote an archive and 0 when it did not. */
/* Does this argument carry a DOS wildcard?  A name containing
 * neither * nor ? is a literal file; anything else is the mask form the native walks. */
/* role: (unlisted) cli scanner - does an argument carry a DOS wildcard (* or ?)
 * interface: arg = an argument word [in]; returns 1 when it contains '*' or '?'. */
static int has_mask(const char *arg) {
    return arg && (strchr(arg, '*') != NULL || strchr(arg, '?') != NULL);
}

/* role: (unlisted) cli b on a directory - walk, sort, build text, encode and write the archive
 * interface: arch_out = archive path to write [in]; file_in = directory argument [in];
 *            returns 1 when an archive was written, 0 otherwise. */
static int cmd_b_dir(const char *arch_out, const char *file_in) {
    u32 H = 0, cat_len = 0;

    u8 *text;
    acb_scan_reset();
    /* Top level, and arg2 = the hardcoded EMPTY literal the native
     * pushes right before the scan (as the SECOND of two arguments it
     * is arg2; its image cell reads 0x00; exactly ONE use per rung).
     * So field 0 is the empty string for every top-level member and
     * stays byte-for-byte what it has always been.
     * arg1 here is past the end of the recovered DS image on this
     * rung and was not recovered; "" and "*.*" are indistinguishable
     * to acb_dos_match, so the port keeps "". */
      /* The walk takes DIRECTORY and TEMPLATE separately -- that is how the native's
       * own FindFirst/FindNext is shaped.  Passing
       * ONE string in the directory slot would stat() a template as a directory, return
       * without a record, and print the native `Nothing do`. */
      const char *dir_in = file_in, *tmpl = "", *prefix = "";
      char dirbuf[ACB_SCAN_PREFIX_MAX];
      if (has_mask(file_in)) {
          /* The argument splits at its LAST separator, as DOS
           * FindFirst does -- the text before it is the DIRECTORY the search runs
           * in, the text after it is the pattern.  MEASURED on this rank's own
           * native 1.01a forms capture:
           * `A\*.TXT` walks A, `C:\CORPUS\*.*` is the SAME archive as `*.*` from
           * inside.  All leave the walk start prefix "".  The old arm passed dir_in
           * "." and the WHOLE argument as the template, which acb_dos_match cannot
           * match -> the port printed `Nothing do`. */
          const char *slash = strrchr(file_in, '/');
          if (slash) {
              size_t dir_len = (size_t)(slash - file_in);
              if (dir_len >= sizeof(dirbuf)) dir_len = sizeof(dirbuf) - 1;
              memcpy(dirbuf, file_in, dir_len); dirbuf[dir_len] = '\0';
              dir_in = dirbuf; tmpl = slash + 1;
          } else {
              dir_in = "."; tmpl = file_in;
          }
      }
      else {
          /* The walk's START PREFIX for a DIRECTORY argument is the
           * LAST path component of that argument, and `.`/`..` are REFUSED -- measured
           * on this rank's own native directory-argument capture
           * 101a_DIRARG_* (ABS/SUB/DOT), the same rule as v108b/v200c. */
          const char *base = base_of(file_in);
          /* A TRAILING separator leaves the last component empty --
           * the DOS filespec has an empty pattern, FindFirst finds nothing, and the
           * native prints `Nothing do` (13 B) and writes NO archive.  MEASURED
           * byte-identically on every rank (<tag>_FORMS_FTS.LOG and
           * 108b_FORMS_TSL.LOG, md5 c327d5c5...). */
          if (base[0] == '\0') { printf("Nothing do\r\r\n"); return 0; }
          if (!strcmp(base, ".") || !strcmp(base, "..")) {
              printf("ERROR: CAN'T CHANGE DIR\r\r\nNothing do\r\r\n");
              return 0;
          }
          prefix = base;
      }
      /* A nonzero walk return is the RECORD-LIMIT warning, NOT an
       * abort -- the native prints it and then compresses the records it collected
       * (the native `Too many files` capture: banner + `Code size=`
       * FOLLOW the message).  The scan is NOT reset here; the walk already printed
       * the native bytes. */
      (void)acb_scan_walk(dir_in, tmpl, prefix, acb_scan_attr);
    text = acb_scan_build_text(&H, &cat_len);
    acb_scan_reset();
    if (!text) { printf("Nothing do%s", ACB_NOTHING_EOL); return 0; }
    /* The native's own bound is (Data size - catalog length) > 256,
     * NOT a bare 257. */
    if ((unsigned long long)H - (unsigned long long)cat_len <= 256ull) {
        printf(ACB_TOO_SMALL_FMT);
        free(text);
        return 0;
    }
    clock_t c0 = clock();
    banner();
    printf("Compress :  %s ", file_in);
    printf(" Data size= %-10u\r\r\n", H);
    u32 plen; u8 *payload = acb_core_encode_stream_at(text, H, 0, &plen);
    u8 *arch = malloc(3 + plen);
    arch[0] = (u8)cat_len;         /* CATALOGUE LENGTH IS WRITTEN ACROSS BYTES 0..1, NOT ONE BYTE.
         * This is the write-side twin of the read-side rule.  Measured on the
         * pinned native captures: byte 0 is `(u8)cat_len` on all six rungs (0x62 on
         * 101a/102c, 0xbe on the rest), byte 2 is 0x08, and byte 1 is
         * 0x80|((cat_len>>8)&0x7f) -- never a bare 0x80.  Native headers:
         *   101a 62 81 08 (cat_len 354), 102c 62 81 10 (354),
         *   113b be 81 68 (446), 117a be 81 90 (446), 123c be 81 c0 (446), 200c be 81 08 (446)
         * i.e. 0x81 everywhere, and 0x81 == 0x80 | ((354..446)>>8 & 0x7f) == 0x80|1.
         * Bit 7 of byte 1 stays SET: it is the context flag on 113b..200c and the version
         * marker on 101a/102c, and every native capture has it set. */
        arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));;
        arch[2] = 0x08;
    memcpy(arch + 3, payload, plen);
    int rc = dump(arch_out, arch, 3 + plen);
    free(arch); free(text); free(payload);
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u32 dsize = H;
    u32 rdiv = (8u * dsize) / 100u;
    u32 bits = acb_core_last_bits();
    printf("Code size= %u  Ratio = %u%% ", plen, rdiv ? bits / rdiv : 0u);
    printf(" Time = %lu sec.       \r\r\n", (unsigned long)((clock() - c0) / CLOCKS_PER_SEC));
    return rc;
}

/* role: (unlisted) cli b - compress one file (or dispatch a directory/mask to cmd_b_dir)
 * interface: arch_out = archive path to write [in]; file_in = input path (a file, a
 *            directory or a mask) [in]; returns 1 on success; a directory/mask is dispatched
 *            to cmd_b_dir. */
static int cmd_b(const char *arch_out, const char *file_in) {
    /* the elapsed-time measurement the Time field needs.  Mirrors v200c_acb
     * (`clock_t c0 = clock();` ... `(clock() - c0) / CLOCKS_PER_SEC`).  time(NULL) --
     * the CURRENT wall-clock second -- prints
     * "Time = 1790936404 sec." where the native prints "Time = 0 sec.".
     * "Nothing do" and the too-small notice are CR CR LF, as measured on the
     * native: the 1.01a refusal captures
     * make every refusal site measurable (NDO/ARG/EMD/ZMM = 13 B "Nothing do", SML = 72 B
     * "These..."), so the terminator is taken from a native, not guessed. */
    clock_t c0 = clock();
    /* The CATALOGUE NAME is the DOS 8.3 name, and DOS
     * UPPER-CASES it -- the same rule the directory-walk path applies.
     * Storing `base_of(argv)`
     * VERBATIM would archive `C:\CORPUS\abn.txt` as `abn.txt` while the
     * native archives `ABN.TXT`.  MEASURED on all eight rungs
     * (the native name-case captures): native
     * U.ACB == native L.ACB byte-for-byte, and the same equality holds with
     * the file's RAW FAT entry laid down lower-case -- so the normalisation is
     * to the UPPER 8.3 spelling, not to argv and not to the DTA's stored case.
     * The display line still echoes `file_in` AS INVOKED, which is also what
     * the native prints. */
    char namebuf[256];
    dos_name(namebuf, sizeof namebuf, base_of(file_in));
    const char *name = namebuf;
    /* ---- the directory scanner (transcription block above) --------------
     * A plain file keeps the single-file path below UNCHANGED, so nothing
     * about the 66 committed single-file archives can move. */
    {{
        struct stat sdir;
        if (has_mask(file_in))
            return cmd_b_dir(arch_out, file_in);
        if (stat(file_in, &sdir) == 0 && S_ISDIR(sdir.st_mode))
            return cmd_b_dir(arch_out, file_in);
    }}
    u32 flen; u8 *fdata = slurp(file_in, &flen);
    if (!fdata) {
        /* no such file / no glob match - real prints Nothing do, no banner */
        printf("Nothing do\r\r\n");
        return 0;
    }
    if (flen < ACB_MIN_SIZE) {
        printf("\r\r\nThese file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n");
        free(fdata);
        return 0;
    }
    size_t nlen = strlen(name);
    if (nlen == 0 || nlen > 250) { fprintf(stderr, "bad name len\n"); return 1; }
    u32 cat_len = (u32)(nlen + 5);            /* archive byte0: catalog size */
    /* Model text (PROVEN by QEMU range-coder dumps + payload md5 matching
     * the real binary for Z258 (258 zeros) and ABN.TXT (6601 B)):
     *   [0x00][name][0x00][file_size:LE24][file data]
     * H = nlen + 5; text[0] = 0x00, text[nlen+1] = 0x00,
     * size at text[nlen+2 .. nlen+4] little-endian (3 bytes), data at text[H..].
     * "Data size" in the real log = nlen+5 + file_size (6613 for ABN). */
    u32 H = (u32)(nlen + 5);
    u8 *text = malloc(H + flen);
    text[0] = 0x00;
    memcpy(text + 1, name, nlen);
    text[nlen + 1] = 0x00;
    text[nlen + 2] = (u8)(flen & 0xff);
    text[nlen + 3] = (u8)((flen >> 8) & 0xff);
    text[nlen + 4] = (u8)((flen >> 16) & 0xff);
    memcpy(text + H, fdata, flen);
    free(fdata);

    banner();
    /* "Compress :  %s " + " Data size= %-10u\r\n" (the literal table).
     * serial: "Compress :  ABN.TXT  Data
     * size= 6613      " */
    /* print the path AS INVOKED, not the basename.  The native echoes its whole argv path
     * ("Compress :  C:\CORPUS\ABN.TXT"), not base_of(file_in) = "ABN.TXT".
     * `v200c_acb`'s `cmd_b` does the same with `file_in`, and the catalog entry keeps using
     * `name`, which is the basename.  The `Data size` value does NOT depend on argv, but
     * the PATH THE PROGRAM PRINTS does.
     */
    printf("Compress :  %s ", file_in);
    printf(" Data size= %-10u\r\r\n", H + flen);

    /* encode = ONE driver call over the whole model text */
    u32 plen; u8 *payload = acb_core_encode_stream_at(text, H + flen, 0, &plen);
    u8 *arch = malloc(3 + plen);
    arch[0] = (u8)cat_len;         /* CATALOGUE LENGTH IS WRITTEN ACROSS BYTES 0..1, NOT ONE BYTE.
         * This is the write-side twin of the read-side rule.  Measured on the
         * pinned native captures: byte 0 is `(u8)cat_len` on all six rungs (0x62 on
         * 101a/102c, 0xbe on the rest), byte 2 is 0x08, and byte 1 is
         * 0x80|((cat_len>>8)&0x7f) -- never a bare 0x80.  Native headers:
         *   101a 62 81 08 (cat_len 354), 102c 62 81 10 (354),
         *   113b be 81 68 (446), 117a be 81 90 (446), 123c be 81 c0 (446), 200c be 81 08 (446)
         * i.e. 0x81 everywhere, and 0x81 == 0x80 | ((354..446)>>8 & 0x7f) == 0x80|1.
         * Bit 7 of byte 1 stays SET: it is the context flag on 113b..200c and the version
         * marker on 101a/102c, and every native capture has it set. */
        arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));;
        arch[2] = 0x08;
    memcpy(arch + 3, payload, plen);
    int rc = dump(arch_out, arch, 3 + plen);
    free(arch); free(text);

    /* "Code size= %u  Ratio = %u%% " (no leading space; the last
     * Passed line ends with \r and Code overwrites it - serial
     * COMP:SRC: "...92 % \rCode size= 7484  Ratio = 28%  Time =
     * 0 sec.       \r\n"; the literal table). */
    u32 dsize = H + flen;
    /* the native's OWN arithmetic:
     *   Ratio = A / (B/100),  A = code BITS,  B = text bits = 8*dsize.
     *   Two divisions, each truncated, the inner one first -- which is
     *   the whole point: (8*dsize)/100 truncates BEFORE A is divided by
     *   it, so this is NOT (A*100)/(8*dsize) and NOT a rounded
     *   percentage.
     *   `plen*100/dsize` is wrong twice over: wrong operand
     *   (bytes for bits) and wrong shape.  It gives 57% where the
     *   native gives 58% on REPSRC51.BIN (A=2438, rdiv=42,
     *   2438/42=58) -- the only 1.01a/1.02c cell that separates them.
     *   Measured 11/11 and 11/11 on the two rungs.  rdiv can only be 0
     *   for dsize<=12, which ACB_MIN_SIZE 257 excludes. */
    u32 rdiv = (8u * dsize) / 100u;
    u32 bits = acb_core_last_bits();
    printf("Code size= %u  Ratio = %u%% ", plen, rdiv ? bits / rdiv : 0u);
    /* elapsed time, not time(NULL).  See the note at the top of cmd_b. */
    printf(" Time = %lu sec.       \r\r\n", (unsigned long)((clock() - c0) / CLOCKS_PER_SEC));
    return rc;
}

/* ===================================================================
 * THE TWO `b` TAILS.
 *
 * `bf` vs `b` is ONE 32-bit cell and nothing else: the key parser
 * writes the DOS search attribute (0x10 for `b`, 0x00 for `bf` on
 * this rung; the later rungs OR it in with a byte cell holding
 * 0x27, so `b` searches 0x37 and `bf` 0x27 there) and the ONLY
 * reader is the directory scanner, so the cell is the DOS search
 * attribute: 0x10 = ATTR_DIRECTORY (walk subdirectories) versus
 * 0x00 (this directory's plain files only).  That is the whole
 * observable difference, and it lives ENTIRELY in the scanner,
 * which skips the two directory entries by comparing the SUFFIX of
 * each found name, right to left, against the "." and ".."
 * literals.
 *
 * The key value lands in acb_cmd_flat, and main() turns it into
 * acb_scan_attr (0x27 for `bf`, 0x37 for `b`), which cmd_b_dir hands
 * to the scanner, so the flag steers the walk.
 *
 * `bN` / `bfN`: the volume size is parsed exactly as the native
 * parses it (see acb_parse_key) and lands in acb_cmd_vol_kb in
 * bytes (N << 10, default 0x400, no suffix = -1 = the native's
 * 0xffffffff "decide automatically").  The port has no volume
 * writer, so the value cannot change what lands in the archive:
 * the native splits into ".00b", ".01b", ... volumes and writes a
 * fixed number of bytes per volume (the split literals and the
 * per-volume cell).  Multi-volume writing is not modelled; the parse
 * half is done and tested.
 * =================================================================== */

/* -- l: list --------------------------------------------------------------- */
/* Real L-path: clears the progress/banner flag and prints each
 * catalog record name + CRLF.  Serial [LIST:ABN] / the committed
 * capture of the 1.01a LOGL output is exactly
 *   41 42 4e 2e 54 58 54 0d 0d 0a   "ABN.TXT" CR CR LF   -- 10 bytes,
 * a BARE name, and the same for all 22 LOGL captures of this rung
 * (and for 102c, whose L01..L11 md5s are identical).  Hence
 * "%s\r\r\n": the app wrote name + LF and the DOS text device turned
 * the LF into CR LF, which is the same convention banner()/the b/r
 * lines already use.
 *
 * The native's list
 * loop picks its format AT RUN TIME (the decompiled loop and the
 * literal table).  The
 * record's PARENT field is measured for length first, and
 *   - EMPTY field     -> the "%s\n" literal: a BARE name, no
 *                       backslash (this is what every committed
 *                       LOGL capture shows: all top-level members,
 *                       whose parent path is the hardcoded empty
 *                       literal the scan is called with);
 *   - NON-EMPTY field -> the "%s\%s" literal: PATH\NAME WITH the
 *                       backslash.
 * Both literals exist in the image and both are used; the apparent
 * "captures show no backslash vs the literal has one" conflict is
 * the empty-field vs non-empty-field split, not a data conflict.
 * The non-empty branch (PATH\NAME)
 * is pinned in code and literals but has NO native capture in the
 * repo (all committed LOGL captures are top-level); settling it
 * needs one native run on a member with a non-empty subdirectory
 * path -- the CWSDPMI/boot images the harness needs are NOT in
 * the repo. */
/* role: (unlisted) cli l - list the archive's catalogue record names
 * interface: arch_in = archive path [in]; returns 1 on success; prints the catalogue record
 *            names. */
static int cmd_l(const char *arch_in) {
    u32 alen; u8 *arch = slurp(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();            /* serial [LIST:SMALL]: Error + Process aborted */
        return 1;
    }
    /* native header gate, before any decode (see header_gate) */
    if (header_gate(arch)) { free(arch); return 1; }
    u32 cat_len = (u32)arch[0] | ((u32)(arch[1] & 0x7f) << 8);
      /* CATALOGUE LENGTH IS NOT ONE BYTE.  v123c derives it from the 19-bit
       * geometry as `V & 0x7fff`, i.e. `b0 | ((b1 & 0x7f) << 8)`; the byte-2 term
       * `((b2 & 7) << 15)` is dropped by the `& 0x7fff` and so does NOT belong here.
       * Bit 7 of b1 is masked off, which is correct for this rung whatever bit 7
       * means (context flag on the later rungs, version marker on 1.01a/1.02c).
       * MEASURED on this rung's own native: `arch[0]` alone gives 4.7/9.0 records and
       * truncates the listing; with the
       * b1 term the count is right. */
    const u8 *payload = arch + 3; u32 plen = alen - 3;

    u32 n1;
    acb_core_reset_first_call();
    u8 *cat = acb_core_decode_stream_at(payload, plen, cat_len, 0, &n1);
    if (n1 < cat_len) {
        free(arch); archive_error(); return 1;
    }
    /* iterate catalog records: [path][0x00][name][0x00][size:LE24]
     * ...  FIELD 0 (the accumulated sub-directory path -- it is NOT
     * a mask)
     * IS ITS OWN NUL-TERMINATED FIELD and the name is the SECOND
     * string, then the size dword is read and shifted right by 8
     * (the name's NUL is discarded).  There is NO stamp on these two
     * rungs, so record_len = mlen + nlen + 5.  The native listener
     * prints PATH\NAME when field 0 is non-empty (that list-loop
     * branch is pinned in code and literals, but has no native
     * capture in the repo -- see cmd_l above). */
    u32 pos = 0;
    while (pos + 1 < cat_len) {
        const char *fmask = (const char *)cat + pos;
        size_t mlen = 0;
        while (pos + mlen < cat_len && cat[pos + mlen] != 0x00) mlen++;
        if (pos + mlen >= cat_len) break;
        const char *fname = (const char *)cat + pos + mlen + 1;
        size_t nlen = 0;
        while ((u32)(pos + mlen + 1 + nlen) < cat_len
               && cat[pos + mlen + 1 + nlen] != 0x00) nlen++;
        if ((u32)(pos + mlen + 1 + nlen) >= cat_len) break;
        if (pos + (u32)mlen + (u32)nlen + 5 > cat_len) break;
        if (mlen) printf("%s\\", fmask);
        printf("%s\r\r\n", fname);
        pos = pos + (u32)mlen + (u32)nlen + 5;
    }

    free(arch);
    return 0;
}

/* -- r: restore ------------------------------------------------------------ */
/* role: (unlisted) cli r - restore every catalogue member from the archive into outdir
 * interface: arch_in = archive path [in]; outdir = restore directory [in]; returns 1 on
 *            success; every catalogue member is written into outdir. */
static int cmd_r(const char *arch_in, const char *outdir) {
    /* elapsed-time measurement, mirroring cmd_b in every rung. */
    clock_t c0 = clock();
    char disp[1024];
    strip_ext(disp, sizeof disp, arch_in);   /* RT display name */
    u32 alen; u8 *arch = slurp(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();            /* serial [RT:SMALL]: Error + Process aborted, NO banner */
        return 1;
    }
    /* Native header gate, before the banner and before any coder call (see
     * header_gate). Native reject logs contain the two message lines only. */
    if (header_gate(arch)) { free(arch); return 1; }
    u32 cat_len = (u32)arch[0] | ((u32)(arch[1] & 0x7f) << 8);
      /* CATALOGUE LENGTH IS NOT ONE BYTE.  v123c derives it from the 19-bit
       * geometry as `V & 0x7fff`, i.e. `b0 | ((b1 & 0x7f) << 8)`; the byte-2 term
       * `((b2 & 7) << 15)` is dropped by the `& 0x7fff` and so does NOT belong here.
       * Bit 7 of b1 is masked off, which is correct for this rung whatever bit 7
       * means (context flag on the later rungs, version marker on 1.01a/1.02c).
       * MEASURED on this rung's own native: `arch[0]` alone gives 4.7/9.0 records and
       * truncates the listing; with the
       * b1 term the count is right. */
    const u8 *payload = arch + 3; u32 plen = alen - 3;

    u32 n1;
    acb_core_reset_first_call();
    u8 *cat = acb_core_decode_stream_at(payload, plen, cat_len, 0, &n1);
    if (n1 < cat_len) {
        free(arch); archive_error(); return 1;
    }
    /* THE WALK'S BOUND IS THE BUFFER, NOT THE DECODE LENGTH.  The first decode
     * OVER-decodes: it returns n1 = cat_len + 0x100 bytes (the native's
     * text_bits_total/8), and the walk bound is cat_len, not n1.
     * The native does NOT walk those n1 bytes.  It mallocs
     * exactly cat_len bytes (flat 0x4056: `push [0xeae4]; call 0x699c`), copies
     * exactly cat_len decoded bytes into that buffer (the catalogue volume's
     * size is set to cat_len in the decode mode, flat 0x41cf), and calls the
     * walk with cat_len as its argument (0x45bc `push [0x9448]` -> 0x4638),
     * whose loop bound is `cmp cursor, [ebp+8]` (flat 0x4772).  The
     * over-decoded tail never enters the walked buffer, so a NUL in it cannot
     * create a record -- no decoder divergence can matter here.
     * MEASURED on the 2.00c ABN archive (60 B, cat_len 16): the seeded
     * decode of 272 B has NULs at offsets 0, 83, 103, ... (byte 0 is the empty
     * field-0 string; the 82-byte field at bytes 1..82 ends at 83); bounding
     * the walk by n1 parses ONE record with size 3957742 -> `Data size= 3957758`
     * and crashes,
     * while the native prints `Data size= 16` + `Error archive file`
     * (the native 1.01a `A200_101` log, 218 B, md5
     * `ee7b30b9c2ec7a577d430e608bda998a`).  With cat_len the port reproduces
     * that transcript byte-for-byte and every other gate stays green. */
    /* THE CATALOG IS WALKED, NOT VALIDATED: the native runs `while
     * (cursor < cat_len)` over the catalog and reads each record as
     * [name0][0x00][name1][0x00][size:4] with NO shape test -- see
     * catalog_record_walk above.  Requiring
     * cat_len == strlen(name0)+1 + strlen(name1)+4 and aborting
     * before the banner when the equality fails would refuse
     * archives the native accepts, printing
     * nothing where the native prints four lines: that
     * equality is what the loop's cursor arithmetic adds up to for
     * a WELL-FORMED catalog, not a guard.
     *
     * `Data size` is the catalog base plus the SUM over all records,
     * which for a
     * single-member catalog is the same number. */
    u32 rec_max = cat_len / 5u + 1u;
    struct acb_dec_rec *rec = (struct acb_dec_rec *)malloc((size_t)rec_max * sizeof *rec);
    if (!rec) { archive_error(); free(arch); return 1; }
    u32 size_sum = 0, nrec = 0;
    int walk_incomplete = 0;
    nrec = catalog_record_walk(cat, cat_len, cat_len, rec, rec_max,
                               &size_sum, &walk_incomplete);
    /* THE RECORD STRINGS ARE POINTERS INTO THE DECODED CATALOGUE BUFFER, and
     * that buffer is NOT ours to keep.  On a single-window archive the
     * catalogue is decoded into the engine's static `text_buf`, and the second
     * driver call decodes the SAME model text from codepos 0 into the same
     * buffer, so the head is rewritten with the same catalogue bytes and the
     * pointers still read correctly -- which is why every <= window cell
     * is green.  Above the window the second call turns `text_buf` into a
     * scrolling window and returns its own accumulator; the head of
     * `text_buf` is then the LAST window, so rec[i].sub/name silently point at
     * payload bytes.  MEASURED on kennedy.xls (1 029 744 B) against the
     * native Canterbury captures: the walk itself
     * reads sub='' name='KENNEDY.XLS' size=1029744, and by the write loop the
     * same cells read sub='e' name='' -- mkdir makes an `e` directory, fopen
     * fails and the restore returns 255 having written nothing, while the
     * native round-trips the archive byte-exactly (its own decode of it is
     * 1029744 B, md5 b408d220...).  Copy the strings so the record table no
     * longer depends on the engine buffer.  The copy is bounded by cat_len:
     * every record contributes mlen+nlen+5 bytes to the catalogue and the two
     * strings cost mlen+nlen+2 of them. */
    char *rec_str = NULL;
    if (nrec) {
        size_t pool_off = 0;
        rec_str = (char *)malloc((size_t)cat_len + 1u);
        if (!rec_str) { archive_error(); free(rec); free(arch); return 1; }
        for (u32 i = 0; i < nrec; i++) {
            size_t l = strlen(rec[i].sub);
            if (pool_off + l + 1 > (size_t)cat_len) break;
            memcpy(rec_str + pool_off, rec[i].sub, l + 1);
            rec[i].sub = rec_str + pool_off; pool_off += l + 1;
            l = strlen(rec[i].name);
            if (pool_off + l + 1 > (size_t)cat_len) break;
            memcpy(rec_str + pool_off, rec[i].name, l + 1);
            rec[i].name = rec_str + pool_off; pool_off += l + 1;
        }
    }

    banner();
    /* "Decompress :  %s " + " Data size= %-10u\r\n" (the literal
     * table).  serial: "Decompress :  ABN  Data
     * size= 6613      " */
    printf("Decompress :  %s ", disp);
    /* `Data size` is the catalog base + SUM over ALL records, not
     * cat_len + the first member's size.  For a single-member
     * catalog -- every 1.01a self-gate -- the two are the same
     * number. */
    printf(" Data size= %-10u\r\r\n", cat_len + size_sum);

    /* POST-GATE FAILURE.  The native's post-gate condition is "the handle was
     * not closed and the member-name index is at most one", whose
     * first half is "the decode did not consume the whole payload,
     * or the volume/member-index cell is zero".  Two port-side
     * facts reach the disjunct the port models:
     *   walk_incomplete -- the native's record walk read past the
     *     catalog window, so there is no member list and no payload
     *     length to decode;
     *   n2 < need       -- the payload decode stopped short.
     * Either one means the decode did not complete.  The native
     * prints this AFTER the " Time = " line and does NOT print
     * "Process aborted" -- see post_gate_archive_error. */
    int decode_incomplete = walk_incomplete;
    /* The model text the native decodes is the WHOLE catalogue followed by the
     * payloads in catalogue order, so its length is cat_len + the SUM of every
     * record's size -- the same number just printed as `Data size`.  Asking for
     * `cat_len + fsize`, i.e. the FIRST record's size alone, is wrong.  On the
     * pinned five-member `101a_short_R.ACB` that is 50 + 400 = 450 instead of
     * 2050, and the single member it writes comes out
     * corrupt (md5 8c547898... against the fixture's 040a848c...): its 400
     * bytes are taken from the middle of A.TXT's payload region.  On a
     * ONE-record catalogue the two are the same number, so every
     * 1.01a self-gate is unaffected. */
    u32 need = cat_len + size_sum;
    u8 *txt = NULL;
    if (!decode_incomplete) {
        acb_core_reset_first_call();
        /* The REAL R-path runs TWO driver calls sharing one cursor:
         * call-1 decodes the catalog with trie_node_count==0 (over-
         * decode branch, sets trie_node_count=1), then call-2
         * decodes the FULL model text with trie_node_count==1.
         * Evidence: serial RT:SRC shows Passed 7/38/76/92 ONLY --
         * an over-decode (file_size+0x100)*8 would add a 99% pass
         * -- and byte 26442 of an over-decoded SRC.C differs.  (The
         * native driver-call chain is what this paragraph reproduces.)
         * Reproduce by issuing one extra catalog decode AFTER the
         * reset so the flag is 1 when call-2 starts
         * (trie_node_count persists across driver calls). */
        u8 *cat1 = acb_core_decode_stream_at(payload, plen, cat_len, 0, &n1); /* trie_node_count 0->1 */
        /* call-2: decode the FULL model text (cat_len + fsize bytes) from the
         * start of the payload (codepos 0) - mirror of the real R-path, verified
         * byte-exact on Z258b.ACB / ABN.ACB (off2 must be 0; the
         * (cat_len+0x100)*8>>2 shift would clamp to EOF on tiny archives). */
        u32 off2 = 0;
        u32 n2;
        txt = acb_core_decode_stream_at(payload, plen, need, off2, &n2);
        (void)cat1;
        if (n2 < need) decode_incomplete = 1;   /* decode stopped short */
    }
    int rc = 0;
    /* " Time = %d sec.       \r\n" (leading space; follows the last
     * Passed \r directly - serial RT:SRC; the literal table). */
    /* elapsed time, not time(NULL).  See the note at the top of cmd_b. */
    printf(" Time = %lu sec.       \r\r\n", (unsigned long)((clock() - c0) / CLOCKS_PER_SEC));
    if (decode_incomplete) {
        /* Post-gate error: no "Process aborted" on this path. */
        post_gate_archive_error();
        free(rec_str);
        free(rec);
        free(arch);
        return 1;
    }
    /* ONE OUTPUT FILE PER RECORD, IN CATALOGUE ORDER.  Record i's payload starts
     * at cat_len + the sum of records 0..i-1 sizes -- the write side builds
     * exactly this text (acb_scan_build_text: the whole catalogue
     * first, then every payload in the same order).  Writing ONE
     * file at `txt + H` with H the FIRST record's end points, in a five-record
     * catalogue, into the catalogue itself.
     * NEITHER `cat` NOR `txt` IS FREED: `acb_core_decode_stream_at` returns the
     * engine's own static `text_buf[]` for a decode that stays inside it, and a
     * 50-byte catalogue always does.  free() on it is heap corruption. */
    u32 off = cat_len;
    for (u32 i = 0; i < nrec && rc == 0; i++) {
        char outpath[1024], dirbuf[1024], subbuf[1024];
        /* FIELD 0 IS THE MEMBER'S RELATIVE SUBDIRECTORY: the faithful
         * equivalent of the native's descend/open-bare-name/climb is
         * outdir/<field0>/<name>, and '\' -- field 0's own separator, never a
         * legal DOS filename character -- becomes '/'.
         * No 1.01a restore oracle in the repository has a non-empty]
         * field 0 (every pinned capture is flat), so this arm follows v108b..v123c's
         * per-record sink and is NOT measured here; the flat arm below is. */
        size_t sl = 0;
        for (const char *q = rec[i].sub; *q && sl + 1 < sizeof subbuf; q++)
            subbuf[sl++] = (*q == '\\') ? '/' : *q;
        subbuf[sl] = 0;
        if (sl) {
            snprintf(dirbuf, sizeof dirbuf, "%s/%s", outdir, subbuf);
            mkdir(dirbuf, 0777);
        } else {
            snprintf(dirbuf, sizeof dirbuf, "%s", outdir);
        }
        snprintf(outpath, sizeof outpath, "%s/%s", dirbuf, rec[i].name);
        if (rec[i].size > need - off) {   /* the sizes must TILE the payload */
            fprintf(stderr, "record %u overruns payload (%u+%u>%u)\n",
                    i, off, rec[i].size, need);
            rc = 1; break;
        }
        rc = dump(outpath, txt + off, rec[i].size);
        off += rec[i].size;
    }
    if (rc == 0 && off != need) {
        fprintf(stderr, "record offsets do not tile data_size (%u!=%u)\n", off, need);
        rc = 1;
    }
    free(rec_str);
    free(rec);
    free(arch);
    return rc;
}

/* -- entry point: argv dispatch (cli) -------------------------------------- */
/* role: (unlisted) cli entry - argv dispatch: argc/word tests, then the b/r/l arm or the sink
 * interface: argc = argument count [in]; argv = argument vector [in]; returns the process
 *            exit code; dispatches the b/r/l arm or the sink. */
int main(int argc, char **argv) {
    acb_key k;
    /* argc < 3 is the very first test, before the command word and
     * before anything is opened. */
    if (argc < 3) { acb_sink_help(); return ACB_SINK_RC; }
    /* The native parses argv[2] into a DOS file spec at this point
     * and takes the sink when the result is empty.  Only the empty-
     * string half of that test is modelled here. */
    if (argv[2][0] == 0) { acb_sink_help(); return ACB_SINK_RC; }

    k = acb_parse_key(argv[1], argc);
    if (k.cmd == 'B') {
        if (argc < 4) {                 /* native prints and exit(0) */
            fputs("Nothing do\r\r\n", stdout);
            exit(0);
        }
        acb_core_set_progress(1);
        acb_cmd_flat   = k.flat;
        acb_cmd_vol_kb = k.vol_kb;
        {
            /* The search attribute cell is NOT the recursion cell.
                 * 0x10 is DOS ATTR_DIRECTORY, and acb_dos_attr() yields 0x20/0x21 for a
                 * FILE, and 0x20 & 0x10 == 0 -- so with 0x10 a file never matches.
                 * A 0x10 cell gathers 0 records on v101a/v102c
                 * against 23 on v108b/v113b/v117a/v123c, printing the native `Nothing do`.
                 * The key's own cell is 0x27 (files) / 0x37 (files+dirs). */
                acb_scan_attr = (u32)(k.flat ? 0x27u : 0x37u);
            int rc = cmd_b(argv[2], argv[3]);
            return rc;
        }
    }
    if (k.cmd == 'R') {
        acb_core_set_progress(1);
        /* argv[3] is used only when argc is EXACTLY 4 -- with argc
         * > 4 the native keeps its default directory. */
        return cmd_r(argv[2], argc == 4 ? argv[3] : ".");
    }
    if (k.cmd == 'L') {
        acb_core_set_progress(0);        /* L path: progress off */
        return cmd_l(argv[2]);
    }
    acb_sink_help();                     /* the sink */
    return ACB_SINK_RC;
}