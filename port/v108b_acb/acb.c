/* acb.c - CLI wrapper for ac_core.c (ACB 1.08b byte-exact port), v108b CLI.
 * Rank v108b = ACB 1.08b; ancestor rank v102c = ACB 1.02c (port/v102c_acb/ALGORITHM.md).
 * Delta from v102c (port/v108b_acb/ENGINE_MAP_108b.{md,tsv}):
 *   version gate 1->8: byte2>>3 == 8 strict, both sites;
 *     reject literal "For decompressing use ACB 1.0%d." (period, no '?' -
 *     the 1.08 marketing form).
 *   header byte2 = 0x40 (8<<3); own archives write 0x40 on all 11 corpus.
 *   catalog record widened 12B -> 16B: cat_len = len(name)+9; the extra
 *     4 bytes are the packed stamp (date/time + attr, 1.13b-class packing;
 *     the date/time fields are present FROM 1.08b on).
 *   COMP console split: "Compress :  " CRLF, then "<name>  Data size= %-10u"
 *     CRLF, then "Code size= ..." CRLF (the name moved to its own line -
 *   measured, the native 1.08b ABN capture).
 *   banner line 2: "ACB 1.08b ... 6.30.1995".
 *   era verb set b bf bN r l p c d - no B/u (no FAST/MAX); DPE verbs
 *     p[PSW]/c[PSW]/d[PSW] are implemented.  `p` is FULLY TRANSCRIBED from the 1.08b DPE
 *   oracle (the native 1.08b `.acp` captures): banner + both FEC numbers byte for
 *     byte, the missing-archive body, the `.acp` size on stderr, then the
 *     codeword itself (0x6e1a/0x6f5d/0x7130/0x716b) written under the .ACP
 *     name with the .acb renamed away, as the native does.  The READER side
 *     of that codeword (0x6fd7/0x72b5/0x72f6) is wired into `c`/`d` and into
 *     the protected `l`/`r` path, so `c`/`d`/`rPSW`/`lPSW` read an `.acp`
 *     back byte-exactly.
 *   TC-mode "archive\"context" parse threaded into b/r/l (taught channel,
 *     added 1.08a; the 1.08b changelog bugfix is the TC bug - not
 *     exercised by the 11-file non-TC corpus).
 *
 * Commands (mirror ACB 1.08b argv dispatch):
 *   acb b [ARCH"CTX] FILE  compress FILE into ARCH (catalog name =
 *                     basename(FILE)); TC context after a '"' in the argv
 *                     word. FILE may be a glob; first match used; no
 *                     match = "Nothing do".
 *   acb l [ARCH"CTX]      listing with the Size/Date/Time/Attr/Name
 *                     columns (no banner, no progress).
 *   acb r [ARCH"CTX] [DIR] restore archive into DIR (default ".") as
 *                     <catalog name>; banner + "Decompress : ..." +
 *                     progress; the restored mtime comes from the
 *                     catalog stamp (measured on the 1.08b restorer).
 *
 * stdout reproduced from the 1.08b QEMU serial captures
 * (the native 1.08b logs|logr, byte-verified hexdumps):
 *   banner         "                 Associative Coder by Buyanovsky\n"
 *                  "ACB 1.08b Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 6.30.1995\n"
 *                  (printed on the b/r success paths - never for
 *                   LIST / too-small / errors)
 *   COMP           "Compress :  " CRLF
 *                  + "<name>  Data size= %-10u" CRLF
 *                  + "Code size= %u  Ratio = %u%% " + " Time = %d sec.       " CRLF
 *   RT             "Decompress :  %s  Data size= %-10u" CRLF
 *                  + " Time = %d sec.       " CRLF
 *                  (%s = basename(ARCH) minus extension)
 *   progress       "Passed... %-2u %% \r" (emitted by ac_core.c, gated by
 *                  acb_core_set_progress)
 *   too small      "\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
 *   error          "Error archive file\nProcess aborted\n"
 *   not found      "Nothing do\r\r\n"
 *   gate reject    "For decompressing use ACB 1.0%d.\nProcess aborted\n"
 *                  (l and r paths; %d = the found byte2>>3)
 * Serial-parity normalization: strip ALL '\r' on both sides (the DOS device
 * driver turned the app's LF into CRLF, doubling CRs wherever the app wrote
 * CRLF); our plain '\n' lines + '\r'-terminated progress canonicalize equal.
 *
 * Archive layout (1.08b):
 *   [3-byte LE header]: byte0 = strlen(name)+9 = catalog-record size
 *                       (16 B record: the 1.02c 12 B record plus the
 *                       packed stamp); byte1 = 0x80; byte2 = version<<3:
 *                       0x40 for 1.08b (1.02c wrote 0x10, 1.01a 0x08).
 *   payload            : range-coded stream of
 *                        [ 0x00 name 0x00 size:LE24 stamp:LE32 file ]
 *                        in ONE coder pass (cat_len + file_size bytes;
 *                        cat_len = nlen+9).
 *
 * Decode mirrors the real R-path: TWO decode calls sharing one code cursor.
 *   call-1: file_size = cat_len  (trie_node_count==0 -> over-decode branch)
 *   call-2: file_size = cat_len + file_size, cursor continues at
 *           min((cat_len+256)*2, 8208) - the port-level over-decode cap
 *           (the native constants behind it: port/v102c_acb/ALGORITHM.md).
 */
/* -- includes, types & core API -------------------------------------------- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <time.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <utime.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t  s32;

/* ac_core.c public API */
u8 *acb_core_encode_stream(const u8 *data, u32 size, u32 *out_len);
u8 *acb_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len);
u32 acb_core_last_bits(void);
u8 *acb_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                              u32 stream_off, u32 *out_len);
void acb_core_reset_first_call(void);
void acb_core_set_progress(int on);
u32  acb_core_arena_image(u8 *dst, u32 n);   /* ac_port.c: static 0xe53f0 arena */
static u32 acb108_guard(u32 len);            /* 0x7068, defined with the FEC block */

/* ac_port.c context-container CORE (see the block header further down) */
int  acb108_ctx_load(const u8 *c, u32 clen);
void acb108_ctx_begin(int encode, const u8 *in, u32 n);
void acb108_ctx_carry(u32 *fsz, int no_catalog);
u8  *acb108_ctx_run(u32 fsz, int chained, u32 *out_len);
u8  *acb108_ctx_member(int encode, const u8 *in, u32 n, u32 *fsz, int chained, u32 *out_len);
u32  acb108_ctx_write(u8 *out, u32 cap);
u32  acb108_ctx_size(void);
int  acb108_ctx_renew_file(const char *path);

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

/* -- the MULTI-VOLUME writer (measured) -----------------------------------
 * The native does not have a separate splitter: the encoded stream is written
 * through one streaming writer that caps each FILE at `volume` bytes (the
 * 3-byte header counts INSIDE the first volume: 0x48bb writes 3 bytes and
 * 0x48df does `0xc874 -= 3` on the first volume), and the last file written is
 * then renamed to `<stem>.acb` (0x5301: close, unlink `<stem>.acb`, rename the
 * last slice). Consequences, all measured in the native 1.08b volume edge set:
 *   - the set is a PURE BYTE SLICE of the single-volume archive, cut at exactly
 *     `volume` bytes (concat(V8.00B..03B, V8.ACB) == VS.ACB);
 *   - an archive that fits in one volume leaves ONE file, `<stem>.acb`;
 *   - `<stem>` is the DOS 8.3 name of the archive argv with its extension
 *     dropped (first dot; base truncated to 8: `LONGGGGGGNAME.TXT` and
 *     `LONGGGGGG.TXT` both give `LONGGGGG`), and the directory part is kept;
 *   - the FINAL name is built as `<stem>.acb`, so a plain `b PL2 ...` writes
 *     `PL2.acb` even though argv had no extension (measured: PL2.ACB);
 *   - volume indices 0..0xab are allowed; the next one prints
 *     "\r\r\nToo many volumes.\r\r\nProcess aborted\r\r\n" (0x361f -> 0x44c4),
 *     leaves the slices already written and does NOT create `<stem>.acb`.
 * The suffix builder is the native's 0x360c verbatim: '.', high nibble, low
 * nibble (0-9 as '0'+n, 10-15 as 0x57+n = LOWERCASE a..f), 'b'.
 * Host/guest mapping: DOS is case-insensitive, so the port keeps the argv
 * spelling of the final name when it IS `<stem>.acb` case-insensitively (all
 * existing captures spell `.ACB`), and writes the slices and any renamed name
 * in the native's own lowercase literal form. */

/* role: (unlisted) cli volume helper - the archive path with its 8.3 name and extension dropped
 * interface: arch_out = the archive path [in]; dst = destination [out]; cap = its size [in];
 *            returns nothing. */
static void vol_stem(const char *arch_out, char *dst, size_t cap) {
    const char *base = arch_out, *sl;
    const char *dot;
    /* BOTH separators: `b0 C:\OUT\VP.ACB` keeps the directory part and splits
     * only the BASENAME (the 8.3 truncation is a basename rule).  Measured:
     * VP.00B..VP.ACB appear in C:\OUT, i.e. the stem is `C:\OUT\VP`. */
    for (sl = arch_out; *sl; sl++) if (*sl == '/' || *sl == '\\') base = sl + 1;
    dot = strchr(base, '.');
    size_t dirlen = (size_t)(base - arch_out);
    size_t blen   = (dot && dot != base) ? (size_t)(dot - base) : strlen(base);
    if (blen > 8) blen = 8;                  /* the DOS 8.3 base width */
    if (dirlen + blen + 1u > cap) blen = cap > dirlen + 1u ? cap - dirlen - 1u : 0u;
    memcpy(dst, arch_out, dirlen);
    memcpy(dst + dirlen, base, blen);
    dst[dirlen + blen] = 0;
}

/* role: (unlisted) cli volume helper - the .NNb suffix, the native 0x360c builder verbatim
 * interface: dst = destination, at least 5 bytes [out]; cap = its size [in]; idx = the volume
 *            index [in]; returns nothing (a no-op when cap < 5). */
static void vol_suffix(char *dst, size_t cap, unsigned idx) {
    unsigned hi = (idx >> 4) & 0xfu, lo = idx & 0xfu;
    if (cap < 5) return;
    dst[0] = '.';
    dst[1] = (char)(hi < 10u ? '0' + hi : 0x57 + hi);
    dst[2] = (char)(lo < 10u ? '0' + lo : 0x57 + lo);
    dst[3] = 'b';
    dst[4] = 0;
}

/* role: (unlisted) cli name helper - is this requested archive basename outside the measured 8.3 domain?
 * interface: arch_out = the archive path asked for [in]; returns 1 when some basename byte is
 *            not one the native's 8.3 parser accepts, 0 otherwise. */
static int verbatim_name(const char *arch_out) {
    const char *b0 = arch_out, *sl;
    for (sl = arch_out; *sl; sl++) if (*sl == '/' || *sl == '\\') b0 = sl + 1;
    for (sl = b0; *sl; sl++) {
        /* a basename the native's 8.3 parser would NOT accept is outside the
         * measured writer domain (`"` is the context-CLI separator).  There the
         * port keeps its own contract: write the archive part VERBATIM. */
        if (!(isalnum((unsigned char)*sl) || strchr("_$~!#%&'()-^@.", *sl)))
            return 1;
    }
    return 0;
}

/* role: (unlisted) cli name helper - the archive name the writer ACTUALLY creates for a requested one
 * interface: arch_out = the archive path asked for [in]; dst = destination [out]; cap = its size
 *            [in]; returns nothing.  This is the native's ONE basename cell (0xC6E8) seen from
 *            the host: the DOS 8.3 fold of the basename plus ".acb", unless the argv spelling
 *            already IS that name (the host is case-sensitive) or the basename is outside the
 *            8.3 domain (then it is written verbatim).  The compress step CREATES this name and
 *            the protect step OPENS it -- DOS folds inside AH=3Ch/AH=3Dh on both sides, so a
 *            9-character argv works natively. */
static void produced_name(const char *arch_out, char *dst, size_t cap) {
    char stem[4096], fin[4200];
    if (verbatim_name(arch_out)) {
        snprintf(dst, cap, "%s", arch_out);
        return;
    }
    vol_stem(arch_out, stem, sizeof stem);
    snprintf(fin, sizeof fin, "%s.acb", stem);
    if (strcasecmp(arch_out, fin) == 0) snprintf(dst, cap, "%s", arch_out);
    else snprintf(dst, cap, "%s", fin);
}

/* role: (unlisted) cli file output - write the archive the native way: one file, or the .NNb slice set
 * interface: arch_out = the archive path asked for [in]; arch = the encoded archive [in]; nbytes =
 *            its length [in]; returns 0 on success, -1 on an I/O failure, and -2 when the volume
 *            count passed the native ceiling (the abort message is already printed). */
