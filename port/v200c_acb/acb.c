/* acb.c - CLI wrapper for ac_port.c (ACB 2.00c port), v123c.
 * v200c = v123c (1.23c) with the FORMAT/GATE/HEADER layer replaced by the 2.00c
 * one and the engine layer re-derived from the 2.00c native: the g200_*
 * transcription is complete and WIRED IN AND LIVE - the encode and the
 * decode entry both run the 2.00c engine itself, so the archive BYTES
 * this port produces come from the 2.00c engine, not from a twin.  The
 * byte gate stands CLOSED at TOTAL 90/0 against the committed native
 * oracles from this source.  The encode and decode entries call
 * g200_engine_session directly, with no twin dispatch.
 *
 * What changes against v117a (every item is a 2.00c-native fact, not an
 * inference):
 *
 * 1. THREE ARCHIVE FORMATS IN ONE BINARY.  The command character picks the
 *    format cell: 'B' -> format 0 (FAST, context depth 31), 'u'/'U' ->
 *    format 2 (MAX, depth 95), anything else -> format 1 (NORMAL, depth
 *    55).  The fold is done by the 128-byte case table; note 'b'
 *    (lowercase) is NOT 'B', so lowercase b is NORMAL.  Header byte 2 =
 *    format << 3:  FAST 0x00, NORMAL 0x08, MAX 0x10.
 * 2. VERSION GATE: accept iff (byte2 >> 3) is 0, 1 or 2; every other value
 *    prints "For decompressing use ACB 1.%02d." (with the ARCHIVE's own
 *    format number) + "Process aborted".  2.00c has ONE depth cell, values
 *    {31,55,95}, not the 1.17a/1.23c three-cell tuning triple.
 * 3. HEADER BYTE 0 is the low byte of a 19-bit packed geometry value
 *    V = ((byte2 & 7) << 17) | (hdr & 32767); the gate ignores the low 3
 *    bits of byte 2 but the GEOMETRY carries them, so the port must keep
 *    all 19 bits and must NOT treat "low bits are zero" as a checkable
 *    precondition.  For the reference archive V = 16.
 * 4. CATALOG: one full DOS name (with the dot) + NUL, then a dword LE whose
 *    low byte is 0 and whose upper three bytes are the size, then a dword
 *    LE packed stamp.  cat_len = strlen(name) + 9.  The "size is stored as
 *    size<<8" fact is what makes that leading zero byte - there is NO
 *    base/extension split (settled by measurement).
 * 5. STAMP low nibble is REMAPPED in 2.00c: (attr & 7) | ((attr & 32) >> 2).
 *    1.13b/1.17a/1.23c store the raw DOS attribute nibble; for the usual
 *    archive member the two forms agree, which is why the 1.1x/1.2x pins
 *    share the stamp bytes with 2.00c.
 * 6. CONSOLE: different banner, "Ratio = N% or X.XXXXX bpc" tail, and the
 *    listing footer gained the file count: "Total ... N bytes ( M file(s) )".
 *    The DECODE mode word comes from the ARCHIVE, not from the command line.
 * 7. Boundary: files <= 256 B are refused, 257 B is the smallest member.
 *
 * Commands:
 *   acb b ARCH FILE   compress FILE into ARCH          (NORMAL)
 *   acb B ARCH FILE   compress FILE into ARCH          (FAST)
 *   acb u ARCH FILE   compress FILE into ARCH          (MAX)
 *   acb l ARCH        list catalog
 *   acb r ARCH [DIR]  restore archive
 *
 * Archive layout (2.00c):
 *   [3-byte header]: byte0 = low byte of V, byte1 = 0x80 (0 in context
 *                    mode), byte2 = format << 3
 *   payload: range-coded stream of catalog records + file data
 * Cell addresses and the 2.00c transcription live in port/v200c_acb/ENGINE_MAP_200c.md
 * and in docs/ROLES_ENGINE.md and docs/GENEALOGY.md, never in this file.
 */
/* -- includes, types & core API -------------------------------------------- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <ctype.h>
#define _GNU_SOURCE
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/select.h>
#include <termios.h>
#include <glob.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <utime.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t  s32;

/* ---- 2.00c format family (the three formats live in ONE binary) ---------- */

#define ACB_FMT_FAST   0u   /* 'B' -> byte2 0x00, depth 31 */
#define ACB_FMT_NORMAL 1u   /* else -> byte2 0x08, depth 55 */
#define ACB_FMT_MAX    2u   /* 'u'/'U' -> byte2 0x10, depth 95 */

/* role: (unlisted) cli 200c key - raw command char to the 2.00c format number (B FAST 0 / u|U MAX 2 / else NORMAL 1)
 * interface: raw = the raw first key character [in]; returns the 2.00c format code: FAST for a raw
 *            'B', MAX when the raw character is 'u' or 'U' (this function tests the two raw
 *            spellings directly and does NOT upcase - the fold is applied one level up, in
 *            acb200_parse_key), NORMAL in every other case. */
static u32 acb200_format_of_cmd(char raw) {
    if (raw == 'B') return ACB_FMT_FAST;
    if (raw == 'u' || raw == 'U') return ACB_FMT_MAX;
    return ACB_FMT_NORMAL;
}

/* role: (unlisted) cli 200c key - format number to the context depth (FAST 31 / MAX 95 / else 55)
 * interface: fmt = the format code (ACB_FMT_FAST / _MAX / _NORMAL) [in]; returns the context depth
 *            for it: 31 for FAST, 95 for MAX, 55 for every other code. */
static u32 acb200_depth_of_format(u32 fmt) {
    return fmt == ACB_FMT_FAST ? 0x1Fu : (fmt == ACB_FMT_MAX ? 0x5Fu : 0x37u);
}

/* role: (unlisted) cli 200c key - the mode name for a format code (FAST_mode / MAX_mode / NORMAL_mode)
 * interface: fmt = the format code (ACB123_FMT_FAST / _MAX / _NORMAL) [in]; returns a static name string
 *            "FAST_mode" / "MAX_mode" / "NORMAL_mode". */
static const char *acb200_mode_word(u32 fmt) {
    return fmt == ACB_FMT_FAST ? "FAST_mode"
         : (fmt == ACB_FMT_MAX ? "MAX_mode" : "NORMAL_mode");
}

/* ---- gate cells: write them, and let a gate read them back ---------------- */

void acb200_gate_set(u32 fmt, u32 depth);
void acb200_cell_probe(const char *site, const char *verb, u32 fmt,
                       const char *mode);

/* role: (unlisted) cli 200c gate - write the format and depth cells through the public setters (one measured twindrive arm)
 * interface: fmt = the format code to publish [in]; returns nothing; writes the format cell and
 *            the depth derived from it (acb200_depth_of_format) through the public gate setters. */
static void acb200_gate_seed(u32 fmt) {
    acb200_gate_set(fmt, acb200_depth_of_format(fmt));
}

/* ---- header geometry: the 19-bit packed value V ------------------------- */

/* role: (unlisted) cli 200c header - rebuild the 19-bit packed geometry V from header bytes 0, 1, 2
 * interface: hdr0 = header byte 0, the low 8 bits of V [in]; hdr1 = header byte 1, whose low 7
 *            bits are V bits 8..14 [in]; hdr2 = header byte 2, whose low 3 bits are V bits 15..17
 *            [in]; returns the packed 19-bit geometry value V. */
/* was acb200_geom_V */
static u32 acb200_header_geometry(u8 hdr0, u8 hdr1, u8 hdr2) {

    return ((u32)(hdr2 & 7u) << 15) | ((u32)(hdr1 & 0x7fu) << 8) | (u32)hdr0;
}

/* ---- 19-bit geometry split (the 2.00c TUNING TRIPLE, collapsed) ---------- */

#define ACB200_HAS_TUNING_TRIPLE 0

/* ac_port.c public API (2.00c engine) */
u8 *acb200_core_encode_stream(const u8 *data, u32 size, u32 *out_len);
u8 *acb200_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len);
u8 *acb200_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                               u32 stream_off, u32 *out_len);
void acb200_core_reset_first_call(void);
void acb200_core_set_progress(int on);
u32 acb200_core_last_bits(void);

/* ac_port.c public API (the 2.00c context container) */
u32 acb200_ctx_size(void);
u32 acb200_ctx_write(u8 *out, u32 cap);
int acb200_ctx_load(const u8 *c, u32 clen);
void acb200_ctx_start(int encode);
int acb200_ctx_renew_file(const char *path);
void acb200_ctx_begin(int encode, const u8 *in, u32 n);
void acb200_ctx_carry(u32 new_len, int no_catalog);
u8 *acb200_ctx_run(u32 fsz, int chained, u32 *out_len);
u8 *acb200_ctx_member(int encode, const u8 *in, u32 n, u32 fsz, int chained,
                      u32 *out_len);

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

/* role: (unlisted) cli name helper - basename after the last / (display/catalog name)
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
 * (the native `CP.HTM.ACB` corpus archive, d537b3c4...). Uppercase alone is NOT
 * enough: a port that only uppercases stores `CP.HTML` (6dd9ceb9...) against that oracle. */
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

/* role: (unlisted) cli name helper - compare two names ASCII case-insensitively
 * interface: a = b = NUL-terminated strings [in]; returns 1 when equal ignoring ASCII case. */
static int ci_eq(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

/* role: (unlisted) cli file input - open a path DOS-like: the exact name first, else the same BASENAME
 *            matched case-insensitively inside its OWN directory.  The native opens every volume
 *            through int 21h, which is case-insensitive, so the stem `ARCH` must reach `ARCH.ACB`
 *            even though this host is case-sensitive.
 * interface: path = host path [in]; returns a FILE* positioned at 0, NULL when nothing matched. */
static FILE *fopen_ci(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) return f;
    const char *base = base_of(path);
    size_t dlen = (size_t)(base - path), i;
    char dir[4096];
    if (dlen >= sizeof dir) return NULL;
    for (i = 0; i < dlen; i++) dir[i] = path[i];
    while (dlen && dir[dlen - 1] == '/') dlen--;
    dir[dlen] = 0;
    DIR *d = opendir(dlen ? dir : ".");
    if (!d) return NULL;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (ci_eq(de->d_name, base)) {
            char full[4096];
            snprintf(full, sizeof full, "%s/%s", dlen ? dir : ".", de->d_name);
            f = fopen(full, "rb");
            break;
        }
    }
    closedir(d);
    return f;
}

#define ACB_VOL_MAX 0xabu

/* Written by acb200_write_archive when it has ALREADY printed the native's own
 * abort message, so cmd_b's error arm must not add "Disk full!" on top of it.
 * Every other failure is reported by cmd_b, unchanged. */
#define ACB200_VOL_LIMIT (-2)

/* role: (unlisted) cli volume helper - the multi-volume stem: the archive path with its final extension dropped
 * interface: dst = destination buffer for the stem [out]; cap = its capacity in bytes [in];
 *            arch_out = the archive path whose final extension is dropped [in]; returns nothing;
 *            copies the path with its last-dot extension removed (the dot is kept only when it is
 *            the whole basename). */
static void acb200_vol_stem(char *dst, size_t cap, const char *arch_out) {
    const char *name = base_of(arch_out);
    const char *dot = NULL, *p;
    for (p = name; *p; p++) if (*p == '.') dot = p;
    size_t n = (dot && dot != name) ? (size_t)(dot - arch_out) : strlen(arch_out);
    if (n >= cap) n = cap - 1;
    memcpy(dst, arch_out, n);
    dst[n] = 0;
}

/* role: (unlisted) cli volume helper - the .NNb suffix for volume index N (digits, then 0x57+hi/lo)
 * interface: dst = destination buffer for the 5-byte suffix ".NNb" [out]; cap = its capacity, at
 *            least 5 [in]; volidx = the volume index, two hex-ish digits [in]; returns nothing;
 *            writes '.', then the high and low nibble (0-9 as '0'+n, 10-15 as 0x57+n), then 'b'
 *            and a terminator; a no-op when cap < 5. */
static void acb200_vol_suffix(char *dst, size_t cap, unsigned volidx) {
    unsigned hi = (volidx >> 4) & 0xfu, lo = volidx & 0xfu;
    if (cap < 5) return;
    dst[0] = '.';
    dst[1] = (char)(hi < 10u ? '0' + hi : 0x57 + hi);
    dst[2] = (char)(lo < 10u ? '0' + lo : 0x57 + lo);
    dst[3] = 'b';
    dst[4] = 0;
}

/* role: (unlisted) cli file input - read an ARCHIVE, SPANNING a 2.00c MULTI-VOLUME set when one is present
 * interface: arch_in = the archive path [in]; len_out = byte count [out]; returns a malloc'd
 *            buffer (NULL on failure).  MEASURED on the native 2.00c: when `<stem>.00b`
 *            exists the reader STARTS THERE (the help text: "unpacking begins with *.00b"),
 *            reads `<stem>.01b`.. consecutively and closes the set with `<stem>.acb` (the renamed
 *            last volume); every volume name is matched DOS-like (`fopen_ci`).  When `<stem>.00b`
 *            does NOT exist the path is read as ONE file, so no single-volume
 *            caller (and no gate/corpus archive, none of which has a `.00b` sibling) moves. */
static u8 *slurp_archive(const char *arch_in, u32 *len_out) {
    char stem[4096], name[4096], sfx[8];
    acb200_vol_stem(stem, sizeof stem, arch_in);
    snprintf(name, sizeof name, "%s.00b", stem);
    FILE *f = fopen_ci(name);
    if (!f) { *len_out = 0; return slurp(arch_in, len_out); }   /* one plain file */
    u8 *buf = NULL; size_t cap = 0, used = 0;
    int closed = 0;  /* the `.acb` fallback CLOSES the set: one append, then stop */
    for (unsigned idx = 0; ; idx++) {
        if (idx > ACB_VOL_MAX) break;               /* the writer's own volume ceiling */
        if (idx) {
            acb200_vol_suffix(sfx, sizeof sfx, idx);
            snprintf(name, sizeof name, "%s%s", stem, sfx);
            f = fopen_ci(name);
            if (!f) {                               /* the set ends at `<stem>.acb` */
                snprintf(name, sizeof name, "%s.acb", stem);
                f = fopen_ci(name);
                if (!f) break;
                closed = 1;
            }
        }
        for (;;) {                                  /* append the whole volume */
            if (used == cap) {
                size_t nc = cap ? cap * 2 : 4096;
                u8 *nb = realloc(buf, nc);
                if (!nb) { free(buf); fclose(f); *len_out = 0; return NULL; }
                buf = nb; cap = nc;
            }
            size_t got = fread(buf + used, 1, cap - used, f);
            used += got;
            if (got == 0) break;
        }
        fclose(f);
        /* WITHOUT THIS BREAK the next iteration would look for `.02b` again,
         * miss it, and append the SAME `.acb` a second time -- up to
         * ACB_VOL_MAX (0xab).  On a NORMAL set the
         * extra copies were never read (the declared sizes stop first); on a
         * MIDDLE-VOLUME HOLE they become real code bytes the native never sees
         * (measured: `del ARCH.02b` -- the data pass read 8208 bytes where the
         * native read 2967). */
        if (closed) break;
    }
    if (!buf) { *len_out = 0; return NULL; }
    *len_out = (u32)used;
    return buf;
}

/* role: (unlisted) cli file output - split the archive into Kb volumes .00b/.01b/... and rename the last to the archive name; ACB200_VOL_LIMIT = the native message already printed
 * interface: arch_out = the final archive path [in]; arch = the encoded archive bytes [in];
 *            nbytes = their byte count [in]; volume_kb = the volume size in Kb: negative writes
 *            one plain file, 0 means 1 Kb per volume, positive is the Kb size [in]; returns 0 on
 *            success, -1 when a volume could not be written or renamed, and ACB200_VOL_LIMIT when
 *            the volume count would exceed ACB_VOL_MAX (the message is already on stdout). */
static int acb200_write_archive(const char *arch_out, const u8 *arch, u32 nbytes,
                                long volume_kb) {
    if (volume_kb < 0) return dump(arch_out, arch, nbytes);   /* `b` with no N */
    u64 volume_bytes = (volume_kb > 0) ? (u64)volume_kb * 1024ull : 1024ull;
    if (volume_bytes == 0) volume_bytes = 1;
    char stem[4096], sfx[8], vol[4096];
    acb200_vol_stem(stem, sizeof stem, arch_out);
    u32 off = 0; unsigned idx = 0; int rc = 0;
    for (;;) {
        if (idx > ACB_VOL_MAX) {
            /* CR CR LF, measured from the native's 200c_ABORT_VOL.LOG */
            printf("\r\r\nToo many volumes.\r\r\nProcess aborted\r\r\n");
            return ACB200_VOL_LIMIT;
        }
        u32 take = nbytes - off;
        if (take > volume_bytes) take = (u32)volume_bytes;
        acb200_vol_suffix(sfx, sizeof sfx, idx);
        snprintf(vol, sizeof vol, "%s%s", stem, sfx);
        if (dump(vol, arch + off, take)) {
            fprintf(stderr, "acb: cannot write volume %s: %s\n", vol,
                    strerror(errno));
            rc = -1; break;                 /* keep the volumes already written */
        }
        off += take; idx++;
        if (off >= nbytes) break;
    }
    if (rc) return rc;

    acb200_vol_suffix(sfx, sizeof sfx, idx - 1);
    snprintf(vol, sizeof vol, "%s%s", stem, sfx);
    if (rename(vol, arch_out)) {
        fprintf(stderr, "acb: cannot rename %s -> %s: %s\n", vol, arch_out,
                strerror(errno));
        return -1;
    }
    return 0;
}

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