extern long acb_cmd_vol_kb;                   /* defined with the b-tail instrumentation below */
static int write_archive(const char *arch_out, const u8 *arch, u32 nbytes) {
    char stem[4096], final[4200], name[4200], sfx[8];
    long kb = acb_cmd_vol_kb;                 /* bytes per volume, or -1 = decide automatically */
    if (verbatim_name(arch_out)) return dump(arch_out, arch, nbytes);
    produced_name(arch_out, final, sizeof final);
    if (kb < 0) return dump(final, arch, nbytes);      /* `b` with no digits: one file */
    vol_stem(arch_out, stem, sizeof stem);
    {
        u32 volume_bytes = (u32)kb;
        u32 off = 0;
        unsigned idx = 0;
        if (volume_bytes == 0) volume_bytes = 1024;
        while (nbytes - off > volume_bytes) {
            if (idx > 0xabu) {
                printf("\r\r\nToo many volumes.\r\r\nProcess aborted\r\r\n");
                return -2;
            }
            vol_suffix(sfx, sizeof sfx, idx);
            snprintf(name, sizeof name, "%s%s", stem, sfx);
            if (dump(name, arch + off, volume_bytes)) return -1;
            off += volume_bytes;
            idx++;
        }
        if (idx > 0xabu) {
            printf("\r\r\nToo many volumes.\r\r\nProcess aborted\r\r\n");
            return -2;
        }
        return dump(final, arch + off, nbytes - off);
    }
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
 * Canterbury file as `ALICE29.TXT`/`KENNEDY.XLS`. The host name `cp.html` -- a
 * spelling DOS cannot create -- leaves the native's catalogue as `CP.HTM`
 * (the native `CP.HTM.ACB` corpus archive, d537b3c4...); a catalogue name
 * spelled `CP.HTML` yields 6dd9ceb9... against that oracle. */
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

/* -- DOS date/time + catalog stamp (1.08b) --------------------------------
 * The 1.08b catalog record carries the packed stamp (the 12B->16B widening,
 * the 16 B record): the 4 bytes after the 3-byte size, little-endian.  The bit
 * layout is the 1.13b-class packer (v123c pack_113b_stamp, measured there):
 *   bits 0..3   attr (FAT attr 0x20 -> P bit 3 = 0x08 = "a..." in listings)
 *   bits 4..9   year - 1980
 *   bits 10..13 month
 *   bits 14..18 day
 *   bits 19..23 hour
 *   bits 24..29 minute
 * The 1.08b listing is byte-identical to the 1.13b one (both oracles pinned
 * to 1997-04-25 02:00 print 04:25:97 02:00 a...), which is the measured
 * basis for reusing the 1.13b packer here (STAMP LADDER NOTE: the 1.08b
 * native write-site g108_diskfull is where a divergent 1.08b packing would
 * be refuted - the byte-exact 11-file arbiter is the check).  mtime -> DOS
 * round-trips the pin: the native restorer set 1997-04-25 02:00.
 */
#define ACB_STAMP_ATTR_NORMAL 0x08u   /* FAT attr 0x20 (archive) -> P bit 3 */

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

/* role: (unlisted) cli stamp - time_t to the DOS date+time word pair
 * interface: t = a Unix time [in]; date_out = out slot for the DOS date word [out];
 *            time_out = out slot for the DOS time word [out]; returns nothing. */
static void mtime_to_dos(time_t t, u16 *date_out, u16 *time_out) {
    *date_out = dos_date_from_time(t);
    *time_out = dos_time_from_time(t);
}

/* role: (unlisted) cli stamp - convert DOS date+time words to time_t (mktime, DST auto)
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
    tm.tm_isdst = -1;
    return mktime(&tm);
}

/* role: (unlisted) cli stamp - set a restored file's mtime (utime, both times)
 * interface: path = the restored file's path [in]; t = its Unix time [in]; returns nothing;
 *            sets both times via utime. */
static void apply_mtime(const char *path, time_t t) {
    struct utimbuf tb;
    tb.actime = t;
    tb.modtime = t;
    utime(path, &tb);
}

/* role: (unlisted) cli stamp - pack DOS date/time + attr into the 4-byte catalog stamp (1.13b-class layout)
 * interface: dos_date = the DOS date word [in]; dos_time = the DOS time word [in];
 *            fat_attr = the attribute byte [in]; returns the packed 4-byte catalog stamp. */
static u32 pack_stamp(u16 dos_date, u16 dos_time, u8 fat_attr) {
    u32 p = 0;
    p |= (u32)((dos_date >> 9) & 0x3f) << 4;   /* year - 1980 */
    p |= (u32)((dos_date >> 5) & 0x0f) << 10;  /* month */
    p |= (u32)( dos_date        & 0x1f) << 14;  /* day */
    p |= (u32)((dos_time >> 11) & 0x1f) << 19;  /* hour */
    p |= (u32)((dos_time >> 5)  & 0x3f) << 24;  /* minute */
    p |= (u32)(fat_attr & 0x0f);                /* attr */
    return p;
}

/* role: (unlisted) cli stamp - unpack the 4-byte catalog stamp back to DOS date/time words
 * interface: p = the packed 4-byte catalog stamp [in]; date_out = out slot for the DOS date
 *            word [out]; time_out = out slot for the DOS time word [out]; returns nothing. */
static void unpack_stamp(u32 p, u16 *date_out, u16 *time_out) {
    u16 d = 0, t = 0;
    d |= (u16)(((p >> 4)  & 0x3f) << 9);  /* year -> DATE bits 9..14 */
    d |= (u16)(((p >> 10) & 0x0f) << 5);   /* month -> DATE bits 5..8 */
    d |= (u16)(((p >> 14) & 0x1f));        /* day -> DATE bits 0..4 */
    t |= (u16)(((p >> 19) & 0x1f) << 11);  /* hour -> TIME bits 11..15 */
    t |= (u16)(((p >> 24) & 0x3f) << 5);   /* minute -> TIME bits 5..10 */
    *date_out = d;
    *time_out = t;
}

/* the packed-stamp attr column as the native lister prints it */
/* role: (unlisted) cli stamp - the packed stamp's attr column as the native lister prints it (a.../....)
 * interface: p = the packed 4-byte catalog stamp [in]; returns the attr column as the native
 *            lister prints it (e.g. an 'a...'/'....' string). */
static const char *stamp_attr_str(u32 p) {
    return (p & 0x8u) ? "a..." : "....";
}

/* The TC-mode context argument `acb b ARCH"CTX ...` (usage text:
 * `archive_name>["context_name]` - the native's own typo, kept) is wired by
 * the seam below: `main` splits argv[2] at its RIGHTMOST `"` into
 * the archive word and g108_ctx_name. */

/* role: (unlisted) cli console - first banner line only (the sink / argv-reject path)
 * interface: no parameters; returns nothing; prints the first banner line (argv-reject/sink path). */
static void banner_line1(void) {
    /* The FIRST banner line only -- the whole of what the native prints when
     * the command word is not one it knows.  The native literal is the
     * 49-byte banner string (17 spaces + a 31-char phrase, then one LF;
     * a 47-byte reading is wrong: MEASURED is 48
     * chars + LF, 49 bytes), read from the committed 1.02c flat slice and
     * cross-checked against the 1.01a twin (the literal cells and the
     * cross-check: the 1.01a twin, banner section).
     *
     * 1.02c delta: on this rung the literal handed to the SINK's format call
     * is the WHOLE help block (the two banner lines followed by a
     * "Usage: ..." text in the same literal), not the bare 49-byte line the
     * 1.01a image carried; the b/r arms still print only the 125-byte
     * two-line banner, one character at a time.  The sink's own stdout and
     * exit code are NOT pinned by any committed 1.02c capture, so this
     * port keeps the banner line and the 1.01a-derived exit code 49 as
     * recorded port choices, not measurements (open item: port/v102c_acb/ALGORITHM.md,
     * exit-code note).
     *
     * CR CR LF is the port's standing convention for an app-written LF
     * under the DOS text device, the same reason banner() below uses it. */
    printf("                 Associative Coder by Buyanovsky\r\r\n");
}

/* role: (unlisted) cli console - the 1.08b two-line banner (b/r success paths)
 * interface: no parameters; returns nothing; prints the two-line 125-byte banner (b/r success paths). */
static void banner(void) {
  /* two lines, byte-verified against the native 1.08b logs|logr
     * (17 spaces + 31 chars + LF, then the 1.08b banner line + LF). */
    banner_line1();
    printf("ACB 1.08b Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 6.30.1995\r\r\n");
}

/* role: (unlisted) cli console - print the Error archive file and Process aborted lines (pre-banner errors)
 * interface: no parameters; returns nothing; prints the pre-banner error pair. */
static void archive_error(void) {
    printf("Error archive file\r\r\nProcess aborted\r\r\n");
}

/* role: (unlisted) cli 108b header - the context-mode test: header byte 1 bit 7 clear means a context archive
 * interface: arch = pointer to the archive header [in]; returns 1 when header byte 1 has bit 7
 *            clear (a context archive), 0 otherwise.
 * MEASURED on the 1.08b capture (the native 1.08b context captures,
 * EXE md5 5bdce4da443f7a4903c7a63e6af98aaa): the plain archive Q2_PLAIN.ACB carries
 * byte 1 = 0x80 (bit 7 SET, header `10 80 40`) and the context archive Q3_CTX.ACB
 * carries byte 1 = 0x00 (bit 7 CLEAR) followed by the 4-byte context tag
 * (`10 00 40 4e 0e 7d ee`, tag 4e0e7dee == R2.CTX[0:4] at pack time).  The mutated stair
 * archive SYN.ACB = `10 00 40 00 42 80 43 16` differs from the verbatim REF.ACB only in
 * bit 7 of byte 1, and that one bit is the whole difference in behaviour (below).
 * Independent static corroboration (no emulator): the refusal string occurs TWICE in the
 * 1.08b image (flat 0xfe39, 0x100ec) and `For decompressing use ACB 1.00a` never -- so
 * 1.08b refuses by this gate and not by a version literal.  Same test as the 1.13b/1.17a/
 * 1.23c rungs. */
static int acb108_needs_context(const u8 *arch) {
    return (arch[1] & 0x80u) == 0u;
}

/* role: (unlisted) cli console - print the Required associative model and Process aborted lines
 * interface: no parameters; returns nothing; prints the native pair with the CR CR LF ending.
 * MEASURED, 1.08b, verbatim from the capture -- the `l` and the
 * `r` path on a bit-7-clear in-version archive with no context file; both are 68 B and
 * `cmp`-identical to each other and to the v113b/v117a captures, and both return rc = 0 to DOS):
 *     Required associative model (context) of data...
 *     Process aborted
 * The wording is taken from THIS rung's own capture. */
static void context_required(void) {
    printf("Required associative model (context) of data...\r\r\n");
    printf("Process aborted\r\r\n");
}

/* ==========================================================================
 * The 1.08b CLI seam: the `name"context` split, the `b`/`r`/`l`
 * wiring, the notice, the Invalid pair, the third message and the renewal verb.
 *
 * Address convention (FLAT, the 1.08b flat image, md5
 * 0d5386170fa30d524be1adefda9a3e0e; DS:x lives at flat[0x3208 + x]).
 *
 * THE CELLS, all MEASURED on the v108b image (asm.bits=32, plus
 * byte-pattern censuses):
 *   [0x1890c]  the context NAME pointer (0x5414 `mov [0x1890c],0`; 0x5448
 *              `mov [0x1890c],eax` = the tail after the rightmost `"`).
 *   [0xc848]   the context-archive flag; MEASURED polarity: 1 == CONTEXT
 *              (header byte 1 bit 7 CLEAR), 0 == PLAIN.  Read prologues write
 *              it at 0x5259 (l copy, =0) / 0x5265 (=1); 0x6096 (r copy, =0) /
 *              0x60a2 (=1).  The `b` block writes it at 0x5725 (=0) / 0x5731
 *              (=1) from the CONTEXT file's open/read answer.
 *   [0xc850]   the context file's first four bytes on `b` (0x5714 push 0xc850);
 *              on the READ side the ARCHIVE's tag (header bytes 3..6) is read
 *              here (0x430e push 0xc850) and compared with [0xc854].
 *   [0xc854]   the context file's first four bytes on `l` (0x5c26) and on `r`
 *              (0x6197), compared against [0xc850] by the shared helper 0x431a.
 *   [0xc78c]   the archive handle the shared helper 0x4308 re-reads the tag from.
 *
 * THE SPLIT (0x540b, sole caller 0x547a inside the argv fn 0x5461).
 *   `enter 4,0; mov ebx,[ebp+8]; [0x1890c]=0; repne scasb strlen; not ecx/dec
 *   ecx -> edx = len (0x542b..0x542e); or cl,cl/je -> skip (0x5430/0x5432);
 *   dec dl (0x5434);` then a BACKWARD scan from dl = len-1 down to dl = 1
 *   (`movzx eax,dl; add eax,ebx; cmp byte[eax],0x22 (0x543f); jne -> dec dl;
 *   or dl,dl; jne (0x5459/0x545b)`): the RIGHTMOST quote wins, index 0 is never
 *   tested, the index is 8-bit, and (len&0xff)==0 means no scan.  Byte-for-byte
 *   the same loop as v113b's and v117a's.
 *
 * THE PROLOGUE IS DUPLICATED.  The read side has TWO copies of the header-read
 * + Required + notice + version-gate body: the `l` copy in the helper reached
 * from 0x5068 (Required DS 0xb828 @0x5241, notice DS 0xb858 @0x526f, version
 * gate `cmp al,8` @0x52d5) and the `r` copy INLINE in the argv fn (Required DS
 * 0xbadb @0x607b, notice DS 0xbb0b @0x60ac).  Both string pairs are the SAME
 * text; only their DS addresses differ.  A third, shared gate copy sits at
 * 0x43a0 (`cmp al,8` @0x43a0, reject DS 0xb788 @0x43a8).
 *
 * THE VERSION WINDOW IS STRICT {8}.  All four `cmp al,8` sites (0x43a0, 0x52d5,
 * 0x5672, 0x612f) accept ONLY 8 -- there is no 17/18/19 anywhere on the image
 * (census: cmp al,18/17/19 -> zero hits).  This is the v108b-specific value, NOT
 * v113b's 13 nor v117a's {17,18,19}; the port's existing `ver != 8` reject is
 * already the measured gate and is reused verbatim.
 *
 * THE THREE PRINTED STRINGS (dump from the image, DS-relative):
 *   0xb828 / 0xbadb  "Required associative model (context) of data..."
 *   0xb858 / 0xbb0b  "This archive was created with using associative model
 *                     (context)."
 *   0xb75a / 0xb95d  "Invalid associative model (context error) !!!"  (stored
 *                     twice; the shared tag helper pushes 0xb75a at 0x4327, the
 *                     read blocks push 0xb95d at 0x5c40 (`r`) and 0x61a8 (`l`))
 *   0xb98b (third)   DS 0xb98b = a leading 0x0a, two lines, a trailing 0x0a;
 *                     the printer 0x98fc appends ONE more 0x0a, so FOUR breaks.
 *                     Sole push at 0x5c5d, on the `r` block (read ok + plain).
 *
 * THE PRINTER 0x98fc prints the NUL-terminated string one char at a time and
 * then appends exactly one 0x0a (0x9929 `push 0xc398; push 0xa; call 0xba98`).
 * Under the DOS text device that 0x0a becomes CR LF, and the port prints the
 * established `\r\r\n` per line; the byte oracles confirm it.
 *
 * THE READ BLOCKS ARE NOT SYMMETRIC (measured, and they differ from v117a):
 *   `l` (helper 0x5068 read + the argv-fn block 0x6180, followed by "Contents
 *        of archive ..." @0x61d4): a context NAME gates the read; the read of
 *        the context's four bytes FAILING prints the Invalid pair
 *        UNCONDITIONALLY (0x61a8); the read succeeding CONTINUES with no third
 *        message.  There is NO third message on `l`.
 *   `r` (prologue inline + the argv-fn block 0x5c00, followed by "Decompress
 *        :" @0x5cef): the block at 0x5c35 branches -- read FAIL + flag -> Invalid
 *        (0x5c40); read FAIL + plain -> continue (0x5c6f) [UNMEASURED]; read OK
 *        + flag -> continue (0x5c6f); read OK + plain -> the THIRD message
 *        (0x5c5d, abort).
 *
 * THE TAG COMPARE (shared helper 0x42f4..0x4340): read the 3 header bytes
 * (0x42f4), `cmp [0xc848],0 / je` (plain -> skip, 0x42ff/0x4306); else read the
 * ARCHIVE's bytes 3..6 into [0xc850] (0x4308..0x4315) and `mov eax,[0xc850];
 * cmp eax,[0xc854]` (0x431a/0x431f); mismatch -> Invalid (0xb75a @0x4327) +
 * abort; match -> `add [0xb710],-4` (the payload base advances past the tag).
 *
 * RENEWAL.  The writer is 0x7563, sole caller the CLI seam at 0x83a0
 * (`e8bef1ffff`), and it prints "Context is saved." itself (0x78df push 0xbe10;
 * 0x78e4 the line printer).  It runs only on a verb whose session set the
 * progress cell [0xbeb8] (b/r; `l` sets progress off) AND only when a context
 * NAME was given.
 *
 * `Read_Only` is NOT measured on 1.08b: the capture stages no
 * read-only container.  The behaviour is the port's cross-rung
 * convention: fopen("wb") failing prints nothing.
 *
 * WHAT IS *NOT* REPRODUCED.  A context file that
 * EXISTS but is not a container makes the NATIVE PAGE-FAULT (rc = 1, no archive).
 * That is a native fault; this port refuses it LOUDLY on stderr and writes no
 * archive.  The refusal is not a claim that the column is closed.
 * ====================================================================== */

/* [0x1890c]: NULL == no context supplied, else the context path (points INTO
 * argv[2], which outlives the dispatch). */
static const char *g108_ctx_name;
/* [0xc848]: 1 == the archive IS a context archive (header byte 1 bit 7 clear). */
static int g108_ctx_flag;
/* [0xc850] on `b`: the context file's first four bytes, which become the
 * archive header's 4-byte tag. */
static u32 g108_ctx_tag;
static int g108_ctx_chained;

/* role: (unlisted) cli argv - split the context form out of argv[2], in place (native 0x540b)
 * interface: s = argv[2] [in/out]; sets g108_ctx_name; returns nothing. */
static void acb108_ctx_arg_split(char *s) {
    unsigned char name_len;

    g108_ctx_name = NULL;                        /* 0x5414 */
    if (!s) return;
    name_len = (unsigned char)(strlen(s) & 0xffu);     /* 0x542b/0x542e */
    if (name_len != 0u) name_len = (unsigned char)(name_len - 1u); /* 0x5434 */
    while (name_len != 0u) {                           /* 0x5436: dl == 0 -> no scan */
        if ((unsigned char)s[name_len] == '"') {       /* 0x543f cmp byte[eax],0x22 */
            g108_ctx_name = s + name_len + 1;          /* 0x5448 */
            s[name_len] = 0;                           /* 0x5450 mov byte[eax],0 */
            return;
        }
        name_len--;                                    /* 0x5457..0x545b: down to dl == 1 */
    }
}

/* role: (unlisted) cli console - the notice line of a context archive (0x526f / 0x60ac)
 * interface: no parameters; returns nothing; prints the one-line notice. */
static void ctx_notice(void) {
    printf("This archive was created with using associative model (context).\r\r\n");
}

/* role: (unlisted) cli console - the mismatched-context error pair (0xb75a / 0xb95d + abort)
 * interface: no parameters; returns nothing; prints the native pair. */
static void ctx_invalid(void) {
    printf("Invalid associative model (context error) !!!\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) cli console - the THIRD message: a plain archive read WITH a context (0xb98b)
 * interface: no parameters; returns nothing; prints the native's third message (FOUR
 *            line breaks) and "Process aborted".  Sole native push 0x5c5d, `r` only. */
static void ctx_plain_ctx_message(void) {
    printf("\r\r\nThis archive was created without using associative model (context).\r\r\n"
           "For creating new associative model point out name of creating context.\r\r\n"
           "\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) cli ctx - the archive's 4-byte tag, at archive offset 3, little-endian
 * interface: arch/alen = the archive image [in]; tag_out = receives the LE32 tag [out];
 *            returns 1 when the image holds 3+4 bytes, 0 otherwise. */
static int acb108_ctx_arch_tag(const u8 *arch, u32 alen, u32 *tag_out) {
    if (alen < 7u) return 0;
    *tag_out = (u32)arch[3] | ((u32)arch[4] << 8)
             | ((u32)arch[5] << 16) | ((u32)arch[6] << 24);
    return 1;
}

/* role: (unlisted) cli ctx - open a context file and read its first four bytes (0x5c16.., 0x6187.., 0x5704..)
 * interface: path = the context path [in]; buf_out = receives the whole file (NULL when it
 *            cannot be opened) [out]; len_out = its byte count [out]; tag_out = receives the
 *            LE32 tag of its first four bytes (zero-padded when shorter) [out]; returns 1 when
 *            the native's read(handle,cell,4) would NOT return -1, 0 otherwise.  The native's
 *            test is `cmp eax,-1` ONLY: -1 comes from a failed OPEN or a read error, so this
 *            returns 0 exactly when the file cannot be OPENED.  A file that opens but holds
 *            0..3 bytes is a SUCCESS there; no capture stages that shape, so the pad is
 *            reported on stderr rather than guessed. */
static int acb108_ctx_read_tag(const char *path, u8 **buf_out, u32 *len_out, u32 *tag_out) {
    u8 *b;
    u32 n = 0, i;
    *buf_out = NULL; *len_out = 0; *tag_out = 0;
    if (!path) return 0;
    b = slurp(path, &n);
    if (!b) return 0;                                  /* the native's open failed */
    if (n < 4u) {
        fprintf(stderr, "acb108: the context file %s holds %u byte(s), fewer than the "
                        "4 the tag needs -- UNMEASURED path (the native's read(4) would "
                        "return a short count, not -1); the tag is zero-padded and no "
                        "native line is claimed for it\n", path, (unsigned)n);
    }
    for (i = 0; i < 4u; i++) *tag_out |= (u32)((i < n) ? b[i] : 0u) << (8u * i);
    *buf_out = b; *len_out = n;
    return 1;
}

/* role: (unlisted) cli ctx - the reading verbs' prologue (helper 0x5068 `l` copy / 0x607b `r` copy)
 * interface: arch = the archive image [in]; flag_out = receives 1 when the archive IS a
 *            context archive (header byte 1 bit 7 clear) [out]; returns 1 when the caller may
 *            continue, 0 when the Required pair or the version message was printed and the
 *            verb must abort.
 * MEASURED order: read 3 header bytes to `test byte[ebp-3],0x80` to bit 7 SET to plain;
 * bit 7 CLEAR and [0x1890c]==0 to Required + abort; then bit 7 SET: flag=0 (no line); bit 7
 * CLEAR: flag=1 + notice; then version = arch[2]>>3, accept ONLY 8, else the reject
 * literal + abort.  So the notice PRECEDES the version gate; a plain archive prints neither. */
static int ctx_read_prologue(const u8 *arch, int *flag_out) {
    int is_ctx = acb108_needs_context(arch);
    if (is_ctx && !g108_ctx_name) { context_required(); return 0; }   /* 0x5241 / 0x607b */
    *flag_out = is_ctx;
    if (is_ctx) ctx_notice();                                         /* 0x526f / 0x60ac */
    {
        u32 ver = (u32)(arch[2] >> 3) & 0xffu;                        /* 0x527c / 0x60b9 */
        if (ver != 8u) {                                              /* 0x52d5 / 0x43a0 */
            printf("For decompressing use ACB 1.0%u.\r\r\n", ver);    /* 0xb788 */
            printf("Process aborted\r\r\n");
            return 0;
        }
    }
    return 1;
}

/* role: (unlisted) cli b - read the named context and set {flag, tag, chained} (0x56f1..0x573b)
 * interface: no parameters; returns 1 when the encode may proceed, 0 when the named context
 *            exists but is not a container and the NATIVE-FAULT path is refused.
 * MEASURED (0x56f1 `mov [0x18900],1`; 0x56fb name-gated; 0x5704 open, 0x5714 read 4 to
 * [0xc850]; 0x5720 `cmp eax,-1` to 0x5725 flag=0 (plain) else 0x5731 flag=1; close).  A
 * file that is ABSENT yields a PLAIN archive and is CREATED by the renewal later;
 * a file that IS a container yields the carried session.  A file that exists but is
 * not a container takes the native's PAGE FAULT -- refused here, loudly. */
static int acb108_ctx_stage_for_b(void) {
    u8 *cont = NULL; u32 clen = 0, tag = 0;
    g108_ctx_flag = 0; g108_ctx_tag = 0; g108_ctx_chained = 0;
    if (!g108_ctx_name) return 1;                                  /* 0x56fb / 0x5702 */
    if (!acb108_ctx_read_tag(g108_ctx_name, &cont, &clen, &tag))
        return 1;                                                  /* 0x5725: plain */
    g108_ctx_flag = 1;                                             /* 0x5731 */
    g108_ctx_tag = tag;
    if (!acb108_ctx_load(cont, clen)) {
        free(cont);
        fprintf(stderr,
                "acb108: `b` names a context file that EXISTS but is not a readable "
                "1.08b container (%s, %u bytes).  The NATIVE PAGE-FAULTS on this input "
                "and the original's own behaviour there is a page fault, so this construction is NOT reproduced.  "
                "No archive is written and no native line is claimed.\n",
                g108_ctx_name, (unsigned)clen);
        return 0;
    }
    g108_ctx_chained = 1;
    free(cont);
    return 1;
}

/* role: (unlisted) cli b - encode the model text through the carried or the fresh session
 * interface: text = the model text [in]; n = its byte count [in]; plen = out slot for the
 *            payload length [out]; returns the payload buffer.  With a context the session is
 *            the container-primed one (acb108_ctx_member runs the prologue, the carry and the
 *            session with its init skipped); without one it is the ordinary fresh encode. */
static u8 *acb108_ctx_encode_for_b(const u8 *text, u32 n, u32 *plen) {
    if (g108_ctx_chained) {
        u32 fsz = n;
        return acb108_ctx_member(1, text, n, &fsz, 1, plen);
    }
    return acb_core_encode_stream_at(text, n, 0, plen);
}

/* role: (unlisted) cli b - write the 1.08b header (3 bytes, or 3 + the 4-byte tag on a context archive)
 * interface: arch = the destination [out]; cat_len = the catalogue length [in]; fmt = the
 *            mode byte (8 on this rung) [in]; returns the header length (3 or 7).  Bit 7 of
 *            byte 1 is SET iff g108_ctx_flag == 0; the tag bytes come from g108_ctx_tag.  The
 *            measured plain archive Q2_PLAIN.ACB carries `10 80 40` and the context archive
 *            Q3_CTX.ACB carries `10 00 40 4e 0e 7d ee` (byte 2 unchanged, only bit 7 cleared
 *            and the tag appended). */
static u32 acb108_ctx_build_header(u8 *arch, u32 cat_len, u32 fmt) {
    arch[0] = (u8)(cat_len & 0xffu);
    arch[1] = (u8)(((cat_len >> 8) & 0x7fu) | (g108_ctx_flag ? 0x00u : 0x80u));
    arch[2] = (u8)((fmt << 3) | ((cat_len >> 15) & 7u));
    if (g108_ctx_flag) {
        arch[3] = (u8)( g108_ctx_tag        & 0xff);
        arch[4] = (u8)((g108_ctx_tag >>  8) & 0xff);
        arch[5] = (u8)((g108_ctx_tag >> 16) & 0xff);
        arch[6] = (u8)((g108_ctx_tag >> 24) & 0xff);
        return 7u;
    }
    return 3u;
}

/* ===================================================================
 * KEY DISPATCH -- native 1.08b.  The address-level transcription lives
 * in port/v108b_acb/ENGINE_MAP_108b.tsv:
 * g108_vgate and g108_vgate_gate2 (the version-gate pair, both sites),
 * and g108_cli_big (the verb-dispatch glue); their native addresses and
 * the disassembled pair live in the engine map.  Semantic model:
 *
 * WHERE THE DISPATCH IS.  main() is the entry the start-up calls with
 * [argc, argv]; main's return value IS the process exit code.
 *
 * THE ARMS, in the native's own order:
 *   1. argc < 3            -> SINK
 *   2. argv[2] empty       -> SINK
 *   3. upcase argv[1][0] through the 256-entry class table and WRITE
 *      IT BACK into argv[1] (inherited from the ancestor, unchanged:
 *      the rule is exactly `if (c >= 'a' && c <= 'z') c -= 0x20`);
 *   4. 'B' ('b' AND 'B' ARE ONE KEY): the key word is a WORD on this
 *      era -- `b`, `bf`, `bN` / `bfN` (N = volume size in KiB; the
 *      multi-volume form; bN|bfN the volume tails - no FAST/MAX: the
 *      1.08b verb set is b bf bN r l p c d).  The
 *      'f' flat flag at position 2 and the digit-only volume parser
 *      are inherited from the ancestor; the 1.08b usage adds the
 *      protection tail `pPSW` after the volume digits (usage example
 *      "ACB bf512pKVARK ...").
 *   5. 'R' / 'L': the 1.02c one-character keys, widened on this era
 *      by the PSW tail for .acp archives (usage examples "ACB rKVARK
 *      wrc", "ACB lKVARK wrc").
 *   6. 'P' / 'C' / 'D' - the 1.08b NEW DPE keys: p[PSW] protect,
 *      c[PSW] correct, d[PSW] deprotect; "PSW -password (len<17) can
 *      be absent" (usage text).  The tail is parsed and all three verbs
 *      are implemented in-process: the codeword writer, the reader and
 *      the set walk.  The port's own rc for an unmeasured native status
 *      is never 0 by accident (the v113b ACB_RC_UNIMPLEMENTED precedent)
 *      - never a crash, never a silent wrong answer.
 *
 * THE SINK hands the MEASURED 1.08b help block to stdout: the two
 * banner lines (banner()) followed by the 113 help lines of USAGE.LOG
 * (acb_help_108b below, byte-measured, md5-pinned).  Both the printed
 * text and the exit code are MEASURED: the native sink captures pin the
 * native 1.08b sink's stdout md5
 * 2dde3ae99859c4a74543ca987a36b87f (8100 B) and its status 109.  The
 * first banner line alone is 49 B, not the sink's output.
 * =================================================================== */
/* The native 1.08b (and every higher rung's) sink PAGES its USAGE text --
 * PrintFmt a block, getch, PrintFmt the next ... -- and main returns the LAST
 * block's produced-character count to exit().  MEASURED on
 * the native 1.08b sink capture: the last block runs from the byte
 * AFTER the final "press any key ....." prompt (offset 6935, the block's leading CR)
 * to the end of stdout -- 1165 rendered bytes, 16 LF, so 1165 - 2*16 = 1133
 * formatted characters; the native status is 1133 & 0xFF = 109 on BOTH sink routes
 * (el1 == el2 == 109). */
#define ACB_SINK_RC 1133
#ifndef ACB_RC_UNIMPLEMENTED
/* A PORT choice, not a measurement (the v113b precedent): the native's
 * ERRORLEVEL on the p/c/d refusal paths is unmeasured.  Non-zero ON
 * PURPOSE, so an unimplemented branch can never be mistaken for a
 * working one. */
#define ACB_RC_UNIMPLEMENTED 3
#endif
/* SINK help block, MEASURED: the 113 help lines of the native 1.08b USAGE capture
 * (md5 2dde3ae99859c4a74543ca987a36b87f), lines 3..115, the two banner lines
 * excluded (printed by banner()).  Each app line ends CRLF inside the
 * literal; the LAST line ("...algorithm.") carries NO terminator in the
 * capture - the literal does not either.
 * The literal carries the TWO LONE CR bytes of the block separators -- the CR
 * that follows the 3rd and 4th "press any key ....." prompts (native offsets
 * 5209 and 6935).  Without them the block prints 8098 B; the native 8100 B
 * (md5 above). */
static const char acb_help_108b[] =
    "480063 CIS,Republic of Kazakhstan Alma-Ata, Zhetisu-2, 56-9, tel 7_3272_271317\r\r\n"
    "Usage: ACB <command> <[path\\]archive_name>[\"context_name] [<[path\\]mask>] [...]\r\r\n"
    "Command: b -Backup files to archive with recurse subdirectories\r\r\n"
    "   bf      -Backup only files to archive without recurse subdirectories\r\r\n"
    "bN | bfN   -Where N is size (Kb) of Volumes (enable multiple Volumes)\r\r\n"
    "   r       -Restore files from archive  , l      -contents of archive\r\r\n"
    "   p[PSW]  -Data Protection from Errors , c[PSW] -Data Correction from Errors\r\r\n"
    "   d[PSW]  -Deprotection of archive, where PSW -password (len<17) can be absent\r\r\n"
    "In case of deficit of disk space multivolume archive is created automatically!!\r\r\n"
    "Examples: ACB b win c:\\win  -packing of the catalogue WIN with subdirectories\r\r\n"
    "ACB b360 d:\\awin c:\\win\\*.* -packing in multivolume archive (by 360 Kb.)\r\r\n"
    "ACB r d:\\awin e:\\win3    -in catalogue WIN3 copy c:\\win\\*.* with subdirectories\r\r\n"
    "ACB p awin  -protection awin.acb->awin.acp,   ACB c awin -testing awin.acp\r\r\n"
    "ACB bf512pKVARK wrc c:\\win\\*.rc -packing only files *.rc from catalogue WIN in\r\r\n"
    "multivolume archive (512Kb) with setting of protection mode with password=KVARK\r\r\n"
    "ACB cKVARK wrc -testing and correction of archive wrc.acp\r\r\n"
    "ACB dKVARK wrc -deprotected wrc.acp->wrc.acb\r\r\n"
    "ACB rKVARK wrc -restore all data from wrc.acp in current catalogue\r\r\n"
    "ACB lKVARK wrc -contents of wrc.acp   Note: After r-operation wrc.acp->wrc.acb\r\r\n"
    "If you think that work on improving the algorithm of associative\r\r\n"
    "coding should be continued, transfer US$ 50 on the account:\r\r\n"
    "        S.W.I.F.T: ABKZKZKX, AT YR ALMATY BRANCH ACCOUNT 015117018\r\r\n"
    "                for continue press any key .....\r\r\n"
    "\"Taught Channel\" - compression of another portion of information taking into\r\r\n"
    "account all earlier compressed information - context. For example: you\r\r\n"
    "transmit by modem into an office a text of the corrected text of an agreement\r\r\n"
    "which was transmitted yesterday. In this case it is possible to expect the\r\r\n"
    "compression in 100 times, in other words, the only latest information was\r\r\n"
    "transmitted. Besides, there is a possibility to maximize compression of the\r\r\n"
    "data of a certain type. For example, write a context from the files *.txt and\r\r\n"
    "use txt-context in compressing txt-files, the same can be done with a VIDEO-\r\r\n"
    "-information and etc. In addition, such an approach ensures an additional data\r\r\n"
    "protection from non-authorised access - without knowledge of the whole\r\r\n"
    "background decoding of the data is impossible in principle. In unpacking the\r\r\n"
    "context should be the same as in packing. The context file is renewed each\r\r\n"
    "time when used. For example: you packed a text of an agreement with the usage\r\r\n"
    "of the context, the context file was renewed and can not be used for unpacking\r\r\n"
    "the received archive but the receiving party (in our example office) has a\r\r\n"
    "yesterday's context identical to yours up to the latest packing, that is why\r\r\n"
    "the transmitted archive in the office will be unpacked and the context file\r\r\n"
    "will be renewed and will be identical to yours. If you want to ban renewal of\r\r\n"
    "the context file set it Read_Only. If the size of the text of the agreement\r\r\n"
    "surpasses 1 Mb, benefit from the usage of the mode \"Taught Channel\" will\r\r\n"
    "decrease. Example: ACB b jon\"office jon.txt - John transmitted to the office\r\r\n"
    "a renewed text;    ACB r jon\"jon - the office unpacked the transmitted text. In\r\r\n"
    "the given example the name of the context file is convenient for interpretation\r\r\n"
    "as address, for John it has the name \"office\" and in the office the name \"jon\".\r\r\n"
    "                for continue press any key .....\r\r\n"
    "                          Agreements\r\r\n"
    "ACB - does not have a possibility to add/take out one or several files\r\r\n"
    "in/out of the archive - only all the data.\r\r\n"
    "In creating a multivolume archive the following agreements are observed:\r\r\n"
    "- 1Kb == 1024 bytes\r\r\n"
    "- name of the first volume *.00b...second *.01b...eleventh *.0ab...last *.acb\r\r\n"
    "- unpacking begins with *.00b\r\r\n"
    "- for DPE-mode (Data Protection from Errors) names *.??b is renamed to *.??p\r\r\n"
    "- for DPE-mode setting \"multivolume archive\"-mode (size of volume 6.5 Mb )\r\r\n"
    "  if there is no other set or set >6.5 Mb\r\r\n"
    "- files with attributes: hidden, system, read_only, placed in archive too\r\r\n"
    "- sizes of the sources data are not boundary, but maximum of separate\r\r\n"
    "  file size is 64 Mb.\r\r\n"
    "                Technical requirements\r\r\n"
    "For work of ACB the following technical means are necessary:\r\r\n"
    "minimum - i486SX-33, RAM 8 Mb;\r\r\n"
    "recommended - Pentium-100 RAM 8 Mb;\r\r\n"
    "Operational systems MS-DOS 6.0+, WINDOWS_3.1+(win32s) or WINDOWS_95.\r\r\n"
    "Usage of archives in the background mode under WINDOWS is effective.\r\r\n"
    "Note: For the work of the algorithm it necessary to have 7.6 Mb of free RAM\r\r\n"
    "(Conv.+Ext.), or if less free memory, the program can be started under\r\r\n"
    "WINDOWS_3.1(win32s) or WINDOWS_95, as the program uses its swapping, that\r\r\n"
    "results in slower packing/unpacking on big sizes of data (with 3Mb free RAM\r\r\n"
    "slowing down can be noticed from 300 Kb of nonpacked data).\r\r\n"
    "                for continue press any key .....\r                Development of ACB-compression\r\r\n"
    "  The ACB-algorithm is a stream algorithm which can be used in digital\r\r\n"
    "telecommunication networks. The Lempel-Ziv algorithm originally is also a\r\r\n"
    "stream one, but the compression coefficient demonstrated by archivators which\r\r\n"
    "use it, is achieved by adjusting the algorithm to a concrete type of data at\r\r\n"
    "the expense of preliminary overview of the latter data, that is why these\r\r\n"
    "modifications are not stream ones, the original Lempel-Ziv algorithm\r\r\n"
    "demonstrates less compression coefficient. Besides, the ACB-compression\r\r\n"
    "coefficient grows asymptotically with the growth of associative frame,\r\r\n"
    "but for LZ exists an optimal size a dictionary for every type of data, the\r\r\n"
    "compression coefficient shows worse results in case of bigger sizes.\r\r\n"
    "Complexity of the ACB-algorithm realized in ACB.EXE Ver.1.08b :\r\r\n"
    "Time  - O(N)=N*(Log2(N)+52) - estimation from above (for data \"white noise\");\r\r\n"
    "RAM (byte) - S(N)=N*9.125+13000;\r\r\n"
    "where N - size of associative frame in bytes (820 Kb).\r\r\n"
    "Size of the ACB-algorithm code (packing+unpacking) - 9 Kb.\r\r\n"
    "ACB-algorithm of the packing/unpacking is symmetric.\r\r\n"
    "ACB-algorithm published in the magazine \"Monitor\" (Russia), N 8 for 1994.\r\r\n"
    "  The usage of the ACB-algorithm in the mode \"Taught Channel\" - is of\r\r\n"
    "great interest - maximum compression of little amount of information\r\r\n"
    "transmitted by communication lines can be achieved by using all the\r\r\n"
    "information transmitted earlier by this information channel, besides reliable\r\r\n"
    "cryptographing is achieved - not knowing all the background of the channel,\r\r\n"
    "decoding is impossible in principle. The hardware support of the algorithm\r\r\n"
    "                for continue press any key .....\rin the mode of the \"Taught Channel\" will allow to use advantages of the\r\r\n"
    "associative coding algorithm to the most extent. The mode \"Taught Channel\"\r\r\n"
    "will allow to decrease the size of the code by 30-80% of the common mode\r\r\n"
    "when compression is made without taking into account the channel background.\r\r\n"
    "The less the size of transmitted data in the current seance related the size\r\r\n"
    "of the data transmitted in the previous seances, the more advantage in the\r\r\n"
    "mode \"Taught Channel\".\r\r\n"
    "  The ideas put in the ACB-algorithm can be used in other applied\r\r\n"
    "tasks: compression of AUDIO-VIDEO information, prognosis of dynamic\r\r\n"
    "series, images recognition, correcting codes (discovery and correction\r\r\n"
    "of errors in data), building effective cache functions and etc.\r\r\n"
    "The Author of ACB is interested in financing these designs.\r\r\n"
    "                Terms of using ACB.EXE Ver.1.08b\r\r\n"
    "- This SHAREWARE program is NOT REGISTERED for use in a business, commercial,\r\r\n"
    "  government, or institutional environment except for evaluation purposes.\r\r\n"
    "- 49% of the sales of the license will be given to the person who has\r\r\n"
    "  funded the licensing of the associative coding algorithm."
;


/* THE SINK (no key / unknown key / empty argv[2]): banner() + the
 * measured 1.08b help block; returns the native status ACB_SINK_RC (109). */
/* role: (unlisted) cli console - the no-key/unknown-key sink: banner() + the measured 1.08b help block; rc 109
 * interface: no parameters; returns the exit code 109; prints the banner plus the measured
 *            1.08b help block (the no-key / unknown-key sink). */
static int acb_sink(void) {
    banner();
    fputs(acb_help_108b, stdout);
    return ACB_SINK_RC;
}

typedef struct {
    unsigned char cmd;   /* 'B' | 'R' | 'L' | 'P' | 'C' | 'D' | 0 = the sink */
    int   flat;          /* 1 = the 'f' tail was consumed */
    long  vol_kb;        /* volume size after the shift/default rules; -1 = auto */
    int   has_psw;       /* 1 = a DPE password tail was present */
    int   p_bare;        /* 1 = the b-tail was 'p'+PSW with NO volume digits
                             (the digit-less in-key pack) */
    char  psw[17];       /* the DPE password (usage: len < 17, may be absent) */
} acb_key;

/* The 1.02c twin of the 1.01a key-parser helper (address-level
 * transcription: port/v102c_acb/ALGORITHM.md, parse-key section):
 * `*out = 0`, then place = 10^len (mod 2^32) divided by 10 once, then
 * one unsigned divide-by-10 per character while accumulating
 * `*out += (c - '0') * place`.  ANY byte outside '0'..'9' takes the
 * failure arm and returns 1.  No sign, no whitespace skip, no
 * trailing-garbage tolerance: `bf 12`, `bf-4` and `bf8x` all fail.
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

/* role: (unlisted) cli argv - decode argv[1] into {cmd, flat, vol_kb, psw}; the b/bf/bN/r/l/p/c/d arms
 * interface: arg1 = the first argument word [in]; argc = argument count [in]; returns the
 *            decoded key {command verb, flat flag, volume size} for the dispatch arms. */
static acb_key acb_parse_key(const char *arg1, int argc) {
    acb_key k;
    unsigned char c = (unsigned char)arg1[0];
    size_t len = strlen(arg1);
    size_t skip = 1;
    u32 n = 0;

    k.cmd = 0; k.flat = 0; k.vol_kb = 0;
    k.has_psw = 0; k.p_bare = 0;      /* 1.08b additions, zeroed like the
                                          ancestor's three fields */
    k.psw[0] = 0;

    /* Upcase, then write back.  Only argv[1][0] is touched, so the later
     * R/L comparisons see the upcased byte while the bf test still sees the
     * RAW argv[1][1] (the upcase rule and the write-back: port/v102c_acb/ALGORITHM.md, key
     * dispatch, inherited by the 1.08b verb dispatch). */
    if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 0x20);

    /* 1.08b NEW: the DPE keys p/c/d, each optionally followed by the
     * PSW tail (usage: "PSW -password (len<17) can be absent").  The tail
     * is parsed here so the verb receives exactly what was handed to the
     * native; the B arm below shares the same tail rule. */
    if (c == 'P' || c == 'C' || c == 'D') {
        k.cmd = c;
        if (len > 1) {
            size_t tl = len - 1;
            if (tl > 16) tl = 16;      /* usage bound len<17; [SKIP] the
                                           native's own >=17 handling is
                                           unmeasured */
            k.has_psw = 1;
            memcpy(k.psw, arg1 + 1, tl);
            k.psw[tl] = 0;
        }
        return k;
    }

    if (c == 'B') {
        k.cmd = 'B';
        /* ORDER MATTERS: the argc test sits BEFORE the bf test and before
         * the N parse.  So `acb bf ARCH` and `acb bf8 ARCH` (argc == 3)
         * both leave through "Nothing do" + exit(0) and never reach the
         * tail at all.  main() performs that exit; here the tail is simply
         * not parsed. */
        if (argc < 4) return k;
        /* The flag-byte test: argv[1][1] may be 'f' or 'F', so a BARE `bf`
         * (a word of length 2) IS a key.  The native accepts it on EVERY rung
         * and writes the mode-b archive -- measured on the live natives: v117a
         * `bf` K04.ACB md5 == `b` K01.ACB md5 == the committed stair oracle
         * (5702.../91056d46e0f3ad664dffe1e446bef1fe); a `len > 2`
         * guard rejects `len == 2` and a comment that justifies it by
         * claiming "a word of length 2 has no flag position" -- a FALSE
         * documented claim, which is the class that CLOSES a question and
         * survives review.  `len >= 2` still keeps the arg1[1] read in bounds:
         * for len < 2 the test short-circuits. */
        if (len >= 2 && (arg1[1] == 'f' || arg1[1] == 'F')) {
            k.flat = 1;
            skip  = 2;
        }
        /* The whole size-suffix parse is 32-bit and the overflow compare is
         * SIGNED, so an all-ones overflow value stays negative and is NOT
         * shifted (the parse shape: the parse-key section, inherited).
         * 1.08b delta: the usage adds the protection tail `pPSW` after the
         * volume digits (example "ACB bf512pKVARK ..."), so the digit span
         * STOPS at 'p'/'P' and the rest is the PSW.  A first character that
         * is neither a digit nor 'p' keeps the ancestor's failure arm. */
        if (arg1[skip] == 0) {
            k.vol_kb = -1;                     /* no suffix -> auto */
        } else {
            const char *q = arg1 + skip;
            while (*q >= '0' && *q <= '9') q++;
      /* The b-tail grammar is STRICT and measured
             * (six native boots): after the digit span the next
             * byte must be END-OF-STRING or the protection flag 'p'/'P'
             * (native 0x55b1 `cmp cl,0x70` / `cmp cl,0x50` -> `jne 0x5665`),
             * and anything else -- `b12x`, `bf12x`, `b1-`, `b1x`, `bx` --
             * takes the banner+help sink at 0x64c4 with rc 109 and writes NO
             * file.  The digit-less 'p' form
             * (`ACB bpKUK ...`, 96 B ACP measured) is a legal member of the
             * same grammar, not an exception. */
            if (*q != 0 && *q != 'p' && *q != 'P') {
                k.cmd = 0;                     /* bad suffix -> the sink */
                k.flat = 0; k.vol_kb = 0;
                return k;
            }
            if (*q == 0) {
                /* all-digit suffix: the inherited digit-only parser */
                (void)acb_parse_dec32(arg1 + skip, &n);
            } else {
                /* the digit span stopped at the 'p' flag: bounded digit-only
                 * mirror of acb_parse_dec32's shape over the span */
                size_t span_len = (size_t)(q - (arg1 + skip)), i;
                u32 pv = 1;
                n = 0;
                for (i = 0; i < span_len; i++) pv *= 10u;
                pv /= 10u;
                for (i = 0; i < span_len; i++) {
                    n += (u32)(arg1[skip + i] - '0') * pv;
                    pv /= 10u;
                }
            }
            {
                s32 sv;
                /* MEASURED: the native sets the volume cell
                 * to **-1** when the digit span parsed ZERO digits -- 0x55A7
                 * `mov dword [0xC6E4],0xffffffff` -- and every later step only
                 * touches a value that is already non-negative: 0x5686
                 * `cmp [0xC6E4],0 / jle` skips the `<<10`, 0x5696
                 * `cmp [0xC6E4],0 / jne` skips the 0x400 default.  So
                 * `ACB bpKUK ...` (no digits at all) means "decide
                 * automatically" = ONE file.  A 1024 fall-through cuts a
                 * 36 260 B archive into 35 slices
                 * where the native writes one `V.ACB`. */
                if (q == arg1 + skip) {
                    sv = -1;                                 /* 0x55A7 */
                } else {
                    sv = (s32)n;
                    if (sv > 0) sv = (s32)((u32)sv << 10);   /* 0x5686 KiB scaling */
                    if (sv == 0) sv = 1024;                  /* 0x569F literal 0 */
                }
                k.vol_kb = (long)sv;
            }
            /* the 1.08b protection tail: `p` flag + PSW.  The LENGTH rule is
             * measured and belongs to the parser: the native copies at most 16
             * bytes and then demands that argv1 END there (0x5604 `cmp
             * ecx,0x10; jae` -> 16 raw bytes via four movsd at 0x5645, then
             * the 0x5665 end test), so a 17+ character PSW in the IN-KEY form
             * is the banner+help SINK (a 17-character in-key PSW: 8100 B,
             * rc 109, no .acp), while a PLAIN `p` with 17+ characters is
             * ACCEPTED and uses the first 16 (95 B, rc 0, and X17.ACP is
             * byte-identical to X16.ACP).  The two verbs differ; this arm is
             * the in-key one. */
            if (*q == 'p' || *q == 'P') {
                const char *tail = q + 1;
                /* the DIGIT-LESS form (`bpKUK`) is a different key
                 * from `b1p...`/`bf512p...`: only it has a captured oracle,
                 * and it is the one whose whole measured behaviour is "run
                 * compress, then run protect in the same process". */
                k.p_bare = (q == arg1 + skip);
                size_t tl = strlen(tail);
                if (tl > 16) {                 /* usage bound len<17 */
                    k.cmd = 0;                 /* -> the sink, rc 109 */
                    k.flat = 0; k.vol_kb = 0;
                    return k;
                }
                k.has_psw = 1;
                /* in the `p` form the volume cell stops being a DATA
                 * size and becomes a CODEWORD size.  0x56A9 `cmp [0xB62C],0`
                 * tests the p flag, 0x56B2 `cmp [0xC6E4],0 / jle` skips a
                 * non-positive value, and 0x56BB/0x56C1 `push [0xC6E4] /
                 * call 0x7068` converts: `0x7068(1024) = 949`, so `b1pKUK`
                 * writes 949-BYTE chunks whose codewords fit in 1 KiB --
                 * measured exactly that way (38 x 949 B + 411 B). */
                if (k.vol_kb > 0) k.vol_kb = (long)acb108_guard((u32)k.vol_kb);
                memcpy(k.psw, tail, tl);
                k.psw[tl] = 0;
            }
        }
        return k;
    }
    /* R and L: the 1.08b era widens the one-character keys with the PSW
     * tail for .acp archives (usage examples "ACB rKVARK wrc", "ACB
     * lKVARK wrc").  The 11-file non-TC corpus exercises only the bare
     * form; a present tail marks a protected archive, and main() hands the
     * PSW to the reading verbs. */
    if (c == 'R' || c == 'L') {
        k.cmd = c;
        if (len > 1) {
            size_t tl = len - 1;
            if (tl > 16) tl = 16;
            k.has_psw = 1;
            memcpy(k.psw, arg1 + 1, tl);
            k.psw[tl] = 0;
        }
    }
    return k;
}

/* Instrumentation points for the two `b`-tail facts the key parser hands to
 * the b path. */
int acb_cmd_flat = 0;
long acb_cmd_vol_kb = -1;
/* Set by the SCAN when it collected NOTHING -- the `.`/`..` refusal, a trailing
 * separator, or a mask whose FindFirst found no file.  The in-key pack needs it:
 * the native STOPS after such a compress step (39 B, no protect
 * banner; a mask that matched nothing: 13 B and rc 1) whereas the TOO-SMALL
 * body does NOT stop it (the
 * 172 B body is the join of the two).  So "wrote nothing" is the wrong
 * test; "scanned nothing" is the measured one. */
static int acb108_b_stop = 0;

/* -- b: compress ----------------------------------------------------------- */
/* MIN_SIZE = 257 - real 1.02c rejects any file < 257 with a two-line
 * message and does NOT create the .ACB (content-independent, serial
 * [COMP:SMALL]/[COMP:TINY]/[COMP:REP30]: a leading blank line, the two
 * messages, blank lines). Empty/absent inputs: absent = "Nothing do\r\r\n"
 * (serial [COMP:EMPTY]/[COMP:RANDOM]); present 0-byte = the too-small
 * message (EDGE B-run).
 *
 * The two too-small literals are NOT independently chosen: they are the
 * two NUL-terminated strings the native hands to its line printer (the
 * literal table: port/v102c_acb/ALGORITHM.md, literal census); the
 * leading LF of the first belongs to the literal (the variant without it
 * has zero references in the image).  The printer appends one more LF to
 * each, so the pair is 36 + 26 = 62 bytes and the string below is exactly
 * those 62 bytes.
 *
 * The threshold is NOT this #define in the native: the native's own
 * bound is (Data size - catalog text length) > 256, NOT a bare 257 (the
 * admission-bound section of the port/v102c_acb/ALGORITHM.md transcription).  For a single
 * file added under a name with no directory the catalog text does not
 * reduce to a constant, so the port keeps the verified 257 and the
 * [SKIP] is recorded in that document rather than silently approximated. */
#define ACB_MIN_SIZE 257u

/* ===================================================================
 * THE DIRECTORY SCANNER -- what the native's `b` does and what the port
 * models.  The full address-level transcription (per-rung scanner/
 * FindFirst/wrapper addresses, the search-attribute cell, the loop body,
 * the limits, the comparator, the record layout, the prefix frame, the
 * traversal order) lives in port/v102c_acb/ALGORITHM.md ("the directory scanner").  Semantic model:
 *
 * THE SEARCH ATTRIBUTE IS NOT THE RECURSE CELL ALONE.  This distinction
 * is what makes `b` and
 * `bf` differ:
 *   101a/102c   the key parser writes 0x10 for `b` and 0x00 for `bf`
 *                RAW into the search-attribute cell
 *   113b..200c  the byte cell holds 0x27 in ALL FOUR rungs (MEASURED in
 *                the DS image: RO|HID|SYS|ARCHIVE) and the parser's
 *                value is ORed in, so
 *   => 101a/102c : `b` searches 0x10, `bf` searches 0x00
 *   => 113b..200c: `b` searches 0x37, `bf` searches 0x27
 * 0x37 has bit 4 (ATTR_DIRECTORY) set, so `b` returns files AND
 * directories; 0x27 does not, so `bf` returns files only.  That is the
 * whole of the difference and it lands exactly where the help text says
 * it does; the ONLY reader of the cell is the scanner, which skips the
 * two directory entries by comparing the SUFFIX of each found name, right
 * to left, against the "." and ".." literals.
 *
 * THE LOOP: the count limit is checked at the TOP of every iteration
 * (before the entry is classified; the limit differs by rung -- 2048 on
 * the first four rungs, 4096 on the last two -- and the message names
 * it); a size limit on each entry (16 MB on the first two rungs, 64 MB
 * on the rest) skips the entry with a message; directories are
 * collected into the sub-directory list (a fixed stride per entry: 13
 * bytes on 101a/102c, wider on the later rungs) and NEVER become
 * records; files become records:
 *   +0     the parent path field, copied
 *   +4     the entry name
 *   +8     the entry size, little-endian dword
 *   +0xc   the attribute byte (later rungs)
 *   +0x10  the packed stamp (later rungs)
 *   (1.01a/1.02c: stride 12, no stamp; 1.13b+: stride 24.)
 *
 * THE TRAVERSAL ORDER: all files of a level are recorded before any
 * sub-directory's, and sub-directories are entered in discovery order,
 * each scanned recursively.
 *
 * THE ORDER INSIDE THE CATALOG is NOT the traversal order: the whole
 * array is sorted once after the walk (the qsort below), grouped by
 * extension (the extension after the FIRST '.', dot excluded; a name
 * with no dot yields an empty key) and ascending by size inside a group;
 * there is no name tiebreak.
 *
 * THE CATALOG BYTE LAYOUT.  MEASURED, not inferred: one record =
 *   <PATH bytes> 00 <DTA 8.3 name> <size LE24> [<stamp LE32>]
 * with the top-level PATH the hardcoded EMPTY literal the native passes
 * right before the scanner call.  The single-file path emits exactly this
 * and is byte-identical to the native
 * archives, which is the cross-check on the reading.
 *
 * FIELD 0 IS NOT A FILE MASK.  IT IS THE ACCUMULATED SUBDIRECTORY PATH.
 * The proof is inside the native's own help
 * text: the native's own line "maximum size of the title is 256 Kb
 * (PATH(s)\NAME(s).EXT(s)\ATTRIBUTE(s))" -- the field is PATH(s), and
 * "*.*" is a FindFirst TEMPLATE, which is a different cell entirely.
 * For the four shapes that matter:
 *          root\F.TXT       -> ""        (top level: parent field is "")
 *          root\A\F.TXT     -> "A"
 *          root\A\B\F.TXT   -> "A\B"
 *          root\A\B\C\F.TXT -> "A\B\C"
 * ACCUMULATION: not replacement, and not truncation to the last
 * component.  A record from a sub-directory is exactly len(prefix)+1
 * bytes longer than the same file at the top level, and not one byte
 * more.  THE PREFIX LIVES IN A FIXED STACK FRAME, so its capacity is
 * measurable and the port's buffer provably cannot outgrow the native's
 * (the smaller of the two rung frames, 1804).
 *
 * The emitter advances the cursor by strlen(path)+1 for the PATH field
 * and by strlen(name) for the name field, then 4 for the size and 4 for
 * the stamp, and it writes the catalog for EVERY record before a single
 * file is opened.  So the model text is
 *      record_0 ++ ... ++ record_{n-1} ++ payload_0 ++ ... ++ payload_{n-1}
 * with both halves in the sorted order, and `Data size` =
 * cat_len + sum(sizes).
 *
 * KNOWN LIMITS, stated rather than hidden:
 *   - the native stores the DTA 8.3 SHORT name.  POSIX has no such
 *     name, so the port stores the literal basename.  For any name that
 *     is already a valid 8.3 name the two agree, and every committed
 *     corpus member is.
 *   - the native's pre-sort order is the DOS FindNext order, which is
 *     not reproducible off DOS.  The port sorts the readdir listing by
 *     name so the run is DETERMINISTIC; the qsort makes that invisible
 *     except for entries that tie on both extension and size, where the
 *     native's own order is whatever its DOS returned.
 * =================================================================== */
#define ACB_SCAN_MAX_RECS      2048u
/* 64 MB (0x4000000): the 1.08b walk's OWN bound, flat 0x399b
 * `cmp dword [eax+0x1a],0x4000000` / `jbe keep` (ds:0xb6c7 = "File %s is
 * too large").  The 16 MB (0x1000000) bound is 101a/102c ONLY (flat
 * 0x38e5 / 0x396d); 1.08b already carries the 64 MB twin, like 113b..200c. */
#define ACB_SCAN_MAX_SIZE      67108864u
/* Capacity of record field 0 = the accumulated sub-directory path.
 * MEASURED off the walk's own stack frame, so this is the NATIVE's bound
 * and not a guess: the early rungs reserve 1804 bytes, the later rungs
 * 1808; the smaller, 1804, is used on every rung so the port cannot emit
 * a prefix the native's buffer could not hold (the frame measurements:
 * the scanner section). */
#define ACB_SCAN_PREFIX_MAX    1804u
/* VESTIGIAL (unused -- it does not survive preprocessing; the live mask
 * lives in acb_scan_attr): the native's base
 * search-attribute byte cell.  101a/102c have NO byte cell (the parser's
 * 0x10/0x00 goes in RAW); 1.08b..2.00c carry the 0x27 cell the parser's value
 * is ORed into -- 108b flat 0x38d9 `movzx eax,byte [0xb620]` / 0x38e0
 * `or eax,[0xc844]`, the 113b-class shape. */
#define ACB_SCAN_ATTR_BASE     0x27u
/* 1.08b: the catalog record carries the 4-byte packed stamp after the
 * 3-byte size (the 12B->16B widening; the 1.01a/1.02c record
 * had none) - the 1.13b-class packing measured at v123c. */
#define ACB_SCAN_STAMP_BYTES   4
#define ACB_SCAN_PACK_STAMP(d,t,a) pack_stamp(d,t,a)
/* the FindFirst search attribute the key selected: 0x27 | (0x10 for
 * `b`, 0 for `bf`) on this rung -- see the transcription block. */
static u32 acb_scan_attr = 0;
#define ACB_NOTHING_EOL  "\r\r\n"
#define ACB_TOO_SMALL_FMT "\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
/* -- scanner state (transcription block above) ---------------------------- */
struct acb_scan_rec {
    char path0[ACB_SCAN_PREFIX_MAX]; /* FIELD 0 = the native's strdup(arg2):  */
                       /* the ACCUMULATED SUBDIRECTORY path, "" at the top    */
                       /* level.  It is NOT a mask: a mask is the FindFirst   */
                       /* template, a different cell.                         */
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
 * walk's arg1.  The template is NOT always "" or "*.*": for the
 * top level of `b <archive> <mask>` cmd_b_dir passes the CLI mask itself as
 * arg1 (the has_mask arm), and the native hands that mask to the
 * DOS kernel's directory search UNCHANGED, so the matching is the DOS
 * KERNEL's -- measured natively for THIS rung (guest QEMU+FreeDOS,
 * the same kernel measured on 1.17a and on 1.01a; the
 * address-level notes: the scanner section).  `*.BIN` ADMITS
 * every file whose extension is exactly "BIN" (8.3, alias view) and
 * REJECTS "RUN.LOG", the no-extension "README", the 4-char extension and
 * the empty extension; `*.*` admits everything INCLUDING the no-extension
 * file.  Uppercase compare.  DOS field semantics:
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
    if (!pd) return acb_dos_field_match(pat, name);
    if (!acb_dos_field_match(pat, nd ? name : name + strlen(name)))
        return 0;
    return acb_dos_field_match(pd + 1, nd ? nd + 1 : name + strlen(name));
}

/* The native skips "." and ".." by comparing the SUFFIX of the found name
 * against the two literals (the compare shape: port/v102c_acb/ALGORITHM.md, the scanner
 * section). */
/* role: (unlisted) cli scanner - suffix compare against a literal (the. / .. entry skip)
 * interface: name = the entry name [in]; lit = the literal to compare [in]; returns 1 when
 *            the name equals the literal (the "."/".." entry skip), 0 otherwise. */
static int acb_tail_is(const char *name, const char *lit) {
    size_t ln = strlen(name), ll = strlen(lit);
    return ln >= ll && memcmp(name + ln - ll, lit, ll) == 0;
}

/* qsort comparator, transcribed from THIS rung's OWN flat: the 1.02c
 * comparator is BYTE-IDENTICAL to the 1.01a one and to the key branch of
 * the 117a comparator (measured ; the address-level transcription:
 * port/v102c_acb/ALGORITHM.md, "the record comparator").  Copies both
 * records to the frame; keys = the extension after the FIRST '.' (dot
 * excluded, empty key when no dot), a bounded byte scan gives the key
 * length + 1, and the compare covers THAT many bytes -- up to AND
 * INCLUDING b's NUL.  At this rung the record is 12 bytes (three words --
 * 1.02c carries no date field) and the sizes are the two size fields of the
 * copies; the key scan, the strlen(b_key)+1 compare and the +/-1 result
 * pair are the same code on the rungs that share the function.
 * Comparing n = strlen(b_key) bytes (one short of the native) and reading
 * a's bytes past a's NUL is a defect: on a strict-prefix
 * pair acb_cat_cmp(a,b) < 0 AND acb_cat_cmp(b,a) < 0 (mutually-less), the
 * median-of-three stops being a bound, the partition scan
 * `do { p++ } while (compare < 0)` (faithful to the native's signed-compare
 * stop -- the native stops it only because a zero compare stops the scan)
 * runs off the record array, and the port SIGSEGVs in strchr/memcmp on
 * unmapped memory (reproduced on the prefix chain K0.B .. K7.BIN.8XY7,
 * mask *.BIN, rc=139; the same chain on the NATIVE
 * guest sorts without crashing).  The comparator here: key scan
 * unchanged; compares strlen(b_key)+1 bytes with a ZERO PAD beyond a's key
 * (the NUL semantics the native's extra byte implements).  It is
 * byte-identical to the native for every pair with strlen(a_key) >=
 * strlen(b_key) -- every pair any committed oracle contains -- and
 * antisymmetric and transitive (a total preorder: field lexicographic
 * with NUL as the lowest character, then size), so the partition scan
 * always meets its stopper and cannot leave the array.  For the remaining
 * class -- a's key a STRICT prefix of b's -- the native compares the bytes
 * of its own HEAP past the name string's terminator (unmodelled, run-shape
 * dependent); the port fixes them at 0x00 and says so; no native oracle
 * pins that class.  Equal keys: return size_a - size_b; the native returns
 * the RAW difference but its qsort consumes only its sign, which the
 * sizes under the native's own 16 MB ceiling always fit. */
/* ---- injected: the block above USES this port's own comparator, which is
 * defined below it, so a forward declaration is required here. ---- */
static int acb_cat_cmp(const void *pa, const void *pb);

/* ---- injected: the NATIVE quicksort range/insertion pair. The
 * 1.01a small-range threshold cell MEASURES 7 in the 1.01a image (exactly
 * one reader and zero writers in the whole image; the value and the read
 * site are in the 1.01a flat image), so
 * the insertion pass runs for ranges of AT MOST 7 records and
 * ACB_CAT_QSORT_THRESHOLD 7u below is the NATIVE value, not a port-level
 * choice.  1.02c delta (recorded as an open audit item in
 * port/v102c_acb/ALGORITHM.md): the 1.02c wrapper carries NO dedicated threshold cell -- its
 * range gate reads the record-count cell, so the 7 threshold cell is not
 * individually pinned for 1.02c; the port keeps the 1.01a/v123c-shape sort,
 * which is byte-exact on every 1.02c gate.
 * libc qsort is a STABLE merge sort; the native's is not (it stops the scan on the
 * first zero compare, median-of-three).  On the pinned MASK oracle 20 of
 * 23 records share a key (.BIN, 64 B, one stamp), so libc and the native disagree
 * completely in the resulting order -- which is why v101a..v117a produced a record order
 * different from the native's on every mask archive.
 * Only the SORT is copied.  acb_cat_cmp stays this port's own, because the comparator
 * is transcribed per rung and must not be silently replaced by the 2.00c one. */
#define ACB_CAT_QSORT_THRESHOLD 7u
struct acb_cat_range { u32 lo, hi; };
static struct acb_cat_range acb_cat_stack[ACB_SCAN_MAX_RECS];

/* role: (unlisted) cli sort - swap two scan records (quicksort primitive)
 * interface: rec_a = first scan record [in/out]; rec_b = second scan record [in/out];
 *            returns nothing; the two records are exchanged. */
static void acb_cat_swap(struct acb_scan_rec *rec_a, struct acb_scan_rec *rec_b) {
    struct acb_scan_rec t = *rec_a; *rec_a = *rec_b; *rec_b = t;
}

/* The native's quicksort range, plus the re-entry after each deferred
 * range.  Iterative: the native's recursion IS the explicit stack, and
 * there is no call here (the address-level transcription, including the
 * 1.02c range-gate structure: port/v102c_acb/ALGORITHM.md, "the
 * native quicksort").
 *
 * IT RETURNS THE SHRUNKEN RANGE, and that is not cosmetic: when the range
 * is small the native falls straight into the INSERTION pass, and that
 * pass is driven by the two pointers the partition left behind, NOT by
 * the base and cur this function was called with.  A version that keeps
 * base/cur local and hands the caller the originals runs its insertion
 * pass over a LARGER range, and the two agree on every committed oracle
 * while disagreeing on random input (measured: 227 of 400 random
 * catalogues with distinct keys, smallest case n=11) because a wider
 * insertion pass still sorts -- it just sorts at the wrong time, and with
 * equal keys it is a no-op, so an equal-key oracle cannot see it either.
 */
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
        /* cmp(p,last) > 0, cmp(base,last) > 0, cmp(p,base) > 0 -- the first
         * argument of each pair is the one the native passes last (the
         * argument order: port/v102c_acb/ALGORITHM.md, the qsort section). */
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
         * (the compare is the two half-lengths, exactly as the native's; port/v102c_acb/ALGORITHM.md) */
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
            /* The insertion loop compares (last - 1) against (last) -- get the
             * pair the wrong way round and the equal-key oracle still passes (the
             * compare order: port/v102c_acb/ALGORITHM.md). */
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
 * (the read sites, one per rung: the scanner section); ARCHIVE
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
 * (the read sites, one per rung: the scanner section); ARCHIVE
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

/* One directory level. Returns 1 when the count guard tripped.
 * the native prints the RECORD-LIMIT warning ("Too many files.\r\r\nCompress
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
  /* The entry lists are DYNAMIC. The native caps RECORDS at the
     * rung's limit; capping the number of DIRECTORY ENTRIES at
     * the same number reads the first 2048
     * entries of a flat directory (2046 files + `.` + `..`), never reaches the
     * record limit, and prints no message at all.  Read every
     * entry, cap the RECORDS. */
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
            /* DOS attribute matching: attribute 0 matches everything, otherwise
             * an entry matches iff (entry_attr & search_attr) != 0. */
            if ((attr == 0 || (eattr & attr)) && acb_dos_match(template, names[i])) {
                /* Count guard: TOP of every iteration */
                if (acb_nrecs == ACB_SCAN_MAX_RECS) {
          /* The native prints this through WriteLn, so each
                     * literal newline is CR CR LF -- MEASURED across the ranks
           * ("Too many files.\r\r\nCompress only N files.\r\r\n", 45 bytes, the FIRST
                     * bytes of stdout).  It is a WARNING that TRUNCATES the walk: the
                     * native then compresses the LIMIT records it collected (the
                     * banner and `Code size=` FOLLOW the message).  `return 1`
                     * still stops the recursion (the native unwinds); cmd_b_dir does
                     * not treat it as an abort. */
                    printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                           (unsigned)ACB_SCAN_MAX_RECS);
                    rc = 1;
                    break;
                }
                if (isdir) {
          /* bound the sub-directory list -- a level can hand us more
                     * entries than the native's own
                     * fixed array could hold (the native's list is an unchecked frame
                     * buffer, 13 bytes per entry; beyond it is native UB).  The bound
                     * equals the record cap, so it moves no reachable case. */
                    if (!acb_tail_is(names[i], ".") && !acb_tail_is(names[i], "..")
                        && acb_scan_npaths < ACB_SCAN_MAX_RECS) {
                        acb_scan_paths[acb_scan_npaths++] = strdup(paths[i]);
                    }
                } else if ((unsigned long long)st.st_size > (unsigned long long)ACB_SCAN_MAX_SIZE) {
                    printf("File %s is too large\r\r\n", names[i]);
                } else {
                    struct acb_scan_rec *r = &acb_recs[acb_nrecs++];
                    /* FIELD 0 = the accumulated sub-directory path of THIS
                     * level, copied verbatim.  The FindFirst template is arg1
                     * and is NOT written into the record (the record build:
                     * the scanner section). */
                    snprintf(r->path0, sizeof r->path0, "%s", prefix);
                    strncpy(r->name, names[i], sizeof r->name - 1);
                    r->name[sizeof r->name - 1] = 0;
          /* the native stores the DTA name, and the DOS
                      * kernel upper-cases it -- measured on THIS rung: a
                      * directory entry laid down lowercase ("dmp03.bin" on
                      * the lane image) reaches the 1.02c archive as
                      * "DMP03.BIN" (guest run work/102c_A, listing
                      * L_102c_A.LOG).  r->path keeps the host spelling so
                      * the payload reopens; the comparator and the catalogue
                      * see the same case the native's do.  Every committed
                      * corpus name is already upper case, so no committed
                      * byte moves. */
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

/* The whole walk: this level first, then every sub-directory in the
 * order it was discovered (traversal notes: the scanner section). */
/* role: (unlisted) cli scanner - recursive walk: this level first, then sub-directories in discovery order
 * interface: dirpath = directory to walk [in]; template = the DOS template [in]; prefix =
 *            the recursion prefix [in]; attr = the DOS attribute filter [in]; returns 1 on
 *            success; this level first, then sub-directories in discovery order. */
static int acb_scan_walk(const char *dirpath, const char *template,
                         const char *prefix, u32 attr) {
    /* `end` is the native's loop bound: read ONCE, after this level has
     * been collected and BEFORE any recursion.  It must be a local,
     * because the recursive call appends to acb_scan_npaths -- re-
     * reading that global as the loop bound makes
     * the bound grow under the loop and re-enters the same sub-directory,
     * recording 9 records for a 4-file tree.  MEASURED across the
     * rungs: the bound is a frame-local (the read sites: port/v102c_acb/ALGORITHM.md). */
    u32 base = acb_scan_npaths, end, i;
    if (acb_scan_level(dirpath, template, prefix, attr)) return 1;
    end = acb_scan_npaths;
    for (i = base; i < end; i++) {
        char next[ACB_SCAN_PREFIX_MAX];
        const char *leaf;
        /* THE DESCENT IS WHERE THE NEXT PREFIX IS BUILT, and what it does
         * is MUTATE A BUFFER -- it does not print:
         *   copy the parent field into the frame buffer;
         *   if the buffer is non-empty, append the separator (the length-0
         *     guard, measured on every rung -- port/v102c_acb/ALGORITHM.md, the scanner
         *     section);
         *   append this sub-directory's name;
         *   recurse with the new prefix, the FindFirst template still in
         *     the template slot.
         * The native statement beside this block is a BUFFER APPEND, not an
         * output routine, and prints nothing: two console lines that printed the
         * FindFirst template once per descent (`\*.*` per sub-directory, for
         * the "*.*" the recursion passes down) would be an embellishment.
         * MEASURED on all eight ranks over a
     * two-descent nested `*.*` walk (the native `*.*` walk captures
         * carry ZERO backslashes). */
        /* The next prefix.  A sub-directory's DTA name is its basename, which
         * is what acb_scan_paths[i] ends in; the native reads it out of the
         * DTA name field, and for any name that is already 8.3 the
         * basename IS the DTA name -- the same caveat the record's name
         * field already carries. */
        leaf = strrchr(acb_scan_paths[i], '/');
        leaf = leaf ? leaf + 1 : acb_scan_paths[i];
        /* Separator ONLY under a non-empty parent -- the length-0 guard,
         * measured on every rung (the scanner section). */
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
            if (stat(acb_recs[i].path, &st) == 0)
                mtime_to_dos(st.st_mtime, &dos_d, &dos_t);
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
 * half, copied from the single-file cmd_b so the two paths cannot
 * drift.  It returns 1 when it wrote an archive and 0 when it did not. */
/* Does this argument carry a DOS wildcard? A name containing
 * neither * nor ? is a literal file; anything else is the mask form the native walks.
 * Defined above cmd_b_dir because cmd_b_dir precedes cmd_b. */
/* role: (unlisted) cli scanner - does an argument carry a DOS wildcard (* or ?)
 * interface: arg = an argument word [in]; returns 1 when it contains '*' or '?'. */
static int has_mask(const char *arg) {
    return arg && (strchr(arg, '*') != NULL || strchr(arg, '?') != NULL);
}

/* role: (unlisted) cli b on several arguments - collect ONE argument's members into the
 *            shared scan accumulator.  The three argument shapes are exactly the
 *            ones cmd_b/cmd_b_dir already accept, with the same split rules:
 *            a wildcard (walk its directory with the pattern), a directory
 *            (walk it with its own basename as the start prefix), and a
 *            plain file (exactly one record, empty field 0).
 * interface: arg = one filespec off the command line [in]; returns the walk's
 *            code (1 = the record-limit warning, which TRUNCATES rather than
 *            aborts), 0 otherwise.
 * MEASURED SHAPE: the native's `b arc a1 a2 ...` composes EVERY filespec into
 * ONE archive (`Data size` on the three-record scale on
 * 1.08b/1.29b/2.00c; 1.01a/1.02c ignore the extra words).  A directory argument the single-arg
 * path would REFUSE (`.`, `..`, a trailing separator) simply contributes no
 * record here: no committed multi case passes one, and guessing where the
 * native's refusal would land inside a multi composition would be an
 * unmeasured console byte. */
static int acb_scan_add_arg(const char *arg) {
    struct stat st;
    char dirbuf[ACB_SCAN_PREFIX_MAX];

    if (has_mask(arg)) {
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
        const char *base = base_of(arg);
        if (base[0] == '\0' || !strcmp(base, ".") || !strcmp(base, ".."))
            return 0;
        return acb_scan_walk(arg, "", base, acb_scan_attr);
    }
    if (stat(arg, &st) == 0 && S_ISREG(st.st_mode)) {
        /* the plain-file form: one record, with the walk's own guards.  The
         * catalogue spelling is the DOS 8.3 UPPER form, exactly what
         * acb_scan_level stores, and the 4-byte stamp is filled by
         * acb_scan_build_text from this path's mtime. */
        if (acb_nrecs == ACB_SCAN_MAX_RECS) {
            printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                   (unsigned)ACB_SCAN_MAX_RECS);
            return 1;
        }
        if ((unsigned long long)st.st_size > (unsigned long long)ACB_SCAN_MAX_SIZE) {
            printf("File %s is too large\r\r\n", base_of(arg));
            return 0;
        }
        {
            struct acb_scan_rec *r = &acb_recs[acb_nrecs++];
            char dosbuf[sizeof r->name];
            r->path0[0] = '\0';       /* a literal name carries no prefix */
            dos_name(dosbuf, sizeof dosbuf, base_of(arg));
            snprintf(r->name, sizeof r->name, "%s", dosbuf);
            r->size = (u32)st.st_size;
            snprintf(r->path, sizeof r->path, "%s", arg);
        }
    }
    return 0;
}

/* role: (unlisted) cli b on several arguments - the native composes every filespec of
 *            `b arc a1 a2 ...` into ONE archive.  Collection goes through
 *            acb_scan_add_arg (wildcard / directory / one record per argument);
 *            placement is the native's own extension-then-size qsort in
 *            acb_scan_build_text; the console echoes the ARGUMENTS in command
 *            order, because that is what the native's echo is (the RECORD order
 *            follows the extension-then-size sort: reversing the command line
 *            leaves the archive byte-identical).
 *
 *            THE ENCODE/WRITE HALF IS cmd_b_dir's, VERBATIM: this is the scan
 *            path, so it uses the same one-shot driver call and the same plain
 *            3-byte header via acb108_ctx_build_header() with the staged context
 *            cell CLEAR.  That is why `acb108_ctx_stage_for_b()` must run here
 *            too: this path bypasses cmd_b, which is where the native's context
 *            block runs, and a stale/absent stage is exactly the class of state
 *            that crashes a session.  No committed multi case names a
 *            context, so the stage is a no-op on every measured cell, but the
 *            call keeps the two b paths structurally identical.
 * interface: arch_out = the archive path to write [in]; args = the filespec
 *            vector, argv[3..] [in]; nargs = its length [in]; returns the
 *            write/encode code (0 = written), like cmd_b and cmd_b_dir. */
static int cmd_b_multi(const char *arch_out, char **args, int nargs) {
    u32 text_len = 0, cat_len = 0;
    u8 *text;
    int i, rc;
    char echo[4096];
    size_t off = 0;

    acb108_b_stop = 0;
    clock_t c0 = clock();

    /* the native's `b` context block (0x56f1) runs once, early -- see cmd_b */
    if (!acb108_ctx_stage_for_b()) return 1;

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
    if (!text) {
        printf("Nothing do%s", ACB_NOTHING_EOL);
        acb108_b_stop = 1;
        return 0;
    }
    if ((unsigned long long)text_len - (unsigned long long)cat_len <= 256ull) {
        printf(ACB_TOO_SMALL_FMT);
        free(text);
        return 0;
    }
    banner();
    /* 1.08b COMP split (measured logc/ABN.LOG): "Compress :  " CRLF, then
     * "<argv filespecs>  Data size= %-10u" CRLF -- the multi echo is the
     * argument list as typed, joined by single spaces, exactly as the native
   * prints it (the native 1.08b multi-log captures). */
    printf("Compress :  \r\r\n");
    printf("%s  Data size= %-10u\r\r\n", echo, text_len);
    u32 plen; u8 *payload = acb_core_encode_stream_at(text, text_len, 0, &plen);
    u8 *arch = malloc(7 + plen);
    u32 hl = acb108_ctx_build_header(arch, cat_len, 8u);
    memcpy(arch + hl, payload, plen);
    rc = write_archive(arch_out, arch, hl + plen);
    free(arch); free(text); free(payload);
    if (rc == -2) return 0;                 /* the native's volume ceiling: it aborts mid-write, exit 0 */
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }

    u32 dsize = text_len;
    u32 rdiv = (8u * dsize) / 100u;
    u32 bits = acb_core_last_bits();
    printf("Code size= %u  Ratio = %u%% ", plen, rdiv ? bits / rdiv : 0u);
    printf(" Time = %lu sec.       \r\r\n", (unsigned long)((clock() - c0) / CLOCKS_PER_SEC));
    return rc;
}

/* role: (unlisted) cli b on a directory - walk, sort, build text, encode and write the archive
 * interface: arch_out = archive path to write [in]; file_in = directory argument [in];
 *            returns 1 when an archive was written, 0 otherwise. */
static int cmd_b_dir(const char *arch_out, const char *file_in) {
    u32 text_len = 0, cat_len = 0;

    u8 *text;
    acb_scan_reset();
    /* Top level, and arg2 = the hardcoded EMPTY literal the native passes right
     * before the scan -- the SECOND of two arguments, so it is arg2 (the argument
     * order and the literal cells: the scanner section).  So field 0
     * is the empty string for every top-level member and stays byte-for-byte
     * what it has always been.
     * arg1 here is the FindFirst TEMPLATE cell (it is NOT written into any
     * record); "" and "*.*" are indistinguishable to acb_dos_match, so the
     * port keeps "". */
      /* the walk takes DIRECTORY and TEMPLATE separately -- that is how v123c
       * calls it, and how the native's own FindFirst/FindNext is shaped.  Passing
       * ONE string in the directory slot stats a template as a directory, the
       * walk returns without a record, and the port prints the native `Nothing do`. */
      const char *dir_in = file_in, *tmpl = "", *prefix = "";
      char dirbuf[ACB_SCAN_PREFIX_MAX];
      if (has_mask(file_in)) {
     /* the argument splits at its LAST separator, as DOS
           * FindFirst does -- the text before it is the DIRECTORY the search runs
           * in, the text after it is the pattern.  MEASURED on this rung's own
           * native 1.08b forms path capture:
           * `A\*.TXT` walks A (1 file F.TXT, prefix ""), `C:\CORPUS\A\*.*` walks
           * that dir recursively (F.TXT + B\F.TXT, prefix ""), and `*.*` from
           * inside is the SAME archive as the absolute `C:\CORPUS\*.*` (ABSM ==
           * 108b_MASK).  All leave the walk start prefix "".  Passing
           * dir_in "." and the WHOLE argument as the template cannot match
           * (acb_dos_match) and prints `Nothing do`. */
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
     /* the walk's START PREFIX for a DIRECTORY argument IS
           * the LAST path component of that argument -- measured, not inferred, on
     * the fresh 1.08b directory-argument captures:
           *   `b ABS.ACB  C:\CORPUS`   (cd \CORPUS) -> prefix CORPUS, Data 9141
           *   `b REL.ACB  CORPUS`      (cd \)       -> the SAME archive 5ec92357...
           *   `b ROOT.ACB \CORPUS`     (cd \)       -> the SAME archive
           *   `b SUB.ACB  C:\CORPUS\A` (cd \CORPUS) -> prefix A, Data 6768
           * and cross-rank on 2.00c (`b DOT.ACB ..\A.B` -> prefix A.B,
      * the native 2.00c DOT listing). This is the same component
           * the native's own recursion accumulates, so for this form the top-level
           * field is NOT "".  A hardcoded "" reproduces
           * the port's own `*.*` archive instead.
           * `.` and `..` are REFUSED by the native -- also measured, not guessed:
           *   the DOT capture    (cd \CORPUS,  arg .)  = these two lines
           *   the DOTDOT capture (cd \CORPUS\A, arg ..) = these two lines
           * and every rank's dir-argument capture (arg .); `l` then prints
           * `Error archive file`, i.e. NO archive is created.  The terminator is
           * the native's CR CR LF, taken from those captured bytes. */
          const char *base = base_of(file_in);
     /* a TRAILING separator leaves the last component empty --
           * the DOS filespec has an empty pattern, FindFirst finds nothing, and the
           * native prints `Nothing do` (13 B) and writes NO archive.  MEASURED
           * byte-identically here (108b_FORMS_TSL.LOG) and on every other rung
      * (the native forms captures): `C:\CORPUS\`,
           * `CORPUS\` and `\` all refuse, no archive (md5 c327d5c5...). */
          if (base[0] == '\0') {
              printf("Nothing do\r\r\n");
              acb108_b_stop = 1;
              return 0;
          }
          if (!strcmp(base, ".") || !strcmp(base, "..")) {
              /* MEASURED: the `ERROR: CAN'T CHANGE DIR` line is the
               * RECURSIVE walk's own refusal -- a FLAT key (`bf`) never issues it,
               * and `bf X.ACB .` prints `Nothing do` alone (13 B, rc 0). */
              if (!acb_cmd_flat) printf("ERROR: CAN'T CHANGE DIR\r\r\n");
              printf("Nothing do\r\r\n");
              acb108_b_stop = 1;
              return 0;
          }
          prefix = base;
      }
   /* a nonzero walk return is the RECORD-LIMIT warning, NOT an
       * abort -- the native prints it and then compresses the records it collected
    * (the `Too many files` message is FOLLOWED by the banner and `Code size=`)
       * -- the scan is NOT reset here; the walk already printed
       * the native bytes. */
      (void)acb_scan_walk(dir_in, tmpl, prefix, acb_scan_attr);
    text = acb_scan_build_text(&text_len, &cat_len);
    acb_scan_reset();
    if (!text) {
        /* MEASURED: a MASK whose FindFirst matches nothing exits 1 --
         * the only nonzero status the compress verb has -- while a directory that
         * scanned nothing stays 0. */
        printf("Nothing do%s", ACB_NOTHING_EOL);
        acb108_b_stop = 1;
        return has_mask(file_in) ? 1 : 0;
    }
    /* the native's own bound is (Data size - catalog length) > 256, NOT a bare
     * 257 (the admission bound: the scanner section). */
    if ((unsigned long long)text_len - (unsigned long long)cat_len <= 256ull) {
        printf(ACB_TOO_SMALL_FMT);
        free(text);
        return 0;
    }
    clock_t c0 = clock();
    banner();
    printf("Compress :  \r\r\n");
    printf("%s  Data size= %-10u\r\r\n", file_in, text_len);
    u32 plen; u8 *payload = acb_core_encode_stream_at(text, text_len, 0, &plen);
    u8 *arch = malloc(3 + plen);
  arch[0] = (u8)cat_len;     /* CATALOGUE LENGTH IS WRITTEN ACROSS BYTES 0..1, NOT ONE BYTE.
     * This is the write-side twin of the read side. Measured on the
         * pinned native captures: byte 0 is correct -- `(u8)cat_len` equals the
         * native's byte 0 on all six rungs -- and byte 2 is correct too.  The
         * byte that carries the HIGH catalogue bits is byte 1: the native writes
         *   0x80 | ((cat_len >> 8) & 0x7f)
         * and its headers read
         *   101a 62 81 08 (cat_len 354), 102c 62 81 10 (354),
         *   113b be 81 68 (446), 117a be 81 90 (446), 123c be 81 c0 (446), 200c be 81 08 (446)
         * (the header-byte census and the derivation: port/v102c_acb/ALGORITHM.md, header bytes).
         * Bit 7 of byte 1 stays SET: it is the context flag on 113b..200c and the
         * version marker on 101a/102c, and every native capture has it set. */
        arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));;
        arch[2] = 0x40;
    memcpy(arch + 3, payload, plen);
    int rc = write_archive(arch_out, arch, 3 + plen);
    free(arch); free(text); free(payload);
    if (rc == -2) return 0;                 /* the native's volume ceiling: it aborts mid-write, exit 0 */
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u32 dsize = text_len;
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
    acb108_b_stop = 0;
  /* elapsed-time measurement for the Time field, mirroring v200c_acb.
     * The Time field must print 0 where a wall-clock second would print the
     * CURRENT second -- the stdout gate catches the difference.  Also mirrors v101a_acb.
     * "Nothing do", the too-small notice and "Disk full!" are CR CR LF: MEASURED
     * "Nothing do" (13 B) and the too-small notice -- "The file(s)..." on 1.08b,
     * 70 B -- from the native 1.08b refusal captures, and "Disk full!" (31 B)
     * from the native abort captures. */
    clock_t c0 = clock();
  /* the CATALOGUE NAME is the DOS 8.3 name, and DOS
     * UPPER-CASES it -- the same rule the directory-walk path below applies.
   * Storing `base_of(argv)` VERBATIM archives `C:\CORPUS\abn.txt` as
     * `abn.txt` while the native archives `ABN.TXT`.  MEASURED on all eight
     * rungs (the native name-case captures): native
     * U.ACB == native L.ACB byte-for-byte, and the same equality holds with
     * the file's RAW FAT entry laid down lower-case -- so the normalisation is
     * to the UPPER 8.3 spelling, not to argv and not to the DTA's stored case.
     * The display line still echoes `file_in` AS INVOKED, which is also what
     * the native prints. */
    char namebuf[256];
    dos_name(namebuf, sizeof namebuf, base_of(file_in));
    const char *name = namebuf;
    /* the `b` context block (0x56f1) runs ONCE, early, before the
     * walk/encode -- it sets the header bit and the tag, or refuses the
     * native-fault path before the banner. */
    if (!acb108_ctx_stage_for_b()) return 1;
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
        printf("\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n");
        free(fdata);
        return 0;
    }
    size_t nlen = strlen(name);
    if (nlen == 0 || nlen > 250) { fprintf(stderr, "bad name len\n"); return 1; }
    /* 1.08b: the catalog record is the 16 B layout --
     * path0 "" + name + 0x00 + size:LE24 + stamp:LE32, so
     * cat_len = nlen + 9 (ABN 7+9 = 16 = 0x10). */
    u32 cat_len = (u32)(nlen + 9);            /* archive byte0: catalog size */
    /* Model text (1.08b):
     *   [0x00][name][0x00][file_size:LE24][stamp:LE32][file data]
     * record_len = nlen + 9 = the record size; "Data size" = record_len + flen
     * (ABN: 16 + 6601 = 6617).  The ancestor's 12 B record
     * (record_len = nlen + 5) is replaced by the widening. */
    u32 record_len = (u32)(nlen + 9);
    u8 *text = malloc(record_len + flen);
    text[0] = 0x00;
    memcpy(text + 1, name, nlen);
    text[nlen + 1] = 0x00;
    text[nlen + 2] = (u8)(flen & 0xff);
    text[nlen + 3] = (u8)((flen >> 8) & 0xff);
    text[nlen + 4] = (u8)((flen >> 16) & 0xff);
    {
        /* the packed stamp: mtime -> DOS date/time, the 1.13b-class
         * packing (the pin 1997-04-25 02:00 round-trips; the
         * byte-exact arbiter checks). */
        struct stat st;
        u16 dos_d = 0, dos_t = 0;
        u32 stamp = 0;
        if (stat(file_in, &st) == 0)
            mtime_to_dos(st.st_mtime, &dos_d, &dos_t);
        stamp = pack_stamp(dos_d, dos_t, ACB_STAMP_ATTR_NORMAL);
        text[nlen + 5] = (u8)(stamp & 0xff);
        text[nlen + 6] = (u8)((stamp >> 8) & 0xff);
        text[nlen + 7] = (u8)((stamp >> 16) & 0xff);
        text[nlen + 8] = (u8)((stamp >> 24) & 0xff);
    }
    memcpy(text + record_len, fdata, flen);
    free(fdata);

    banner();
    /* 1.08b COMP split (measured logc/ABN.LOG): "Compress :  " CRLF, then
     * "<argv file>  Data size= %-10u" CRLF -- the name moved to its own
     * line (the 1.02c single line "Compress :  <name>  Data size= ..."
     * is split across the two rungs). */
    printf("Compress :  \r\r\n");
    printf("%s  Data size= %-10u\r\r\n", file_in, record_len + flen);

    /* encode = ONE driver call over the whole model text (the call shape: port/v102c_acb/ALGORITHM.md).
     * with a carried context the session is the container-primed one;
     * without one it is the ordinary fresh encode. */
    u32 plen; u8 *payload = acb108_ctx_encode_for_b(text, record_len + flen, &plen);
    u8 *arch = malloc(7 + plen);
    /* the header is BUILT by acb108_ctx_build_header(), which
   * writes the 3 measured plain bytes (cat_len across bytes 0..1 and
     * byte 2 = version<<3 = 0x40) and APPENDS the 4-byte tag on a
     * context archive, returning 3 or 7.  The measured headers: Q2_PLAIN.ACB
     * `10 80 40` and Q3_CTX.ACB `10 00 40 4e 0e 7d ee`. */
    u32 hl = acb108_ctx_build_header(arch, cat_len, 8u);
    memcpy(arch + hl, payload, plen);
    int rc = write_archive(arch_out, arch, hl + plen);
    free(arch); free(text);
    if (rc == -2) return 0;                 /* the native's volume ceiling: aborts mid-write, exit 0 */
    if (rc) {
        /* 1.02c: non-interactive "Disk full!" + abort on write failure (port/v102c_acb/ALGORITHM.md) */
        printf("Disk full!\r\r\nProcess aborted\r\r\n");
        return 1;
    }

    /* "Code size= %u  Ratio = %u%% " (no leading space; the last
     * Passed line ends with \r and Code overwrites it - serial COMP:SRC:
     * "...92 % \rCode size= 7484  Ratio = 28%  Time = 0 sec.       \r\n";
     * the literal: port/v102c_acb/ALGORITHM.md, literal census). */
    u32 dsize = record_len + flen;
  /* the native's OWN ratio arithmetic (the shape and the cells:
     * port/v102c_acb/ALGORITHM.md, the COMP-line section):
     *   Ratio = A / (B/100),  A = code BITS,  B = text bits = 8*dsize.  Two
     *   zeroing steps before each division, so BOTH divisions truncate --
     *   the inner one first, which is the whole point: (8*dsize)/100
     *   truncates BEFORE A is divided by it, so this is NOT (A*100)/(8*dsize)
     *   and NOT a rounded percentage.
     *   The `plen*100/dsize` shape is wrong twice over: wrong operand (bytes
     *   for bits) and wrong shape.  It gives 57% where the native gives 58% on
     *   REPSRC51.BIN (A=2438, rdiv=42, 2438/42=58) -- the only 1.01a/1.02c cell
     *   that separates them.  Measured 11/11 and 11/11 on the two rungs.
     *   rdiv can only be 0 for dsize<=12, which ACB_MIN_SIZE 257 excludes. */
    u32 rdiv = (8u * dsize) / 100u;
    u32 bits = acb_core_last_bits();
    printf("Code size= %u  Ratio = %u%% ", plen, rdiv ? bits / rdiv : 0u);
    printf(" Time = %lu sec.       \r\r\n", (unsigned long)((clock() - c0) / CLOCKS_PER_SEC));
    /* THE RENEWAL, after the ratio line -- the native writer 0x7563 runs only
     * when a context NAME was given (and only on a verb whose session set the
     * progress cell, i.e. `b`/`r`, never `l`).  A name whose file is ABSENT is
     * CREATED here (NOFILE.Z -> R2.CTX); a Read_Only container makes
     * acb108_ctx_renew_file() fail SILENTLY and no line is printed. */
    if (g108_ctx_name) acb108_ctx_renew_file(g108_ctx_name);
    return rc;
}

/* ===================================================================
 * THE TWO `b` TAILS.
 *
 * `bf` vs `b` is ONE attribute cell and nothing else, and it lives ENTIRELY
 * in the scanner: `b` searches with the
 * directory bit set and walks subdirectories, `bf` searches files only.  The
 * cell, its two writers, its one reader and the suffix comparisons the
 * scanner uses to skip the "." / ".." entries: port/v102c_acb/ALGORITHM.md, the scanner
 * section.  The flat-file case and the directory case are both exercised by the
 * gate.
 *
 * `bN` / `bfN`: the volume size is parsed exactly as the native parses it (see
 * acb_parse_key) and lands in acb_cmd_vol_kb in bytes (N << 10, default 1024,
 * no suffix = -1 = the native's all-ones "decide automatically").  The writer
 * splits the stream into ".00b", ".01b", ... parts at the parsed size
 * (`write_archive`); the last part is `<stem>.acb`.
 * =================================================================== */

/* Forward declarations: the .acp READER helpers live in the DPE block further
 * down (they are built on the codeword pipeline); the reading verbs above use
 * them for the PROTECTED arm of the measured open chain. */
static int acb108_open_chain(const char *arg, char *out, size_t cap, int *is_prot);
static u8 *slurp_set(const char *arg, u32 *len_out, int *incomplete);
static int acb108_acp_restore_fail(const char *what, const char *path);
static int acb108_deprotect_set(const char *arg, const char *psw,
                                unsigned psw_len, char *acb_out,
                                size_t acb_cap);
static int acb108_restored_name(const char *cw, int last, char *out, size_t cap);
static u8 *acb108_l_protected(const char *path, const char *psw, unsigned psw_len,
                              u32 *len_out);

/* -- l: list --------------------------------------------------------------- */
/* Real L-path: clears the progress flag and prints each catalog record name
 * + CRLF.  Serial [LIST:ABN] and the committed capture
 * the native 1.02c LOGL capture is exactly
 *   41 42 4e 2e 54 58 54 0d 0d 0a   "ABN.TXT" CR CR LF   -- 10 bytes,
 * a BARE name; all 22 LOGL captures of this rung say the same, and their md5s
 * are IDENTICAL to 1.01a's for the same member.  Hence "%s\r\r\n": the app wrote
 * name + LF and the DOS text device turned the LF into CR LF, the same convention
 * banner()/the b/r lines already use.
 *
 * [SKIP] -- UNRESOLVED CONFLICT, left on the capture side deliberately.
 * The native's list loop does NOT print the bare name: its code says
 * `name + '\' + record[1] + LF` (the loop shape and the two list literals,
 * "%s\%s\n" and "%s\n" -- the 1.02c twin loop; the address-level
 * transcription on every rung: port/v102c_acb/ALGORITHM.md, the list section), while 264
 * md5-verified native captures show no backslash, and 1.13b's twin loop has
 * no backslash either.  Both cannot be right.  The captures win here: they
 * are the only ORACLE in the repo for this cell, and `l` is not covered by
 * the stdout gate at all (that script builds only LOGC and LOGR cells;
 * its LOGL listing lands in `onl` and is never used).  Settling it needs one
 * native run: stop at the list format call with the record pointer in hand
 * and read record[1] -- the CWSDPMI/boot images that harness needs are NOT
 * in the repo. */
/* role: (unlisted) cli l - list the archive's catalogue members (header trio + one row per record + total)
 * interface: arch_in = archive path [in]; psw/psw_len = the password cell, used only when the
 *            resolved archive is protected [in]; returns 1 on success; prints the catalogue
 *            record names. */
static int cmd_l(const char *arch_in, const char *psw, unsigned psw_len) {
    char path[4096];
    int prot = 0;
    u32 alen; u8 *arch;
    int vol_incomplete = 0;

    /* THE MEASURED OPEN CHAIN (0x5068 arg 0).  `l` is a READING verb, so it
     * resolves `.00b` -> `.acb` -> `.00p` -> `.acp`; the last two are PROTECTED
     * and are decoded into the archive before the prologue.  Failure to resolve
     * prints the measured `Error archive file` + `Process aborted` (LNONE).
     * A `.00b` FIRST SLICE is joined: the catalogue lives in it, so `l`
     * lists with or without the rest of the set -- the native never needs the
     * tail here, and an incomplete set is only noted on stderr. */
    arch = slurp_set(arch_in, &alen, &vol_incomplete);
    if (arch) {
        if (vol_incomplete)
            fprintf(stderr, "acb: '%s' is a multi-volume set with a missing tail and no "
                    "<stem>.acb fallback -- only the slices present were read\n", arch_in);
    } else if (acb108_open_chain(arch_in, path, sizeof path, &prot) != 0) {
        archive_error();
        return 1;
    } else if (prot) {
        /* 0x5dec: `This archive is protected.` comes BEFORE any decode, and `l`
         * never writes -- the decoded archive is a private buffer. */
        arch = acb108_l_protected(path, psw, psw_len, &alen);
        if (!arch) return ACB_RC_UNIMPLEMENTED;
    } else {
        arch = slurp(path, &alen);
    }
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();            /* serial [LIST:SMALL]: Error + Process aborted */
        return 1;
    }
    /* THE READING PROLOGUE (the `l` copy reached from 0x5068).
     * Read the 3 header bytes -> Required pair when bit 7 is clear and NO
     * context name was given (measured) -> the flag [0xc848] -> the
     * notice when the archive IS a context archive -> the version gate, STRICT
     * {8} (all four `cmp al,8` sites; the 68 B body is `cmp`-identical to the
     * `r` path's).
     * The Required pair, the notice and the version gate are
     * ONE prologue, exactly as the native's own body. */
    int flag = 0;
    if (!ctx_read_prologue(arch, &flag)) { free(arch); return 1; }

    /* THE `l`-PATH CONTEXT BLOCK (0x6180, gated on the NAME).  The native reads
     * the context's first four bytes into [0xc854] and treats a READ FAILURE as
     * the Invalid pair UNCONDITIONALLY (0x61a8); a read OK CONTINUES with NO
     * third message on this verb.  The tag COMPARE itself is the shared helper
     * 0x42f4 (0x431a `cmp eax,[0xc854]`, mismatch -> 0xb75a @0x4327).  No corpus
     * cell stages a MATCHING container for `l`, so the carried decode below is
     * UNMEASURED and says so on stderr. */
    u8 *cont = NULL; u32 contlen = 0;
    int chained = 0;
    if (g108_ctx_name) {
        u32 ctag = 0, atag = 0;
        if (!acb108_ctx_read_tag(g108_ctx_name, &cont, &contlen, &ctag)) {
            ctx_invalid();                             /* 0x61a8 */
            free(arch);
            return 1;
        }
        if (flag) {
            if (!acb108_ctx_arch_tag(arch, alen, &atag) || atag != ctag) {
                ctx_invalid();                         /* the 0x431a / 0x4327 compare */
                free(cont); free(arch);
                return 1;
            }
            chained = acb108_ctx_load(cont, contlen);
            fprintf(stderr, "acb108: `l` on a CONTEXT archive whose container PARSES -- the "
                            "carried catalogue decode is UNMEASURED on 1.08b (the capture has "
                            "no such cell); the listing below is this port's own claim\n");
        }
    }

    u32 cat_len = (u32)arch[0] | ((u32)(arch[1] & 0x7f) << 8);
    /* 1.08b header: byte1 carries the context flag in bit 7 and the high
     * cat_len bits (0 on the 11-file corpus); byte2 carries the version. */
    /* THE PAYLOAD FOLLOWS A 7-BYTE HEADER (3 + the 4-byte tag) ON A CONTEXT
     * ARCHIVE and 3 bytes otherwise. */
    if (flag && alen < 7u) { free(cont); free(arch); archive_error(); return 1; }
    const u8 *payload = arch + (flag ? 7u : 3u);
    u32 plen = alen - (flag ? 7u : 3u);

    u32 n1;
    u8 *cat;
    if (flag && chained) {
        /* A carried container runs ONE session whose argument is the CATALOGUE
         * LENGTH -- a FIRST pass, so the carry's no_catalog margin applies (the
         * native's [0xb628] stays 0 before any catalogue is parsed).  UNMEASURED
         * on 1.08b (no committed cell stages a MATCHING container for `l`); the
         * carried-session CORE itself is the one the CTX-108B gate measures. */
        u32 fsz = cat_len;
        acb108_ctx_begin(0, payload, plen);
        acb108_ctx_carry(&fsz, 1);
        cat = acb108_ctx_run(fsz, 1, &n1);
    } else {
        acb_core_reset_first_call();
        cat = acb_core_decode_stream_at(payload, plen, cat_len, 0, &n1);
    }
    if (!cat || n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }
    /* 1.08b listing (the `l` capture of ABN.TXT, CRs stripped): the header trio,
     * a blank line, one row per record
     *   "%-10u%02u:%02u:%02u  %02u:%02u  %s  " + [sub \] name,
     * a blank line, then "Total ... %u bytes" WITHOUT the 1.23c
     * "( N file(s) )" count.  The 16 B record walk:
     * [path][0][name][0][size:LE24][stamp:LE32], stride mlen+nlen+9.
     * Byte-identical to the 1.13b listing (both oracles print
     * 04:25:97 02:00 a... on the pin). */
    /* 0xbbb5 IS the literal "Contents of archive  %s.acb:\n": the argument is
     * the STEM (0xc6e8), and the extension is part of the format string.  So a
     * bare `l LA` (LA.ACP on disk) still labels the listing LA.acb -- measured
     * (ACPRES LACP/LACB/LBOTH all print `<stem>.acb`). */
    char disp[1024];
    strip_ext(disp, sizeof disp, arch_in);
    printf("Contents of archive  %s.acb:\r\r\n", disp);
    printf("Size        Date    Time   Attr  Name\r\r\n");
    printf("bytes     mm:dd:yy  hh:mm  ahrs\r\r\n");
    printf("\r\r\n");
    u32 pos = 0;
    u32 total_size = 0;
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
        u32 name_off = (u32)(mlen + 1);
        u32 rec_len = (u32)mlen + (u32)nlen + 9;
        if (pos + rec_len > cat_len) break;
        u32 fsize = ((u32)cat[pos + name_off + nlen + 1]
                  | ((u32)cat[pos + name_off + nlen + 2] << 8)
                  | ((u32)cat[pos + name_off + nlen + 3] << 16));
        u32 stamp = ((u32)cat[pos + name_off + nlen + 4]
                  | ((u32)cat[pos + name_off + nlen + 5] <<  8)
                  | ((u32)cat[pos + name_off + nlen + 6] << 16)
                  | ((u32)cat[pos + name_off + nlen + 7] << 24));
        u16 dos_date = 0, dos_time = 0;
        unpack_stamp(stamp, &dos_date, &dos_time);
        u8 d_day  = (u8)(dos_date & 0x1f);
        u8 d_mon  = (u8)((dos_date >> 5) & 0x0f);
        u8 d_year = (u8)(((dos_date >> 9) & 0x7f) + 80);
        u8 t_hour = (u8)((dos_time >> 11) & 0x1f);
        u8 t_min  = (u8)((dos_time >> 5) & 0x3f);
        const char *attr = stamp_attr_str(stamp);
        printf("%-10u%02u:%02u:%02u  %02u:%02u  %s  ",
               fsize, d_mon, d_day, d_year, t_hour, t_min, attr);
        if (mlen) printf("%s\\", fmask);
        printf("%s\r\r\n", fname);
        total_size += fsize;
        pos += rec_len;
    }
    printf("\r\r\nTotal ... %u bytes\r\r\n", total_size);

    free(cont);
    free(arch);
    return 0;
}

/* -- the catalog RECORD WALK (restore side) ---------------------------------
 *
 * SAME SHAPE AS v101a_acb's `catalog_record_walk`, which is transcribed from the
 * 1.01a image (the walk shape and its measurements: port/v102c_acb/ALGORITHM.md, the list
 * section); the two rungs differ on the coder, not on the catalogue, and
 * the shape is MEASURED here from the pinned 1.02c capture:
 * `Data size= 2050` for the five-member SHORT fixture = cat_len 50 + sum 2000,
 * and 50 = 5 records x (mlen 0 + 1 + nlen 5 + 1 + 3) -- no stamp field, which
 * is the same `ACB_SCAN_STAMP_BYTES 0` the WRITE side uses.  The
 * LIST handler above walks the identical tiling and is byte-equal to the pinned
 * `102c_short_L.LST` on all five records.
 *
 *     loop:  n0 = strlen(cat+cursor); cursor += n0 + 1      ; FIELD 0 -> sub
 *            n1 = strlen(cat+cursor); cursor += n1           ; name    -> name
 *            size = LE32(cat+cursor) >> 8                    ; 3-byte size
 *            cursor += 4
 *            stamp = LE32(cat+cursor)                         ; 1.08b: 4-byte
 *            cursor += 4
 *            until cursor >= cat_len
 *
 * `>> 8` folds the name's own NUL into the discarded low byte, which is why
 * the size reads as a LE24 and the record advances by n0 + n1 + 9 on this
 * rung (n0 + n1 + 5 on the ancestor 12 B shape).
 *
 * THE NATIVE HAS NO SHAPE TEST HERE -- the loop condition is `cursor < cat_len`
 * and nothing else -- so `*incomplete` (a read that would leave the decoded
 * window) is the port's stand-in for the native's unbounded strlen, NOT a
 * guard the native performs.
 */