/* role: (unlisted) cli name helper - lower-case everything from the last dot on (the listing display name)
 * interface: dst = destination [out]; cap = its capacity [in]; name = source path [in];
 *            returns nothing; dst receives the name with everything from the last dot
 *            lower-cased (the listing display name). */
static void lc_ext_name(char *dst, size_t cap, const char *name) {
    const char *b = base_of(name);
    snprintf(dst, cap, "%s", b);
    char *dot = strrchr(dst, '.');
    if (dot) {
        for (char *c = dot; *c; c++) *c = (char)tolower((unsigned char)*c);
    }
}

/* -- Banner (2.00c) -------------------------------------------------------- */
/* Byte-verified against the 19 recorded native 2.00c console captures (`c`
 * and `r`) and the recorded usage screen.  Note both lines differ from 1.23c: "of Buyanovsky"
 * (not "by"), and the 2.00c line carries "(Shareware)" and "Copyright(C)".
 * The two directory names above are spelled out instead of written as a path with a
 * trailing star, because a comment opener inside a comment is what -Wcomment flags;
 * with -Werror in the mutant builds that turned every mutant into
 * NOT_A_CONTROL:build_failed and silenced this file's red controls. Found,
 * introduced when the path was quoted into this comment. */
/* role: (unlisted) cli console - the 2.00c two-line banner (b/r success paths)
 * interface: no parameters; returns nothing; prints the two-line 125-byte banner (b/r success paths). */
static void banner(void) {
    printf("                 Associative Coder of Buyanovsky\r\r\n");
    printf("ACB ver.2.00c (Shareware) Copyright(C) 1994-97 George Buyanovsky 04.25.1997\r\r\n");
}

/* role: (unlisted) cli console - print the Error archive file and Process aborted lines (pre-banner errors)
 * interface: no parameters; returns nothing; prints the pre-banner error pair. */
static void archive_error(void) {
    printf("Error archive file\r\r\nProcess aborted\r\r\n");
}

/* role: (unlisted) cli 200c header - the context-mode test: header byte 1 bit 7 clear means a context archive
 * interface: arch = pointer to the archive header [in]; returns 1 when header byte 1 has bit 7
 *            clear (a context archive), 0 otherwise. */
static int acb200_needs_context(const u8 *arch) {
    return (arch[1] & 0x80u) == 0u;
}

/* role: (unlisted) cli console - print the Required associative model and Process aborted lines
 * interface: no parameters; returns nothing; prints the native "Required associative model
 *            (context) of data..." line and "Process aborted" (both with the CR CR LF ending). */
static void context_required(void) {
    printf("Required associative model (context) of data...\r\r\n");
    printf("Process aborted\r\r\n");
}

/* =========================================================================
 * THE CLI SEAM of the context layer (v200c / ACB 2.00c):
 * the USAGE-line `archive_name"context_name` split, the reading verbs'
 * prologue, the third message and the tag check.
 *
 * MEASURED, not inferred from the transcripts alone.  Source: the committed
 * flat image the 2.00c flat image (2.00c, 66720 B, md5
 * a197d9d0c868e1866ed230fd06560b8a), FLAT convention: code addresses are
 * IDENTITY, a data cell DS:x lives at flat[0x3208 + x].  Every string below
 * is read out of that image at its DS offset and every byte site is cited,
 * so a reader can re-derive each claim.  THE ADDRESSES ARE THIS RUNG'S OWN:
 * they are NOT the 1.29b addresses shifted by a constant (the data island
 * moved +0x20, code moved by other amounts), which is why the splitter was
 * re-disassembled here rather than assumed.
 *
 * THE SPLIT (0x5318, ONE call site in the whole image, at 0x5381).
 * `enter 4,0`; 0x5321 `mov dword [0xd4d0],0`; 0x532b..0x533b
 * `mov edi,ebx / push ds / pop es / xor al,al / mov ecx,-1 / repne scasb /
 * not ecx / dec ecx / mov edx,ecx` (ecx == edx == strlen); 0x533d `or cl,cl`
 * / 0x533f `jne 0x5360` (cl is the INVARIANT `len & 0xff`); 0x5341 `or dl,dl`
 * / 0x5343 `je 0x5364` (dl is the moving index); 0x5345 `movzx eax,dl` /
 * 0x5348 `add eax,ebx` / 0x534a `cmp byte [eax],0x22`; 0x534d
 * `mov [ebp-4],eax`; 0x5350 `jne 0x5360`; 0x5352 `inc eax` / 0x5353
 * `mov [0xd4d0],eax` / 0x5358 `mov eax,[ebp-4]` / 0x535b `mov byte [eax],0`;
 * 0x535e `jmp 0x5364`; 0x5360 `dec dl` / 0x5362 `jmp 0x5341`; ret at 0x5367.
 * Semantics: NULL == "no context"; indices (len & 0xff)-1 DOWN to 1 are
 * tested (index 0 is never tested, and (len & 0xff) == 0 means no scan at
 * all) -- the same three named limits the earlier rungs reproduce, so this
 * rung's ctx_arg_split() is a transcription with THIS rung's cell (0xd4d0)
 * and THIS rung's scan shape (the 2.00c scan materialises the index with
 * movzx/add instead of indexing directly, which is why 0x534a is the cmp and
 * not 0x5328 as on 1.29b).
 *
 * THE READING PROLOGUE.  Both reading verbs run the same five steps in the
 * same order and differ only in what follows:
 *   `r` 0x5140..0x51a0: read(handle,[ebp-4],3) at 0x5154, then
 *        0x5159 `test byte [ebp-3],0x80` / 0x515d `jne 0x5178` (bit 7 SET -> plain)
 *        0x515f `cmp dword [0xd4d0],0` / 0x5166 `jne 0x5178`  (a name given -> skip)
 *        0x5168 push 0xc361 (Required) / 0x516d call 0xa41c / 0x5173 call 0x4497
 *        0x5178 `test byte [ebp-3],0x80` / 0x517c `je 0x518a`
 *        0x517e `mov dword [0xd410],0`   (PLAIN: the flag is 0)
 *        0x518a `mov dword [0xd410],1`   (CONTEXT: the flag is 1)
 *        0x5194 push 0xc391 (the notice -- ONLY on the flag-1 arm)
 *        0x51a0.. the version gate: `movzx ecx,byte [ebp-2] / sar ecx,3`
 *   `l` 0x5fb1..0x6007 is the same block with DS:0xc642 (Required) and
 *        DS:0xc672 (notice) and the same measured ORDER: notice BEFORE the
 *        version gate.  This rung MEASURES that order (the earlier rung could
 *        not), so it is implemented as measured here.
 * 0xd410 = "this archive IS a context archive"; 0xd4d0 = the context NAME
 * (the splitter's cell); the earlier rungs call the same two roles
 * [0xd3f0] and [0xd4b0] -- the rung moved the addresses, not the roles.
 *
 * THE `r`-ONLY NAME BLOCK (0x5b70..0x5bcf), after the banner: gated on the
 * NAME alone (0x5b77 `je 0x5bcf`), it OPENS the context file and reads 4
 * bytes into 0xd41c, then:
 *   read == -1 (0x5b95 `jne 0x5bb0` not taken):
 *        flag != 0 (0x5b9a `je 0x5bc9` not taken) -> 0x5ba3 push 0xc4c4 (Invalid) + abort;
 *        flag == 0 -> 0x5bc9 close the handle and CONTINUE (unmeasured: no cell
 *                    stages a missing context for a plain archive);
 *   read != -1:
 *        flag != 0 (0x5bb0 `jne 0x5bc9`) -> close and continue to the tag check;
 *        flag == 0 -> 0x5bb9 push 0xc4f2 (the THIRD message) + abort == cell D14.
 * The `l` verb has the same open/read/fail block at 0x60cf..0x60ea but it is
 * gated on the FLAG as well, so a plain archive never opens the context file
 * at all == cell D13, which prints nothing about a context and leaves the
 * file untouched.
 *
 * THE THIRD MESSAGE.  DS:0xc4f2 = "\nThis archive was created without using
 * associative model (context).\nFor creating new associative model point out
 * name of creating context.\n" and the print helper 0xa41c appends ONE 0x0a
 * after the last character, so the cell has FOUR line breaks: a leading blank,
 * the two lines, a trailing blank -- exactly D14's transcript.  The CR shape
 * (\r\r\n per printed line) is SHARED with the 1.29b rung, where the raw
 * console log D14.LOG was captured; v200c has no raw-log capture of its own, so
 * the gate asserts the 4-line-break structure of the shared string and says
 * so, rather than claiming a v200c raw-CR measurement it does not have.
 *
 * THE TAG CHECK (0x3f1a).  `cmp eax,[0xd41c]` at 0x3f68, mismatch -> push
 * 0xc234 (Invalid) + abort; the archive's own tag was read from the code
 * stream and the context's from the file at 0x5b89 / 0x60c7.  This helper is
 * the KEY READER, so it serves BOTH reading verbs; its compare occurs twice
 * (0x3f68 and 0x42ff), i.e. once per reading verb.
 *
 * PRINT ORDER, as the capture measures it (D5/D12 = notice, banner, Invalid,
 * "Process aborted"; D14 = banner, blank, two lines, blank, "Process
 * aborted"): the notice precedes the version gate, the banner precedes the
 * name block, and the tag check precedes the "Decompress (...)" line.
 *
 * UNMEASURED PATHS -- each is loud on stderr and claims no native line:
 * a context file that cannot be read for a PLAIN archive; a context file
 * shorter than the 4 bytes the tag needs; a context archive shorter than the
 * 7 bytes its header needs; and the version gate on a context archive.
 * ====================================================================== */

/* [0xd4d0]: NULL == "no context supplied" (the native's 0), else the context
 * path.  It points INTO argv[2] (the native keeps a pointer into the argument
 * too); the argument vector outlives the dispatch, so no copy is needed. */
static const char *g200_ctx_path;

/* role: (unlisted) cli argv - split the USAGE-line context form out of argv[2], in place
 * interface: s = argv[2] [in/out]; sets g200_ctx_path; returns nothing.
 * The native's 0x5318; see the block header for the byte-by-byte reading. */
static void acb200_ctx_arg_split(char *s) {
    unsigned char name_len;

    g200_ctx_path = NULL;                        /* 0x5321 */
    if (!s) return;
    name_len = (unsigned char)(strlen(s) & 0xffu);     /* 0x532b..0x533b */
    if (name_len != 0u) name_len = (unsigned char)(name_len - 1u); /* 0x533d..0x5343 */
    while (name_len != 0u) {                           /* 0x5341: dl == 0 -> no scan */
        if ((unsigned char)s[name_len] == '"') {       /* 0x534a */
            g200_ctx_path = s + name_len + 1;          /* 0x5353 */
            s[name_len] = 0;                           /* 0x535b */
            return;
        }
        name_len--;                                    /* 0x5360..0x5362: down to dl == 1 */
    }
}

/* role: (unlisted) cli console - the notice line of a context archive (DS:0xc391 / 0xc672)
 * interface: no parameters; returns nothing; prints the one-line notice with the CR CR LF
 *            ending, at the position the capture measures (before the version gate). */
static void acb200_ctx_notice(void) {
    printf("This archive was created with using associative model (context).\r\r\n");
}

/* role: (unlisted) cli console - the mismatched-context error pair (DS:0xc234 / 0xc4c4 + abort)
 * interface: no parameters; returns nothing; prints "Invalid associative model (context
 *            error) !!!" and "Process aborted", the native's 0x3f68 / 0x5ba3 / 0x60d8. */