/* One decoded catalogue record.  The pointers alias the decoded catalogue
 * buffer `cat`, which must stay alive until every member has been written. */
struct acb_dec_rec {
    const char *sub;    /* FIELD 0: accumulated sub-directory path, "" at top level */
    const char *name;   /* the member's 8.3 name                                  */
    u32         size;   /* the record's own LE24 size                             */
    u32         stamp;  /* the 1.08b packed stamp (the 16 B record); 0 on the */
                       /* ancestor 12 B shape                                   */
};

/* role: (unlisted) cli catalog - bounded strlen inside the decoded catalog window (-1 if no NUL)
 * interface: cat = decoded catalog bytes [in]; cat_len = its length [in]; from = start
 *            offset of the name [in]; returns the name length, or -1 when no NUL is found
 *            inside the window. */
static long name_len_bounded(const u8 *cat, u32 cat_len, u32 from) {
    for (u32 i = from; i < cat_len; i++)
        if (cat[i] == 0) return (long)(i - from);
    return -1;
}

/* Records at least 9 bytes long on this rung (empty field 0, empty name,
 * 3-byte size + 4-byte stamp), so cat_len/9 + 1 is a hard upper bound on
 * the count.  cat_len on this rung is 15 bits wide
 * (`b0 | ((b1 & 0x7f) << 8)`), so the bound is COMPUTED, not a constant. */
/* role: (unlisted) cli catalog - walk the decoded 16 B records, collect names/sizes/stamps and the size sum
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
    if (cat_len == 0) return 0;                     /* the `cat_len == 0` early out */
    for (;;) {
        long n0 = name_len_bounded(cat, avail, cur);
        if (n0 < 0) { *incomplete = 1; return nrec; }
        const char *sub = (const char *)cat + cur;
        cur += (u32)n0 + 1;
        long n1 = name_len_bounded(cat, avail, cur);
        if (n1 < 0) { *incomplete = 1; return nrec; }
        const char *nm = (const char *)cat + cur;
        cur += (u32)n1;
        if (cur + 4 > avail) { *incomplete = 1; return nrec; }
        u32 sz = ((u32)cat[cur] | ((u32)cat[cur + 1] << 8) |
                  ((u32)cat[cur + 2] << 16) | ((u32)cat[cur + 3] << 24)) >> 8;
        cur += 4;
        /* 1.08b: the 4-byte packed stamp after the 3-byte size (the
         * 12B->16B widening) - the record advances by 8, not 4. */
        u32 st = 0;
        if (cur + 4 > avail) { *incomplete = 1; return nrec; }
        st = ((u32)cat[cur] | ((u32)cat[cur + 1] << 8) |
              ((u32)cat[cur + 2] << 16) | ((u32)cat[cur + 3] << 24));
        cur += 4;
        if (nrec >= rec_max) { *incomplete = 1; return nrec; }
        rec[nrec].sub   = sub;
        rec[nrec].name  = nm;
        rec[nrec].size  = sz;
        rec[nrec].stamp = st;
        nrec++;
        *size_sum += sz;                 /* `Data size` is cat_len + the SUM of ALL */
        if (cur >= cat_len) break;
    }
    return nrec;
}

/* -- r: restore ------------------------------------------------------------ */
/* role: (unlisted) cli r - restore every catalogue member into outdir (1.08b version gate + stamp mtime)
 * interface: arch_in = archive path [in]; outdir = restore directory [in]; psw/psw_len = the
 *            password cell, used only when the resolved archive is protected [in]; returns 1
 *            on success; every catalogue member is written into outdir. */
static int cmd_r(const char *arch_in, const char *outdir, const char *psw, unsigned psw_len) {
    clock_t c0 = clock();
    char disp[1024];
    strip_ext(disp, sizeof disp, arch_in);   /* RT display name */
    char path[4096], acbpath[4096];
    int prot = 0;
    int vol_incomplete = 0;
    u32 alen; u8 *arch;

    /* THE MEASURED OPEN CHAIN (0x5068 arg 0), exactly as for `l`: `.00b` ->
     * `.acb` -> `.00p` -> `.acp`.  The native opens FIRST and prints `Error
     * archive file` + `Process aborted` when nothing resolves (RNONE, 39 B --
     * no banner), which is why this precedes everything else.
     * A `.00b` first slice is JOINED with the rest of the set; the
     * `.acb` fallback and the missing-tail abort are slurp_set's. */
    arch = slurp_set(arch_in, &alen, &vol_incomplete);
    if (!arch) {
        if (acb108_open_chain(arch_in, path, sizeof path, &prot) != 0) {
            archive_error();
            return 1;
        }
        arch = slurp(path, &alen);
    }
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();            /* serial [RT:SMALL]: Error + Process aborted, NO banner */
        return 1;
    }
    /* THE READING PROLOGUE (the `r` copy, native 0x607b).  Read the
     * 3 header bytes -> Required pair when bit 7 is clear and NO context name was
     * given (68 B, `cmp`-identical to `l`'s) -> the flag [0xc848] ->
     * the notice when the archive IS a context archive (its first line) ->
     * the version gate, STRICT {8} (the `cmp al,8` sites).
     * The Required pair, the notice and the gate are ONE prologue, exactly as
     * the native's own body, and the Required pair precedes the banner (that
     * route prints no banner). */
    int flag = 0;
    if (!prot) {
        if (!ctx_read_prologue(arch, &flag)) { free(arch); return 1; }
        /* THE BANNER IS UNCONDITIONAL AND SITS RIGHT AFTER THE PROLOGUE, BEFORE the
         * name block and before the decode -- the measured order is notice, then
         * the two banner lines, then the Invalid pair; a plain archive carries the
         * banner too. */
        banner();
    } else {
        /* THE PROTECTED ORDER IS THE REVERSE (native 0x5b9a open -> 0x5bd9 banner
         * -> 0x5bf3 [0xb62c] -> 0x5bfc 0x687c deprotect -> 0x5c03 reopen ->
         * prologue inside that open): banner, then `ACB Deprotect running...`
         * plus the decode, then the prologue runs on the DECODED bytes. */
        banner();
        /* 0x687c: the SAME set loop `d` runs -- not the one codeword the open
         * chain happened to resolve (`path` is only the FIRST `.NNp`). */
        if (acb108_deprotect_set(arch_in, psw, psw_len, acbpath,
                                 sizeof acbpath) != 0) {
            free(arch);
            return ACB_RC_UNIMPLEMENTED;
        }
        free(arch);
        /* 0x5c03 REOPEN through the measured open chain: the restored set is
         * joined from `.00b`, `.01b`, ... and the `<stem>.ACB` fallback, exactly
         * as at entry -- `slurp(acbpath)` alone would read the LAST volume. */
        arch = slurp_set(arch_in, &alen, &vol_incomplete);
        if (!arch) arch = slurp(acbpath, &alen);
        if (!arch || alen < 3) {
            if (arch) free(arch);
            archive_error();
            return 1;
        }
        if (!ctx_read_prologue(arch, &flag)) { free(arch); return 1; }
    }

    /* THE `r`-ONLY NAME BLOCK (0x5c00..0x5c5d), gated on the NAME ALONE.  Its two
     * tests are INDEPENDENT -- the open/read answer (`cmp eax,-1` at 0x5c26) and
     * the flag [0xc848]:
     *   read failed + flag  -> Invalid (0x5c40) + abort                  [measured]
     *   read failed + plain -> continue (0x5c4f)                        [UNMEASURED]
     *   read ok     + plain -> the THIRD message (0x5c5d) + abort       [UNMEASURED]
     *   read ok     + flag  -> the tag compare (the shared helper, 0x42f4) [measured]
     * The tag COMPARE itself is the shared helper 0x42f4 (0x431a `cmp eax,[0xc854]`,
     * mismatch -> 0xb75a @0x4327), and both Invalid strings are byte-identical, so
     * the port performs it here for both verbs.  NOTE v108b differs from v117a/v113b: the `l`
     * block is name-gated too (see cmd_l), and the `l` block has no third message. */
    u8 *cont = NULL; u32 contlen = 0;
    int chained = 0;
    if (g108_ctx_name) {
        u32 ctag = 0, atag = 0;
        if (!acb108_ctx_read_tag(g108_ctx_name, &cont, &contlen, &ctag)) {
            if (flag) {
                ctx_invalid();                         /* 0x5c40 */
                free(arch);
                return 1;
            }
            fprintf(stderr, "acb108: `r` on a PLAIN archive whose named context file "
                            "could not be read -- UNMEASURED path (0x5c4f, continue); "
                            "no native line is claimed for it\n");
        } else if (!flag) {
            ctx_plain_ctx_message();                   /* 0x5c5d -- UNMEASURED on 1.08b */
            free(cont); free(arch);
            return 1;
        } else if (!acb108_ctx_arch_tag(arch, alen, &atag) || atag != ctag) {
            ctx_invalid();                             /* the 0x431a / 0x4327 compare */
            free(cont); free(arch);
            return 1;
        } else {
            chained = acb108_ctx_load(cont, contlen);
            fprintf(stderr, "acb108: `r` on a CONTEXT archive whose container PARSES -- "
                            "the carried decode and the renewal are UNMEASURED on 1.08b "
                            "(the capture has no such cell); the restore below is this "
                            "port's own claim\n");
        }
    }

    u32 cat_len = (u32)arch[0] | ((u32)(arch[1] & 0x7f) << 8);
    /* 1.08b header: byte1 carries the context flag in bit 7 and the high
     * cat_len bits (0 on the 11-file corpus); byte2 carries the version. */
    /* THE PAYLOAD FOLLOWS A 7-BYTE HEADER (3 + the 4-byte tag) ON A CONTEXT
     * ARCHIVE and 3 bytes otherwise. */
    if (flag && alen < 7u) { free(cont); free(arch); archive_error(); return 1; }
    const u8 *payload = arch + (flag ? 7u : 3u);
    u32 plen = alen - (flag ? 7u : 3u);

    /* Engine call 1: the catalogue, at the native's `cat_len`.  A carried
     * container runs ONE session whose argument is the CATALOGUE LENGTH -- a FIRST
     * pass, so the carry's no_catalog margin applies (the native's [0xb628] stays 0
     * before any catalogue is parsed); the ordinary case resets the first-call flag
     * and decodes fresh. */
    u32 n1;
    u8 *cat;
    if (flag && chained) {
        u32 fsz = cat_len;
        acb108_ctx_begin(0, payload, plen);
        acb108_ctx_carry(&fsz, 1);
        cat = acb108_ctx_run(fsz, 1, &n1);
    } else {
        acb_core_reset_first_call();
        cat = acb_core_decode_stream_at(payload, plen, cat_len, 0, &n1);
    }
    if (!cat || n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }
    /* WALK EVERY RECORD, NOT JUST THE FIRST ONE.  Requiring
     * `mlen0 + 1 + ilen + 4 == cat_len` -- the tiling of a ONE-record catalogue
     * -- and then reading the size and the payload offset out of that single
     * record is the one-record model.  Measured on the pinned
     * `102c_short_R.ACB` (five members):
     * 1 + 5 + 4 = 10 != cat_len 50, so that model dies on stderr with "catalog shape
     * mismatch" and restores nothing at all, while `l` on the same archive
     * printed all five names.  `Data size= 2050` in the pinned
     * `102c_short_R.LOG` is cat_len 50 + sum(5 x 400) = 2050, so the native
     * sums EVERY record's size; and the model text the native decodes is the
     * whole catalogue followed by the payloads in catalogue order.  For a
     * one-record catalogue every number here is unchanged, which is why the
     * defect is invisible on the 11 single-record members of the 1.02c gate. */
    /* 1.08b: the 16 B record makes the minimal record 9 B (empty sub,
     * empty name), so cat_len/9 + 1 is the bound (cat_len/5 + 1 on the
     * ancestor 12 B shape). */
    u32 rec_max = cat_len / 9u + 1u;
    struct acb_dec_rec *rec = (struct acb_dec_rec *)malloc((size_t)rec_max * sizeof *rec);
    if (!rec) { archive_error(); free(cont); free(arch); return 1; }
    /* STABILISE THE CATALOGUE BEFORE THE DATA DECODE.  `catalog_record_walk`
     * stores `rec[i].name`/`.sub` as POINTERS into `cat`, which is the engine's
     * static `text_buf`.  A <=window data decode ALSO returns text_buf, so
     * `catalog||payload` stays contiguous and the pointers stay valid; but a
     * >window decode takes the big-file branch and returns a SEPARATE buffer,
     * while `coder_init` re-reads the payload over text_buf -- so the pointers
     * would then alias the restored DATA (a garbage output name; measured: the
     * `>`window restore wrote a file named after the data).  Copy the catalogue
     * out first; on a <=window archive the copy is equivalent. */
    u8 *cat_stable = (u8 *)malloc(cat_len ? (size_t)cat_len : 1u);
    if (!cat_stable) { archive_error(); free(rec); free(cont); free(arch); return 1; }
    memcpy(cat_stable, cat, (size_t)cat_len);
    u32 size_sum = 0;
    int walk_incomplete = 0;
    u32 nrec = catalog_record_walk(cat_stable, cat_len, n1, rec, rec_max,
                                   &size_sum, &walk_incomplete);
    /* The catalogue must be consumed EXACTLY, or the size sum -- and therefore
     * both the printed `Data size` and the decode length -- would be wrong.
     * The stderr text and the silent stdout are what this function emits
     * for such a catalogue.
     * NEITHER `cat` NOR `txt` IS EVER FREED: `acb_core_decode_stream_at`
     * returns the engine's own `static u8 text_buf[]` for any
     * decode that does not take the big-file branch, and a 50-byte catalogue
     * never does.  free(cat) is a heap corruption ("free(): invalid size"),
     * not a leak cleanup. */
    if (walk_incomplete || nrec == 0) {
        fprintf(stderr, "catalog shape mismatch\n");
        free(cat_stable); free(rec); free(cont); free(arch); return 1;
    }

    /* The banner was already printed right after the prologue; the ordering is
     * notice -> banner -> name block -> "Decompress :" (measured). */
    /* the two RT literals: "Decompress :  %s " + " Data size= %-10u\r\n" (the
     * literal table: port/v102c_acb/ALGORITHM.md). */
    printf("Decompress :  %s ", disp);
    printf(" Data size= %-10u\r\r\n", cat_len + size_sum);

    /* THE MISSING-TAIL ABORT (measured on the reading verbs): the catalogue came out of
     * the first slice, so the `Decompress :` line is already on the console --
     * the failure is discovered only when the decoder asks for the NEXT volume.
     * The native prints the two lines with a leading CRLF and exits 0, and
     * writes NO output file.  The message's `input path:` argument is the
     * literal `Invalid path` (0xb689), not the argv. */
    if (vol_incomplete) {
        printf("\r\r\nArchive volume is not found, input path: Invalid path\r\r\n"
               "Process aborted\r\r\n");
        free(cat_stable); free(rec); free(cont); free(arch);
        return 0;
    }

    u32 n2;
    u32 need = cat_len + size_sum;
    u8 *txt;
    if (flag && chained) {
        /* A carried container re-loads and runs the member (the catalogue pass
         * cleared the model); the ordinary case resets the first-call flag and
         * decodes fresh. */
        if (!acb108_ctx_load(cont, contlen)) {
            free(rec); free(cont); free(arch); archive_error(); return 1;
        }
        u32 fsz = need;
        txt = acb108_ctx_member(0, payload, plen, &fsz, 1, &n2);
    } else {
        acb_core_reset_first_call();
        /* The REAL R-path runs TWO driver calls sharing one cursor: call-1 decodes
         * the catalog with trie_node_count==0 (over-decode branch, sets trie_node_count=1), then
         * call-2 decodes cat_len+fsize with trie_node_count==1 - EXACT size (the driver
         * entry point with text_bits_total = file_size*8; evidence: serial
         * RT:SRC shows Passed 7/38/76/92 ONLY, an (file_size+256)*8 over-decode
         * would add a 99% pass - and byte 26442 of an over-decoded SRC.C differs;
         * the addresses: port/v102c_acb/ALGORITHM.md).
         * Reproduce by issuing one extra catalog decode AFTER the reset so the
         * flag is 1 when call-2 starts (trie_node_count persists across driver calls). */
        u8 *cat1 = acb_core_decode_stream_at(payload, plen, cat_len, 0, &n1); /* trie_node_count 0->1 */
        /* call-2: decode the FULL model text (cat_len + SUM(sizes) bytes) from the
         * start of the payload (codepos 0) - mirror of the real R-path, verified
         * byte-exact on Z258b.ACB / ABN.ACB (off2 must be 0, NOT the
         * (cat_len+256)*2 heuristic, which clamps to EOF on tiny archives). */
        txt = acb_core_decode_stream_at(payload, plen, need, 0, &n2);
        (void)cat1;
    }
    if (!txt || n2 < need) {
        fprintf(stderr, "data decode short %u<%u\n", n2, need);
        free(cat_stable); free(rec); free(cont); free(arch); return 1;
    }
    /* ONE OUTPUT FILE PER RECORD, IN CATALOGUE ORDER.  Record i's payload
     * starts at cat_len + the sum of records 0..i-1 sizes -- the native writes
     * the whole catalogue first and then the payloads in the same order
     * (acb_scan_build_text builds exactly this text).  ONE file written
     * from `txt + H` with H = the first record's end
     * points INTO the catalogue for a five-record catalogue: on the
     * pinned 101a capture the single file that writes that way comes out with md5
     * 8c54789841f3388616df7007b0978322 against the fixture's
     * 040a848cd5e065722e778aff666b6f06. */
    int rc = 0;
    u32 off = cat_len;
    for (u32 i = 0; i < nrec && rc == 0; i++) {
        char outpath[1024], dirbuf[1024], subbuf[1024];
        /* FIELD 0 IS THE MEMBER'S RELATIVE SUBDIRECTORY: the faithful
         * equivalent of the native's "descend into it, open the bare name,
         * climb back out" is outdir/<field0>/<name>, and '\' -- field 0's own
         * separator, never a legal DOS filename character -- becomes '/'.
         * [SKIP] no 1.01a/1.02c restore oracle in the repository has a
         * non-empty field 0 (every pinned capture is flat), so this arm is
         * transcribed from v108b..v123c's per-record sink, NOT measured here; the
         * flat arm below IS measured. */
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
        if (rec[i].size > need - off) {          /* the sizes must TILE the payload */
            fprintf(stderr, "record %u overruns payload (%u+%u>%u)\n", i, off, rec[i].size, need);
            rc = 1; break;
        }
        rc = dump(outpath, txt + off, rec[i].size);
        off += rec[i].size;
        /* 1.08b: the restored mtime comes from the catalog stamp
         * (measured on the 1.08b restorer: the pin 1997-04-25 02:00
         * landed on all 11 restored files).  The guard skips a zero
         * stamp, which no native 1.08b archive carries. */
        if (rec[i].stamp) {
            u16 dd = 0, dt = 0;
            unpack_stamp(rec[i].stamp, &dd, &dt);
            apply_mtime(outpath, dos_to_time(dd, dt));
        }
    }
    if (rc == 0 && off != need) {
        fprintf(stderr, "record offsets do not tile data_size (%u!=%u)\n", off, need);
        rc = 1;
    }
    /* the RT time literal " Time = %d sec.       \r\n" (leading space; follows
     * the last Passed \r directly - serial RT:SRC; the literal: port/v102c_acb/ALGORITHM.md). */
    printf(" Time = %lu sec.       \r\r\n", (unsigned long)((clock() - c0) / CLOCKS_PER_SEC));
    /* THE RENEWAL, after the Time line -- keyed on the context NAME and present
     * only on `b`/`r` (never `l`).  A Read_Only container makes
     * acb108_ctx_renew_file() fail SILENTLY and no line is printed.  The refusal
     * cells (the Required pair, the Invalid pair and the third message) returned
     * before the decode, so they never reach it. */
    if (g108_ctx_name) acb108_ctx_renew_file(g108_ctx_name);
    free(cat_stable); free(rec); free(cont); free(arch);
    return rc;
}