static void acb200_ctx_invalid(void) {
    printf("Invalid associative model (context error) !!!\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) cli console - the THIRD message: a plain archive read WITH a context (DS:0xc4f2)
 * interface: no parameters; returns nothing; prints the native's third message (FOUR line
 *            breaks: leading blank, two lines, trailing blank) and "Process aborted".
 * The native's site is 0x5bb9; the string already ends in 0x0a and the print
 * helper appends one more, which is where the trailing blank comes from. */
static void acb200_ctx_plain_ctx_message(void) {
    printf("\r\r\nThis archive was created without using associative model (context).\r\r\n"
           "For creating new associative model point out name of creating context.\r\r\n"
           "\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) cli ctx - the archive's 4-byte tag, at archive offset 3, little-endian
 * interface: arch/alen = the archive image [in]; tag_out = receives the LE32 tag [out];
 *            returns 1 when the image holds 3+4 bytes, 0 otherwise. */
static int acb200_ctx_tag(const u8 *arch, u32 alen, u32 *tag_out) {
    if (alen < 7u) return 0;
    *tag_out = (u32)arch[3] | ((u32)arch[4] << 8)
             | ((u32)arch[5] << 16) | ((u32)arch[6] << 24);
    return 1;
}

/* role: (unlisted) cli ctx - the reading verbs' prologue (0x5140..0x51a0 / 0x5fb1..0x6007)
 * interface: arch = the archive image [in]; flag_out = receives 1 when the archive IS a
 *            context archive (header byte 1 bit 7 clear) [out]; returns 1 when the caller
 *            may continue, 0 when the Required pair was printed and the verb must abort.
 * The "Required" refusal fires only for a CONTEXT archive with NO context name
 * (0x515f / 0x5fba), and the notice is printed only for a context archive WITH a
 * name (0x5194 / 0x5ff2) -- the two conditions are complementary, so a plain
 * archive prints neither line. */
static int acb200_ctx_read_prologue(const u8 *arch, int *flag_out) {
    int is_ctx = acb200_needs_context(arch);
    if (is_ctx && !g200_ctx_path) { context_required(); return 0; }
    *flag_out = is_ctx;
    if (is_ctx) acb200_ctx_notice();
    return 1;
}

/* role: (unlisted) cli ctx - open the context file and read its first four bytes (0x5b81..0x5b93,
 *       0x60c7..0x60d3)
 * interface: buf_out = receives the whole file (NULL when it cannot be opened) [out];
 *            len_out = its byte count [out]; tag_out = receives the LE32 tag of its
 *            first four bytes (zero-padded when the file is shorter) [out]; returns 1 when
 *            the native's read(handle,0xd41c,4) would NOT return -1, 0 when it would.
 * The native's test is `cmp eax,-1` ONLY (0x5b95 / 0x60d6).  `read` returns -1 when the
 * OPEN failed (the handle stays -1, because 0x3502's failure is not tested) or on a read
 * error -- so this returns 0 exactly when the file cannot be OPENED.  A file that opens
 * but holds 0..3 bytes is a SUCCESS there (a short count, not -1) with a partly
 * zero-filled destination cell; no capture cell stages that shape, so the pad is reported
 * on stderr rather than guessed. */
static int acb200_ctx_stage_tag(u8 **buf_out, u32 *len_out, u32 *tag_out) {
    u8 *b;
    u32 n = 0, i;
    *buf_out = NULL; *len_out = 0; *tag_out = 0;
    b = slurp(g200_ctx_path, &n);
    if (!b) return 0;                                  /* the native's open failed */
    if (n < 4u) {
        fprintf(stderr, "acb200: the context file %s holds %u byte(s), fewer than the "
                        "4 the tag needs -- UNMEASURED path (the native's read(4) would "
                        "return a short count, not -1); the tag is zero-padded and no "
                        "native line is claimed for it\n", g200_ctx_path, (unsigned)n);
    }
    for (i = 0; i < 4u; i++) *tag_out |= (u32)((i < n) ? b[i] : 0u) << (8u * i);
    *buf_out = b; *len_out = n;
    return 1;
}

/* -- DOS date/time helpers ------------------------------------------------- */
/*
 * DOS date (16-bit):
 *   bits 0-4: day    (1-31)
 *   bits 5-8: month  (1-12)
 *   bits 9-15: year  (offset from 1980, 0 = 1980)
 *
 * DOS time (16-bit):
 *   bits 0-4: seconds / 2   (0-29)
 *   bits 5-10: minute      (0-59)
 *   bits 11-15: hour       (0-23)
 */
/* role: (unlisted) cli stamp - time_t to DOS date word (day/month/year-1980)
 * interface: t = a Unix time [in]; returns the DOS date word (day / month / year-1980). */
static u16 dos_date_from_time(time_t t) {
    struct tm *tm = localtime(&t);
    if (!tm) return 0;
    u16 d = 0;
    d |= (u16)(tm->tm_mday & 0x1f);
    d |= (u16)(((tm->tm_mon + 1) & 0x0f) << 5);
    d |= (u16)(((tm->tm_year - 80) & 0x7f) << 9);
    return d;
}

/* role: (unlisted) cli stamp - time_t to DOS time word (2-second field/min/hour)
 * interface: t = a Unix time [in]; returns the DOS time word (2-second field / minute / hour). */
static u16 dos_time_from_time(time_t t) {
    struct tm *tm = localtime(&t);
    if (!tm) return 0;
    u16 d = 0;
    d |= (u16)((tm->tm_sec / 2) & 0x1f);
    d |= (u16)((tm->tm_min & 0x3f) << 5);
    d |= (u16)((tm->tm_hour & 0x1f) << 11);
    return d;
}

/* Encode a struct stat's mtime into DOS date/time. */
/* role: (unlisted) cli stamp - struct stat mtime to the DOS date + time word pair
 * interface: st = the struct stat whose st_mtime is converted [in]; date_out = out slot for the
 *            DOS date word [out]; time_out = out slot for the DOS time word [out]; returns
 *            nothing. */
static void mtime_to_dos(struct stat *st, u16 *date_out, u16 *time_out) {
    *date_out = dos_date_from_time(st->st_mtime);
    *time_out = dos_time_from_time(st->st_mtime);
}

/* Decode DOS date/time back to a time_t (approximate - loses sub-second). */
/* role: (unlisted) cli stamp - convert DOS date+time to time_t via mktime (isdst -1, so a pinned summer date does not shift)
 * interface: dos_date = the DOS date word [in]; dos_time = the DOS time word [in]; returns
 *            the Unix time (mktime, DST auto). */
static time_t dos_to_time(u16 dos_date, u16 dos_time) {
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_mday  = dos_date & 0x1f;
    tm.tm_mon   = ((dos_date >> 5) & 0x0f) - 1;
    tm.tm_year  = ((dos_date >> 9) & 0x7f) + 80;
    tm.tm_hour  = (dos_time >> 11) & 0x1f;
    tm.tm_min   = (dos_time >> 5) & 0x3f;
    tm.tm_sec   = (dos_time & 0x1f) * 2;
    tm.tm_isdst = -1; /* let mktime resolve DST, else pinned summer dates shift +1h */
    return mktime(&tm);
}

/* Apply a time_t as file mtime via utime(). */
/* role: (unlisted) cli stamp - apply a time_t as file mtime via utime()
 * interface: path = the restored file's path [in]; t = its Unix time [in]; returns nothing;
 *            sets both times via utime. */
static void apply_mtime(const char *path, time_t t) {
    struct utimbuf tb;
    tb.actime = t;
    tb.modtime = t;
    utime(path, &tb);
}

/* -- native catalog stamp (2.00c layout) ----------------------------------- */

#define ACB_STAMP_ATTR_NORMAL 0x20u   /* raw DOS attr byte in, P bit 3 out */

/* role: (unlisted) cli stamp - pack the DOS date/time and raw attr byte into the 4-byte LE catalog stamp (attr nibble remapped)
 * interface: dos_date = the DOS date word (bits 9-14 year-1980, 5-8 month, 0-4 day) [in];
 *            dos_time = the DOS time word (bits 11-15 hour, 5-10 minute) [in]; fat_attr = the
 *            FAT attribute byte, REMAPPED before packing [in]; returns the packed 4-byte catalogue
 *            stamp: the date/time fields keep the 1.13b/1.17a/1.23c layout, but the low bits are
 *            laid down as (fat_attr & 7) | ((fat_attr & 0x20) >> 2) - the low three attribute bits
 *            are kept and the archive bit 0x20 is folded down into bit 3, NOT the twin's raw low
 *            nibble (port/v200c_acb/ENGINE_MAP_200c.md, port/v123c_acb/ALGORITHM.md). */
static u32 pack_200_stamp(u16 dos_date, u16 dos_time, u8 fat_attr) {
    u32 p = 0;
    p |= (u32)((dos_date >> 9) & 0x3f) << 4;   /* year - 1980 */
    p |= (u32)((dos_date >> 5) & 0x0f) << 10;  /* month */
    p |= (u32)( dos_date        & 0x1f) << 14;  /* day */
    p |= (u32)((dos_time >> 11) & 0x1f) << 19;  /* hour */
    p |= (u32)((dos_time >> 5)  & 0x3f) << 24;  /* minute */
    /* 2.00c remapped attribute nibble */
    p |= (u32)((fat_attr & 7u) | ((fat_attr & 0x20u) >> 2));
    return p;
}

/* role: (unlisted) cli stamp - the packed stamp to the DOS date + time words (the listing/restore inverse)
 * interface: stamp = the packed 4-byte catalogue stamp [in]; date_out = out slot for the DOS date
 *            word [out]; time_out = out slot for the DOS time word [out]; returns nothing. */
static void unpack_200_stamp(u32 stamp, u16 *date_out, u16 *time_out) {
    u16 d = 0, t = 0;
    d |= (u16)(((stamp >> 4)  & 0x3f) << 9);  /* year -> DATE bits 9..14 */
    d |= (u16)(((stamp >> 10) & 0x0f) << 5);  /* month -> DATE bits 5..8 */
    d |= (u16)(((stamp >> 14) & 0x1f)      );  /* day -> DATE bits 0..4 */
    t |= (u16)(((stamp >> 19) & 0x1f) << 11); /* hour -> TIME bits 11..15 */
    t |= (u16)(((stamp >> 24) & 0x3f) << 5);  /* minute -> TIME bits 5..10 */
    *date_out = d;
    *time_out = t;
}

/* -- 2.00c catalog record helpers ------------------------------------------ */

#define ACB_PSW_MAX 16u

struct acb_key {
    char verb;

    u32  fmt;
    int  no_recurse;
    long volume_kb;       /* -1 when not given */
    char psw[ACB_PSW_MAX];
    u32  psw_len;         /* bytes the native would copy, 0..16 */
    int  has_psw;
    int  leftover;        /* unconsumed tail -> the native jumps to HELP */
};

/* role: (unlisted) cli 200c key - upcase one ASCII character (the key-upcase rule)
 * interface: c = the raw character [in]; returns its ASCII upcase (a-z to A-Z), c itself otherwise. */
static char acb200_fold(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 0x20) : c;
}

/* role: (unlisted) cli 200c key - copy the password tail into the 16-byte cell (native does NOT NUL-terminate)
 * interface: k = the key record whose psw[] and psw_len are written [in/out]; src = the password tail of
 *            argv[1] [in]; returns nothing; copies at most ACB_PSW_MAX bytes and records the length,
 *            deliberately WITHOUT a NUL terminator (the native does not either); an empty src leaves k alone. */
static void acb200_take_psw(struct acb_key *k, const char *src) {
    size_t n = strlen(src);
    if (n == 0) return;
    k->psw_len = (u32)(n < ACB_PSW_MAX ? n : ACB_PSW_MAX);
    memcpy(k->psw, src, k->psw_len);   /* the native does not NUL-terminate */
}

/* Parse argv[1]. Returns 1 on success, 0 when the native would print HELP. */
/* role: (unlisted) cli 200c key - parse argv[1] into {verb, fmt, no_recurse, volume_kb, psw}; 1 = ok, 0 = HELP
 * interface: arg = argv[1], the whole key string [in]; k = the decoded key record {verb, fmt, no_recurse,
 *            volume_kb, has_psw, psw, psw_len}, zeroed before parsing [out]; returns 1 for a parsed key and 0
 *            when the caller must print the help block. */
static int acb200_parse_key(const char *arg, struct acb_key *k) {
    memset(k, 0, sizeof *k);
    char raw = arg[0];
    char fld = acb200_fold(raw);
    size_t len = strlen(arg);

    k->fmt = acb200_format_of_cmd(raw);
    k->volume_kb = -1;
    k->verb = (raw == 'b' || raw == 'B' || raw == 'u' || raw == 'U') ? 'B' : fld;

    if (k->verb == 'B') {
        if (len <= 1) return 1;
        size_t off = 1;
        if (arg[1] == 'f' || arg[1] == 'F') { k->no_recurse = 1; off = 2; }
        if (arg[off] >= '0' && arg[off] <= '9') {
            long v = 0;
            while (arg[off] >= '0' && arg[off] <= '9') { v = v * 10 + (arg[off] - '0'); off++; }
            k->volume_kb = v;
        }
        if (arg[off] == 'p' || arg[off] == 'P') {
            k->has_psw = 1;
            off++;
            if (arg[off]) {
                acb200_take_psw(k, arg + off);
                off += k->psw_len;
            }
        }
        if (arg[off] != 0) { k->leftover = 1; return 0; }   /* -> HELP */
        return 1;
    }
    if (arg[1]) acb200_take_psw(k, arg + 1);
    return 1;
}

/* getch() that cannot wedge a batch harness.  On a terminal the native waits for
 * one keystroke with no echo and no Enter; here the same is done through
 * termios.  When stdin is NOT a terminal (a redirected file, a pipe, /dev/null,
 * a CI pipe) the native's read would block on an empty stream, so a ZERO-TIMEOUT
 * select is used and the pause is skipped when nothing is buffered.  That is a
 * deliberate, documented deviation: it exists so the stdout gate cannot hang,
 * and it is the ONLY place this port does not follow the native byte for byte. */
/* -- console: help text + non-blocking pause (cli) ------------------------- */
/* role: (unlisted) cli console - getch for the help pause; non-tty uses a zero-timeout select (documented deviation, keeps the harness from hanging)
 * interface: no parameters; returns nothing; waits for one keypress: on a tty it switches to raw mode, reads
 *            one byte and restores the termios state, on a non-tty it polls with a zero-timeout select and
 *            reads at most one byte (documented deviation so a harness cannot hang). */
static void acb200_getch_nonblocking(void) {
    if (!isatty(STDIN_FILENO)) {
        fd_set fds; struct timeval tv; FD_ZERO(&fds); FD_SET(0, &fds);
        tv.tv_sec = 0; tv.tv_usec = 0;
        if (select(1, &fds, NULL, NULL, &tv) > 0) { char c; ssize_t n = read(0, &c, 1); (void)n; }
        return;
    }
    struct termios old, raw;
    if (tcgetattr(STDIN_FILENO, &old) != 0) { getchar(); return; }
    raw = old; raw.c_lflag &= ~(unsigned)(ICANON | ECHO);
    raw.c_cc[VMIN] = 1; raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
        char c; ssize_t n = read(STDIN_FILENO, &c, 1); (void)n;
        tcsetattr(STDIN_FILENO, TCSANOW, &old);
    }
}

static const char HELP_S0[] =
    "                 Associative Coder of Buyanovsky\n"
    "ACB ver.2.00c (Shareware) Copyright(C) 1994-97 George Buyanovsky 04.25.1997\n"
    "Usage: ACB <command> <[path\\]archive_name>[\"context_name] [<[path\\]mask>] [...]\n"
    "Command:\n"
    "   b       -Backup files to archive with recurse subdirectories\n"
    "Note: command \"b\" has 3 modifications : \"B\" FAST, \"b\" NORMAL, \"u\" MAX.\n"
    "   bf      -Backup only files to archive without recurse subdirectories\n"
    "bN | bfN   -Where N is size (Kb) of Volumes (enable multiple Volumes)\n"
    "   r[PSW]  -Restore files from archive\n"
    "   l[PSW]  -List archive contents    Note: PSW -password (len<17) can be absent\n"
    "   p[PSW]  -Error Protection  *.acb->*.acp\n"
    "   c[PSW]  -Error Correction\n"
    "   d[PSW]  -Deprotection of archive  *.acp->*.acb\n"
    "EXAMPLES:\n"
    "ACB b win c:\\win  -packing of the catalogue WIN with subdirectories\n"
    "ACB B360 d:\\awin c:\\win\\*.* -FAST packing in multivolume archive (360 Kb.)\n"
    "ACB r d:\\awin e:\\win3    -in catalogue WIN3 copy c:\\win\\*.* with subdirectories\n"
    "ACB uf53pKUK wrc c:\\win\\*.rc -MAX.packing of only files *.rc from catalogue WIN\n"
    "in multivolume archive (53Kb) with setting of protection mode with password=KUK\n"
    "ACB lKUK  wrc -contents of wrc.??p    Note: After r-operation wrc.??p->wrc.??b\n"
    "ACB rKUK  wrc -restore all data from wrc.??p in the current catalogue\n"
    "ACB pALmA wrc -setting of protection mode with password=ALmA  wrc.??b->wrc.??p\n"
    "ACB cALmA wrc -testing and correcting of archive wrc.??p\n"
    "ACB dALmA wrc -deprotected wrc.??p->wrc.??b\n"
    "                   Press any key to continue ......";
static const char HELP_S1[] =
    "\n"
    "                        \"TRAINABLE CHANNEL\" - MODE:\n"
    "\"TRAINABLE CHANNEL\" - compression of another portion of information taking into\n"
    "account all earlier compressed information -context. For example: you transmit\n"
    "by modem a corrected version of the text transmitted yesterday. In this case\n"
    "it's possible to expect 100-time compression, in other words, only the latest\n"
    "information was transmitted. Besides, there's a possibility to maximize\n"
    "compression of the data of a certain type. For example, create a context from\n"
    "the files *.txt and use this txt-context to compress txt-files. In addition,\n"
    "such an approach ensures additional data protection against non-authorised\n"
    "access -it's impossible in principle without knowledge of the whole background\n"
    "data being decoded. In unpacking the context should be the same as in packing.\n"
    "The context file is renewed each time it is used. For example: you packed the\n"
    "text of an agreement using the context, the context file was renewed and can't\n"
    "be used to unpack the received archive but the receiving party (in our example\n"
    "\"office\") has a yesterday's context identical to yours up to the latest\n"
    "packing, that is why the transmitted archive in the office will be unpacked\n"
    "and the context file will be renewed and identical to yours. If you want to\n"
    "ban renewal of the context file set it in Read_Only.\n"
    "                        EXAMPLE:\n"
    "ACB b john\"office.jon john.txt - John transmitted to the office a renewed text\n"
    "ACB r john\"john.ofs            - the office unpacked the transmitted text.\n"
    "In the given example the name of the context file is convenient to be\n"
    "interpreted as address, for John it has the name \"office.jon\" and in the\n"
    "office the name \"john.ofs\".\n"
    "                   Press any key to continue ......";
static const char HELP_S2[] =
    "\n"
    "                        AGREEMENTS:\n"
    "ACB - does not have a possibility to add/take out one or several files\n"
    "      in/out of the archive - only all the data.\n"
    "- files with attributes: hidden, system, read_only are placed to archive too\n"
    "- Commands: l,p,c,d can be used in the \"TRAINABLE CHANNEL\"-mode\n"
    "- sizes of the compressed data are not limited, but the maximum separate file\n"
    "  size is 64 Mb.\n"
    "- maximum number of files in the archive is 4096.\n"
    "- maximum size of the title is 256 Kb (PATH(s)\\NAME(s).EXT(s)\\ATTRIBUTE(s)).\n"
    "- If there is not enough disk space multivolume archive is created\n"
    "  automatically!  (1 Kb == 1024 bytes)\n"
    "- name of the first volume *.00b...second *.01b...eleventh *.0ab...last *.acb\n"
    "- unpacking begins with *.00b\n"
    "- for EP-mode (Errors Protection) names *.??b are renamed *.??p\n"
    "- for EP-mode always \"multivolume archive\" mode is set (by default size of\n"
    "  volume is 13 Mb, if nothing else or more than 13 Mb is set)\n"
    "                        TECHNICAL REQUIREMENTS:\n"
    "For work of ACB the following technical means are necessary:\n"
    "recommended - Pentium-133 RAM 16 Mb;  minimum - i486SX-33 RAM 16 Mb;\n"
    "Operational systems are: MS-DOS 6.+,DOS session in WIN_95 & OS/2 & WIN_NT-4.0\n"
    "  - minimum size of swapping 8 Mb;    maximum not less than 16 Mb;\n"
    "  - size DPMI must be 16 Mb (sometimes it is sufficient to have 15 Mb)\n"
    "Note: Usage of archives in the background mode under WINDOWS is effective.\n"
    "      It can be recommended for computers with 20 Mb RAM and more.\n"
    "                   Press any key to continue ......";
static const char HELP_S3[] =
    "\rFor the ACB-algorithm it's necessary to have 1550 Kbytes of FREE RAM (Cnv+Ext),\n"
    "or if free memory is less, the program can be executed under WINDOWS_95, OS/2\n"
    "WIN_NT-4.0, as the program uses its swapping, that results in dramatic slower\n"
    "packing/unpacking in big sizes of data (with 3Mb free RAM, slowing down takes\n"
    "place with 100 Kb (or more) of nonpacked data).\n"
    "\n"
    "===================================================================\n"
    "The Registered Version of this program can be purchased and received\n"
    "immediately on the Internet at Albert's Ambry.  Registration at Albert's\n"
    "also eliminates shipping and handling costs.  Please go to:\n"
    "      http://www.alberts.com\n"
    "  Search on: acb_200c.zip\n"
    "  Click on the \"Buy It\" Hotlink to register this software.\n"
    "  Thank you for registering this program.\n"
    "===================================================================\n"
    "George Buyanovsky\n"
    "Internet e-mail: < acb@online.ru >";

/* Native EOL: the app writes '\n', the capture shows '\r\r\n'. */
/* role: (unlisted) cli console - write a help block with the native CR CR LF line ending
 * interface: s = the NUL-terminated help text [in]; returns nothing; writes it to stdout with every '\n'
 *            translated to the native CR CR LF ending. */
static void acb200_put_block(const char *s) {
    for (const char *p = s; *p; p++) {
        if (*p == '\n') fputs("\r\r\n", stdout);
        else            putchar(*p);
    }
}

/* The native 2.00c sink PAGES its USAGE text and main returns the LAST
 * block's produced characters to exit().  MEASURED in
 * the native 2.00c sink capture: the last block runs from the byte
 * after the final "Press any key to continue ......" prompt (offset 4924) to the end
 * of stdout -- 942 rendered bytes, 16 LF, so 942 - 2*16 = 910 formatted characters;
 * the native status is 910 & 0xFF = 142 on BOTH sink routes (el1 == el2 == 142). */
#define ACB_SINK_RC 910

/* role: (unlisted) cli console - print the four help blocks, pausing between them with the non-blocking getch
 * interface: no parameters; returns nothing; prints the four help blocks, pausing between them
 *            on a tty. */
static void acb200_help(void) {
    static const char *const S[4] = { HELP_S0, HELP_S1, HELP_S2, HELP_S3 };
    for (int i = 0; i < 4; i++) {
        acb200_put_block(S[i]);
        if (i < 3) acb200_getch_nonblocking();
    }
}

/* -- 2.00c DPE: password cell, CRC, FEC geometry, p/c/d (cli) -------------- */
#define ACB_RC_UNIMPLEMENTED 3

/* The 16 bytes the native pre-loads into the cell.  Read from the image, not
 * typed from a string in a help text: 15 digits and the NUL that ends them. */
#define ACB200_PSW_CELL_LEN 16u
static const unsigned char ACB200_PSW_CELL_DEFAULT[ACB200_PSW_CELL_LEN] =
    "123456789012345";

/* role: (unlisted) cli 200c DPE - build the 16-byte password cell: pre-loaded default, else the PSW + NUL
 * interface: cell = out slot for the 16-byte password cell [out]; psw = the password bytes [in];
 *            psw_len = their length [in]; given = non-zero when a password was supplied [in];
 *            returns nothing; the pre-loaded default is copied first and the NUL-terminated
 *            password over it when given. */
static void acb200_psw_cell(unsigned char cell[ACB200_PSW_CELL_LEN],
                             const char *psw, unsigned psw_len, int given) {
    memcpy(cell, ACB200_PSW_CELL_DEFAULT, ACB200_PSW_CELL_LEN);
    if (!given || !psw || !psw_len) return;
    if (psw_len < ACB200_PSW_CELL_LEN) memcpy(cell, psw, psw_len + 1u);  /* + NUL */
    else                            memcpy(cell, psw, ACB200_PSW_CELL_LEN);
}

#define ACB200_CRC_MASK 4294967287u

/* role: (unlisted) cli 200c DPE - the native CRC over the password cell (poly 0xFFFFFFF7, MSB-first)
 * interface: cell = the bytes to hash [in]; count = byte count [in]; returns the native CRC over
 *            them (poly 0xFFFFFFF7, MSB-first). */
static u32 acb200_crc(const unsigned char *cell, u32 count) {
    u32 c = 0;
    u32 i;
    for (i = 0; i < count; i++) {
        unsigned char cur = cell[i];
        int b;
        for (b = 0; b < 8; b++) {
            u32 bit = (u32)((cur >> 7) & 1u);
            u32 top = (c >> 31) & 1u;
            cur = (unsigned char)(cur << 1);
            c <<= 1;
            if (bit != top) c ^= ACB200_CRC_MASK;
        }
    }
    return c;
}

/* role: (unlisted) cli 200c DPE - integer square root (binary search) for the FEC geometry
 * interface: x = the value to take the integer square root of [in]; returns floor(sqrt(x)) by
 *            binary search. */
static u32 acb200_isqrt(u32 x) {
    u32 hi, lo, g, t;
    if (x == 0) return 0;
    hi = 31u - (u32)__builtin_clz(x);
    t = hi + 1u;
    hi = (t >> 1) + (t & 1u);
    lo = 1u << hi;
    hi = lo;
    lo >>= 1;
    g = lo + 1u;
    while (hi > g) {
        g = (g - 1u + hi) >> 1;
        { u32 sq = g * g;
          if (sq == x) return g;
          if (sq > x) hi = g;
          else         lo = g; }
        g = lo + 1u;
        if (!(hi > g)) break;
    }
    return lo;
}

struct acb200_geom { u32 acp_size; u32 block_err; int print_block; };

/* role: (unlisted) cli 200c DPE - derive the FEC geometry chain: .acp size, block-error and stochastic-error limits
 * interface: archive_len = the .acb byte size [in]; geom = out slot for the FEC geometry
 *            {acp_size, block_err, print_block} [out]; returns nothing. */
static void acb200_fec_geometry(u32 archive_len, struct acb200_geom *geom) {
    u32 declared_len = archive_len + 8u;          /* AH=42h size, then add 8 */
    u32 q = ((declared_len << 3) / 247u) + 2u;    /* q = (declared_len*8)/247 + 2 */
    geom->acp_size       = ((255u * q - 255u) >> 3) + 1u;
    geom->block_err = acb200_isqrt(geom->acp_size * 8u) >> 3;
    geom->print_block = (geom->acp_size >= 8192u);
}

/* Opt-in self-test, INERT unless the environment names it.  An environment
 * variable, deliberately NOT a command-line flag: a new argv[1] value would
 * change what every gate sees for an unrecognised key, and the gates are the
 * thing that must not move. */
/* role: (unlisted) cli 200c DPE - opt-in CRC self-test (inert unless ACB_SELFTEST_CRC=1)
 * interface: no parameters; returns nothing; checks the CRC of the default password cell against
 *            the native's value and exits 4 on a mismatch. */
static void acb200_crc_selftest(void) {
    u32 got = acb200_crc(ACB200_PSW_CELL_DEFAULT, ACB200_PSW_CELL_LEN);
    if (got != 3590303242u) {
        fprintf(stderr, "acb: CRC-SELFTEST FAIL: CRC16(default cell)=0x%08lx, "
                        "want 0xd5ffae0a\n", (unsigned long)got);
        exit(4);
    }
    fprintf(stderr, "acb: CRC-SELFTEST OK: CRC16(default cell)=0x%08lx\n",
            (unsigned long)got);
}

#ifndef ACB_RC_UNIMPLEMENTED
/* A PORT choice, not a measurement: there is no ERRORLEVEL anywhere in
 * the native material and no capture of a failing p/c/d, so the native's status is
 * unmeasured.  Non-zero ON PURPOSE, so an unimplemented branch can never be
 * mistaken for a working one. */
#define ACB_RC_UNIMPLEMENTED 3
#endif

/* `p`.  Prints the banner and the two geometry lines -- all measured -- and
 * then REFUSES on stderr with a non-zero status, because the Reed-Solomon
 * container is not transcribed.  The refusal is loud on purpose: this project
 * treats a refusal as the correct outcome in preference to a crash or to a
 * silent wrong answer. */
/* role: (unlisted) cli 200c DPE - p: banner + the two measured FEC numbers, then a loud refusal
 * interface: arch = the archive path [in]; psw = the password bytes [in]; psw_len = their length
 *            (0 = no password) [in]; returns the unimplemented status: the banner and the two
 *            measured FEC numbers are printed, then the .acp subsystem refuses. */
static int acb200_cmd_p(const char *arch, const char *psw, unsigned psw_len) {
    unsigned char cell[ACB200_PSW_CELL_LEN];
    struct acb200_geom g;
    struct stat st;
    u32 crc;

    printf("ACB Protect running...\r\r\n");      /* native, byte for byte */
    fflush(stdout);

    acb200_psw_cell(cell, psw, psw_len, psw_len != 0);
    crc = acb200_crc(cell, ACB200_PSW_CELL_LEN);

    /* S_ISREG, not just stat success: the native OPENS the .acb with int 21h
     * AH=3Dh and DOS refuses to open a directory as a file, so the native
     * takes its error branch there.  A bare stat() succeeds on a directory and
     * would print an invented pair of numbers. */
    if (!arch || stat(arch, &st) != 0 || !S_ISREG(st.st_mode)) {
        fprintf(stderr, "acb: 'p' cannot read '%s' as a file: the native opens "
                        "the .acb with int 21h AH=3Dh (which fails on anything "
                        "that is not a regular file) and only then takes its size "
                        "with AH=42h, so no number can be printed.\n"
                        "acb: NOT DONE: no .acp was written and no protection was "
                        "applied.\n", arch ? arch : "(null)");
        return ACB_RC_UNIMPLEMENTED;
    }

    acb200_fec_geometry((u32)st.st_size, &g);
    if (g.print_block)
        printf("Maximal permissible size of block error ......... = %-9lu bytes.\r\r\n",
               (unsigned long)g.block_err);
    printf("Maximal permissible quantity of stochastic errors = %-9lu bits.\r\r\n",
           (unsigned long)(g.acp_size >> 4));
    fflush(stdout);

    /* The printed label reads `esi` ON PURPOSE: the words "GEOMETRY: esi = "
   * are a frozen output contract (the protection gate parses them and
   * the matrix `PORT_KEYS` table records them), so that
     * token is a format string, not a variable name.  The quantity is acp_size. */
    fprintf(stderr,
            "acb: 'p' GEOMETRY: esi = %lu B -- the size of the .acp the native "
            "writes for a %lu B archive.  This is a measured chain, NOT a "
            "written container.\n",
            (unsigned long)g.acp_size, (unsigned long)st.st_size);

    fprintf(stderr,
            "acb: 'p' printed the native banner and the two FEC numbers, both "
            "measured (CRC of the 16 password-cell bytes = 0x%08lx, the value "
            "the native puts in the .acp).\n"
            "acb: NOT DONE: the .acp PARITY GENERATOR is not transcribed.  A "
            "native .acp now exists and the geometry above reproduces its size "
            "exactly, but one artifact does not determine the generator: that "
            "file shares no 8-byte run with the .acb it protects, is not an "
            "XOR mask of it at any period up to 16, and no 255-byte window of "
            "it is a cyclic RS(255,.) codeword under any standard primitive "
            "polynomial -- measured against the bytes, not assumed.\n"
            "acb: NOT DONE: no .acp was written and no protection was applied.\n",
            (unsigned long)crc);
    return ACB_RC_UNIMPLEMENTED;
}

/* role: (unlisted) cli 200c DPE - c / d: print the native banner and refuse (no .acp container transcribed)
 * interface: verb = the command letter being refused ('c' / 'd') [in]; what_not_done = the name of the
 *            missing facility, quoted back in the message [in]; returns ACB_RC_UNIMPLEMENTED; prints the
 *            native banner line and a loud not-done message on stderr. */
static int acb200_ep_branches(const char *verb, const char *what_not_done) {
    printf("%s\r\r\n", verb);
    /* 2.00c only; the 1.x twins keep the shorter text because no native .acp
     * oracle exists for them.  The native's `c` prints "Error not found." on
     * stdout when its syndrome count comes out zero, and "Found Error !!!  %u
     * bits corrected !!!" otherwise.  NEITHER verdict is emitted here, and the
     * reason is worth stating rather than hiding: "Error not found." is a
     * CLAIM ABOUT THE BYTES of an .acp, and this port cannot read the parity
     * that such a claim would have to be based on.  Printing it for an intact
     * file would be luck, and printing it for a corrupt one would be a lie
     * that a caller could not detect -- which is the one outcome this project
     * refuses to ship. */
    fprintf(stderr,
            "acb: '%s' printed its native banner.  A native .acp oracle now "
            "exists (the 2.00c `.acp` capture, 3 379 B) but the parity "
            "structure that would have to be read to reach a verdict on it is "
            "not transcribed -- see the VERIFIED ENCRYPTION LAYER block above.\n"
            "acb: NOT DONE: no verdict is printed.  The native prints "
            "\"Error not found.\" here, and that is a claim about the bytes of "
            "the .acp; emitting it without reading them would be invented.\n"
            "acb: not done: %s\n", verb, what_not_done);
    return ACB_RC_UNIMPLEMENTED;
}

/* Diagnostics for key features this port parses but does not implement.  They go
 * to STDERR on purpose: the native prints nothing extra, so putting them on
 * stdout would corrupt every capture comparison.  They exist so a caller can
 * never mistake "the key was understood and the feature ignored" for "the
 * feature worked". */
/* role: (unlisted) cli 200c key - stderr diagnostics for key features parsed but not implemented (f / volume / password)
 * interface: k = the parsed key record [in]; returns nothing; prints one stderr line per parsed-but-not-done
 *            feature: 'f' (no directory recursion), Kb volumes (multivolume splitting) and the password
 *            (no .acp reader). */
static void acb200_warn_key_features(const struct acb_key *k) {
    if (k->no_recurse)
        fprintf(stderr, "acb: key requests 'f' (no directory recursion); this port "
                        "compresses the single named file only -- NOT DONE\n");
    if (k->volume_kb > 0)
        fprintf(stderr, "acb: key requests %ld Kb volumes (native %ld B after the "
                        "<<10): .00b/.01b splitting plus the .acb rename\n",
                k->volume_kb, k->volume_kb * 1024);
    if (k->has_psw && k->psw_len)
        fprintf(stderr, "acb: key carries a %u-byte password; the native uses it "
                        "only for a protected (.acp) archive, and this port has "
                        "no .acp reader -- the password is parsed, not applied\n",
                k->psw_len);
}

/* -- b: compress ----------------------------------------------------------- */
#define ACB_MIN_SIZE 257u   /* 2.00c: <=256 refused, 257 is the smallest member */

#define ACB_SCAN_MAX_RECS      4096u
#define ACB_SCAN_MAX_SIZE      67108864u

#define ACB_SCAN_PREFIX_MAX    1804u
#define ACB_SCAN_ATTR_BASE     0x27u
#define ACB_SCAN_STAMP_BYTES   4
#define ACB_SCAN_PACK_STAMP(d,t,a) pack_200_stamp((d),(t),(a))
/* the FindFirst search attribute the key selected: 0x27 | (0x10 for
 * `b`, 0 for `bf`) on this rung -- see the transcription block. */
static u32 acb_scan_attr = 0;
#define ACB_NOTHING_EOL  "\r\r\n"
#define ACB_TOO_SMALL_FMT "\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
/* -- scanner state (transcription block above) ---------------------------- */
struct acb_scan_rec {
    char path0[ACB_SCAN_PREFIX_MAX]; /* FIELD 0 = the native's strdup(arg2): */
                       /* the ACCUMULATED SUBDIRECTORY path, "" at the top */
                       /* level. It is NOT a mask: the search attribute is */
                       /* what selects names, not this field. */
    char name[16];     /* the DTA 8.3 name at offset 0x1e (13 bytes + NUL) */
    u32  size;         /* dword at DTA offset 0x1a */
    char path[1024];   /* how the port reopens the member; the native keeps */
                       /* the found DTA path and re-opens it when it appends */
                       /* the payload */
};
static struct acb_scan_rec acb_recs[ACB_SCAN_MAX_RECS];
static u32  acb_nrecs;
static char *acb_scan_paths[ACB_SCAN_MAX_RECS];  /* sub-directories, in order */
static u32  acb_scan_npaths;

/* role: (unlisted) cli b scanner - match a DOS wildcard against ONE 8.3 field (* ?, ASCII-uppercased)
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

/* role: (unlisted) cli b scanner - pointer to the last dot in a name, NULL when there is none
 * interface: name = a name [in]; returns the pointer to its last '.', or NULL. */
static const char *acb_last_dot(const char *name) {
    const char *d = NULL, *p;
    for (p = name; *p; p++) if (*p == '.') d = p;
    return d;
}

/* role: (unlisted) cli b scanner - match a FindFirst template: base and extension fields separately, "" matches everything
 * interface: pat = the wildcard template [in]; name = the candidate name [in]; returns 1 on
 *            a match (template split at the last dot, each part field-matched). */
static int acb_dos_match(const char *pat, const char *name) {
    const char *pd, *nd;
    if (!pat[0]) return 1;                    /* "" template: match everything */
    pd = acb_last_dot(pat);
    nd = acb_last_dot(name);
    if (!pd) return acb_dos_field_match(pat, name)
                 ;                             /* no dot in pattern: base only */
    if (!acb_dos_field_match(pat, nd ? name : name + strlen(name)))
        return 0;
    return acb_dos_field_match(pd + 1, nd ? nd + 1 : name + strlen(name));
}

/* role: (unlisted) cli b scanner - does name end with lit (the. / .. test)
 * interface: name = the entry name [in]; lit = the literal to compare [in]; returns 1 when
 *            the name equals the literal (the "."/".." entry skip), 0 otherwise. */
static int acb_tail_is(const char *name, const char *lit) {
    size_t ln = strlen(name), ll = strlen(lit);
    return ln >= ll && memcmp(name + ln - ll, lit, ll) == 0;
}

/* role: (unlisted) cli b scanner - catalog sort order: extension, then name (G first when neither has one), then size
 * interface: pa = first record [in]; pb = second record [in]; returns <0/0/>0 with the
 *            native order: extension key first, then size. */
static int acb_cat_cmp(const void *pa, const void *pb) {
    const struct acb_scan_rec *a = (const struct acb_scan_rec *)pa;
    const struct acb_scan_rec *b = (const struct acb_scan_rec *)pb;
    const char *ea = strchr(a->name, '.');
    const char *eb = strchr(b->name, '.');
    ea = ea ? ea + 1 : a->name + strlen(a->name);
    eb = eb ? eb + 1 : b->name + strlen(b->name);
    {
        const char *sa, *sb;
        size_t na, nb, n, i;
        if (ea[0] || eb[0]) {
            sa = ea; sb = eb;
        } else {
            if (a->name[0] == 'G' && b->name[0] != 'G') return -1;
            if (b->name[0] == 'G' && a->name[0] != 'G') return 1;
            sa = a->name; sb = b->name;
        }
        na = strlen(sa); nb = strlen(sb); n = nb + 1;
        for (i = 0; i < n; i++) {
            unsigned char ca = (unsigned char)(i <= na ? sa[i] : 0);
            unsigned char cb = (unsigned char)(i <= nb ? sb[i] : 0);
            if (ca != cb) return ca > cb ? 1 : -1;
        }
    }
    return (a->size > b->size) - (a->size < b->size);
}

#define ACB_CAT_QSORT_THRESHOLD 7u
struct acb_cat_range { u32 lo, hi; };
static struct acb_cat_range acb_cat_stack[ACB_SCAN_MAX_RECS];

/* role: (unlisted) cli b scanner - swap two catalog records
 * interface: rec_a = first scan record [in/out]; rec_b = second scan record [in/out];
 *            returns nothing; the two records are exchanged. */
static void acb_cat_swap(struct acb_scan_rec *rec_a, struct acb_scan_rec *rec_b) {
    struct acb_scan_rec t = *rec_a; *rec_a = *rec_b; *rec_b = t;
}

/* role: (unlisted) cli b scanner - one qsort partition step; short ranges are left to the insertion pass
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

        if ((last - base) <= (cur - p)) {
            acb_cat_stack[*stack_top].lo = p;  acb_cat_stack[*stack_top].hi = cur; (*stack_top)++;
            cur = last;
        } else {
            acb_cat_stack[*stack_top].lo = base; acb_cat_stack[*stack_top].hi = last; (*stack_top)++;
            base = p;
        }
    }
}

/* role: (unlisted) cli b scanner - the catalog quicksort driver (median-of-three + explicit stack)
 * interface: records = the catalogue record array [in/out]; count = record count [in];
 *            returns nothing; the range pass plus the small-range insertion pass. */
static void acb_cat_qsort(struct acb_scan_rec *records, u32 count) {
    u32 nsp = 0, base = 0, cur = count, p, last;
    acb_cat_qsort_range(records, &base, &cur, &nsp);
    for (;;) {
        p = base + 1;
        while (p < cur) {
            last = p;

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

/* role: (unlisted) cli b scanner - the DOS attribute the port reports: 0x10 dir, 0x20 writable, 0x21 read-only
 * interface: path = a host path [in]; isdir = non-zero when it is a directory [in]; returns
 *            0x10 (dir) or 0x20/0x21 (file, writable/read-only). */
static u32 acb_dos_attr(const char *path, int isdir) {
    if (isdir) return 0x10u;
    return (access(path, W_OK) == 0) ? 0x20u : 0x21u;
}

/* role: (unlisted) cli b scanner - free the sub-directory list and zero its count
 * interface: list = array of sub-directory name strings [in/out]; count = its element count
 *            [in/out]; returns nothing; the strings are freed and the count zeroed. */
static void acb_scan_release(char **list, u32 *count) {
    u32 i;
    for (i = 0; i < *count; i++) free(list[i]);
    *count = 0;
}

/* role: (unlisted) cli b scanner - release the sub-directory list and drop every catalog record
 * interface: no parameters; returns nothing; frees the sub-directory list and clears the
 *            record count. */
static void acb_scan_reset(void) {
    acb_scan_release(acb_scan_paths, &acb_scan_npaths);
    acb_nrecs = 0;
}

/* One directory level. Returns 1 when the count guard tripped.
 * The native prints the RECORD-LIMIT warning ("Too many files.\r\r\nCompress
 * only N files.\r\r\n") and then COMPRESSES the LIMIT records it collected -- the
 * warning is NOT an abort (measured on every rank:
 * the native `Too many files` capture, banner + `Code size=`
 * FOLLOW the message).  The recursion still stops (the guard TRUNCATES the walk);
 * cmd_b_dir ignores the return and builds the archive from the collected records. */
/* role: (unlisted) cli b scanner - one directory level: readdir + DOS attr/template filter into the record array; 1 = count guard tripped
 * interface: dirpath = directory to scan [in]; template = the DOS template [in]; prefix =
 *            the recursion prefix for names [in]; attr = the DOS attribute filter [in];
 *            returns 1 on success, 0 on failure. */
static int acb_scan_level(const char *dirpath, const char *template,
                          const char *prefix, u32 attr) {
    DIR *d;
    struct dirent *de;
  /* the entry lists are DYNAMIC. The native caps RECORDS at the
     * rung's limit; the number of DIRECTORY ENTRIES read is not capped at
     * that same number, else a flat directory of >2048 files would read only
     * the first 2048 entries (2046 files + `.` + `..`), never reach the record
     * limit and print no message at all -- while the native aborts the walk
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

                if (acb_nrecs == ACB_SCAN_MAX_RECS) {
          /* the native prints this through WriteLn, so each
                     * literal newline is CR CR LF -- MEASURED on every rank
           * (the native `Too many files` capture: "Too many
                     * files.\r\r\nCompress only N files.\r\r\n", 45 bytes, the FIRST
                     * bytes of stdout).  It is a WARNING that TRUNCATES the walk: the
                     * native then compresses the LIMIT records it collected (the capture
                     * shows the banner and `Code size=` AFTER the message).  `return 1`
                     * still stops the recursion (the native unwinds), while cmd_b_dir
                     * treats it as a warning, not an abort. */
                    printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                           (unsigned)ACB_SCAN_MAX_RECS);
                    rc = 1;
                    break;
                }
                if (isdir) {
          /* bound the sub-directory list -- without an entry
                     * cap a level can hand us more entries than the native's own
                     * fixed array could hold (the native's list is an unchecked frame
                     * buffer, 13 bytes per entry; beyond it is native UB).  This bound
                     * equals ACB_SCAN_MAX_RECS, so it moves no reachable case. */
                    if (!acb_tail_is(names[i], ".") && !acb_tail_is(names[i], "..")
                        && acb_scan_npaths < ACB_SCAN_MAX_RECS) {
                        acb_scan_paths[acb_scan_npaths++] = strdup(paths[i]);
                    }
                } else if ((unsigned long long)st.st_size > (unsigned long long)ACB_SCAN_MAX_SIZE) {
                    printf("File %s is too large\r\r\n", names[i]);
                } else {
                    struct acb_scan_rec *r = &acb_recs[acb_nrecs++];

                    snprintf(r->path0, sizeof r->path0, "%s", prefix);
                    strncpy(r->name, names[i], sizeof r->name - 1);
                    r->name[sizeof r->name - 1] = 0;
          /* the native stores the DTA name and the DOS
                     * kernel upper-cases it -- measured on THIS rung: a
                     * directory entry laid down lowercase ("dmp03.bin" on the
                     * lane image) reaches the 2.00c archive as "DMP03.BIN"
                     * (guest run work/200c_A).  r->path keeps the host
                     * spelling so the payload reopens; the comparator (incl.
                     * its 'G' test) and the catalogue see the same case the
                     * native's do.  Every committed capture name is already
                     * upper case, so no committed byte moves.                                  */
                    {
            /* one rule for both names sites -- the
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
    /* free the entries the guard skipped, then the arrays themselves. */
    for (; i < nent; i++) { free(names[i]); free(paths[i]); }
    free(names); free(paths);
    return rc;
}

/* role: (unlisted) cli b scanner - recursive descent over the sub-directories the level collected, building the native sub-path prefix
 * interface: dirpath = directory to walk [in]; template = the DOS template [in]; prefix =
 *            the recursion prefix [in]; attr = the DOS attribute filter [in]; returns 1 on
 *            success; this level first, then sub-directories in discovery order. */
static int acb_scan_walk(const char *dirpath, const char *template,
                         const char *prefix, u32 attr) {

    u32 base = acb_scan_npaths, end, i;
    if (acb_scan_level(dirpath, template, prefix, attr)) return 1;
    end = acb_scan_npaths;
    for (i = base; i < end; i++) {
        char next[ACB_SCAN_PREFIX_MAX];
        const char *leaf;

        /* The next prefix.  A sub-directory's DTA name is its basename, which
         * is what acb_scan_paths[i] ends in; the native reads it out of the DTA
         * at +0x1e, and for any name that is already 8.3 the basename IS the
         * DTA name -- the same caveat the record's name field already carries. */
        leaf = strrchr(acb_scan_paths[i], '/');
        leaf = leaf ? leaf + 1 : acb_scan_paths[i];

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
/* role: (unlisted) cli b scanner - build the model text: sorted catalog (path0, name, size, stamp) then every payload in the same order
 * interface: out_total_len = out slot for the model-text byte count (catalog + payloads)
 *            [out]; out_cat_len = out slot for the catalog byte count [out]; returns the
 *            model text: the sorted catalogue followed by the payloads in the same order. */
static u8 *acb_scan_build_text(u32 *out_total_len, u32 *out_cat_len) {
    u32 cat_len = 0, tot = 0, i;
    u8 *text, *p;
    if (acb_nrecs == 0) return NULL;
    /* ---- TEST HOOK ACB_PRESORT -------------------------------------
         * The pre-sort instrument drives the pre-sort order through this
         * variable, and the hook was MISSING from the repository, so the instrument's
         * self-test could not pass and its 1771-case search never ran.  Adding it makes
         * the claim testable either way, which is the whole point.
         *
         * INERT unless the variable is set.  This is NOT native behaviour and must not be
         * mistaken for a transcription of anything: DOS FindNext is not observable off
         * DOS, so the pre-sort array is an INPUT, and this hook exists only to ask WHICH
         * input the native used.
         *
         * Semantics, matching the instrument: a comma-separated list of DESTINATION
         * indices, where record at slot i moves to slot dst[i].  A malformed list is
         * REFUSED LOUDLY rather than partly applied -- a silently ignored permutation would
         * search the wrong space, which is the exact failure the instrument self-test
         * exists to catch, and this project has already paid for it twice. */
        {
            const char *ps = getenv("ACB_PRESORT");
            if (ps && *ps) {
        /* THE THREE TABLES ARE HEAP, NOT STACK. With them in
                 * the frame the function needs 11.6 MB of stack (tmp alone is
                 * 4096 x 2848 B), and GCC allocates the WHOLE frame in the
                 * prologue -- so before this fix EVERY multi-argument `b`, hook
                 * set or not, required more than the default 8 MB stack and
                 * died with SIGSEGV on the first stack touch: measured on this
                 * host (`ulimit -s` = 8192) with the canonical binary,
                 * `b out.acb RSRC1024.BIN RSRC2048.BIN RSRC4096.BIN`, backtrace
                 * acb_scan_build_text <- cmd_b_multi <- main; the same command
                 * succeeds under `ulimit -s unlimited` and reproduces the native
                 * oracle byte-for-byte.  The single-file path never enters this
                 * function, which is why only the multi-argv cells were hit.
                 * A failed allocation is refused loudly in the hook's own style;
                 * the two failure exits below terminate the process. */
                u32 *dst = (u32 *)malloc((size_t)ACB_SCAN_MAX_RECS * sizeof *dst);
                u32 *used = (u32 *)malloc((size_t)ACB_SCAN_MAX_RECS * sizeof *used);
                struct acb_scan_rec *tmp = (struct acb_scan_rec *)
                    malloc((size_t)ACB_SCAN_MAX_RECS * sizeof *tmp);
                u32 n = 0, x;
                const char *q = ps;
                int bad = 0;
                if (!dst || !used || !tmp) {
                    fprintf(stderr, "acb: ACB_PRESORT refused: out of memory\n");
                    exit(64);
                }
                for (x = 0; x < ACB_SCAN_MAX_RECS; x++) used[x] = 0;
                while (*q && n < ACB_SCAN_MAX_RECS) {
                    char *endp;
                    unsigned long v = strtoul(q, &endp, 10);
                    if (endp == q || v >= acb_nrecs) { bad = 1; break; }
                    dst[n++] = (u32)v;
                    q = endp;
                    if (*q == ',') q++;
                }
                if (bad || n != acb_nrecs) {
                    fprintf(stderr, "acb: ACB_PRESORT refused: %s, indices %u, need %u",
                            bad ? "malformed or out of range" : "wrong count", n, acb_nrecs);
                    exit(64);
                }
                for (x = 0; x < acb_nrecs; x++) {
                    if (used[dst[x]]) {
                        fprintf(stderr, "acb: ACB_PRESORT refused: index %u used twice", dst[x]);
                        exit(64);
                    }
                    used[dst[x]] = 1;
                    tmp[dst[x]] = acb_recs[x];
                }
                memcpy(acb_recs, tmp, acb_nrecs * sizeof acb_recs[0]);
                free(tmp); free(used); free(dst);
            }
        }
    acb_cat_qsort(acb_recs, acb_nrecs);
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
        /* THE MEMBER SIZE IS 26 BITS, NOT 24.  Every catalogue record is
         * `prefix 0 name 0 size[3] stamp[4]`, and the two HIGH bits of the size
         * ride in stamp bits 30..31:
         *     size = size24 | ((stamp >> 30) << 24)
     * -- the rule the `l` walk prints,
         * and the field tops out at 2^26 = 64 MiB, exactly the 64 MB the
         * 1.08b..2.00c walk admits.  The stamp itself uses bits 0..29
         * only (pack_200_stamp: attr nibble, year, month, day, hour, minute),
         * so 30..31 are free for the size.
         *
         * MEASURED ON THE ORIGINAL, not inferred.  The native 2.00c EXE packed
         * neuro/asl16.nii (19 071 328 B) and restored it BYTE-FOR-BYTE (md5
         * 9c2f52dfac6b03ccf73dbfcaa81b3999 == the input); its listing prints
         * 19 071 328 and its `Data size= 19 071 346` = catalogue 18 + the
     * 26-bit size (the native 2.00c captures, stand a scratch build directory, the
     * adjudicating run pinned in the native per-rung oracle table).
         * A 24-bit-only write and read truncates the six >= 16 MiB corpus
         * members to `size & 0xFFFFFF`: asl16 19 071 328 (-> 2 294 112),
         * asl32 38 142 304, mozilla 51 220 480, nci 33 553 445,
         * samba 21 606 400, webster 40 527 865.
         * That is a PORT BUG, not a format limit: the 3-byte field is only
         * the low 24 bits, and a static reading of it at face value stops
         * there.  The round trip above is what shows the other two bits,
         * which is why the size is read and written as 26.
         *
         * NO GREEN CELL MOVES.  For size < 2^24 the two packed bits are zero,
         * so the stamp bytes -- and therefore the whole compressed stream --
         * do not depend on the two extra bits.  A member >= 2^26 has no
         * representation (the value is taken mod 2^26); the walk refuses
         * >= 64 MiB from 1.08b on and no corpus member reaches 64 MiB, so that
         * wrap is UNMEASURED and stated as arithmetic only.
         *
         * Pin: this note is the encoder half of the 26-bit rule; the decoder
         * half is in cmd_r (rec.size) and the printer half in cmd_l (fsize_pr). */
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
            /* bits 24..25 of the size, in the stamp's two free top bits */
            stamp |= ((acb_recs[i].size >> 24) & 3u) << 30;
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
/* role: (unlisted) cli b on several arguments - collect ONE argument's members into the
 *            shared scan accumulator.  The three argument shapes are the ones
 *            cmd_b already accepts: a wildcard (walk its directory with the
 *            pattern), a directory (walk it with its own basename as the start
 *            prefix), and a plain file (exactly one record, no prefix).
 * interface: arg = one filespec off the command line [in]; returns the walk's
 *            code (1 = the record-limit warning, which TRUNCATES rather than
 *            aborts), 0 otherwise.
 * MEASURED SHAPE: the native's `b arc a1 a2 ...` composes EVERY filespec into
 * one archive (`Data size` on the three-record scale on 1.08b/1.29b/2.00c;
 * `main` hands every filespec to cmd_b, so all seven committed multi cells are
 * driveable from the CLI).  A directory argument that the single-arg path would refuse (`.`,
 * `..`, a trailing separator) simply contributes no record here: no committed
 * multi cell passes one, and guessing the native's refusal position inside a
 * multi composition would be an unmeasured console byte. */
static int acb_scan_add_arg(const char *arg) {
    struct stat st;
    char dirbuf[ACB_SCAN_PREFIX_MAX];

    if (strpbrk(arg, "*?")) {
        /* the wildcard form: split at the LAST separator, as cmd_b_dir does */
        const char *slash = strrchr(arg, '/');
        if (slash) {
            size_t dir_len = (size_t)(slash - arg);
            if (dir_len >= sizeof(dirbuf)) dir_len = sizeof(dirbuf) - 1;
            memcpy(dirbuf, arg, dir_len); dirbuf[dir_len] = '\0';
            return acb_scan_walk(dirbuf, slash + 1, "", acb_scan_attr);
        }
        return acb_scan_walk(".", arg, "", acb_scan_attr);
    }
    if (stat(arg, &st) == 0 && S_ISDIR(st.st_mode)) {
        /* the directory form -- same start-prefix rule as cmd_b_dir */
        const char *base = base_of(arg);
        if (base[0] == '\0' || !strcmp(base, ".") || !strcmp(base, ".."))
            return 0;
        return acb_scan_walk(arg, "", base, acb_scan_attr);
    }
    if (stat(arg, &st) == 0 && S_ISREG(st.st_mode)) {
        /* the plain-file form: one record, with the walk's own guards */
        if (acb_nrecs == ACB_SCAN_MAX_RECS) {
            printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                   (unsigned)ACB_SCAN_MAX_RECS);
            return 1;
        }
        if ((unsigned long long)st.st_size > (unsigned long long)ACB_SCAN_MAX_SIZE) {
            printf("File %s is too large\r\r\n", base_of(arg));
            return 0;
        }
        struct acb_scan_rec *r = &acb_recs[acb_nrecs++];
        char dosbuf[sizeof r->name];
        r->path0[0] = '\0';   /* FIELD 0: a literal name carries no prefix */
        dos_name(dosbuf, sizeof dosbuf, base_of(arg));
        snprintf(r->name, sizeof r->name, "%s", dosbuf);
        r->size = (u32)st.st_size;
        snprintf(r->path, sizeof r->path, "%s", arg);
    }
    /* a name with no entry at all: FindFirst finds nothing, so the argument
     * contributes no record (no committed multi cell passes an absent name). */
    return 0;
}

/* role: (unlisted) cli b on several arguments - the native composes every filespec of
 *            `b arc a1 a2 ...` into ONE archive (`main` hands every filespec to
 *            cmd_b, so the seven committed 2.00c multi cells
 *            M2/M4/M5/N5/Y3/O3/M6 are driveable from the CLI).  Collection
 *            goes through acb_scan_add_arg (wildcard, directory or one record
 *            per argument); placement is the native's own extension-then-size
 *            qsort in acb_scan_build_text; the console line echoes the
 *            ARGUMENTS in command order, because that is what the native's
 *            echo is (the RECORD order is the native's own rule: O3, the
 *            reversed M4, is byte-identical to M4).  The context layer is NOT
 *            carried on this path, exactly as on cmd_b_dir: the native's
 *            context behaviour on a multi-member walk was never captured.
 * interface: arch_out = the archive path to write [in]; args = the filespec
 *            vector, argv[3..] [in]; nargs = its length [in]; cmdchar = the raw
 *            command character selecting the format [in]; volume_kb = the
 *            volume size in Kb [in]; returns the write/encode code (0 = written),
 *            like cmd_b and cmd_b_dir. */
static int cmd_b_multi(const char *arch_out, char **args, int nargs, char cmdchar,
                       long volume_kb) {
    u32 text_len = 0, cat_len = 0;
    u32 fmt = acb200_format_of_cmd(cmdchar);
    u8 *text;
    int i;
    char echo[4096];
    size_t off = 0;

    /* The engine's format/depth cells MUST be seeded before the encode, exactly
     * as cmd_b seeds them: this path bypasses cmd_b, and an unseeded engine
     * compresses a three-record cell to a few bytes short of the native archive
     * and SIGSEGVs inside g200_collect_leaf_rows_enc on the large cells
     * (H > 32 KB) -- predicted by the v129b measurement, and the seed is what
     * this path needs here for the same structural reason. */
    acb200_gate_seed(fmt);

    acb_scan_reset();
    for (i = 0; i < nargs; i++)
        (void)acb_scan_add_arg(args[i]);   /* the limit warning truncates, not aborts */

    /* the echo is a display line, not an oracle byte: clamping at the buffer
     * end keeps the snprintf window non-negative. */
    for (i = 0; i < nargs; i++) {
        if (i && off + 1 < sizeof(echo)) echo[off++] = ' ';
        if (off + 1 < sizeof(echo)) {
            size_t cap = sizeof(echo) - off;
            int w = snprintf(echo + off, cap, "%s", args[i]);
            off += (w > 0 && (size_t)w < cap) ? (size_t)w : cap;
        }
    }
    echo[sizeof(echo) - 1] = '\0';

    text = acb_scan_build_text(&text_len, &cat_len);
    acb_scan_reset();
    if (!text) { printf("Nothing do%s", ACB_NOTHING_EOL); return 0; }
    if ((unsigned long long)text_len - (unsigned long long)cat_len <= 256ull) {
        printf(ACB_TOO_SMALL_FMT);
        free(text);
        return 0;
    }
    clock_t c0 = clock();
    banner();
    printf("Compress ( %s ) :\r\r\n", acb200_mode_word(fmt));
    printf("%s  Data size= %-10u\r\r\n", echo, text_len);

    u32 plen;
    u8 *payload = acb200_core_encode_stream_at(text, text_len, 0, &plen);
    if (!payload) { free(text); printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u8 *arch = malloc(3 + plen);
    arch[0] = (u8)(cat_len & 0xff);
    arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));
    arch[2] = (u8)((fmt << 3) | ((cat_len >> 15) & 7u));
    memcpy(arch + 3, payload, plen);
    int rc = acb200_write_archive(arch_out, arch, 3 + plen, volume_kb);
    free(arch); free(text); free(payload);
    if (rc == ACB200_VOL_LIMIT) return 1;      /* message already on stdout */
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }

    /* the tail is the SINGLE-FILE tail byte for byte: this rung prints the bpc
     * field and pads with 12 spaces (measured: all 7 multi and all 9 single
   * consoles of the native 1.29b logs end `sec.` + 12 spaces). */
    u32 dsize = text_len;
    u32 rdiv = (8u * dsize) / 100u;
    u32 bits = acb200_core_last_bits();
    u32 bpc5 = dsize ? (u32)((((uint64_t)bits) * 100000u) / dsize) : 0u;
    printf("Code size= %u  Ratio = %u%% or %u.%05u bpc  Time = %u sec.            \r\r\n",
           plen, rdiv ? (int)(bits / rdiv) : 0,
           bpc5 / 100000u, bpc5 % 100000u,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
    return rc;
}


/* `b` on a DIRECTORY, or on a FindFirst TEMPLATE (the native has one walk and
 * no second entry point).  The walk, the record array, the sort and the catalog
 * half are the transcription above; this is only the console + encode + write
 * half, copied from this port's own single-file cmd_b so the two paths cannot
 * drift.  It returns 1 when it wrote an archive and 0 when it did not.
 *
 * `dir_in`  the directory to scan -- the ARGUMENT when the argument names a
 *           directory, and "." (the current directory) when the argument is a
 *           template, because a template is relative to the CWD by definition.
 * `tmpl`    the walk's arg1, the FindFirst template.  "" for the
 *           argument-is-a-directory shape (which is what this port passed before,
 *           so that shape's bytes do not move) and the argument itself for the
 *           template shape.
 * `echo`    what the native's console line prints: the ARGUMENT AS TYPED.  The
 *           native echoes its own argument -- `*.*  Data size= 9115` for a mask
 *           (the mask-from-root capture) and `C:\CORPUS  Data size= 9141`
 *           for a directory (the dir-argument capture) -- never a resolved path
 *           and never a basename.
 *
 * THE CONTEXT LAYER IS NOT ENTERED ON THIS SHAPE.  The port's
 * single-file cmd_b dispatches here -- before its own context block -- when the
 * argument names a directory or carries a wildcard, and this walk therefore
 * writes the 3-byte-headed archive.  The native's splitter runs in
 * the dispatcher (0x5318, called from 0x5381) and so truncates argv[2] for THIS
 * shape too, but WHICH of the two shapes the native's context layer serves on a
 * `b` of a directory is not measured: no cell of the 2.00c context capture drives
 * the walk with a context name, and the same is true of every earlier rung.  This
 * path is therefore kept byte-exact and claims nothing here. */
/* role: (unlisted) cli b - the directory/template shape of b: walk, catalog, console, encode, write; 1 = an archive was written
 * interface: arch_out = the archive path to write [in]; dir_in = the directory walked for the
 *            archive (or "." for a bare wildcard) [in]; tmpl = the file template/wildcard to
 *            match, "" for the whole directory [in]; prefix = the walk's START PREFIX, i.e.
 *            field 0 of the top level [in]; echo = the argv spelling echoed in the
 *            console line [in]; cmdchar = the raw command character selecting the format [in];
 *            volume_kb = the volume size in Kb, negative for a single file [in]; returns 1 once an
 *            archive was written, 0 on the native soft refusals ("Nothing do", "too small"). */
static int cmd_b_dir(const char *arch_out, const char *dir_in, const char *tmpl,
                     const char *prefix, const char *echo, char cmdchar, long volume_kb) {
    u32 text_len = 0, cat_len = 0;
    u32 fmt = acb200_format_of_cmd(cmdchar);

    u8 *text;
    acb_scan_reset();

  /* a nonzero walk return is the RECORD-LIMIT warning, NOT an
     * abort -- the native prints it and then compresses the records it collected
   * (the native `Too many files` capture: banner + `Code size=`
     * FOLLOW the message).  The scan is NOT reset here; the walk already printed
     * the native bytes. */
    (void)acb_scan_walk(dir_in, tmpl, prefix, acb_scan_attr);
    text = acb_scan_build_text(&text_len, &cat_len);
    acb_scan_reset();
    if (!text) { printf("Nothing do%s", ACB_NOTHING_EOL); return 0; }

    if ((unsigned long long)text_len - (unsigned long long)cat_len <= 256ull) {
        printf(ACB_TOO_SMALL_FMT);
        free(text);
        return 0;
    }
    clock_t c0 = clock();
    banner();
    printf("Compress ( %s ) :\r\r\n", acb200_mode_word(fmt));
    printf("%s  Data size= %-10u\r\r\n", echo, text_len);
    u32 plen; u8 *payload = acb200_core_encode_stream_at(text, text_len, 0, &plen);
    u8 *arch = malloc(3 + plen);

    arch[0] = (u8)(cat_len & 0xff);
    arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));
    arch[2] = (u8)((fmt << 3) | ((cat_len >> 15) & 7u));
    memcpy(arch + 3, payload, plen);
    int rc = acb200_write_archive(arch_out, arch, 3 + plen, volume_kb);
    free(arch); free(text); free(payload);
    if (rc == ACB200_VOL_LIMIT) return 1;      /* message already on stdout */
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u32 dsize = text_len;
    u32 rdiv = (8u * dsize) / 100u;
    u32 bits = acb200_core_last_bits();
    u32 bpc5 = dsize ? (u32)((((uint64_t)bits) * 100000u) / dsize) : 0u;
    printf("Code size= %u  Ratio = %u%% or %u.%05u bpc  Time = %u sec.            \r\r\n",
           plen, rdiv ? (int)(bits / rdiv) : 0,
           bpc5 / 100000u, bpc5 % 100000u,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
    return rc;
}

/* role: (unlisted) cli b - single-file backup: console + header geometry + encode + volume write
 * interface: arch_out = the archive path to write [in]; file_in = the file to compress, or the
 *            directory/wildcard dispatched to cmd_b_dir [in]; cmdchar = the raw command character
 *            selecting the format [in]; volume_kb = the volume size in Kb, negative for a single
 *            file [in]; returns 0 on the native soft refusals ("Nothing do", "too small"), 1 on a
 *            bad display-name length, otherwise the write/encode code. */
static int cmd_b(const char *arch_out, const char *file_in, char cmdchar,
                 long volume_kb) {
  /* the CATALOGUE NAME is the DOS 8.3 name, and DOS
     * UPPER-CASES it -- the same rule the directory-walk path below
   * applies. Storing `base_of(argv)`
     * VERBATIM archives `C:\CORPUS\abn.txt` as `abn.txt` while the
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
    u32 fmt  = acb200_format_of_cmd(cmdchar);   /* raw argv[1][0]; see the block above */

    acb200_gate_seed(fmt);
    acb200_cell_probe("gate", "b", fmt, acb200_mode_word(fmt));

    {{
        struct stat sdir;
        if (stat(file_in, &sdir) == 0 && S_ISDIR(sdir.st_mode)) {
      /* the walk's START PREFIX for a DIRECTORY argument is the
             * LAST path component of that argument -- measured, not inferred, on the fresh
       * 1.08b directory-argument captures (ABS/REL/ROOT -> the
             * same archive; SUB -> prefix A) and cross-rank on 2.00c itself: the committed
       * capture: the native 2.00c DOT listing is `b DOT.ACB ..\A.B` ->
             * field 0 `A.B`.  `.` and `..` are REFUSED by the native (the dir-argument capture on
             * every rank, arg `.`: `ERROR: CAN'T CHANGE DIR` + `Nothing do`; `l` then
             * prints `Error archive file` -- NO archive is created).  The terminator is
             * the native's CR CR LF, taken from those captured bytes. */
            const char *base = base_of(file_in);
      /* a TRAILING separator leaves the last component empty --
             * the DOS filespec's pattern is empty, FindFirst finds nothing, and the
             * native prints `Nothing do` (13 B) and writes NO archive.  MEASURED
       * byte-identically (the native 2.00c forms capture and
             * every other rank; md5 c327d5c5...). */
            if (base[0] == '\0') { printf("Nothing do\r\r\n"); return 0; }
            if (!strcmp(base, ".") || !strcmp(base, "..")) {
                printf("ERROR: CAN'T CHANGE DIR\r\r\nNothing do\r\r\n");
                return 0;
            }
            return cmd_b_dir(arch_out, file_in, "", base, file_in, cmdchar, volume_kb);
        }
        if (strpbrk(file_in, "*?")) {
      /* the argument splits at its LAST separator, as DOS
             * FindFirst does -- the text before it is the DIRECTORY the search runs in,
       * the text after it is the pattern. MEASURED (the native 1.08b captures
             * 108b_FORMS_* and this rank's 200c_FORMS_FWP/FAB): `A\*.TXT` walks A,
             * `C:\CORPUS\*.*` is the SAME archive as `*.*` from inside; the walk start
             * prefix stays "".  Passing dir_in "." and the WHOLE argument as
             * the template cannot match in the scan, and prints `Nothing do`. */
            char db[ACB_SCAN_PREFIX_MAX];
            const char *slash = strrchr(file_in, '/');
            if (slash) {
                size_t dir_len = (size_t)(slash - file_in);
                if (dir_len >= sizeof(db)) dir_len = sizeof(db) - 1;
                memcpy(db, file_in, dir_len); db[dir_len] = '\0';
                return cmd_b_dir(arch_out, db, slash + 1, "", file_in, cmdchar, volume_kb);
            }
            return cmd_b_dir(arch_out, ".", file_in, "", file_in, cmdchar, volume_kb);
        }
    }}
    u32 flen; u8 *fdata = slurp(file_in, &flen);
    if (!fdata) {

        printf("Nothing do\r\r\n");
        return 0;
    }
    if (flen < ACB_MIN_SIZE) {
        /* 1.13b wording, still the wording of 2.00c. */
        printf("\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n");
        free(fdata);
        return 0;
    }
    size_t nlen = strlen(name);
    if (nlen == 0 || nlen > 250) { fprintf(stderr, "bad name len\n"); return 1; }

    u32 cat_len = (u32)(nlen + 9);
    u32 text_len = cat_len + (u32)flen;

    /* Get DOS date/time from file mtime */
    struct stat st;
    u16 dos_d = 0, dos_t = 0;
    if (stat(file_in, &st) == 0) {
        mtime_to_dos(&st, &dos_d, &dos_t);
    }
    u32 stamp = pack_200_stamp(dos_d, dos_t, ACB_STAMP_ATTR_NORMAL);
    /* THE MEMBER SIZE IS 26 BITS -- the top two ride in stamp bits 30..31.
     * The shared evidence block is in acb_scan_build_text(). */
    stamp |= ((flen >> 24) & 3u) << 30;

    u8 *text = malloc(text_len);
    text[0] = 0x00;
    memcpy(text + 1, name, nlen);

    text[nlen + 1] = 0x00;                            /* size dword low byte, and the name terminator */
    /* the size field is the LOW 24 bits; bits 24..25 are in the stamp above */
    text[nlen + 2] = (u8)(flen & 0xff);
    text[nlen + 3] = (u8)((flen >> 8) & 0xff);
    text[nlen + 4] = (u8)((flen >> 16) & 0xff);
    /* packed catalog stamp (LE32) */
    text[nlen + 5] = (u8)( stamp        & 0xff);
    text[nlen + 6] = (u8)((stamp >>  8) & 0xff);
    text[nlen + 7] = (u8)((stamp >> 16) & 0xff);
    text[nlen + 8] = (u8)((stamp >> 24) & 0xff);
    memcpy(text + text_len - flen, fdata, flen);
    free(fdata);

    /* =====================================================================
     * The PACK side's context layer.  MEASURED sites, same
     * flat image as the block header above:
     *   0x4810 `cmp [0xd410],0` / 0x4817 `jne` / 0x4819 `or byte [ebp-3],0x80`
     *          -- the header is 7 bytes with bit 7 CLEAR when the context file
     *          was read (the flag at 0xd410 is 1), 3 bytes with bit 7 SET
     *          otherwise;
     *   0x4844..0x4850 `push [0xd358] / lea eax,[ebp-4] / push eax / push 3 /
     *          call 0x3538` -- write the 3-byte header;
     *   0x4855 `cmp [0xd410],0` / 0x485c `je` / 0x485e `push [0xd358] /
     *          0x4864 push 0xd418 / 0x4869 mov eax,4 / call 0x3538` -- write the
     *          4-byte tag cell after the header;
     *   0x566f the pack-time read that fills that tag cell (`push [0xd4d0] /
     *          0x5680 call 0x3502 / 0x5688 push 0xd418 / push 4 / 0x568f
     *          call 0x351b`), and 0x5694 `cmp eax,-1` -> the flag at 0x5699 /
     *          0x56a5.
     * The two answers are INDEPENDENT, and that is what makes cells C1 and C6
     * possible: a file that is there but is not a container still yields the
     * tag (C1: bit 7 clear, no priming), while a file that is ABSENT yields no
     * tag (C6: bit 7 set, the PLAIN archive) and is CREATED by the renewal.
     * The renewal is keyed on the NAME, not on the file (`cmp dword [0xd4d0],0`
     * at 0x8226, `call 0x6c0b`), and on this rung the message is DS:0xc898
     * "Context is saved.", printed by the writer at 0x6f15.
     * ===================================================================== */
    int ctx_file_present = 0, ctx_primed = 0;
    u8 *cont = NULL; u32 contlen = 0;
    u32 tag[4] = { 0, 0, 0, 0 };
    if (g200_ctx_path) {
        u32 i;
        cont = slurp(g200_ctx_path, &contlen);
        acb200_ctx_start(1);                     /* the session direction, encode */
        if (cont) {
            ctx_file_present = 1;
            for (i = 0; i < 4u; i++) tag[i] = (i < contlen) ? cont[i] : 0u;
            ctx_primed = acb200_ctx_load(cont, contlen);
        }
    }

    clock_t c0 = clock();
    banner();

    printf("Compress ( %s ) :\r\r\n", acb200_mode_word(fmt));
    printf("%s  Data size= %-10u\r\r\n", file_in, text_len);

    /* encode = ONE driver call over the whole model text.  With a context the
     * session is the container-primed one: acb200_ctx_member() runs the reader
     * prologue, the carry (only when the container parsed) and the session with
     * its init skipped -- the native's order.  A context file that is NOT a
     * container runs the FULL init, so C1's payload is P0's. */
    u32 plen; u8 *payload;
    if (g200_ctx_path) {
        payload = acb200_ctx_member(1, text, text_len, text_len, ctx_primed, &plen);
    } else {
        payload = acb200_core_encode_stream_at(text, text_len, 0, &plen);
    }
    if (!payload) { free(text); if (cont) free(cont); printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u32 hdr = ctx_file_present ? 7u : 3u;
    u8 *arch = malloc(hdr + plen);

    arch[0] = (u8)(cat_len & 0xff);
    arch[1] = (u8)(((cat_len >> 8) & 0x7fu) | (ctx_file_present ? 0x00u : 0x80u));
    arch[2] = (u8)((fmt << 3) | ((cat_len >> 15) & 7u));
    if (ctx_file_present) {
        arch[3] = (u8)tag[0]; arch[4] = (u8)tag[1];
        arch[5] = (u8)tag[2]; arch[6] = (u8)tag[3];
    }
    memcpy(arch + hdr, payload, plen);
    int rc = acb200_write_archive(arch_out, arch, hdr + plen, volume_kb);
    free(arch); free(text); if (cont) free(cont);
    if (rc == ACB200_VOL_LIMIT) return 1;      /* message already on stdout */
    if (rc) {
        printf("Disk full!\r\r\nProcess aborted\r\r\n");
        return 1;
    }

    u32 dsize = text_len;
    /* 2.00c added a bpc field: "Ratio = N% or X.XXXXX bpc".  The bit count
     * is NOT derivable from the byte length - across the 19 logc captures
     * (plen*8 - bpc*dsize) is 1..6, i.e. it is the coder's real flushed bit
     * count, so the engine must report it. */
    u32 bits = acb200_core_last_bits();

    u32 rdiv = (8u * dsize) / 100u;
    u32 bpc5 = dsize ? (u32)((((uint64_t)bits) * 100000u) / dsize) : 0u;
    printf("Code size= %u  Ratio = %u%% or %u.%05u bpc  Time = %u sec.            \r\r\n",
           plen, rdiv ? (int)(bits / rdiv) : 0,
           bpc5 / 100000u, bpc5 % 100000u,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));

    /* THE RENEWAL, after the ratio line -- keyed on the context NAME
     * (`cmp dword [0xd4d0],0` at 0x8226), never on the file: a name whose file
     * is absent is CREATED by the writer's own create-for-write (the capture's
     * C6).  A Read_Only container suppresses it SILENTLY, because the ban the
     * ladder measures is the failure of the OPEN, not a test of an attribute
     * (acb200_ctx_renew_file() returns 0 without printing). */
    if (g200_ctx_path) acb200_ctx_renew_file(g200_ctx_path);
    return rc;
}

/* -- l: list --------------------------------------------------------------- */

/* role: (unlisted) cli 200c gate - the version gate: accept iff (byte2 >> 3) is in {0,1,2}; 0 = the native rejection message
 * interface: verb = the command letter being gated [in]; hdr2 = archive header byte 2 [in];
 *            fmt_out = out slot for the format code decoded as hdr2 >> 3 [out]; returns 1 when the
 *            format is 0, 1 or 2 (accepted, and the cells are published), 0 when it is above 2
 *            (rejected). */
static int acb200_gate(const char *verb, u8 hdr2, u32 *fmt_out) {
    u32 fmt = (u32)(hdr2 >> 3);
    *fmt_out = fmt;
    if (fmt > 2u) return 0;            /* 0,1,2 accepted; 3..31 rejected */

    acb200_gate_seed(fmt);
    acb200_cell_probe("gate", verb, fmt, acb200_mode_word(fmt));
    return 1;
}

/* role: (unlisted) cli field - print one catalogue string field with the native's LF expansion
 * interface: s = NUL-terminated catalogue field (the accumulated prefix OR the member name) [in];
 *            returns nothing.  EVERY 0x0A byte in either field is emitted as the three-byte
 *            sequence CR CR LF, which is what the native's capture holds -- measured, not
 *            assumed: on B01 the prefix carries 7 such bytes and the name 6, and the capture
 *            has exactly 2*13 MORE 0x0D than the port and the SAME number of 0x0A (664/664);
 *            on byte_03 it is 13 + 9 = 22 and +44 / 5349-5349.  A decode-side explanation is
 *            refuted by the `Total`: byte_03's `750665728 bytes ( 5322 file(s) )` is reproduced
 *            EXACTLY, and a 13-byte insert would shift every later record boundary.  Invisible
 *            on every green cell -- no corpus member name holds a control byte. */
static void acb200_print_field(const char *s) {
    for (; *s; s++) {
        if ((unsigned char)*s == 0x0A) fputs("\r\r\n", stdout);
        else putchar((unsigned char)*s);
    }
}

/* role: (unlisted) cli l - list: gate, decode the catalogue, print one line per record plus the 2.00c footer
 * interface: arch_in = archive path [in]; returns 1 on success; prints the catalogue record
 *            names. */
static int cmd_l(const char *arch_in) {
    u32 alen; u8 *arch = slurp_archive(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();
        return 1;
    }

    /* the reading prologue -- the "Required" pair for a context
     * archive with no context name, then the flag and the notice (0x5fb1..0x6007).
     * The notice precedes the version gate here, which is what this rung
     * MEASURES (v123c could not: every v123c context cell carried an accepted fmt). */
    int flag = 0;
    if (!acb200_ctx_read_prologue(arch, &flag)) { free(arch); return 1; }

    u32 fmt;
    if (!acb200_gate("l", arch[2], &fmt)) {
        printf("For decompressing use ACB 1.%02d.\r\r\n", fmt);
        printf("Process aborted\r\r\n");
        free(arch);
        return 1;
    }
    u32 packed_geometry = acb200_header_geometry(arch[0], arch[1], arch[2]); /* 19-bit geometry, all of it */

    /* ALL 19 BITS ARE THE CATALOGUE LENGTH.  The mask `V & 32767` contradicted
     * this file's own header (rule 3: the geometry carries the low bits of byte
     * 2 and must be kept whole) and was invisible on every green cell, because
     * for a well-formed archive (cat_len <= 32767) byte 2's low three bits are
     * zero and V == V & 32767 exactly.  It is visible only on the OPEN GEOMV
     * class (`b2 & 7 != 0`, the version-gate `B*` cells), where the native decodes
 * the FULL V bytes: measured, the port printed ONE record (195 B)
     * where the native prints 646 (B01) .. 5322 (byte_03) records.  With the
     * full V the port reproduces the native's record COUNT and its `Total` on
     * byte_03 exactly (5322 files, 750665728 bytes) and the count on B01 (646);
     * the remaining differences are inside decoded NAME text (see below). */
    u32 cat_len = packed_geometry;
    const u8 *payload = arch + 3; u32 plen = alen - 3;

    /* THE CONTEXT FILE IS OPENED ON THIS VERB **ONLY** FOR A CONTEXT ARCHIVE
     * (the 0x60cf block is gated on the flag), so a plain archive with a
     * context name never touches it -- cell D13, which prints nothing about a
     * context at all.  When it IS opened, a failed 4-byte read is the Invalid
     * pair (0x60d8) and the tag mismatch is checked by the shared key reader
     * 0x3f1a (0x3f68 `cmp eax,[0xd41c]`, count 2 -- one per reading verb).  The
     * capture has no `l`-with-a-mismatched-context cell; the port claims the
     * same behaviour the earlier rung claims (the comparator is the SAME key
     * reader) and flags the path on stderr. */
    int ctx_mode = flag;
    u8 *cont = NULL; u32 contlen = 0;
    if (ctx_mode) {
        u32 ctag = 0, atag = 0;
        if (!acb200_ctx_stage_tag(&cont, &contlen, &ctag)) {
            acb200_ctx_invalid();                 /* 0x60d8 */
            free(arch);
            return 1;
        }
        if (!acb200_ctx_tag(arch, alen, &atag) || atag != ctag) {
            fprintf(stderr, "acb200: `l` on a context archive whose tag differs from the "
                            "context's -- UNMEASURED path (the capture has no such cell; "
                            "the comparator is the shared key reader 0x3f1a); no native "
                            "line is claimed for it\n");
            acb200_ctx_invalid();
            free(cont); free(arch);
            return 1;
        }
    }

    u32 n1;
    acb200_core_reset_first_call();

    u8 *cat;
    if (!ctx_mode) {
        cat = acb200_core_decode_stream_at(payload, plen, packed_geometry, 0, &n1);
    } else {
        /* ---- `l` with a context is ONE session whose argument is
         * the CATALOGUE LENGTH -- a FIRST pass, which is why the capture's D8
         * prints no " Data size=" and renews nothing: the session's own print
         * (0x7c7a) and the renewal are gated on flags this pass does not set.
         * A container the reader refuses takes the FRESH fallback with the
         * payload at offset 7 -- the capture's D8 staged context is the pristine
         * 6605-byte file, which parses as no container and yields the plain walk. */
        payload = arch + 7; plen = alen - 7u;
        if (acb200_ctx_load(cont, contlen)) {
            acb200_ctx_begin(0, payload, plen);
            acb200_ctx_carry(cat_len, 1 /* a first pass: the reader's 0x100 margin */);
            cat = acb200_ctx_run(cat_len, 1, &n1);
        } else {
            acb200_core_reset_first_call();
            cat = acb200_core_decode_stream_at(payload, plen, cat_len, 0, &n1);
        }
    }

    if (!cat || n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }
    /* 2.00c records: [0][full DOS name][0][size dword][P:4 LE32] -> len+9 */
    u32 pos = 0;
    int first = 1;
    u32 total_size = 0, nfiles = 0;
    char disp[1024];
    lc_ext_name(disp, sizeof disp, arch_in);
    printf("Contents of archive  %s:\r\r\n", disp);
    printf("Size        Date    Time   Attr  Name\r\r\n");
    printf("bytes     mm:dd:yy  hh:mm  ahrs\r\r\n\r\r\n");

    /* The WALK is bounded by the DECODED length `n1`, not by the declared
     * `cat_len`: the reader decodes cat_len + 0x100 bytes (measured: B01
     * n1 = 33040 = 32784 + 256) and the native prints the record that
     * STRADDLES cat_len, then stops.  The bound is invisible on well-formed
     * archives -- their records sum to cat_len exactly, so the last record
     * ends on the boundary and the stop fires there (byte-08: 1 record;
     * M2: 2) -- and it is what produces the native's extra FINAL record on
     * the GEOMV class (646 vs the pre-fix 645 on B01, 5322 vs 5321 on
     * byte_03; that record is zero-sized, which is why the 645-record Total
     * already equalled the native's 646-record Total). */
    u32 walk_len = n1;
    while (pos + 1 < walk_len) {

        const char *fmask = (const char *)cat + pos;
        size_t mlen = 0;
        while (pos + mlen < walk_len && cat[pos + mlen] != 0x00) mlen++;
        if (pos + mlen >= walk_len) break;
        const char *fname = (const char *)cat + pos + mlen + 1;
        size_t nlen = 0;
        while ((u32)(pos + mlen + 1 + nlen) < walk_len
               && cat[pos + mlen + 1 + nlen] != 0x00) nlen++;
        if ((u32)(pos + mlen + 1 + nlen) >= walk_len) break;
        u32 name_off = (u32)(mlen + 1);
        u32 rec_len = (u32)mlen + (u32)nlen + 9;
        if (pos + rec_len > walk_len) break;

        /* 26-bit member size: LE24 in the record, top two bits in stamp
         * 30..31 (the shared evidence block is in acb_scan_build_text()). */
        u32 fsize = ((u32)cat[pos + name_off + nlen + 1])
                  | ((u32)cat[pos + name_off + nlen + 2] << 8)
                  | ((u32)cat[pos + name_off + nlen + 3] << 16);
        u32 stamp = ((u32)cat[pos + name_off + nlen + 4])
                  | ((u32)cat[pos + name_off + nlen + 5] <<  8)
                  | ((u32)cat[pos + name_off + nlen + 6] << 16)
                  | ((u32)cat[pos + name_off + nlen + 7] << 24);
        u16 dos_date, dos_time;
        unpack_200_stamp(stamp, &dos_date, &dos_time);

        /* Convert DOS date to mm:dd:yy */
        u8 d_day  = dos_date & 0x1f;
        u8 d_mon  = (dos_date >> 5) & 0x0f;

        u8 d_year = ((dos_date >> 9) & 0x7f) + 80;   /* year - 1900, printed as-is */
        /* Convert DOS time to hh:mm */
        u8 t_hour = (dos_time >> 11) & 0x1f;
        u8 t_min  = (dos_time >> 5) & 0x3f;

        char abuf[5];
        abuf[0] = (stamp & 0x8u) ? 'a' : '.';
        abuf[1] = (stamp & 0x2u) ? 'h' : '.';
        abuf[2] = (stamp & 0x1u) ? 'r' : '.';
        abuf[3] = (stamp & 0x4u) ? 's' : '.';
        abuf[4] = 0;

        (void)first;
        /* Byte-verified record format (ref logl/ABN.LST):
         *   %-10u%02u:%02u:%02u  %02u:%02u  a...  NAME */

        /* The printed size is the FULL 26-bit member size: the record's low
         * 24 bits plus stamp bits 30..31 in the top byte.
         *     size = size24 | ((stamp >> 30) << 24)
         * MEASURED on B01's six consecutive records (native top byte
         * 2,0,2,3,0,3 == stamp >> 30, and the native's own `Total ...
         * 784092867 bytes` equals the exact sum) and confirmed as a SIZE, not
         * an internal-flags byte, by the native asl16 round trip: stamp bit 30
         * = 1 there, the native restores all 19 071 328 bytes byte-for-byte and
         * prints `Data size= 19 071 346` (acb_scan_build_text() carries the
         * evidence block).  All corpus and probe stamps with bits 30..31 == 0
         * are unchanged by the high bits, which is why every green cell is
         * blind to them. */
        u32 fsize_pr = fsize | ((stamp >> 30) << 24);
        printf("%-10u%02u:%02u:%02u  %02u:%02u  %s  ",
               fsize_pr, d_mon, d_day, d_year, t_hour, t_min, abuf);
        if (mlen) { acb200_print_field(fmask); putchar('\\'); }
        acb200_print_field(fname);
        fputs("\r\r\n", stdout);
        total_size += fsize_pr;
        nfiles++;
        first = 0;
        pos += rec_len;
        /* The native stops AFTER printing the record that reaches the declared
         * catalogue end (see the walk note above). */
        if (pos >= cat_len) break;
    }
    /* 2.00c footer gained the file count (logl/M2.LST):
     *   Total ... 8601 bytes ( 2 file(s) ) */
    printf("\r\r\nTotal ... %u bytes ( %u file(s) )\r\r\n", total_size, nfiles);
    (void)packed_geometry;
    free(cont); free(arch);

    return 0;
}

/* -- r: restore ------------------------------------------------------------ */

/* role: (unlisted) cli r - create every directory level of a / path
 * interface: path = the destination path, each of whose levels is created [in]; returns nothing. */
static void acb200_mkpath(const char *path) {
    char tmp[1024];
    size_t n = strlen(path);
    if (n == 0 || n >= sizeof tmp) return;
    memcpy(tmp, path, n + 1);
    for (size_t i = 1; i <= n; i++) {
        if (tmp[i] != '/' && tmp[i] != 0) continue;
        char save = tmp[i];
        tmp[i] = 0;
        mkdir(tmp, 0777);
        tmp[i] = save;
    }
}

#define ACB200_MIN_REC_LEN 9u

struct acb200_rec {
    const char *sub;    /* FIELD 0: accumulated sub-directory path, "" at top */
    const char *name;   /* NUL-terminated, points into the decoded catalogue */
    u32 size;           /* 26-bit member size: LE24 in the record + stamp bits 30..31 */
    u32 stamp;          /* 4-byte LE packed 2.00c stamp */
};

/* role: (unlisted) cli r - restore: gate, decode catalogue + data, slice per record by size, restore each mtime from its stamp
 * interface: arch_in = archive path [in]; outdir = restore directory [in]; returns 1 on
 *            success; every catalogue member is written into outdir. */
static int cmd_r(const char *arch_in, const char *outdir) {
    char disp[1024];
    strip_ext(disp, sizeof disp, arch_in);
    acb200_mkpath(outdir);
    u32 alen; u8 *arch = slurp_archive(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();
        return 1;
    }
    /* THE READING PROLOGUE (0x5140..0x51a0) -- the "Required"
     * pair for a context archive with NO context name, the flag and the notice.
     * It precedes the version gate and the banner; cells D6/D9 abort here. */
    int flag = 0;
    if (!acb200_ctx_read_prologue(arch, &flag)) { free(arch); return 1; }

    u32 fmt;
    if (!acb200_gate("r", arch[2], &fmt)) {
        printf("For decompressing use ACB 1.%02d.\r\r\n", fmt);
        printf("Process aborted\r\r\n");
        free(arch);
        return 1;
    }

    u32 packed_geometry = acb200_header_geometry(arch[0], arch[1], arch[2]); /* 19-bit geometry, all of it */

  /* ALL 19 BITS, the SAME rule the `l` path carries.  The mask `V & 32767`
     * contradicts this function's OWN comment a
     * few lines below -- "the catalogue -- the session 0x7c67 is entered with
     * esi = V (the call at 0x5bf6)" -- and the code already DECODES with V
     * (`acb200_core_decode_stream_at(payload, plen, V, ...)`), so on a member
     * with `b2 & 7 != 0` the mask decodes the whole catalogue and then walks a
     * 16-byte prefix of it.  Invisible on every green cell: `b2 & 7 == 0`
     * there, hence V == V & 32767 identically.  No `r` capture exists for the
     * GEOMV class, so this arm stays UNMEASURED -- it is the same algebraic
     * no-op and the same header rule, not a new claim. */
    u32 cat_len = packed_geometry;

    /* THE BANNER IS UNCONDITIONAL ON THIS VERB and sits at 0x5b37, i.e. right
     * after the header open + prologue + gate returned and BEFORE the name block
     * (0x5b70).  The capture measures it in both worlds -- D1 (notice, banner,
     * Decompress) and D7 (banner, Decompress) -- so it is neither gated on the
     * flag nor on the name. */
    banner();

    /* THE `r`-ONLY NAME BLOCK (0x5b70..0x5bcf), gated on the NAME ALONE
     * (0x5b77 `je 0x5bcf`).  Its two tests are INDEPENDENT: the open/read answer
     * (0x5b95 `cmp eax,-1`) and the flag (0x5b9a / 0x5bb0). */
    u8 *cont = NULL; u32 contlen = 0;
    if (g200_ctx_path) {
        u32 ctag = 0, atag = 0;
        if (!acb200_ctx_stage_tag(&cont, &contlen, &ctag)) {  /* 0x5b95 `jne` not taken */
            if (flag) {
                acb200_ctx_invalid();                   /* 0x5ba3 (Invalid) + abort */
                free(cont); free(arch);
                return 1;
            }
            /* flag == 0: 0x5bc9 closes and CONTINUES.  UNMEASURED -- no capture
             * cell stages a missing context for a plain archive; loud on stderr,
             * no native line claimed. */
            fprintf(stderr, "acb200: `r` on a PLAIN archive whose named context "
                            "file could not be read -- UNMEASURED path (0x5bc9, "
                            "close and continue); no native line is claimed for it\n");
        } else if (!flag) {
            acb200_ctx_plain_ctx_message();             /* 0x5bb9, cell D14 */
            free(cont); free(arch);
            return 1;
        } else if (!acb200_ctx_tag(arch, alen, &atag) || atag != ctag) {
            /* THE TAG CHECK: the archive's own 4-byte tag (header offset 3) vs the
             * context file's first four bytes.  It is the shared key reader
             * 0x3f1a (`cmp eax,[0xd41c]` at 0x3f68, mismatch -> 0xc234 Invalid +
             * abort), so it serves BOTH reading verbs.  Cells D5 / D12. */
            acb200_ctx_invalid();
            free(cont); free(arch);
            return 1;
        }
    }

    /* THE PAYLOAD FOLLOWS A 7-BYTE HEADER (3 + the 4-byte tag) ON A CONTEXT
     * ARCHIVE and 3 bytes otherwise (the flag at 0xd410 is the header length the
     * file reader used). */
    if (flag && alen < 7u) { free(cont); free(arch); archive_error(); return 1; }
    const u8 *payload = arch + (flag ? 7u : 3u);
    u32 plen = alen - (flag ? 7u : 3u);

    /* THE CONTAINER IS READ ONCE (the reader 0x6f28, called at 0x7ccf); the
     * reader's answer selects the carried session (the init skipped) or the full
     * init. */
    int chained = (cont != NULL) && acb200_ctx_load(cont, contlen);

    /* =====================================================================
     * THE TWO DECODE PASSES, each with the size the native computes for it:
     *   catalogue -- the session 0x7c67 is entered with esi = V (the call at
     *                0x5bf6).
     *   data      -- the helper 0x4fb3 with argument 1 (the call at 0x5c19)
     *                returns the file size plus the summed per-record sizes,
     *                i.e. cat_len + sum(sizes) = data_size, and THAT is the
     *                session's argument for the second pass.  The session prints
     *                ` Data size= %-10u` at 0x7c7a under `cmp [0xc148],0`
     *                ("a catalogue is parsed"), which is why the capture's Data
     *                size line is the TOTAL and is emitted on `r` only.
     * A container the reader ACCEPTS is carried into BOTH passes (the native
     * calls 0x6f28 each time -- the catalogue pass clears the model); one it
     * REFUSES leaves the full init, which is why D1's pristine stage walks plain.
     * ===================================================================== */
    u32 n1;
    u8 *cat;
    if (flag && chained) {
        acb200_ctx_begin(0, payload, plen);
        acb200_ctx_carry(cat_len, 1 /* a first pass: the reader's 0x100 margin */);
        cat = acb200_ctx_run(cat_len, 1, &n1);
    } else {
        acb200_core_reset_first_call();
        cat = acb200_core_decode_stream_at(payload, plen, packed_geometry, 0, &n1);
    }

    if (!cat || n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }

    /* WALK EVERY RECORD TO THE END OF THE CATALOGUE.
     * 2.00c record: [field0:mlen][0][name:nlen][0][size:3 LE][stamp:4 LE],
     * rec_len = mlen + nlen + 9.  Every scan is bounded by cat_len, not by the
     * over-decoded V-byte buffer, so a truncated record is a shape error instead
     * of a read past the catalogue. */
    u32 rec_max = cat_len / ACB200_MIN_REC_LEN + 1u;
    struct acb200_rec *rec = (struct acb200_rec *)malloc((size_t)rec_max * sizeof *rec);
    if (!rec) { free(cat); archive_error(); free(arch); return 1; }
    u32 nrec = 0, sum_sizes = 0, pos = 0;
    int shape_err = 0;
    while (pos < cat_len) {
        /* FIELD 0 FIRST: the accumulated sub-directory path, "" at the top
         * level, NOT a mask (see cmd_l at the same two-string shape). */
        const char *fmask = (const char *)cat + pos;
        const char *mend = memchr(fmask, 0, cat_len - pos);
        if (!mend) { shape_err = 1; break; }
        size_t mlen = (size_t)(mend - fmask);
        const char *nm = mend + 1;
        u32 room = cat_len - pos - (u32)mlen - 1;   /* bytes left for the name */
        if (room == 0 || memchr(nm, 0, room) == NULL) { shape_err = 1; break; }
        size_t nlen = strlen(nm);
        u32 rec_len = (u32)mlen + (u32)nlen + 9;
        if (rec_len > cat_len - pos) { shape_err = 1; break; }
        if (nrec >= rec_max) { shape_err = 1; break; }
        const u8 *r = cat + pos + mlen + nlen + 2;
        rec[nrec].sub   = fmask;
        rec[nrec].name  = nm;
        /* 26-bit member size: the low 24 bits in the record, the top two in
         * stamp bits 30..31 (the shared evidence block is in
         * acb_scan_build_text()).  A 24-bit-only read truncates the
         * six >= 16 MiB corpus members. */
        rec[nrec].stamp = (u32)r[3] | ((u32)r[4] << 8)
                        | ((u32)r[5] << 16) | ((u32)r[6] << 24);
        rec[nrec].size  = (u32)r[0] | ((u32)r[1] << 8) | ((u32)r[2] << 16)
                        | ((rec[nrec].stamp >> 30) << 24);
        nrec++;
        sum_sizes += rec[nrec - 1].size;
        pos += rec_len;
    }
    /* The catalogue must be consumed EXACTLY: a leftover byte means the record
     * walk and the header disagree, and sum(sizes) would then be wrong.
     * THE STDOUT HERE IS `archive_error()`, i.e. the native's own message,
     * and the reason goes to stderr only.
     * A shape error has no counterpart in the native -- the native never walks
     * the catalogue as a text structure on `r`, the per-record sink is called by
     * the engine -- so there is nothing to be byte-exact against, and the only
     * thing that can be checked is that stdout is unchanged on any
     * failure input.  (v123c_acb prints "catalog shape mismatch"
     * on stderr alone; that difference is left alone here on purpose: no 2.00c
     * oracle exists for a malformed catalogue, and inventing one text is worse
     * than keeping the native's text.) */
    if (shape_err || nrec == 0 || pos != cat_len) {
        fprintf(stderr, "catalog shape mismatch (pos=%u cat_len=%u nrec=%u)\n",
                pos, cat_len, nrec);
        free(rec); free(cat); free(cont); archive_error(); free(arch); return 1;
    }

    u32 data_size = cat_len + sum_sizes;

    clock_t c0 = clock();
    /* The DECODE mode word comes from the ARCHIVE, not from the command line
     * (logr/F_ABN.LOG prints FAST_mode for a b2=0x00 archive).  The banner was
     * already printed above (0x5b37 is before this line). */
    printf("Decompress ( %s ) :  %s\r\r\n", acb200_mode_word(fmt), disp);
    printf(" Data size= %-10u\r\r\n", data_size);

    u32 n2;
    u8 *txt;
    if (flag && chained) {
        /* THE READER RUNS AGAIN (0x7ccf): the catalogue pass cleared the model,
         * so the container is re-loaded and the DATA is the member.  Its session
         * size argument is the total, which is exactly what the capture's
         * ` Data size=` reports. */
        if (!acb200_ctx_load(cont, contlen)) {
            free(rec); free(cat); free(cont); archive_error(); free(arch); return 1;
        }
        txt = acb200_ctx_member(0, payload, plen, data_size, 1, &n2);
    } else {
        /* 2.00c runs ONE engine decode per member, so every port decode call must
         * start from the fresh-process state: the data decode below is a new call
         * and needs its own reset. */
        acb200_core_reset_first_call();
        txt = acb200_core_decode_stream_at(payload, plen, data_size, 0, &n2);
    }
    if (!txt || n2 < data_size) {
        fprintf(stderr, "data decode short %u<%u\n", n2, data_size);
        free(txt); free(rec); free(cat); free(cont); free(arch); return 1;
    }

    /* Slice the payload per record, IN RECORD ORDER, starting at cat_len -- the
     * catalogue is the first cat_len bytes of the decoded model text and the
     * member payloads follow it.  Starting at H = len(name)+9, the
     * FIRST record's own length, is inside the catalogue: on the 4-member flat
     * fixture that writes 45 bytes of catalogue tail followed by the first 555 bytes
     * of the first payload (measured `cmp -l` = 45 differing bytes on C1.BIN, and
     * 32 on the 3-member tree).  The per-record size also bounds the slice, so a
     * catalogue whose sizes overrun the payload is a shape error, not a read past
     * the buffer. */
    int rc = 0;
    u32 off = cat_len;
    for (u32 i = 0; i < nrec && rc == 0; i++) {
        char outpath[1024], dirbuf[1024], subbuf[1024];

        size_t sl = 0;
        for (const char *q = rec[i].sub; *q && sl + 1 < sizeof subbuf; q++)
            subbuf[sl++] = (*q == '\\') ? '/' : *q;
        subbuf[sl] = 0;
        if (sl) {
            snprintf(dirbuf, sizeof dirbuf, "%s/%s", outdir, subbuf);
            acb200_mkpath(dirbuf);
        } else {
            snprintf(dirbuf, sizeof dirbuf, "%s", outdir);
        }
        snprintf(outpath, sizeof outpath, "%s/%s", dirbuf, rec[i].name);
        if (rec[i].size > data_size - off) {
            fprintf(stderr, "record %u overruns payload (%u+%u>%u)\n",
                    i, off, rec[i].size, data_size);
            rc = 1;
            break;
        }
        rc = dump(outpath, txt + off, rec[i].size);
        /* Restore mtime from THIS record's own catalogue stamp */
        if (rc == 0) {
            u16 cat_date, cat_time;
            unpack_200_stamp(rec[i].stamp, &cat_date, &cat_time);
            time_t restored_time = dos_to_time(cat_date, cat_time);
            if (restored_time != (time_t)-1) {
                apply_mtime(outpath, restored_time);
            }
        }
        off += rec[i].size;
    }
    if (off != data_size) {
        fprintf(stderr, "record offsets do not tile data_size (%u!=%u)\n",
                off, data_size);
        rc = 1;
    }

    free(txt); free(rec); free(cat);

    printf(" Time = %u sec.            \r\r\n", (unsigned)((clock() - c0) / CLOCKS_PER_SEC));

    /* THE RENEWAL, after the Time line (cells D1..D4 / D10 / D11).  It is keyed
     * on the context NAME, never on the file, and a Read_Only container simply
     * makes acb200_ctx_renew_file() fail SILENTLY -- the writer's
     * create-for-write is the native's AH=3Ch and its failure is not printed --
     * which is D10's measured shape: files restored, no line, container
     * untouched.  The two refusal cells (D5/D12) and the plain+name cell (D14)
     * returned before the decode, so they never reach it. */
    if (g200_ctx_path) acb200_ctx_renew_file(g200_ctx_path);
    free(cont); free(arch);
    return rc;
}

/* -- entry point: argv dispatch (cli) -------------------------------------- */
/* role: (unlisted) cli entry - argv dispatch: SELFTEST hook, key parse, then b/B/u, l, r, c, p, d or HELP
 * interface: argc = argument count [in]; argv = argument vector [in]; returns the process
 *            exit code; dispatches the b/r/l arm or the sink. */
int main(int argc, char **argv) {
    /* Inert unless the environment asks for it -- see the block header. */
    { const char *st = getenv("ACB_SELFTEST_CRC");
      if (st && *st == '1') acb200_crc_selftest(); }
    if (argc < 3) {

        acb200_help();
        return ACB_SINK_RC;
    }
  /* MEASURED (the native empty-argv captures): a ZERO-LENGTH argv[2]
     * takes the SAME console sink as `argc < 3` -- the whole USAGE text and the
     * sink's status, not `Nothing do`.  The native's dispatcher parses argv[2]
     * into a DOS file spec and falls through to the usage text when the result
     * is empty (the 1.08b twin's own comment; the test is modelled here only in
     * its empty-string half, which is the half the oracle measures).
     *
     * `argv[2] == ""` IS a reachable state on THIS rung, and the DOS side is
     * measured rather than assumed: COMMAND.COM passes the quotes through
     * (PSP tail for `ACB.EXE b ""` is `20 62 20 22 22 20`, printed by the
     * committed 123-byte TAIL.COM), and the C run-time then STRIPS the quotes
     * and KEEPS the empty token -- the oracle shows `l "<name>"` == `l <name>`
     * byte-for-byte and a quoted `b` name producing the identical archive, and
     * `b "" C:\IN2.TXT` still sinking (an empty token DROPPED by the run-time
     * would make argc 3 and print `Nothing do` instead).  A port that drops the
     * empty token prints `Nothing do` / `Error archive file` on all four empty
     * forms, while the native prints this sink.
     *
     * Placed BEFORE the `"` split because the split is a no-op on an empty
     * string (the native's split scans from len-1 down to 1). */
    if (argv[2][0] == 0) {
        acb200_help();
        return ACB_SINK_RC;
    }

    /* At 0x5318, the USAGE-line `archive_name"context_name` form,
     * split out of argv[2] BEFORE the key parse -- the native's single call
     * site (0x5381), and argv[2] is mutated in place there.  The split runs for
     * EVERY verb, as the native's does, because it sits in the dispatcher; but
     * only the b/r/l arms consult g200_ctx_path, so `c`, `p` and `d` take
     * their own path (an argv[2] carrying a `"` is truncated for them
     * too -- a shape no capture cell exercises, and one this port does not
     * claim: it is UNMEASURED). */
    acb200_ctx_arg_split(argv[2]);

    struct acb_key k;
    if (!acb200_parse_key(argv[1], &k)) {

        acb200_help();
        return ACB_SINK_RC;
    }

    acb200_core_set_progress(1);
    /* 2.00c: the COMMAND CHARACTER selects the archive format, not just the
     * verb -- 'B' FAST, 'u'/'U' MAX, everything else NORMAL -- resolved by
     * acb200_format_of_cmd.  k.verb is the verb as it stands after the
     * native's own normalisation, so `u` and `U` arrive here as 'B'. */
    if (k.verb == 'B') {
        if (argc < 4) {

            printf("Nothing do\r\r\n");
            return 0;
        }
        acb200_warn_key_features(&k);
        acb_scan_attr = (u32)(k.no_recurse ? 0x27u : 0x37u);

    /* `b arc a1 a2 ...` - the native composes EVERY
         * filespec into one archive (measured on this rung: three
         * records, `Data size= 32085`).  `main` hands every filespec to
         * cmd_b, so the seven committed multi/ cells are
         * driven from the CLI. */
        if (argc > 4)
            return cmd_b_multi(argv[2], &argv[3], argc - 3, argv[1][0], k.volume_kb);

        return cmd_b(argv[2], argv[3], argv[1][0], k.volume_kb);
    }
    if (k.verb == 'L') {
        acb200_core_set_progress(0);
        return cmd_l(argv[2]);
    }
    if (k.verb == 'R') return cmd_r(argv[2], argc >= 4 ? argv[3] : ".");
    if (k.verb == 'C') return acb200_ep_branches("ACB Correct running...",
        "the Reed-Solomon/CRC .acp container is not transcribed, so the archive "
        "was neither read nor corrected");
    if (k.verb == 'P') return acb200_cmd_p(argv[2], k.psw, k.psw_len);
    if (k.verb == 'D') return acb200_ep_branches("ACB Deprotect running...",
        "the Reed-Solomon/CRC .acp container is not transcribed, so no .acp was "
        "read and no .acb was written");
    acb200_help();
    return ACB_SINK_RC;
}