/* ==========================================================================
 * VERIFIED ENCRYPTION LAYER -- password cell, CRC, FEC geometry, and `p`.
 *
 * WHAT IS IN HERE, AND WHY IT IS HERE
 * --------------------------------------------------------------------------
 * Everything below is transcribed from the 1.08b flat image
 * (the 1.08b flat image, FLAT convention: flat[a] is the code
 * byte at a) and every number it produces is checked against a capture that exists on
 * disk.  Nothing here is inferred from a task statement.
 *
 *   password cell   DS:0xb608, pre-loaded with "123456789012345" + NUL -- the
 *                   16 image bytes, read straight out of the flat.
 *   CRC             0x6eb9 (rcl form), mask 0xfffffff7, seed 0.
 *   geometry        0x7183, acp-size helper 0x711b, isqrt 0x6dc0.
 *   FEC bitset      0xe53f0 (runtime, absent from the image; the .acp writer reaches it only through bt/bts/btr/btc/bsf/bsr).
 *
 * THE .acp GENERATOR IS HERE. Four bit routines transcribed from
 * the same flat image, plus the inverse pair for the reader:
 *   0x6e1a  involution over cw*8 bits: every visited pair is swapped
 *   0x6f5d  one 255-bit block: 247 dense source bits -> holey dest + 8 parity
 *   0x7130  the block sweep: source p*8+247(k-1) -> dest 255(k-1)
 *   0x716b  dword XOR-mask by the password-cell CRC
 *   0x6fd7  inverse block + single-bit correction (syndrome)    [reader]
 *   0x72b5  the reader sweep                                    [reader]
 *   0x72f6  the reader tail (guard, header CRC, *len = S-8)     [reader]
 * Byte-exactness is measured on the captured artifacts, not argued: A1.ACP
 * (96 B), BIG.ACP (37454 B), Z60/Z64/F64/ABN0 and the three password cells,
 * all `cmp`-identical to the native's files.
 *
 * acp_size -- the number the geometry chain ends in -- is NOT an internal
 * quantity: it is the BYTE SIZE of the .acp the native writes.

 *   THIS RUNG HAS A REAL .acp ORACLE, AND IT CLOSES TWO THINGS AT ONCE.  The
 *  native 1.08b `p` is captured with its artifacts (the native 1.08b `.acp` captures
 *   captures): a 64-byte .acb gives a 96-byte .acp, md5
 *   178344c84b459e9a85086d6ebde0e140; a 36260-byte archive gives 37454 bytes
 *   and prints the pair (block 68, stochastic 2340).  Both are `acp_size`, so
 *   the size identity is measured against BYTES on this rung, not only against
 *   digits.
 *     - the .acp is 24 dwords, and the whole codeword is XOR-MASKED dword-wise
 *       by the CRC of the 16 password-cell bytes: A1(default) ^ A2("KUK") and
 *       A1 ^ A3("ABCDE") are each ONE constant across all 24 dwords, and those
 *       constants are exactly crc(default) ^ crc(their cell) as this port
 *       computes it (0x975d21fb / 0x25dc95a8 / 0x173).  That is also a
 *       measurement of the CELL RULE itself at THREE password lengths -- 3 and
 *       5 characters ("copy strlen+1 over the default, the default tail
 *       survives") and 16 ("copy 16 bytes, NO NUL", the other branch): all
 *       three predicted masks match the artifact bytes exactly.
 *     - the masked codeword is NOT SYSTEMATIC.  It carries no copy of the
 *       archive at any offset, is not that copy bit-reversed, is not a dword
 *       swap of it, and no constant XOR key makes it one (best overlap 3
 *       bytes).  So the .acp cannot be READ as a copy: it is a permutation of
 *       the message bits + a (255,247) parity code + the dword mask, and only
 *       the inverse pipeline recovers it.
 *     - `bpKUK` and `b`+`pKUK` give DIFFERENT .acp bytes for the same archive
 *       and password, so the packed-in-one-key route is not an equivalent
 *       generator either.
 *   The port therefore prints the banner and the two FEC numbers byte for byte
 *   AND writes the codeword under the .ACP name, removing the .ACB -- the
 *   native's rename.  The absence of a systematic window is
 *   measured on both sides: the .acp is a PERMUTATION of the message bits plus
 *   a (255,247) bit-parity code and a dword XOR-mask, so it can only be read by
 *   running the inverse pipeline, never by copying a window out of it.
 *
 * --------------------------------------------------------------------------
 * CONTROL (a) -- the CRC.  MEASURED, three independent ways:
 *   * CRC of the 16 default-cell bytes == 0xd5ffae0a, the value the native
 *     writes into the .acp.
 *   * the native add/sbb form, the rcl form and rung-0 AC.C's crc()
 *     (port/v0_symc/AC.C:91-100) evaluated at 32 bits with seed 0 and
 *     polynomial 0xfffffff7 agree on 6464 vectors (length 0-1 exhaustive,
 *     length 2 stride 4, lengths 3-16 an LCG sample plus structured cases):
 *     0 divergences.  One function is therefore correct for both CRC forms;
 *     the missing `xor ebx,ebx` in the add/sbb form is safe because
 *     `sbb ebx,ebx` defines ebx outright.
 *   * the 64-bit variants are NOT claimed to agree; only these 32-bit forms do.
 *
 * CONTROL (b) -- the geometry.  MEASURED against all 27 native `p` logs in the
 * tree, each paired with the .acb it protected by exact basename in the same
 * directory: 27/27. Plus the 2.00c version-gate captures
 * p_d_bypass.PROT.LOG (6 bits, no block-error line), which is the ONLY cell
 * that separates S = length from S = length + 8.
 *
 * NOTE ON A FORMULA THAT LOOKS RIGHT AND IS NOT.  The `acp_size` chain does NOT
 * involve the malloc size. It starts at (the literal `push 0xffffff01`
 * the caller passes as argument 2) and takes +255 once per pass of a q-long
 * loop plus one more, so
 *       acp_size = ((255*q - 255) >> 3) + 1,   q = (S*8)/247 + 2
 * with S the value argument 2 receives.  A formula of the shape
 * "((A*8 - 247 + 255*q) >> 3) + 1" is WRONG: for the two
 * oracle archives it yields 710/37 and 760/38 where the captures say 559/33
 * and 599/34.
 *
 * S ITSELF is the archive LENGTH PLUS 8.  The `p` driver opens the .acb, asks
 * its size with int 21h AH=42h (flat 0x34b4), adds 8, and passes that to the
 * geometry routine.  The +8 is not cosmetic and the oracle proves it: a 60-byte
 * archive prints 6 stochastic bits with S=68 and 4 bits with S=60, and the
 * capture says 6.
 *
 * THE BLOCK-ERROR LINE IS CONDITIONAL.  flat 0x7785: `cmp esi,0x2000 ; jb` --
 * the line is printed only when `acp_size >= 0x2000`.  That is why the 6-bit
 * capture has the stochastic line and no block line at all.
 * ========================================================================== */

/* The 16 bytes the native pre-loads into the cell.  Read from the image, not
 * typed from a string in a help text: 15 digits and the NUL that ends them. */
#define ACB108_PSW_CELL_LEN 16u
static const unsigned char ACB108_PSW_CELL_DEFAULT[ACB108_PSW_CELL_LEN] =
    "123456789012345";

/* Build the cell from the key's password.  Two native branches, transcribed:
 *   len <  16 : `cmp ecx,0x10 ; jae LONG` then `rep movsb` with ecx = strlen+1
 *              -- the NUL is COPIED, so byte strlen becomes 0 and the
 *              DEFAULT's tail from strlen+1 onward survives.
 *   len >= 16 : four `movsd` -- exactly 16 bytes, no NUL.
 * `given` is 0 when the key carried no password at all, which leaves the cell
 * at the default (that is what the native does: it only writes the cell when a
 * password was parsed). */
static void acb108_psw_cell(unsigned char cell[ACB108_PSW_CELL_LEN],
                             const char *psw, unsigned psw_len, int given) {
    memcpy(cell, ACB108_PSW_CELL_DEFAULT, ACB108_PSW_CELL_LEN);
    if (!given || !psw || !psw_len) return;
    if (psw_len < ACB108_PSW_CELL_LEN) memcpy(cell, psw, psw_len + 1u);  /* + NUL */
    else                            memcpy(cell, psw, ACB108_PSW_CELL_LEN);
}

/* The CRC.  Reflected, mask 0xfffffff7, seed 0, each byte MSB-first:
 *   top = crc>>31 ; crc <<= 1 ; if (bit != top) crc ^= 0xfffffff7
 * This is the native 0x6eb9 (rcl form) in value, and the value is what rung-0's
 * crc() computes at 32 bits (see the header). */
#define ACB108_CRC_MASK 0xfffffff7u
/* role: crc_reflected (R31) - reflected CRC-32 with mask 0xfffffff7 over a byte range */
static u32 acb108_crc(const unsigned char *p, u32 n) {
    u32 c = 0;
    u32 i;
    for (i = 0; i < n; i++) {
        unsigned char data_byte = p[i];
        int b;
        for (b = 0; b < 8; b++) {
            u32 bit = (u32)((data_byte >> 7) & 1u);
            u32 top = (c >> 31) & 1u;
            data_byte = (unsigned char)(data_byte << 1);
            c <<= 1;
            if (bit != top) c ^= ACB108_CRC_MASK;
        }
    }
    return c;
}

/* role: (unlisted) FEC helper - integer square root by the native's bit method */
/* Integer sqrt, transcribed from flat 0x6dc0: a bsr seed, then a Newton
 * step bracketed by a fixed upper bound (ecx) and a running lower bound (edx).
 * MEASURED equal to floor(sqrt(x)) on 5800 inputs (0..3999, k^2-1, k^2, k^2+1
 * for k < 600, and both oracle values): 0 divergences.  The multiplication is
 * kept in 32 bits because the native compares only the LOW half of `mul eax`.
 * x == 0 is unreachable from the caller (acp_size >= 1, so x = acp_size*8 >= 8)
 * and `bsr` leaves its destination UNDEFINED for a zero source, so it is
 * answered with 0 rather than with an invented number. */
static u32 acb108_isqrt(u32 x) {
    u32 hi, lo, g, t;
    if (x == 0) return 0;
    hi = 31u - (u32)__builtin_clz(x);      /* bsr ecx,edi */
    t = hi + 1u;                           /* inc ecx */
    hi = (t >> 1) + (t & 1u);              /* rcr ecx,1 ; rcl edx,1 ; add ecx,edx */
    lo = 1u << hi;                         /* mov edx,1 ; shl edx,cl */
    hi = lo;                               /* mov ecx,edx */
    lo >>= 1;                              /* shr edx,1 */
    g = lo + 1u;                           /* mov eax,edx ; inc eax */
    while (hi > g) {                       /* cmp ecx,eax ; jbe done */
        g = (g - 1u + hi) >> 1;            /* dec eax ; add eax,ecx ; shr eax,1 */
        { u32 sq = g * g;                  /* mul eax -- low half only */
          if (sq == x) return g;           /* je -> mov eax,esi */
          if (sq > x) hi = g;              /* jae -> mov ecx,esi */
          else         lo = g; }           /*      mov edx,esi */
        g = lo + 1u;
        if (!(hi > g)) break;              /* cmp ecx,eax ; ja loop */
    }
    return lo;
}

/* FEC geometry.  Everything is 32-bit and wraps exactly like the native's
 * registers: q uses `shl eax,3` and the .acp size accumulates +255 per pass. */
struct acb108_geom { u32 acp_size; u32 block_err; int print_block; };

/* role: (unlisted) FEC geometry - .acp size, block error and the report flag from the archive length */
static void acb108_fec_geometry(u32 archive_len, struct acb108_geom *g) {
    u32 declared_len = archive_len + 8u;          /* AH=42h size, then add 8 */
    u32 q = ((declared_len << 3) / 247u) + 2u;    /* q = (declared_len*8)/247 + 2 */
    g->acp_size       = ((255u * q - 255u) >> 3) + 1u;
    g->block_err = acb108_isqrt(g->acp_size * 8u) >> 3;
    g->print_block = (g->acp_size >= 0x2000u);         /* cmp esi,0x2000 ; jb */
}

/* role: (unlisted) FEC report - print the two geometry lines */
/* 0x7183's REPORT HALF: the writer pipeline prints these two lines itself, so
 * every caller that re-encodes (p, and c's rewrite branch) gets them at the
 * native's own site.  The block-error line is CONDITIONAL (cmp esi,0x2000 ; jb
 * skips it) -- that is why a 96-byte .acp prints only the stochastic line. */
static void acb108_geom_report(u32 cw) {
    if (cw >= 0x2000u)
        printf("Maximal permissible size of block error ......... = %-9lu bytes.\r\r\n",
               (unsigned long)(acb108_isqrt(cw * 8u) >> 3));
    printf("Maximal permissible quantity of stochastic errors = %-9lu bits.\r\r\n",
           (unsigned long)(cw >> 4));
}

/* -- .acp codeword (1.08b): transcribed from the 1.08b flat image --
 * 0x6e1a network, 0x6f5d block encoder, 0x7130 sweep, 0x716b mask and the
 * 0x709f/0x711b geometry.  Bit i of the native's static buffer 0xe53f0 is
 * b[i>>3] bit (i&7) -- the same little-endian bit numbering BT/BTS/BTR/BTC use.
 * Every value here is checked against the native `.acp` emulator --check and
 * against the captured artifacts (the native 1.08b `.acp` captures). */
static int  acb108_bit(const u8 *b, u32 i) { return (b[i >> 3] >> (i & 7)) & 1; }
static void acb108_bit_set(u8 *b, u32 i)   { b[i >> 3] |= (u8)(1u << (i & 7)); }
static void acb108_bit_clr(u8 *b, u32 i)   { b[i >> 3] &= (u8)~(1u << (i & 7)); }
static void acb108_bit_flip(u8 *b, u32 i)  { b[i >> 3] ^= (u8)(1u << (i & 7)); }

/* Fixed DWORD offset inside the codeword buffer where the decoded block carries
 * the declared length S = archive_len + 8.  The native reads it as the absolute
 * `[0xe5414]`, which is `buffer + 0x24` because the buffer is the static cell
 * 0xe53f0 -- a buffer-cell offset, never a separate global. */
#define ACB108_DECLARED_LEN_OFF 0x24u

/* role: (unlisted) FEC codeword - swap two bits when they differ */
/* 0x6e1a: every visited pair is swapped (unequal bits are flipped, equal ones
 * are untouched -- one involution over the whole codeword). */
static void acb108_swap(u8 *b, u32 i, u32 j) {
    if (acb108_bit(b, i) != acb108_bit(b, j)) { acb108_bit_flip(b, i); acb108_bit_flip(b, j); }
}
/* role: (unlisted) FEC codeword - the bit-permutation network */
static void acb108_network(u8 *b, u32 remainder, u32 extent, u32 stride) {
    u32 pos = 0, layer_end = 0, layer_step = 0, tail_pos = extent;
    int head_swap = (int)remainder;
    for (;;) {
        u32 pair_pos;
        if (pos >= extent) return;
        layer_end += stride; pos += layer_step; layer_step++; pair_pos = pos;
        if (head_swap == 0) { head_swap = -1; acb108_swap(b, pos, tail_pos); tail_pos++; }
        pair_pos += stride; pos++;
        if (pos >= layer_end) continue;
        for (;;) {
            acb108_swap(b, pos, pair_pos);
            pair_pos += stride; pos++;
            if (pos >= layer_end) break;
        }
    }
}

/* role: (unlisted) FEC block - encode one 247-bit block into 255 bits */
/* 0x6f5d: 247 dense source bits p1..p1+246 -> holey dest p2+2..p2+254 + parity.
 * `parity_seam` is the hole's POSITION inside the current 8-bit group (compared
 * against the descending `weight`, never used as a mask); `parity_sel` is the
 * one-hot selector of the eight parity slots, and its value is the slot index
 * PLUS ONE, which is why the position is `p2 + parity_sel - 1` (native 0x6faa:
 * `mov ecx,0x100 ; shr ecx,1 ; ... dec eax ; add eax,[ebp+0xc]`). */
static void acb108_block_enc(u8 *b, u32 p1, u32 p2) {
    u32 write_pos = p2 + 255u, read_pos = p1 + 247u, weight = 0x100u;
    u32 parity_seam = 0x80u, parity_sel, syndrome = 0;
    for (;;) {
        for (;;) {
            weight--; write_pos--;
            if (parity_seam == weight) break;
            read_pos--;
            if (acb108_bit(b, read_pos)) { syndrome ^= weight; acb108_bit_set(b, write_pos); }
            else acb108_bit_clr(b, write_pos);
        }
        parity_seam >>= 1;
        if (parity_seam == 1) break;
    }
    for (parity_sel = 0x100u; (parity_sel >>= 1) != 0; ) {
        u32 pos = p2 + parity_sel - 1u, bit = (syndrome >> 7) & 1u;
        syndrome = ((syndrome << 1) | bit) & 0xffu;
        if (bit) acb108_bit_set(b, pos); else acb108_bit_clr(b, pos);
    }
}

/* 0x7130: encode 255-bit blocks; returns the codeword byte size (0x709f) */
/* role: (unlisted) FEC sweep - encode every block, returns the codeword byte size */
static u32 acb108_sweep_enc(u8 *b, u32 src, u32 dst, u32 n) {
    while (--n) { src += 0xf7u; dst += 0xffu; acb108_block_enc(b, src, dst); }
    dst += 0xffu;
    return (dst >> 3) + 1u;
}

/* 0x716b: XOR the key over `count` dwords of the codeword buffer */
/* role: (unlisted) FEC codeword - xor the key over count dwords */
static void acb108_mask_dwords(u8 *b, u32 count, u32 key) {
    u32 i;
    for (i = 0; i < count; i++) {
        u32 w;
        memcpy(&w, b + 4u * i, 4u);
        w ^= key;
        memcpy(b + 4u * i, &w, 4u);
    }
}

/* 0x709f / 0x711b / 0x7068 -- the three geometry numbers the reader needs */
/* role: (unlisted) FEC geometry - codeword length for a declared length */
static u32 acb108_cw(u32 declared_len) {
    u32 cw = (((declared_len * 8u) / 247u) * 255u + 255u) >> 3;
    cw += 1u;
    return (cw + 0x20u > 0x642000u) ? 0u : cw;
}
/* role: (unlisted) FEC geometry - prefix length for a declared length */
static u32 acb108_prefix(u32 declared_len) {
    return acb108_cw(declared_len) - declared_len + 0x20u;
}
/* role: (unlisted) FEC geometry - reader guard length */
/* 0x7068: the reader's guard length.  The native is `xor edx,edx ; div 255`
 * (0x708a/0x708c), `imul eax,0xf7` (0x708e), `shr 3` (0x7094), `add eax,-39`
 * (0x7097, `0xffffffd9`), `ret 4` (0x709c).  The -39 is the native's own
 * constant; no measured derivation of its magnitude exists, so it is kept
 * verbatim rather than given an invented name. */
static u32 acb108_guard(u32 len) {
    u32 lb = (len + 0x20u > 0x642000u) ? (0x642000u - 0x20u) : len;
    return ((((lb * 8u) / 255u) * 247u) >> 3) - 39u;
}

/* role: (unlisted) FEC block - decode one 255-bit block and correct one bit */
/* 0x6fd7: the inverse of 0x6f5d -- read the 8 parity bits, un-permute the 247
 * data bits, and correct ONE bit when the syndrome is a single set bit index
 * (bsr != bsf); returns the syndrome, which is the reader's error count unit.
 * The two parity roles are the same as in the encoder but in the other order:
 * `parity_sel` gathers the slots first, `parity_seam` then walks the data. */
static u32 acb108_block_dec(u8 *b, u32 p1, u32 p2) {
    u32 syndrome = 0, read_pos, write_pos, weight, parity_seam, parity_sel;
    for (parity_sel = 0x100u; (parity_sel >>= 1) != 0; ) {
        u32 pos = p2 + parity_sel - 1u;
        syndrome = (syndrome << 1) | (u32)acb108_bit(b, pos);
    }
    read_pos = p2 + 255u; write_pos = p1 + 247u; weight = 0x100u; parity_seam = 0x80u;
    for (;;) {
        for (;;) {
            weight--; read_pos--;
            if (parity_seam == weight) break;
            write_pos--;
            if (acb108_bit(b, read_pos)) { syndrome ^= weight; acb108_bit_set(b, write_pos); }
            else acb108_bit_clr(b, write_pos);
        }
        parity_seam >>= 1;
        if (parity_seam == 1) break;
    }
    if (syndrome != 0) {
        int msb = 31 - __builtin_clz(syndrome), lsb = __builtin_ctz(syndrome);
        if (msb != lsb) acb108_bit_flip(b, p1 + syndrome - (u32)msb - 2u);
    }
    return syndrome;
}

/* 0x72b5: the inverse sweep; the return value is the CORRECTION COUNT */
/* role: (unlisted) FEC sweep - decode every block, returns the correction count */
static u32 acb108_sweep_dec(u8 *b, u32 p1, u32 p2, u32 n) {
    u32 cnt = 0;
    while (--n) { p1 -= 0xf7u; p2 -= 0xffu; if (acb108_block_dec(b, p1, p2)) cnt++; }
    return cnt;
}

/* role: (unlisted) FEC decoder - decode an .acp codeword into the archive buffer */
/* 0x72f6: the reader tail.  Returns the archive offset inside b (0 = failure),
 * prints the native's two messages AT THEIR OWN SITES -- "Invalid password !!"
 * when the guard range fails (0x7373; this is how the native reports a wrong
 * password) and the correction line when the sweep fixed anything (0x7420).
 * A header-CRC failure is SILENT in the native (0x7408 returns 0 printing
 * nothing), so it is silent here too.
 *
 * THE DECLARED LENGTH IS READ TWICE, and the two reads are NOT merged:
 *   declared_len_guard  the guard cell at buffer + ACB108_DECLARED_LEN_OFF,
 *                       valid only between acb108_block_dec and the 0x7389
 *                       restore (it is a copy of the block decoder's output);
 *   declared_len        the header word at header_off + 4, valid only after
 *                       the sweep.  Same quantity (S = archive_len + 8), two
 *                       physical copies, and the native never compares them. */
static u32 acb108_acp_decode(u8 *b, u32 cwlen, u32 key, u32 *outlen, u32 *corr) {
    /* The native saves 0x10 DWORDS (64 bytes) to 0x1cff0: 0x7336 pushes
     * (count=0x10, src=0xe53f0, dst=0x1cff0) into 0x96dc, which is
     * `rep movsd`, i.e. the count is in dwords.  The guard cell at BUF+0x24
     * (ACB108_DECLARED_LEN_OFF) is read from the DECODED block at 0x7354 and
     * only then restored at 0x7389, which is why the save is taken before the
     * block decode. */
    u8 save[64];
    u32 bit_count, root, declared_len_guard, block_span, block_count;
    u32 header_off, header_crc, declared_len;
    acb108_mask_dwords(b, cwlen >> 2, key);
    bit_count = cwlen * 8u;
    root = acb108_isqrt(bit_count);
    acb108_network(b, bit_count - root * root, root * root, root);
    memcpy(save, b, 64);
    acb108_block_dec(b, 0x100u, 0u);
    declared_len_guard = 0;
    memcpy(&declared_len_guard, b + ACB108_DECLARED_LEN_OFF, 4u);
    if (acb108_guard(cwlen) > declared_len_guard || cwlen < declared_len_guard) {
        printf("Invalid password !!\r\r\n");
        return 0;
    }
    memcpy(b, save, 64);
    block_span = (declared_len_guard * 8u) / 247u;
    block_count = block_span + 2u;
    header_off = acb108_prefix(declared_len_guard);
    *corr = acb108_sweep_dec(b, 0xf7u * (block_span + 1u) + header_off * 8u, 0xffu * (block_span + 1u), block_count);
    header_crc = 0; memcpy(&header_crc, b + header_off, 4u);
    memset(b + header_off, 0, 4u);
    declared_len = 0; memcpy(&declared_len, b + header_off + 4u, 4u);
    if (!acb108_cw(declared_len) || acb108_crc(b + header_off, declared_len) != header_crc) {
        memcpy(b + header_off, &header_crc, 4u);
        return 0;
    }
    memcpy(b + header_off, &header_crc, 4u);
    *outlen = declared_len - 8u;
    if (*corr)
        printf("Found Error !!!  %lu bits corrected !!!\r\r\n", (unsigned long)*corr);
    return header_off + 8u;
}

/* role: (unlisted) file name - build base.ext from an argv file spec */
/* build <base>.<ext> from an argv file spec: the native REPLACES a missing or
 * different extension rather than appending blindly (measured: `c CA.ACP` opens
 * CA.ACP, not CA.ACP.acp).  Returns 0 on success. */
static int acb108_with_ext(const char *argv, const char *ext, char *out, size_t cap) {
    const char *base = argv, *sl, *dot = NULL;
    size_t n;
    if (!argv || !*argv) return -1;
    for (sl = argv; *sl; sl++) if (*sl == '/' || *sl == '\\') base = sl + 1;
    for (sl = base; *sl; sl++) if (*sl == '.') dot = sl;
    n = (size_t)((dot ? dot : base + strlen(base)) - argv);
    if (n + 1u + strlen(ext) + 1u > cap) return -1;
    memcpy(out, argv, n);
    out[n] = '.';
    memcpy(out + n + 1u, ext, strlen(ext) + 1u);
    return 0;
}

/* role: (unlisted) file name - the protect/deprotect stem of an argv path */
/* THE BASE CELL 0xC6E8: the archive argv with its EXTENSION removed.  Every
 * protect/deprotect step builds its names from this ONE cell -- the compress
 * step copies it at 0x478A, protect at 0x65D2, deprotect at 0x68A4 -- which is
 * why `p C:\\OUT\\A0.ACB` protects A0.ACB and writes A0.ACP (the
 * `.00b` suffix and the `.acb` fallback are appended to the STEM, never to the
 * argv).  The directory part is kept (measured: VP.00B..VP.ACB in `C:\\OUT`). */
static int acb108_stem(const char *arg, char *stem, size_t cap) {
    const char *base = arg, *sl, *dot = NULL;
    size_t n;
    if (!arg || !*arg) return -1;
    for (sl = arg; *sl; sl++) if (*sl == '/' || *sl == '\\') base = sl + 1;
    for (sl = base; *sl; sl++) if (*sl == '.') dot = sl;
    n = (size_t)((dot ? dot : base + strlen(base)) - arg);
    if (n + 1u > cap) return -1;
    memcpy(stem, arg, n);
    stem[n] = 0;
    return 0;
}

/* role: (unlisted) file name - case-insensitive existence test */
/* DOS opens are CASE-INSENSITIVE; the host is not.  The native builds lowercase
 * suffix strings (".00b"/".acb"/".00p"/".acp" at DS 0xb819/0xb714/0xb81e/
 * 0xb823), so the name it builds is tried first and the same suffix
 * upper-cased second. */
static int acb108_file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* role: (unlisted) file name - append a volume suffix to a stem */
/* Append a 4-character volume suffix to a STEM -- never re-split it: a stem
 * such as `BIG.TXT` must keep its `.TXT` (a second acb108_with_ext would eat
 * it).  Tries the suffix as built, then upper-cased, as DOS folds case. */
static int acb108_with_sfx(const char *stem, const char *sfx, char *out, size_t cap) {
    size_t stem_len = strlen(stem), i;
    if (stem_len + 5u > cap) return -1;
    memcpy(out, stem, stem_len);
    memcpy(out + stem_len, sfx, 5u);
    if (acb108_file_exists(out)) return 0;
    for (i = 1; i < 4u; i++) out[stem_len + i] = (char)toupper((unsigned char)sfx[i]);
    if (acb108_file_exists(out)) return 0;
    return -1;
}

/* THE VOLUME SET OF A PROTECT/DEPROTECT COMMAND -- one enumeration, shared by
 * `p` (0x6610/0x6640) and `d` (0x6916/0x6954), which are the same loop on two
 * sides of the same codeword:
 *   - `<stem>.NN<ext>`, index 0, 1, ... -- the FIRST MISS ends the slice set, so
 *     a HOLE at .00b makes the loop fall straight through to the last volume
 *     and leave .01/.02 alone (measured: only the `.acb` is protected);
 *   - the miss then appends the LAST-volume extension (`.acb` for `p`, `.acp`
 *     for `d`) to the stem; when THAT resolves it is the last volume
 *     ([0xB618]=1) and the loop ends after it; when it does not, the caller
 *     prints the measured missing body -- after the slices it already coded or
 *     restored (measured).
 * Returns 1 when the last volume resolved, 0 otherwise; the slice names found
 * so far are always returned. */
/* role: (unlisted) cli name helper - resolve the volume set of a `p`/`d` command
 * interface: arg = the archive argv [in]; slice_ext = 'b' for `p`, 'p' for `d` [in];
 *            last_ext = "acb"/"ACP" [in]; out = the resolved list [out]; n_out = its
 *            length [out]; returns 1 when the LAST volume resolved, 0 otherwise. */
static int acb108_set_names(const char *arg, char slice_ext, const char *last_ext,
                            const char ***out, unsigned *n_out) {
    char stem[4096], name[4200], sfx[8];
    const char **names = NULL;
    unsigned n = 0, cap = 0, idx;
    int last = 0, failed = 0;

    *out = NULL; *n_out = 0;
    if (acb108_stem(arg, stem, sizeof stem) != 0 || !stem[0]) return 0;

    for (idx = 0; idx <= 0xabu; idx++) {
        vol_suffix(sfx, sizeof sfx, idx);
        sfx[3] = slice_ext;                 /* 0x68fb forces 'p' for `d` */
        if (acb108_with_sfx(stem, sfx, name, sizeof name) != 0) break;
        if (n == cap) {
            const char **nn = realloc(names, sizeof *names * (cap + 8u));
            if (!nn) { failed = 1; break; }
            names = nn; cap += 8u;
        }
        names[n] = strdup(name);
        if (!names[n]) { failed = 1; break; }
        n++;
    }
    /* (the suffix builder's last byte is 'b'; `d` overwrites it with 'p') */
    snprintf(sfx, sizeof sfx, ".%s", last_ext);
    if (!failed && acb108_with_sfx(stem, sfx, name, sizeof name) == 0) {
        if (n == cap) {
            const char **nn = realloc(names, sizeof *names * (cap + 1u));
            if (!nn) failed = 1;
            else     names = nn;
        }
        if (!failed) {
            names[n] = strdup(name);
            if (!names[n]) failed = 1;
            else { n++; last = 1; }
        }
    }
    if (failed) {
        while (n) free((void *)names[--n]);
        free(names);
        return 0;
    }
    *out = names; *n_out = n;
    return last;
}

/* role: (unlisted) FEC selftest - opt-in CRC self-test */
/* Opt-in self-test, INERT unless the environment names it.  An environment
 * variable, deliberately NOT a command-line flag: a new argv[1] value would
 * change what every gate sees for an unrecognised key, and the gates are the
 * thing that must not move. */
static void acb108_crc_selftest(void) {
    u32 got = acb108_crc(ACB108_PSW_CELL_DEFAULT, ACB108_PSW_CELL_LEN);
    if (got != 0xd5ffae0au) {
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

/* THE PROTECT STEP'S CORE: one codeword per archive name, on ONE buffer.
 *
 * `names[0..n-1]` are the archives in the order the native visits them: for a
 * single `p` there is exactly one, and for an in-key `b...pPSW` pack the slice
 * set the compress step wrote plus its final `<stem>.acb`.
 *
 * The buffer is the native's OWN static 0xe53f0 area for every iteration
 * (0x7220 codes IN PLACE), so the writer's input past the staged message is
 * (a) the compress step's trie arena on the first iteration and (b) the
 * PREVIOUS iteration's codeword afterwards.  Both are reproduced by staging
 * each message over ONE arena-initialised buffer and never re-initialising it.
 *
 * The codeword is named after the source with the LAST CHARACTER turned into
 * 'p' (0x6818 `mov byte [len+0xC82B],0x70`), which is how `V2.00b` becomes
 * `V2.00p` -- and, by the same statement, how the last volume `V2.ACB` becomes
 * `V2.ACP`.  ONE rule for slices and for the fallback.  The case of that last
 * character follows the source's own (`b` -> `p`, `B` -> `P`): DOS folds it
 * anyway, the host does not. */
/* THE WRITER'S TAIL PAST THE CODEWORD, derived, not padded.
 *
 * Staging writes the message at `pfx + 8` for `declared_len - 8` bytes, so the
 * highest staged byte is
 *     pfx + 8 + (declared_len - 8) - 1 = pfx + declared_len - 1 = cw + 0x1f,
 * and the header CRC reads exactly the same `[pfx, pfx + declared_len)` span.
 * The far edge is the sweep: its last block reads the 247-bit window that
 * starts at `pfx*8 + q*247` and ends at `pfx*8 + q*247 + 0x1f6` (0x1f6 =
 * 0x100 + 246: the 0x20-byte prefix offset in bits, plus the 246-bit window).
 * With `pfx*8 = 8*cw - 8*declared_len + 0x100` and
 * `8*declared_len = q*247 + r` (0 <= r < 247), that end is
 *     pfx*8 + q*247 + 0x1f6 = 8*cw + 0x1f6 - r,
 * whose byte is `cw + 0x3e` (62) when r = 0 and never more than `cw + 62`
 * (r = 0 is reachable: e.g. declared_len 31 or 247).  So the exact minimum is
 * `cw + 63` bytes: the arena image, which must cover every byte the sweep can
 * read, ends at index `cw + 62`.  `acb108_network` adds at most one bit (the
 * `tail_pos = extent` swap when `cw*8` is a perfect square), i.e. byte `cw`,
 * still inside.  `acb108_mask_dwords` stops at `4*(cw>>2) - 1` and `dump`
 * writes exactly `cw` bytes. */
#define ACB108_CW_TAIL 63u

static int acb108_protect_names(const char *const *names, unsigned n, int last,
                                const char *psw, unsigned psw_len) {
    unsigned char cell[ACB108_PSW_CELL_LEN];
    struct acb108_geom g;
    struct stat st;
    u32 crc, maxcw = 0, i;
    u8 *codeword_buf;

    acb108_psw_cell(cell, psw, psw_len, psw_len != 0);
    crc = acb108_crc(cell, ACB108_PSW_CELL_LEN);

    for (i = 0; i < n; i++) {
        if (!names[i] || stat(names[i], &st) != 0 || !S_ISREG(st.st_mode)) {
            fprintf(stderr, "acb: 'p' FAILED: '%s' is not a regular file.\n",
                    names[i] ? names[i] : "(null)");
            return ACB_RC_UNIMPLEMENTED;
        }
        acb108_fec_geometry((u32)st.st_size, &g);
        if (!g.acp_size) {
            fprintf(stderr, "acb: 'p' FAILED: no codeword size for '%s'.\n", names[i]);
            return ACB_RC_UNIMPLEMENTED;
        }
        if (g.acp_size > maxcw) maxcw = g.acp_size;
    }

    codeword_buf = calloc(1, (size_t)maxcw + ACB108_CW_TAIL);
    if (!codeword_buf) {
        fprintf(stderr, "acb: 'p' FAILED: out of memory for %lu bytes.\n",
                (unsigned long)maxcw);
        return ACB_RC_UNIMPLEMENTED;
    }
    /* THE BUFFER IS NOT A FRESH ARRAY.  The native's .acp bit buffer is the
     * SAME static area 0xe53f0 that the main coder's trie arena occupies, and
     * the writer codes from it: the message is staged at `prefix`, but the bits
     * it reads outside the message are whatever the arena holds.  In a fresh
     * process that is zeros (hence every plain `p` capture matches a
     * zero-filled buffer); after a `b` in the SAME process it is the arena the
     * compress step left behind, and the .acp bytes differ (measured).
     * Materialising the port's own arena model is therefore the writer's real
     * input, not a correction: for a plain `p` it writes zeros and this line
     * changes nothing. */
    acb_core_arena_image(codeword_buf, maxcw + ACB108_CW_TAIL);

    for (i = 0; i < n; i++) {
        struct acb108_geom gg;
        u32 declared_len, cw, pfx, q, wlen, kk, alen = 0, z;
        u8 *ab;
        char out[4096];

        (void)stat(names[i], &st);
        acb108_fec_geometry((u32)st.st_size, &gg);
        cw = gg.acp_size;
        declared_len = (u32)st.st_size + 8u;
        pfx = cw - declared_len + 0x20u;
        q = (declared_len * 8u) / 247u;

        /* 0x6818 `mov byte [len+0xC82B],0x70` is ONE statement: the LAST
         * CHARACTER of the name becomes 'p'.  A slice `SS.00b` -> `SS.00p`, and
         * the last volume `SS.ACB` -> `SS.ACP` is the same rewrite -- but ONLY
         * when that entry really IS the `<stem>.acb` fallback.  A slice set
         * WITHOUT its last volume must still be named slice by slice
         * (UU.00p/UU.01p/UU.02p, never an .ACP), so the fallback test is the
         * enumeration's own `last` flag AND the last list position, not the
         * position alone.  The fallback's extension is spelled `.ACP` because
         * the native's buffer holds the DOS-folded source name; a slice keeps
         * its own case ('B' -> 'P', `b` -> `p`). */
        if (last && i + 1u == n) {
            if (acb108_with_ext(names[i], "ACP", out, sizeof out) != 0) {
                fprintf(stderr, "acb: 'p' FAILED: no codeword name for '%s'.\n",
                        names[i]);
                free(codeword_buf);
                return ACB_RC_UNIMPLEMENTED;
            }
        } else {
            size_t name_len;
            snprintf(out, sizeof out, "%s", names[i]);
            name_len = strlen(out);
            if (!name_len) { free(codeword_buf); return ACB_RC_UNIMPLEMENTED; }
            out[name_len - 1u] = (out[name_len - 1u] == 'B') ? 'P' : 'p';
        }

        ab = slurp(names[i], &alen);
        if (!ab || alen != (u32)st.st_size) {
            free(ab); free(codeword_buf);
            fprintf(stderr, "acb: 'p' FAILED: '%s' could not be read.\n", names[i]);
            return ACB_RC_UNIMPLEMENTED;
        }

        acb108_geom_report(cw);       /* one line (or two) PER VOLUME, as 0x7183 */
        /* The printed label reads `esi` ON PURPOSE: the words "GEOMETRY: esi = "
     * are a frozen output contract (the protection gate parses them and
     * the matrix `PORT_KEYS` table records them), so that
         * token is a format string, not a variable name.  The quantity is acp_size. */
        if (n == 1)
            fprintf(stderr,
                    "acb: 'p' GEOMETRY: esi = %lu B -- the size of the .acp written "
                    "for a %lu B archive (the sweep must return this same number).\n",
                    (unsigned long)cw, (unsigned long)st.st_size);

        memcpy(codeword_buf + pfx + 8u, ab, alen);
        z = declared_len; memcpy(codeword_buf + pfx + 4u, &z, 4u);   /* header dword1 */
        z = 0;            memcpy(codeword_buf + pfx, &z, 4u);        /* header dword0 */
        z = acb108_crc(codeword_buf + pfx, declared_len);            /* then the CRC */
        memcpy(codeword_buf + pfx, &z, 4u);
        wlen = acb108_sweep_enc(codeword_buf, pfx * 8u - 0xf7u, 0xffffff01u, q + 2u);
        if (wlen != cw) {
            free(ab); free(codeword_buf);
            fprintf(stderr, "acb: 'p' FAILED: sweep returned %lu, geometry %lu.\n",
                    (unsigned long)wlen, (unsigned long)cw);
            return ACB_RC_UNIMPLEMENTED;
        }
        kk = acb108_isqrt(cw * 8u);
        acb108_network(codeword_buf, cw * 8u - kk * kk, kk * kk, kk);
        acb108_mask_dwords(codeword_buf, cw >> 2, crc);
        if (dump(out, codeword_buf, cw) != 0) {
            free(ab); free(codeword_buf);
            fprintf(stderr, "acb: 'p' FAILED: could not write '%s'.\n", out);
            return ACB_RC_UNIMPLEMENTED;
        }
        free(ab);
        if (remove(names[i]) != 0) {
            free(codeword_buf);
            fprintf(stderr, "acb: 'p' WROTE '%s' but could not remove '%s'.\n",
                    out, names[i]);
            return ACB_RC_UNIMPLEMENTED;
        }
        if (n == 1)
            fprintf(stderr,
                    "acb: 'p' WROTE the .acp codeword: %lu B -> '%s' (%lu B), and "
                    "renamed the .acb away, as the native does.  CRC of the 16 "
                    "password-cell bytes = 0x%08lx -- the value the .acp is masked "
                    "by.\n",
                    (unsigned long)st.st_size, out, (unsigned long)cw,
                    (unsigned long)crc);
        /* The codeword just written is now B[0..cw) and stays there: the NEXT
         * iteration stages its own message over it and codes in place, exactly
         * as the native's shared buffer does. */
    }
    if (n > 1)
        fprintf(stderr,
                "acb: 'p' WROTE %u codewords -- one per volume, each named from "
                "the slice it replaces (0x6818), the last from the produced "
                "name -- and removed the archive it encoded.\n", n);
    free(codeword_buf);
    return 0;
}

/* role: (unlisted) CLI - the p verb: write the .acp codeword and rename .acb away */
/* `p`.  Prints the banner and the two geometry lines -- all measured -- and
 * then WRITES the .acp codeword and RENAMES the .acb away, as the native does.
 * The codeword is transcribed from the flat image (0x6e1a/0x6f5d/0x7130/0x716b)
 * and every produced artifact is byte-identical to the captured one. */
static int acb108_cmd_p(const char *arch, const char *psw, unsigned psw_len) {
    const char **names = NULL;
    unsigned n = 0;
    int last, rc = 0;

    printf("ACB Protect running...\r\r\n");      /* native, byte for byte */
    fflush(stdout);

    /* THE NATIVE PROTECTS THE WHOLE VOLUME SET, not one file (0x659C..0x686A,
     * measured): the compress step's slices `.NNb` in index
     * order, then the `<stem>.acb` FALLBACK as the LAST volume.  `p` and the
     * in-key `b...pPSW` pack run the SAME loop -- the in-key form only adds the
     * compress step in the same process -- so both share acb108_protect_names,
     * and the enumeration is shared with `d` (acb108_set_names).
     * A plain `p` is a FRESH process: the writer's static 0xe53f0 buffer holds
     * zeros, so the first codeword equals a standalone single-file protect
     * (measured: X00 == the port's own `pKUK` on the same 1024 B), and
     * every later volume codes over the PREVIOUS codeword. */
    last = acb108_set_names(arch, 'b', "acb", &names, &n);
    if (n)
        rc = acb108_protect_names(names, n, last, psw, psw_len);
    if (!last) {
        /* 0x6640's error branch.  MEASURED (PNOS, 102 B) and re-measured on
         * a SLICE SET WITHOUT ITS LAST VOLUME: the slices are coded
         * FIRST and the body follows them.  The native returns DOS status 0;
         * the port returns a nonzero code on purpose, so a partial set can never
         * look like a finished one.  "Invalid path" is a native CONSTANT
         * (DS:0xb689), so quoting it is a transcription, not a guess. */
        printf("\r\r\nArchive volume is not found, input path: Invalid path\r\r\n");
        printf("Process aborted\r\r\n");
        fflush(stdout);
        fprintf(stderr,
                "acb: 'p' reproduced the MEASURED 1.08b missing-archive body "
                "(102 B, md5 a1377cfff4a74794f89a53c75ad61eb4)%s\n"
                "acb: NOT DONE: no last-volume .acp was written (the slices that "
                "did resolve were coded and their .b files removed); the native "
                "returns status 0 on this branch, the port returns %d on purpose.\n",
                n ? " AFTER coding the slices that resolved," : ";",
                ACB_RC_UNIMPLEMENTED);
        rc = ACB_RC_UNIMPLEMENTED;
    }
    while (n) free((void *)names[--n]);
    free(names);
    return rc;
}

/* `b...pPSW` -- the IN-KEY protection pack, measured on the one
 * captured cell (`bpKUK B1.ACB C:\CORPUS\ABN.TXT`, the native 1.08b `.acp` captures:
 * D1/D2/D3.ACP = 54401ba1aac0c13e6295f3b114a51a2e on four boots).
 *
 * IT IS NOT A COMPOSITION OF TWO PROCESSES.  The native runs the compress verb
 * and the protect verb in ONE process, so the .acp writer's bit buffer -- the
 * SAME static area 0xe53f0 the main coder uses as its trie arena -- still holds
 * the arena the compress step filled.  The writer codes cw bytes from that
 * buffer and the message only covers `prefix`..`prefix+S`, so the bits it reads
 * PAST the message end are arena, not zeros: a separate `p` process (BSS-zero
 * arena) writes dd7d92e4... for the same archive and the same cell.
 *
 * The transcription is therefore a SEQUENCE, with the port's own arena model
 * carried across the two verbs in-process (the writer materialises it, see
 * `acb_core_arena_image`); nothing about the archive, the header CRC, the
 * geometry or the mask cell changes between the two routes -- measured, the
 * reader restores the `bp` artifact with 0 corrected bits.
 *
 * MEASURED: the digit/flat keys (`b<N>pKUK`,
 * `bf512pKVARK`) go through the same sequence -- the digit is a CODEWORD size
 * and is inert until it SPLITS -- and a set that DOES split is protected one
 * codeword per slice.  The mask source form is measured as well (below); the
 * arena a directory encoder leaves in the shared buffer is not separately
 * measured. */
static int acb108_cmd_bp(const char *archive, const char *file_in,
                         const char *psw, unsigned psw_len) {
    struct stat st;
    char stem[4200], name[4300], sfx[8];
    int rc;
    /* MEASURED: a MASK is an ordinary
     * compress input -- the scanner archives every match into ONE `<stem>.acb`
     * and the protect half then walks the set the compress step wrote, exactly
     * as for a named file.  The codewords are reproduced byte for byte
     * (`MSK.ACP` 1307 B `99c23759...`, `F6.ACP` 1307 B `1400103e...`), because the
     * writer codes over the arena the compress step leaves in the shared
     * buffer and the port materialises that arena from its own trie state
     * (`acb_core_arena_image`) -- the same model measured on the
     * single-file route.
     *
     * A source the SCANNER could not read at all STOPS the pack: a directory is
     * 39 B `ERROR: CAN'T CHANGE DIR` + `Nothing do` with NO
     * protect banner and no missing-volume body, and a mask that matches
     * nothing is 13 B with the native's rc 1.  That is `acb108_b_stop`, NOT
     * "no archive was written": the TOO-SMALL body does not stop the pack (the
     * committed 172 B cell is the join of the two bodies). */
    rc = cmd_b(archive, file_in);           /* the compress verb, transcribed */
    if (rc != 0) return rc;
    if (acb108_b_stop) return 0;            /* the compress step already spoke */
    /* THE PROTECT STEP VISITS THE WHOLE VOLUME SET (0x659C..0x686A, measured):
     * chdir, copy the base cell 0xC6E8 (0x65D2), build the `.NNb`
     * suffix (0x65E6/0x360C), FindFirst (0x6610), the base+".acb" FALLBACK that
     * sets [0xB618]=1 = LAST (0x6640), then per volume open (0x6794) -> the
     * codeword writer (0x67DA -> 0x7220) -> unlink the slice (0x67F7) -> the
     * last name character becomes 'p' (0x6818) -> create/write (0x6825/0x6833),
     * looping while [0xB618]==0.
     *
     * The name the protect step opens is the one the COMPRESS step WROTE, not
     * the argv: the native keeps ONE basename cell (0xC6E8), compress copies it
     * at 0x478A and creates at 0x47FB, protect copies it at 0x65D2 and opens it
     * at 0x6794, and DOS folds 8.3 inside AH=3Ch/AH=3Dh on BOTH sides -- which
     * is why `ACB bpKUK OUT_bpKUK.ACB ...` works natively and writes
     * OUT_BPKU.ACP.  Opening the raw argv on a
     * case-sensitive host finds nothing. */
    vol_stem(archive, stem, sizeof stem);
    {
        const char **names = NULL;
        unsigned n = 0, cap = 0, idx;
        int prc;

        /* 0x6610: the slice set, in the .NNb order the suffix builder produces */
        for (idx = 0; idx <= 0xabu; idx++) {
            vol_suffix(sfx, sizeof sfx, idx);
            snprintf(name, sizeof name, "%s%s", stem, sfx);
            if (stat(name, &st) != 0) break;
            if (n == cap) {
                const char **nn = realloc(names, sizeof *names * (cap + 8u));
                if (!nn) { free(names); return ACB_RC_UNIMPLEMENTED; }
                names = nn; cap += 8u;
            }
            names[n] = strdup(name);
            if (!names[n]) { free(names); return ACB_RC_UNIMPLEMENTED; }
            n++;
        }

        /* 0x6640: the base+".acb" FALLBACK, the LAST volume.  When the compress
         * step wrote nothing ("Nothing do", "too small") this name is absent
         * and the measured missing-archive body is what the native prints. */
        produced_name(archive, name, sizeof name);
        if (stat(name, &st) != 0 || !S_ISREG(st.st_mode)) {
            while (n) free((void *)names[--n]);
            free(names);
            return acb108_cmd_p(name, psw, psw_len);
        }
        if (n == cap) {
            const char **nn = realloc(names, sizeof *names * (cap + 1u));
            if (!nn) { while (n) free((void *)names[--n]); free(names);
                       return ACB_RC_UNIMPLEMENTED; }
            names = nn;
        }
        names[n] = strdup(name);
        if (!names[n]) { while (n) free((void *)names[--n]); free(names);
                         return ACB_RC_UNIMPLEMENTED; }
        n++;

        if (n == 1u) {
            /* one volume: the single-verb path, banner and messages included */
            prc = acb108_cmd_p(names[0], psw, psw_len);
        } else {
            printf("ACB Protect running...\r\r\n");   /* once, before the loop */
            fflush(stdout);
            prc = acb108_protect_names(names, n, 1, psw, psw_len);
        }
        while (n) free((void *)names[--n]);
        free(names);
        return prc;
    }
}

/* role: (unlisted) CLI - the measured missing-archive body of c and d */
/* The measured missing-archive body shared by `c` and `d` (ACP4 CNOS 102 B,
 * DNOS 104 B).  The native returns DOS status 0 here; the port returns
 * ACB_RC_UNIMPLEMENTED on purpose, so a failure can never look like a success. */
static int acb108_acp_missing(const char *what, const char *acp) {
    printf("\r\r\nArchive volume is not found, input path: Invalid path\r\r\n");
    printf("Process aborted\r\r\n");
    fflush(stdout);
    fprintf(stderr,
            "acb: '%s' reproduced the MEASURED 1.08b missing-.ACP body; nothing "
            "was read or written.  The native returns status 0 here, the port "
            "returns %d on purpose.\n", what, ACB_RC_UNIMPLEMENTED);
    (void)acp;
    return ACB_RC_UNIMPLEMENTED;
}

/* role: (unlisted) file input - read an .acp into a native-sized zero-padded buffer */
/* Read an .ACP into a buffer of the native's own size.  The file is `cw` bytes,
 * but the DECODED archive is written at BUF+prefix+8 and the sweep reads beyond
 * the file's last byte -- the native's buffer is 0xe53f0..0x1cff0, i.e. far
 * larger than any codeword.  A file-sized buffer would run past its end (and did,
 * on the first attempt: the header CRC then read garbage). */
static u8 *acb108_read_cw(const char *path, u32 *len_out) {
    FILE *f = fopen(path, "rb");
    long n;
    u8 *b;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    b = calloc(1, (size_t)n + 256u);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    fclose(f);
    *len_out = (u32)n;
    return b;
}

/* role: (unlisted) file name - try a case-folded extension */
static int acb108_try_ext(const char *arg, const char *ext, char *out, size_t cap) {
    char up[8];
    size_t i;
    if (acb108_with_ext(arg, ext, out, cap) != 0) return -1;
    if (acb108_file_exists(out)) return 0;
    for (i = 0; ext[i] && i + 1u < sizeof up; i++)
        up[i] = (char)toupper((unsigned char)ext[i]);
    up[i] = 0;
    if (acb108_with_ext(arg, up, out, cap) != 0) return -1;
    if (acb108_file_exists(out)) return 0;
    return -1;
}

/* role: (unlisted) file input - read a multi-volume archive set */
/* THE MULTI-VOLUME READER (measured):
 *   - `.00b` WINS over an existing `<stem>.acb` (`l PX` lists the member of the
 *     .00b slice, not the valid PX.ACB that sits beside it);
 *   - the set is a pure concatenation .00b, .01b, .02b, ... in index order;
 *   - on the FIRST MISSING `.NNb` the reader falls back to `<stem>.acb` and
 *     STOPS (native flag [0xb618]); slices past the hole are IGNORED.  So a
 *     hole `.00b + .02b + .acb` reads `.00b + .acb`, and a missing tail with no
 *     `<stem>.acb` at all is the abort below;
 *   - no `.00b` at all -> NULL, and the caller runs the ordinary open chain.
 * Returns a malloc'd, zero-padded buffer (the reader's window runs past EOF). */
static u8 *slurp_set(const char *arg, u32 *len_out, int *incomplete) {
    char name[4096], sfx[8];
    u8 *buf = NULL;
    u32 total = 0, cap = 0;
    unsigned idx = 0;
    int first = 0, missing = 0;
    *incomplete = 0;
    for (;;) {
        FILE *f;
        long n;
        vol_suffix(sfx, sizeof sfx, idx);
        if (acb108_try_ext(arg, sfx + 1, name, sizeof name) != 0) { missing = 1; break; }
        f = fopen(name, "rb");
        if (!f) { missing = 1; break; }
        if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0
            || n > 0x7ffffff0L) { fclose(f); free(buf); *len_out = 0; return NULL; }
        if (total + (u32)n + 256u > cap) {
            u32 ncap = cap ? cap : 4096u;
            u8 *nb;
            while (ncap < total + (u32)n + 256u) ncap *= 2u;
            nb = (u8 *)realloc(buf, ncap);
            if (!nb) { fclose(f); free(buf); *len_out = 0; return NULL; }
            buf = nb;
            cap = ncap;
        }
        if (n && fread(buf + total, 1, (size_t)n, f) != (size_t)n) {
            fclose(f); free(buf); *len_out = 0; return NULL;
        }
        fclose(f);
        total += (u32)n;
        first = 1;
        idx++;
    }
    if (!first) { free(buf); *len_out = 0; return NULL; }
    if (missing) {
        /* the fallback tail: <stem>.acb, and STOP either way */
        if (acb108_try_ext(arg, "acb", name, sizeof name) == 0) {
            FILE *f = fopen(name, "rb");
            long n = -1;
            if (!f) { free(buf); *len_out = 0; return NULL; }
            if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
                fclose(f); free(buf); *len_out = 0; return NULL;
            }
            if (total + (u32)n + 256u > cap) {
                u8 *nb = (u8 *)realloc(buf, total + (u32)n + 256u);
                if (!nb) { fclose(f); free(buf); *len_out = 0; return NULL; }
                buf = nb;
                cap = total + (u32)n + 256u;
            }
            if (n && fread(buf + total, 1, (size_t)n, f) != (size_t)n) {
                fclose(f); free(buf); *len_out = 0; return NULL;
            }
            fclose(f);
            total += (u32)n;
        } else {
            *incomplete = 1;      /* the measured "Archive volume is not found" abort */
        }
    }
    /* zero the window past the data (the native's read buffer is 64-byte
     * granular and the decoder runs past the last byte) */
    memset(buf + total, 0, 256u);
    *len_out = total;
    return buf;
}

/* role: (unlisted) file input - the protect/deprotect open chain */
/* The measured open chain of the READING verbs -- native 0x5068 with arg 0:
 * `.00b` -> `.acb` -> `.00p` -> `.acp`, every open read-only (AH=3Dh, AL=0;
 * the four extension strings and their four call sites at 0x50ec/0x5133/0x5176/
 * 0x51af).  A hit on `.00p` or `.acp` jumps to 0x51f2, which sets the PROTECTED
 * cell [0xb62c]=1 and RETURNS WITHOUT the header prologue: the prologue then
 * runs on the DECODED archive (`l` at 0x6045, `r` via the second 0x5068 call
 * after 0x687c).  This is NOT the `c`/`d` chain: ACPRES measured those on
 * `<base>.ACP` ONLY (`c CA.ACP` opens CA.ACP, a plain `CB.ACB` gives the
 * not-found body).
 * `.00b`/`.00p` are the FIRST volume of a multi-volume archive; the reading
 * path joins the set before this chain (slurp_set), so a hit here is the
 * fallback and is reported on stderr. */
static int acb108_open_chain(const char *arg, char *out, size_t cap, int *is_prot) {
    static const char *const ext[4] = { "00b", "acb", "00p", "acp" };
    static const int prot[4] = { 0, 0, 1, 1 };
    int i;
    *is_prot = 0;
    for (i = 0; i < 4; i++) {
        if (acb108_try_ext(arg, ext[i], out, cap) == 0) {
            *is_prot = prot[i];
            if (i == 0 || i == 2)
                fprintf(stderr, "acb: resolved '%s' to the FIRST VOLUME '%s'; the "
                        "set join (.00b, .01b, ... in index order) read nothing, so "
                        "only the named file is used\n", arg, out);
            return 0;
        }
    }
    return -1;
}

/* role: (unlisted) CLI - the two console lines of a decode failure */
/* The two measured console lines of a decode failure on the reading verbs
 * (`l` 0x600e/0x601b, `r` 0x6ac6/0x6ad3; both go through 0x44c4). */
static int acb108_acp_restore_fail(const char *what, const char *path) {
    printf("Data can not be restore\r\r\n");
    printf("Process aborted\r\r\n");
    fflush(stdout);
    fprintf(stderr, "acb: '%s' could not decode '%s' (password guard or header CRC); "
            "nothing was written.  The native returns 0, the port returns %d.\n",
            what, path, ACB_RC_UNIMPLEMENTED);
    return ACB_RC_UNIMPLEMENTED;
}

/* `l`'s PROTECTED branch: print the measured line (0x5dec), decode the codeword
 * with the DEFAULT password cell (a plain `l` carries no PSW), and hand back a
 * PRIVATE copy of the decoded archive.  The file is only read, never written --
 * the captures show `.ACP` intact after `l` (ACPRES LA.ACP / ACPCOR LX.ACP). */
static u8 *acb108_l_protected(const char *path, const char *psw, unsigned psw_len,
                              u32 *len_out) {
    unsigned char cell[ACB108_PSW_CELL_LEN];
    u32 blen = 0, len = 0, corr = 0, off;
    u8 *codeword_buf, *arch;
    printf("This archive is protected.\r\r\n");
    fflush(stdout);
    /* `lPSW` and a plain `l` differ only in this cell. */
    acb108_psw_cell(cell, psw, psw_len, psw_len != 0);
    codeword_buf = acb108_read_cw(path, &blen);
    if (!codeword_buf || blen < 64u) {
        free(codeword_buf);
        acb108_acp_restore_fail("l", path);
        return NULL;
    }
    off = acb108_acp_decode(codeword_buf, blen, acb108_crc(cell, ACB108_PSW_CELL_LEN),
                            &len, &corr);
    if (!off) {
        free(codeword_buf);
        acb108_acp_restore_fail("l", path);
        return NULL;
    }
    arch = (u8 *)malloc(len ? (size_t)len : 1u);
    if (!arch) { free(codeword_buf); return NULL; }
    memcpy(arch, codeword_buf + off, (size_t)len);
    free(codeword_buf);
    *len_out = len;
    return arch;
}

/* `r`'s PROTECTED branch: the native's 0x687c call is the SAME set loop `d`
 * runs (0x687c..0x6b60), and only THEN does `r` reopen the archive
 * (0x5c03) and decode it.  Measured console:
 * `ACB Deprotect running...`, ONE deprotect pass over the whole set, then the
 * ordinary `Decompress :` block from the REOPENED archive -- which is why a
 * full-size decode also prints the decoder's own `Passed... 50 %` line.
 * A guard/CRC failure prints `Data can not be restore` + `Process aborted` and
 * NO Decompress line.  Per volume the `.NNp`/`.ACP` is DELETED (AH=41h at
 * 0x6ad8) BEFORE the `.NNb`/`.ACB` is CREATED (AH=3Ch at 0x6b00, AH=40h at
 * 0x6b1a) -- not a rename.
 *
 * Deprotecting only the FIRST slice would write a bogus
 * `<stem>.ACB` from it and then decode that: 4 000 B of WRONG data
 * (`6553c6ab...` instead of `d10b0d79...`) and no `Passed` line, because the short
 * decode never reaches the progress threshold. */
/* role: (unlisted) cli restore - deprotect the whole volume set `r` was pointed at
 * interface: arg = the archive argv (as at entry) [in]; psw/psw_len = the password cell
 *            [in]; acb_out = the LAST restored name, the file `r` reopens [out];
 *            acb_cap = its size [in]; returns 0, or the refusal code. */
static int acb108_deprotect_set(const char *arg, const char *psw, unsigned psw_len,
                                char *acb_out, size_t acb_cap) {
    unsigned char cell[ACB108_PSW_CELL_LEN];
    const char **names = NULL;
    unsigned n = 0, i;
    u32 key;
    int last;

    printf("ACB Deprotect running...\r\r\n");    /* native, byte for byte */
    fflush(stdout);

    /* `rPSW` and a plain `r` differ only in this cell. */
    acb108_psw_cell(cell, psw, psw_len, psw_len != 0);
    key = acb108_crc(cell, ACB108_PSW_CELL_LEN);

    /* 0x6916/0x6954: `.NNp` in index order, the FIRST miss falling through to
     * `<stem>.ACP`, which sets [0xB618]=1 (the LAST volume). */
    last = acb108_set_names(arg, 'p', "ACP", &names, &n);
    if (!n) {
        return acb108_acp_restore_fail("r", arg);
    }
    if (acb108_with_ext(names[n - 1u], "ACB", acb_out, acb_cap) != 0) {
        while (n) free((void *)names[--n]);
        free(names);
        fprintf(stderr, "acb: 'r' FAILED: no .ACB name could be derived.\n");
        return ACB_RC_UNIMPLEMENTED;
    }

    for (i = 0; i < n; i++) {
        u8 *codeword_buf;
        u32 blen = 0, len = 0, corr = 0, off;
        char out[4096];
        char failname[4096];

        codeword_buf = acb108_read_cw(names[i], &blen);
        if (!codeword_buf || blen < 64u) {
            snprintf(failname, sizeof failname, "%s", names[i]);
            free(codeword_buf);
            while (n) free((void *)names[--n]);
            free(names);
            return acb108_acp_restore_fail("r", failname);
        }
        off = acb108_acp_decode(codeword_buf, blen, key, &len, &corr);
        if (!off) {
            snprintf(failname, sizeof failname, "%s", names[i]);
            free(codeword_buf);
            while (n) free((void *)names[--n]);
            free(names);
            return acb108_acp_restore_fail("r", failname);
        }
        if (acb108_restored_name(names[i], last && i + 1u == n,
                                 out, sizeof out) != 0) {
            snprintf(failname, sizeof failname, "%s", names[i]);
            free(codeword_buf);
            while (n) free((void *)names[--n]);
            free(names);
            fprintf(stderr, "acb: 'r' FAILED: no restored name for '%s'.\n",
                    failname);
            return ACB_RC_UNIMPLEMENTED;
        }
        remove(names[i]);                       /* 0x6ad8, BEFORE the create */
        if (dump(out, codeword_buf + off, len) != 0) {
            free(codeword_buf);
            while (n) free((void *)names[--n]);
            free(names);
            fprintf(stderr, "acb: 'r' FAILED: could not write '%s'.\n", out);
            return ACB_RC_UNIMPLEMENTED;
        }
        free(codeword_buf);
        if (i + 1u == n) snprintf(acb_out, acb_cap, "%s", out);
        fprintf(stderr, "acb: 'r' deprotected '%s' (%lu B, %lu corrected) into "
                "'%s' (%lu B) and removed the codeword, as the native does.\n",
                names[i], (unsigned long)blen, (unsigned long)corr, out,
                (unsigned long)len);
    }
    while (n) free((void *)names[--n]);
    free(names);
    if (!last) {
        /* MEASURED: when the loop runs out of slices and there is
         * no `<stem>.ACP`, the native prints the SAME missing-volume body `d`
         * prints for the same shape -- `Archive volume is not found, input path:
         * Invalid path` + `Process aborted`, 233 B with the banner -- and the
         * slices are already restored.  A DECODE-failure
         * body (`Data can not be restore`) is a different message for
         * a different cause.  A set WITH its last volume never reaches this. */
        return acb108_acp_missing("r", arg);
    }
    return 0;
}

/* `d` -- deprotect. MEASURED (the native 1.08b `.acp` captures, ACP2/ACP4/
 * ACPRES): banner only on success; it resolves `<base>.ACP` (that extension
 * ONLY -- a plain `.ACB` is the measured DNOS/DACB not-found body), decodes,
 * writes `<base>.ACB` and removes the `.ACP`; a failed decode prints the
 * decoder's own line (guard) followed by "Data can not be restore" and
 * "Process aborted". */
/* `d` -- deprotect.  THE NATIVE VISITS THE WHOLE VOLUME SET (0x687c..0x6b60),
 * one codeword after another, exactly mirroring the protect loop:
 *   0x68a4 copy the base cell 0xC6E8 -> the name 0xC82C
 *   0x68e6/0x360c build the suffix of volume [ebp-4], then FORCE its last
 *          character to 'p' (0x68fb `mov byte [0xc77b],0x70`) and append it
 *   0x6916 FindFirst(<base>.NNp); found -> use the DTA name
 *   0x6954 not found -> copy the base, append ".acp" (0xbced), FindFirst again
 *          and set [0xB618]=1 = THIS IS THE LAST VOLUME
 *   0x6a8c open, 0x7448 decode into the shared 0xe53f0 buffer
 *   0x6ad8 DELETE the codeword, 0x6af9 last name character = 'b' (so `.NNp`
 *          becomes `.NNb` and `.acp` becomes `.acb`), 0x34e8 create, 0x3538 write
 *   0x6b4f loop while [0xB618]==0
 * A single-file `d` is the same loop with an empty slice set: volume 0 is not
 * found, the `.acp` fallback answers, and the loop ends after one pass -- which
 * is why a one-file path is correct but incomplete.
 *
 * The restore name for the LAST volume is written as `<stem>.ACB` (the native
 * writes the last character of `<stem>.acp` as 'b', i.e. `<stem>.acb`; DOS
 * folds the case, the host does not, and every committed `d` cell is pinned to
 * the upper-case spelling). */
/* role: (unlisted) cli restore - the name a decoded codeword is written under
 * interface: cw = the codeword path [in]; last = 1 for the `<stem>.ACP` fallback [in];
 *            out = destination [out]; cap = its size [in]; returns 0, or -1 when the
 *            name does not fit. */
static int acb108_restored_name(const char *cw, int last, char *out, size_t cap) {
    size_t name_len;
    if (last) return acb108_with_ext(cw, "ACB", out, cap);
    snprintf(out, cap, "%s", cw);
    name_len = strlen(out);
    if (!name_len) return -1;
    /* 0x6af9 `mov byte [ecx+0xC82B],0x62` -- the mirror of 0x6818: the LAST
     * CHARACTER of the codeword's name becomes 'b', so `SS.00p` -> `SS.00b`.
     * The `<stem>.ACP` fallback is the same rewrite with the DOS-folded
     * extension spelling (`with_ext`), as on the protect side. */
    out[name_len - 1u] = (out[name_len - 1u] == 'P') ? 'B' : 'b';
    return 0;
}

/* role: (unlisted) CLI - the d verb: deprotect an .acp codeword */
static int acb108_cmd_d(const char *arg, const char *psw, unsigned psw_len) {
    unsigned char cell[ACB108_PSW_CELL_LEN];
    char stem[4096], acp[4200];
    const char **names = NULL;
    unsigned n = 0, i;
    int last = 0, rc = 0, stop = 0;
    u32 key;

    printf("ACB Deprotect running...\r\r\n");    /* native, byte for byte */
    fflush(stdout);

    acb108_psw_cell(cell, psw, psw_len, psw_len != 0);
    key = acb108_crc(cell, ACB108_PSW_CELL_LEN);

    if (acb108_stem(arg, stem, sizeof stem) != 0 || !stem[0])
        return acb108_acp_missing("d", arg);

    /* 0x6916/0x6954: the SAME enumeration `p` runs (see acb108_set_names) --
     * `.NNp` in index order, the first miss falling through to `<stem>.ACP`,
     * which sets [0xB618]=1 (the LAST volume). */
    last = acb108_set_names(arg, 'p', "ACP", &names, &n);
    if (!n) {                                   /* nothing resolves: measured body */
        rc = acb108_acp_missing("d", stem);
        stop = 1;
    }

    for (i = 0; !stop && i < n; i++) {
        u8 *codeword_buf;
        u32 blen = 0, off, len = 0, corr = 0;

        codeword_buf = acb108_read_cw(names[i], &blen);
        if (!codeword_buf || blen < 64u) {
            free(codeword_buf);
            rc = acb108_acp_missing("d", names[i]);
            stop = 1;
            continue;
        }
        off = acb108_acp_decode(codeword_buf, blen, key, &len, &corr);
        if (!off) {
            printf("Data can not be restore\r\r\n");
            printf("Process aborted\r\r\n");
            fflush(stdout);
            free(codeword_buf);
            fprintf(stderr, "acb: 'd' decode FAILED on '%s' (guard or header CRC); "
                    "nothing more was restored.  The native returns 0, the port "
                    "returns %d.\n", names[i], ACB_RC_UNIMPLEMENTED);
            rc = ACB_RC_UNIMPLEMENTED;
            stop = 1;
            continue;
        }
        if (acb108_restored_name(names[i], last && i + 1u == n,
                                 acp, sizeof acp) != 0) {
            free(codeword_buf);
            fprintf(stderr, "acb: 'd' FAILED: no restore name for '%s'.\n", names[i]);
            rc = ACB_RC_UNIMPLEMENTED;
            stop = 1;
            continue;
        }
        /* The native DELETES the codeword (AH=41h at 0x6ad8) and only then
         * CREATES the restored file (0x34e8/0x3538) -- it is not a rename, so
         * an interrupted write leaves neither file.  Reproduced in that order. */
        remove(names[i]);
        if (dump(acp, codeword_buf + off, len) != 0) {
            free(codeword_buf);
            fprintf(stderr, "acb: 'd' FAILED: could not write '%s'.\n", acp);
            rc = ACB_RC_UNIMPLEMENTED;
            stop = 1;
            continue;
        }
        free(codeword_buf);
        fprintf(stderr, "acb: 'd' WROTE '%s' (%lu B) from '%s' (%lu B, %lu "
                "corrected) and removed the codeword, as the native does.\n",
                acp, (unsigned long)len, names[i], (unsigned long)blen,
                (unsigned long)corr);
    }
    /* The native's next iteration would FindFirst and fail: the set had no
     * `.acp` fallback.  The measured missing body is what it prints then; the
     * slices already restored above stay on disk, as they do natively. */
    if (!stop && !last) rc = acb108_acp_missing("d", stem);

    while (n) free((void *)names[--n]);
    free(names);
    return rc;
}

/* role: (unlisted) CLI - correct one volume of the `c` loop
 * `c` -- correct.  MEASURED (ACP1/ACP4/ACPCOR)
 * and read off the flat image: `c` runs the SAME volume loop as `d`
 * (0x687c..0x6b60) with the corrections counter in place of the rename, so on a
 * protected set it visits EVERY volume -- `SP.00p`, `SP.01p`, `SP.02p`, then the
 * `<base>.ACP` fallback as the last volume -- and prints ONE `Error not found.`
 * line per volume when there is nothing to correct (101 B, four
 * lines).  A single file is that loop with an empty slice set, which is what
 * every single-file `c` capture is.  Zero corrections rewrites NOTHING (the
 * `Y00..YP` copies equal the pre-`c` `X00..XP`); one or more corrections prints
 * the decoder's own `Found Error !!!` line, then the writer's geometry line(s),
 * and the codeword is REWRITTEN IN PLACE under the same name.  A guard failure
 * prints only `Invalid password !!`.
 *
 * interface: acp = the codeword path [in]; key = the masked cell CRC [in]; returns 0,
 *            or the refusal code. */
static int acb108_correct_one(const char *acp, u32 key) {
    u8 *codeword_buf;
    u32 blen = 0, off, len = 0, corr = 0;

    codeword_buf = acb108_read_cw(acp, &blen);
    if (!codeword_buf || blen < 64u) {
        free(codeword_buf);
        return acb108_acp_missing("c", acp);
    }
    off = acb108_acp_decode(codeword_buf, blen, key, &len, &corr);
    if (!off) {                                  /* guard line already printed */
        free(codeword_buf);
        fprintf(stderr, "acb: 'c' decode FAILED on '%s' (guard or header CRC); "
                "nothing was written.  The native prints its refusal for this "
                "volume and continues the loop -- it returns 0 even when every "
                "volume refused the guard; the port follows.\n",
                acp);
        return ACB_RC_UNIMPLEMENTED;
    }
    if (corr == 0) {
        free(codeword_buf);
        printf("Error not found.\r\r\n");        /* measured in every capture */
        fflush(stdout);
        return 0;
    }
    /* REWRITE BRANCH (native 0x7512 -> 0x7183 -> 0x3538): the decoded buffer
     * already holds {crc, S, archive} at off-8, so re-encoding is the writer
     * pipeline applied IN PLACE, over the same prefix. */
    {
        u32 declared_len = len + 8u, cw2 = acb108_cw(declared_len), pfx = off - 8u;
        u32 q = (declared_len * 8u) / 247u, kk, wlen;
        if (!cw2 || cw2 != blen || pfx != acb108_prefix(declared_len)) {
            free(codeword_buf);
            fprintf(stderr, "acb: 'c' FAILED: decoded geometry disagrees with the "
                    "file size (%lu vs %lu).\n",
                    (unsigned long)cw2, (unsigned long)blen);
            return ACB_RC_UNIMPLEMENTED;
        }
        acb108_geom_report(cw2);                 /* the writer prints these */
        wlen = acb108_sweep_enc(codeword_buf, pfx * 8u - 0xf7u, 0xffffff01u, q + 2u);
        if (wlen != cw2) {
            free(codeword_buf);
            fprintf(stderr, "acb: 'c' FAILED: sweep returned %lu, geometry %lu.\n",
                    (unsigned long)wlen, (unsigned long)cw2);
            return ACB_RC_UNIMPLEMENTED;
        }
        kk = acb108_isqrt(cw2 * 8u);
        acb108_network(codeword_buf, cw2 * 8u - kk * kk, kk * kk, kk);
        acb108_mask_dwords(codeword_buf, cw2 >> 2, key);
        if (dump(acp, codeword_buf, cw2) != 0) {
            free(codeword_buf);
            fprintf(stderr, "acb: 'c' FAILED: could not rewrite '%s'.\n", acp);
            return ACB_RC_UNIMPLEMENTED;
        }
        free(codeword_buf);
        fprintf(stderr, "acb: 'c' REWROTE '%s' (%lu B, %lu corrected bits), as the "
                "native does.\n", acp, (unsigned long)cw2, (unsigned long)corr);
        return 0;
    }
}

/* role: (unlisted) cli correct - the whole volume set
 * interface: arg = the archive argv [in]; psw/psw_len = the password cell [in];
 *            returns 0, or the refusal code. */
static int acb108_cmd_c(const char *arg, const char *psw, unsigned psw_len) {
    unsigned char cell[ACB108_PSW_CELL_LEN];
    const char **names = NULL;
    unsigned n = 0, i;
    u32 key;
    int rc = 0;

    printf("ACB Correct running...\r\r\n");      /* native, byte for byte */
    fflush(stdout);

    acb108_psw_cell(cell, psw, psw_len, psw_len != 0);
    key = acb108_crc(cell, ACB108_PSW_CELL_LEN);

    /* 0x6916/0x6954: the same enumeration `d` runs -- `.NNp` in index order,
     * the first miss falling through to `<stem>.ACP` (the LAST volume). */
    (void)acb108_set_names(arg, 'p', "ACP", &names, &n);
    if (!n) return acb108_acp_missing("c", arg);
    for (i = 0; i < n; i++) {
        /* MEASURED: a guard refusal (wrong PSW) prints its
         * `Invalid password !!` for THIS volume and the loop keeps going --
         * the native set cell is four refusal lines, rc 0, nothing written.
         * The loop is volume-driven, so a refused volume does not stop it. */
        rc = acb108_correct_one(names[i], key);
    }
    while (n) free((void *)names[--n]);
    free(names);
    /* The native's `c` set cell returns 0 even when every volume refused the
     * guard.  A mid-loop `rc` of 3 only ever comes from a
     * guard/CRC refusal, which the native counts and continues past. */
    (void)rc;
    return 0;
}

/* -- entry point: argv dispatch (cli) -------------------------------------- */
/* role: (unlisted) cli entry - argv dispatch: argc/word tests, then the b/r/l arm or the sink
 * interface: argc = argument count [in]; argv = argument vector [in]; returns the process
 *            exit code; dispatches the b/r/l arm or the sink. */
int main(int argc, char **argv) {
    /* Inert unless the environment asks for it -- see the block header. */
    { const char *st = getenv("ACB_SELFTEST_CRC");
      if (st && *st == '1') acb108_crc_selftest(); }
    acb_key k;
    /* argc < 3 is the very first test, before the command word and before
     * anything is opened (the arm order: port/v102c_acb/ALGORITHM.md, key dispatch; the 1.08b
     * sink shape: g108_vgate). */
    if (argc < 3) return acb_sink();
    /* The native parses argv[2] into a DOS file spec at this point and takes
     * the sink when the result is empty.  Only the empty-string half of that
     * test is modelled here -- see the note in cmd_b. */
    if (argv[2][0] == 0) return acb_sink();

    /* the native splits argv[2] at its RIGHTMOST `"` (the argv
     * function 0x5461, its call site 0x547a) BEFORE the key is decoded, so the
     * archive path and g108_ctx_name are both in hand for every verb. */
    acb108_ctx_arg_split(argv[2]);

    k = acb_parse_key(argv[1], argc);
    /* 1.08b NEW: the DPE verbs p/c/d[PSW] (usage: "PSW -password (len<17)
     * can be absent").  `p` is transcribed end to end; `c` and `d` run the
     * measured reader pipeline over the whole volume set. */
    if (k.cmd == 'P')                         /* transcribed: codeword + rename */
        return acb108_cmd_p(argv[2], k.psw, (unsigned)strlen(k.psw));
    if (k.cmd == 'C')
        return acb108_cmd_c(argv[2], k.psw, (unsigned)strlen(k.psw));
    if (k.cmd == 'D')
        return acb108_cmd_d(argv[2], k.psw, (unsigned)strlen(k.psw));
    if (k.cmd == 'B') {
        if (argc < 4) {                 /* the native prints and exits 0 */
            fputs("Nothing do\r\r\n", stdout);
            exit(0);
        }
        acb_core_set_progress(1);
        acb_cmd_flat   = k.flat;
        acb_cmd_vol_kb = k.vol_kb;
        {
      /* the search attribute cell is NOT the recursion
                 * cell: 0x10 is DOS ATTR_DIRECTORY, and acb_dos_attr() yields 0x20/0x21 for a
                 * FILE, and 0x20 & 0x10 == 0 -- with the recursion cell a file can
                 * never match at all.  MEASURED: `b X.ACB .` gathers 0 records
                 * against 23 with the key's own cell, printing the native `Nothing do`.
                 * The key's own cell is 0x27 (files) / 0x37 (files+dirs). */
                acb_scan_attr = (u32)(k.flat ? 0x27u : 0x37u);
        }
        /* the 1.08b protection tail `b...pPSW` (usage example
         * "ACB bf512pKVARK ...").  The DIGIT-LESS, non-flat key (`bpKUK`) runs
         * compress and protect in ONE process and the writer codes the arena
         * residue the compress step left, so it is transcribed as a sequence
         * (acb108_cmd_bp).  The three other measured shapes go through the same
         * sequence: `b1pKUK` (digit form, volume 1024 -> the native's CODEWORD
         * size 949) writes the SAME codeword as `bpKUK` (`54401ba1...`)
         * whenever no split happens, and `bf512pKVARK` (flat) writes a DIFFERENT
         * one (`e1b84b2e...`) -- same size, so `f` changes the coder, not the
         * length.  An explicit volume digit that SPLITS protects one codeword
         * per slice (`acb108_cmd_bp` walks the whole set). */
        if (k.has_psw) {
            return acb108_cmd_bp(argv[2], argv[3], k.psw,
                                 (unsigned)strlen(k.psw));
        }
    /* `b arc a1 a2 ...` - the native composes EVERY
         * filespec into one archive (measured on this rung: three
         * records, `Data size= 32085`).  (The `pPSW` tail above still archives a
         * single filespec: no committed multi case carries a password.) */
        if (argc > 4)
            return cmd_b_multi(argv[2], &argv[3], argc - 3);
        {
            int rc = cmd_b(argv[2], argv[3]);
            return rc;
        }
    }
    if (k.cmd == 'R') {
        acb_core_set_progress(1);
        /* the native compares argc against 4, so argv[3] is used only when
         * argc is EXACTLY 4 -- with argc > 4 the native keeps its default
         * directory (the R-arm gate: port/v102c_acb/ALGORITHM.md, key dispatch). */
        return cmd_r(argv[2], argc == 4 ? argv[3] : ".",
                     k.psw, (unsigned)strlen(k.psw));
    }
    if (k.cmd == 'L') {
        acb_core_set_progress(0);        /* progress off on the L path (port/v102c_acb/ALGORITHM.md) */
        return cmd_l(argv[2], k.psw, (unsigned)strlen(k.psw));
    }
    return acb_sink();
}