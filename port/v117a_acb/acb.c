/* acb.c - CLI wrapper for ac_port.c (ACB 1.17a byte-exact port), v113b CLI.
 * v117a = v113b (1.13b) with the engine layer pointed at the 1.17a twin:
 *   - banner "ACB ver.1.17a Copyright (c) 1994-96  George Buyanovsky  02.15.1996";
 *   - version gate 18 (byte2 = 0x90);
 *   - catalog record format [0][name][0][size:LE24][P:LE32 packed stamp],
 *     nlen + 9 bytes - the same LENGTH as 1.13b, but the last four bytes are
 *     one packed stamp P, NOT a DOS date/time pair;
 *   - the catalog name carries the full DOS name incl. extension;
 *   - listing l shows Size Date Time Attr Name columns (113b style);
 *   - restore r reproduces the member mtime from the packed catalog stamp.
 *
 * Commands:
 *   acb b ARCH FILE   compress FILE into ARCH
 *   acb l ARCH        list the catalog
 *   acb r ARCH [DIR]  restore archive
 *
 * Archive layout (1.17a):
 *   [3-byte header]: byte0 = cat_len (strlen(name)+9), byte1 = 0x80,
 *                    byte2 = version<<3 (1.17a)
 *   payload: range-coded stream of catalog records + file data
 *
 * Core engine: ac_port.c carries the FULL 1.13b engine (p01..p06) plus the
 * appended 1.17a engine twin (p07, g117_* symbols) and the p08 exports
 * (acb117_core_*).  This binary uses ONLY the 117 twin; the 113 engine
 * stays in the file as the version-ladder reference.
 *
 * Determinism: 1.17a embeds the input mtime in the catalog stamp, so every
 * encode depends on the input timestamp; the port is byte-exact against the
 * 1.17a references at the native pin 1997-04-25 02:00:00 (input name ==
 * DOS name).
 *
 * The catalog-record byte layout and the date pin are stated in the header
 * above; the native-to-port correspondence, the addressing convention and the
 * image provenance are in port/v117a_acb/ENGINE_MAP_117a.md, never in this file.
 */
/* -- includes, types & core API -------------------------------------------- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#define _GNU_SOURCE
#include <time.h>
#include <sys/stat.h>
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
u8 *acb117_core_encode_stream(const u8 *data, u32 size, u32 *out_len);
u8 *acb117_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len);
u8 *acb117_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                               u32 stream_off, u32 *out_len);
void acb117_core_reset_first_call(void);
void acb117_core_set_progress(int on);
void acb117_key_select(u32 mode);       /* key ladder (B FAST / u MAX) */
void acb117_gate_select(u32 ver);  /* the 1.17a gate selects the tuning trio */

/* ac_port.c context CORE (see the block header further down) */
int  acb117_ctx_load(const u8 *c, u32 clen);
void acb117_ctx_begin(int encode, const u8 *in, u32 n);
void acb117_ctx_carry(u32 *fsz, int no_catalog);
u8  *acb117_ctx_run(u32 fsz, int chained, u32 *out_len);
u8  *acb117_ctx_member(int encode, const u8 *in, u32 n, u32 *fsz, int chained, u32 *out_len);
u32  acb117_ctx_write(u8 *out, u32 cap);
u32  acb117_ctx_size(void);
int  acb117_ctx_renew_file(const char *path);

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
 * (the native `CP.HTM.ACB` corpus archive, d537b3c4...). Uppercase alone is NOT
 * enough: `CP.HTML` (6dd9ceb9...) does not match that oracle. */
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

/* -- Banner (1.17a) ------------------------------------------------------- */
/* role: (unlisted) cli console - the 1.17a two-line banner (b/r success paths)
 * interface: no parameters; returns nothing; prints the two-line 125-byte banner (b/r success paths). */
static void banner(void) {
    printf("                 Associative Coder by Buyanovsky\r\r\n");
    printf("ACB ver.1.17a Copyright (c) 1994-96  George Buyanovsky  02.15.1996         \r\r\n");
}

/* role: (unlisted) cli console - print the Error archive file and Process aborted lines (pre-banner errors)
 * interface: no parameters; returns nothing; prints the pre-banner error pair. */
static void archive_error(void) {
    printf("Error archive file\r\r\nProcess aborted\r\r\n");
}

/* role: (unlisted) cli 117a header - the context-mode test: header byte 1 bit 7 clear means a context archive
 * interface: arch = pointer to the archive header [in]; returns 1 when header byte 1 has bit 7
 *            clear (a context archive), 0 otherwise.
 * MEASURED on the 1.17a capture (the native 1.17a context captures,
 * EXE md5 bf36f564ca0bdfc78832d1a364009b09): the plain archive Q2_PLAIN.ACB carries
 * byte 1 = 0x80 (bit 7 SET, header `10 80 90`) and the context archive Q3_CTX.ACB
 * carries byte 1 = 0x00 (bit 7 CLEAR) followed by the 4-byte context tag
 * (`10 00 90 79 73 47 64`, tag 79734764 == R2.CTX[0:4] at pack time).  The mutated stair
 * archive SYN.ACB = `10 00 90 00 c2 60 b1 9e` differs from the verbatim REF.ACB only in
 * bit 7 of byte 1, and that one bit is the whole difference in behaviour (below).
 * Same test as the 1.13b/1.23c/1.29b rungs; docs/RUNGS_BIT7_CATLEN.md sec.4.4 reads the
 * same `test byte [ebp-3],0x80` gate out of the 1.17a image. */
static int acb117_needs_context(const u8 *arch) {
    return (arch[1] & 0x80u) == 0u;
}

/* role: (unlisted) cli console - print the Required associative model and Process aborted lines
 * interface: no parameters; returns nothing; prints the native pair with the CR CR LF ending.
 * MEASURED, 1.17a, verbatim from the capture (S1 and S6 logs -- the `l` and the
 * `r` path on a bit-7-clear in-version archive with no context file; both are 68 B and
 * `cmp`-identical, and both return rc = 0 to DOS):
 *     Required associative model (context) of data...
 *     Process aborted
 * The wording is taken from THIS rung's own capture, not inherited from 1.23c -- the
 * lesson is that the wording is a per-rung fact to be read; here it was read and
 * is byte-identical to the v108b/v113b/v123c captures. */
static void context_required(void) {
    printf("Required associative model (context) of data...\r\r\n");
    printf("Process aborted\r\r\n");
}

/* ==========================================================================
 * The 1.17a CLI seam: the `name"context` split, the `b`/`r`/`l`
 * wiring, the notice, the Invalid pair, the third message and the renewal verb.
 *
 * Address convention (FLAT, the 1.17a flat image, md5
 * 4eb64524155eab1f4d30d406730ee615): code addresses are FILE OFFSETS; a data
 * cell DS:x lives at flat[0x3208 + x] (measured: notice DS 0xc0e9 -> file
 * 0xf2f1, Required DS 0xc0b9 -> 0xf2c1, Invalid DS 0xbfa4 -> 0xf1ac, the third
 * DS 0xc21c -> 0xf424, "Context is saved." DS 0xc6a0 -> 0xf8a8).
 *
 * The cells this seam reproduces, all MEASURED on the v117a image
 * (asm.bits=32, plus byte patterns):
 *   [0x191b8]  the context NAME pointer (0x552b `mov [0x191b8],0`; 0x555f
 *              `mov [0x191b8],eax` the tail after the rightmost `"`).  A NULL
 *              here is the native's "no context supplied".  Five `push
 *              [0x191b8]` sites on the image.
 *   [0xd0e8]   the context-archive flag: 1 == a context archive (header byte 1
 *              bit 7 CLEAR).  Set 0 (plain) at 0x52ff / 1 (context) at 0x530b by
 *              the reading prologue, and 0 at 0x58ed / 1 at 0x58f9 by the `b`
 *              block.  NOTE the polarity: 0 = PLAIN, 1 = CONTEXT.
 *   [0xd0f0]   the archive's 4-byte tag (offset 3..6): read by the volume
 *              helper 0x4340 (`0x4342 push 0xd0f0` / `0x434a call read`), and,
 *              on `b`, the destination of the context file's first four bytes
 *              (`0x58dc push 0xd0f0`).
 *   [0xd0f4]   the CONTEXT file's first four bytes: read on `l` (0x63d0) and on
 *              `r` (0x5dee).
 *   [0xbeb8]   the renewal gate's first cell (0x85a8 `cmp [0xbeb8],0 / je`): the
 *              port's acb117_core_set_progress() cell, non-zero once a session
 *              has run.
 *   [0x191ac]  the direction cell (0x58b4 `mov [0x191ac],1`), set by the `b`
 *              block.
 *
 * THE SPLIT (0x5522, sole caller 0x5591).  `enter 4,0; mov ebx,[ebp+8];
 * [0x191b8]=0; repne scasb strlen; not ecx/dec ecx -> edx = len (0x5542/0x5544);
 * or cl,cl/je -> skip (0x5547/0x5549); dec dl (0x554b);` then a BACKWARD scan
 * from dl = len-1 down to dl = 1 (`movzx eax,dl; add eax,ebx; cmp byte[eax],0x22
 * (0x5556); jne -> dec dl; or dl,dl; jne (0x5570)`): the RIGHTMOST quote wins,
 * index 0 is never tested, the index is 8-bit, and (len&0xff)==0 means no scan.
 * Byte-for-byte the same loop as v113b's ctx_arg_split and v129b's.
 *
 * THE THREE PRINTED STRINGS (dumped from the image, file offsets):
 *   0xc0e9 (notice)   "This archive was created with using associative model
 *                      (context)."
 *   0xbfa4 == 0xc1ee  "Invalid associative model (context error) !!!"  (the
 *                      message is stored TWICE, byte-identical: the shared tag
 *                      helpers push 0xbfa4 at 0x3f8e / 0x435c, and the reading
 *                      verbs' own open-failure path pushes 0xc1ee at 0x5e08
 *                      (`r`) and 0x63e1 (`l`)).
 *   0xc21c (third)    file 0xf424 = a leading 0x0a, two lines, and a trailing
 *                      0x0a; the printer 0xa18c appends ONE more 0x0a, so the
 *                      cell has FOUR line breaks.  Reached on `r` ONLY
 *                      (0x5e25, the sole `push 0xc21c` on the image).
 *
 * THE TAG COMPARE.  Two independent native twins read the ARCHIVE's tag into
 * [0xd0f0] and compare it with [0xd0f4] (the context file's first four bytes):
 * the volume helper 0x4340-0x436e (`0x4354 cmp eax,[0xd0f4]`, mismatch ->
 * 0x435c push 0xbfa4 + abort; match -> `0x436e add [0xbfa0],-4` advances the
 * payload base by the 4 tag bytes), and the copy helper 0x3f34 (`0x3f86` the
 * same compare, mismatch -> 0x3f8e).  Both print the byte-identical string, so
 * the cell cannot distinguish them; the port implements the compare in this CLI
 * seam, flag-gated, after the notice and (on `r`) the banner, and BEFORE the
 * listing / `Decompress` print -- which is where cells S2 (`l`, 133 B) and S3
 * (`r`, 262 B) measure it.
 *
 * THE VERSION WINDOW (0x5322 `movzx eax,[ebp-2]; sar eax,3`; accept at 0x537b
 * `cmp al,0x12 (18) / je`, 0x537f `cmp al,0x11 (17)`, and 0x53a3 `cmp byte
 * [0xbec0],0x13 (19) / jne` -> else `push 0xc018` "For decompressing use ACB
 * 1.%02d." + abort at 0x53d4).  MEASURED: the window is {17,18,19}, NOT v113b's
 * literal 13 -- and it is the same window the `l`/`r` gates already carry.
 *
 * RENEWAL.  The gate is 0x85a8 (`cmp [0xbeb8],0 / je 0x85bf` then `cmp
 * [0x191b8],0 / je 0x85bf` then `call 0x777b` at 0x85ba): the writer runs only
 * on a verb whose session set [0xbeb8]!=0 (the coder entry) AND only when a
 * context NAME was given.  `b`/`r` run a session; `l` does not, so the renewal
 * is reachable on `b`/`r` and NOT on `l`.  The writer 0x777b (`0x7785 push
 * [0x191b8]` / `call 0x34e8` the AH=3Ch create) prints "Context is saved."
 * itself (0x7af3 push 0xc6a0), which is why acb117_ctx_renew_file() owns it.
 *
 * WHAT IS *NOT* REPRODUCED. The capture's first step names a context
 * file that EXISTS but is not a container and the NATIVE PAGE-FAULTS (rc = 1,
 * no archive).  That construction is a native fault; this port refuses it
 * LOUDLY on stderr with a non-zero status and writes no archive.  The refusal is
 * not a claim that the column is closed.
 * ====================================================================== */

/* [0x191b8]: NULL == no context supplied (the native's 0), else the context
 * path, pointing INTO argv[2]; the argument vector outlives the dispatch. */
static const char *g117_ctx_name;
/* [0xd0e8]: 1 == the archive is a context archive (header byte 1 bit 7 clear). */
static int g117_ctx_flag;

/* role: (unlisted) cli argv - split the USAGE-line context form out of argv[2], in place
 * interface: s = argv[2] [in/out]; sets g117_ctx_name; returns nothing.
 * The native's 0x5522; see the block header for the byte-by-byte reading. */
static void acb117_ctx_arg_split(char *s) {
    unsigned char name_len;

    g117_ctx_name = NULL;                        /* 0x552b */
    if (!s) return;
    name_len = (unsigned char)(strlen(s) & 0xffu);     /* 0x5542 not/dec */
    if (name_len != 0u) name_len = (unsigned char)(name_len - 1u); /* 0x554b dec dl */
    while (name_len != 0u) {                           /* 0x554d: dl == 0 -> no scan */
        if ((unsigned char)s[name_len] == '"') {       /* 0x5556 cmp byte[eax],0x22 */
            g117_ctx_name = s + name_len + 1;          /* 0x555f mov [0x191b8],eax */
            s[name_len] = 0;                           /* 0x5567 mov byte[eax],0 */
            return;
        }
        name_len--;                                    /* 0x556e..0x5574: down to dl == 1 */
    }
}

/* role: (unlisted) cli console - the notice line of a context archive (0x5315 / 0xc0e9)
 * interface: no parameters; returns nothing; prints the one-line notice with the CR CR LF
 *            ending, at the position the reading prologue measures (Required to notice to version gate). */
static void ctx_notice(void) {
    printf("This archive was created with using associative model (context).\r\r\n");
}

/* role: (unlisted) cli console - the mismatched-context error pair (0xbfa4 / 0xc1ee + abort)
 * interface: no parameters; returns nothing; prints "Invalid associative model (context
 *            error) !!!" and "Process aborted", the native's 0x3f8e / 0x435c / 0x5e08 / 0x63e1 sites. */
static void ctx_invalid(void) {
    printf("Invalid associative model (context error) !!!\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) cli console - the THIRD message: a plain archive read WITH a context (0xc21c)
 * interface: no parameters; returns nothing; prints the native's third message (FOUR line
 *            breaks: leading blank, two lines, trailing blank) and "Process aborted".
 * The native site is 0x5e25, reached on `r` ONLY (there is no `push 0xc21c` on the `l`
 * path -- the image census finds exactly one); the string starts with a 0x0a at file 0xf424
 * and ends with one, and the printer appends one more. */
static void ctx_plain_ctx_message(void) {
    printf("\r\r\nThis archive was created without using associative model (context).\r\r\n"
           "For creating new associative model point out name of creating context.\r\r\n"
           "\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) cli ctx - the archive's 4-byte tag, at archive offset 3, little-endian
 * interface: arch/alen = the archive image [in]; tag_out = receives the LE32 tag [out];
 *            returns 1 when the image holds 3+4 bytes, 0 otherwise. */
static int acb117_ctx_arch_tag(const u8 *arch, u32 alen, u32 *tag_out) {
    if (alen < 7u) return 0;
    *tag_out = (u32)arch[3] | ((u32)arch[4] << 8)
             | ((u32)arch[5] << 16) | ((u32)arch[6] << 24);
    return 1;
}

/* role: (unlisted) cli ctx - open a context file and read its first four bytes (0x58cc..0x58e8,
 *       0x5ddf..0x5dfa, 0x63c0..0x63dc)
 * interface: path = the context path [in]; buf_out = receives the whole file (NULL when it
 *            cannot be opened) [out]; len_out = its byte count [out]; tag_out = receives the
 *            LE32 tag of its first four bytes (zero-padded when the file is shorter) [out];
 *            returns 1 when the native's read(handle,cell,4) would NOT return -1, 0 when it
 *            would.  The native's test is `cmp eax,-1` ONLY.  `read` returns -1 when the OPEN
 *            failed (the handle stays -1, because 0x3502's failure is not tested) or on a read
 *            error -- so this returns 0 exactly when the file cannot be OPENED.  A file that
 *            opens but holds 0..3 bytes is a SUCCESS there (a short count, not -1) with a
 *            partly zero-filled destination cell; no capture cell stages that shape, so the
 *            pad is reported on stderr rather than guessed. */
static int acb117_ctx_read_tag(const char *path, u8 **buf_out, u32 *len_out, u32 *tag_out) {
    u8 *b;
    u32 n = 0, i;
    *buf_out = NULL; *len_out = 0; *tag_out = 0;
    if (!path) return 0;
    b = slurp(path, &n);
    if (!b) return 0;                                  /* the native's open failed */
    if (n < 4u) {
        fprintf(stderr, "acb117: the context file %s holds %u byte(s), fewer than the "
                        "4 the tag needs -- UNMEASURED path (the native's read(4) would "
                        "return a short count, not -1); the tag is zero-padded and no "
                        "native line is claimed for it\n", path, (unsigned)n);
    }
    for (i = 0; i < 4u; i++) *tag_out |= (u32)((i < n) ? b[i] : 0u) << (8u * i);
    *buf_out = b; *len_out = n;
    return 1;
}

/* role: (unlisted) cli ctx - the reading verbs' prologue (0x52c0..0x53e1, the arg==0 arm of 0x509d)
 * interface: arch = the archive image [in]; flag_out = receives 1 when the archive IS a
 *            context archive (header byte 1 bit 7 clear) [out]; returns 1 when the caller
 *            may continue, 0 when the Required pair or the version message was printed and
 *            the verb must abort.
 * MEASURED order (v123c): read 3 header bytes (0x52d3) to `test byte[ebp-3],0x80` (0x52d8) to
 * bit 7 SET to plain (jne 0x52f9); bit 7 CLEAR and [0x191b8]==0 to Required + abort
 * (0x52e7/0x52f4) to `test .../je 0x530b` to bit 7 SET: [0xd0e8]=0 (0x52ff, plain, no line);
 * bit 7 CLEAR: [0xd0e8]=1 (0x530b) + notice (0x5315) to version window {17,18,19}, else
 * "For decompressing use ACB 1.%02d." + abort (0x53d4).  So the notice PRECEDES the version
 * gate; a plain archive prints neither line. */
static int ctx_read_prologue(const u8 *arch, int *flag_out) {
    int is_ctx = acb117_needs_context(arch);
    if (is_ctx && !g117_ctx_name) { context_required(); return 0; }   /* 0x52e7 */
    *flag_out = is_ctx;
    if (is_ctx) ctx_notice();                                          /* 0x5315 */
    {
        u32 ver = (u32)(arch[2] >> 3) & 0xffu;                         /* 0x5322 */
        if (ver < 17u || ver > 19u) {                                  /* 0x537b/0x53a3 */
            printf("For decompressing use ACB 1.%02d.\r\r\n", ver);    /* 0x53d4 */
            printf("Process aborted\r\r\n");
            return 0;
        }
    }
    return 1;
}

/* [0xd0f0] on `b`: the context file's first four bytes, which become the archive
 * header's 4-byte tag.  [0xd0e8] is g117_ctx_flag. */
static u32 g117_ctx_tag;
static int g117_ctx_chained;

/* role: (unlisted) cli b - read the named context and set {flag, tag, chained} (0x58b4..0x5903)
 * interface: no parameters; returns 1 when the encode may proceed, 0 when the named context
 *            exists but is not a container and the NATIVE-FAULT path was refused.
 * MEASURED (0x58b4 `mov [0x191ac],1`; 0x58c4 `cmp [0x191b8],0 / je 0x5909` name-gated;
 * 0x58cc open the name, 0x58dc read 4 to [0xd0f0]; 0x58e8 `cmp eax,-1` to 0x58ed [0xd0e8]=0
 * (plain), else 0x58f9 [0xd0e8]=1; close).  A file that is ABSENT therefore yields a PLAIN
 * archive and is CREATED later by the renewal; a file that IS a container yields
 * the carried session.  A file that exists but is not a container takes the native's
 * PAGE FAULT -- refused here, loudly, with no archive. */
static int acb117_ctx_stage_for_b(void) {
    u8 *cont = NULL; u32 clen = 0, tag = 0;
    g117_ctx_flag = 0; g117_ctx_tag = 0; g117_ctx_chained = 0;
    if (!g117_ctx_name) return 1;                                  /* 0x58c4 / 0x58ca */
    if (!acb117_ctx_read_tag(g117_ctx_name, &cont, &clen, &tag))
        return 1;                                                  /* 0x58ed: plain */
    g117_ctx_flag = 1;                                             /* 0x58f9 */
    g117_ctx_tag = tag;
    if (!acb117_ctx_load(cont, clen)) {
        free(cont);
        fprintf(stderr,
                "acb117: `b` names a context file that EXISTS but is not a readable "
                "1.17a container (%s, %u bytes).  The NATIVE PAGE-FAULTS on this input "
                "and the original's own behaviour there is a page fault, so this construction is NOT reproduced.  "
                "No archive is written and no native line is claimed.\n",
                g117_ctx_name, (unsigned)clen);
        return 0;
    }
    g117_ctx_chained = 1;
    free(cont);
    return 1;
}

/* role: (unlisted) cli b - encode the model text through the carried or the fresh session
 * interface: text = the model text [in]; text_len = its byte count [in]; plen = out
 *            slot for the payload length [out]; returns the payload buffer.  With a
 *            context the session is the container-primed one (acb117_ctx_member runs the
 *            prologue, the carry and the session with its init skipped); without one it
 *            is the ordinary fresh encode.  Takes the fsz pointer acb117_ctx_member
 *            expects. */
static u8 *acb117_ctx_encode_for_b(const u8 *text, u32 text_len, u32 *plen) {
    if (g117_ctx_chained) {
        u32 fsz = text_len;
        return acb117_ctx_member(1, text, text_len, &fsz, 1, plen);
    }
    return acb117_core_encode_stream_at(text, text_len, 0, plen);
}

/* role: (unlisted) cli b - write the 1.17a header (3 bytes, or 3 + the 4-byte tag on a context archive)
 * interface: arch = the destination [out]; cat_len = the catalogue length [in]; fmt = the
 *            mode byte (17/18/19) [in]; returns the header length (3 or 7).  Header bit 7 of
 *            byte 1 is SET iff g117_ctx_flag == 0; the tag bytes come from [0xd0f0]
 *            (g117_ctx_tag).  The measured context archive Q3_CTX.ACB carries `10 00 90` --
 *            byte 2 (fmt 18) UNCHANGED, only bit 7 cleared and the tag appended. */
static u32 acb117_ctx_build_header(u8 *arch, u32 cat_len, u32 fmt) {
    arch[0] = (u8)(cat_len & 0xffu);
    arch[1] = (u8)(((cat_len >> 8) & 0x7fu) | (g117_ctx_flag ? 0x00u : 0x80u));
    arch[2] = (u8)((fmt << 3) | ((cat_len >> 15) & 7u));
    if (g117_ctx_flag) {
        arch[3] = (u8)( g117_ctx_tag        & 0xff);
        arch[4] = (u8)((g117_ctx_tag >>  8) & 0xff);
        arch[5] = (u8)((g117_ctx_tag >> 16) & 0xff);
        arch[6] = (u8)((g117_ctx_tag >> 24) & 0xff);
        return 7u;
    }
    return 3u;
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
/* role: (unlisted) cli stamp - a struct stat's mtime to the DOS date+time word pair
 * interface: st = the struct stat whose st_mtime is converted [in]; date_out = out slot for the
 *            DOS date word [out]; time_out = out slot for the DOS time word [out]; returns
 *            nothing. */
static void mtime_to_dos(struct stat *st, u16 *date_out, u16 *time_out) {
    *date_out = dos_date_from_time(st->st_mtime);
    *time_out = dos_time_from_time(st->st_mtime);
}

/* Decode DOS date/time back to a time_t (approximate - loses sub-second). */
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
    tm.tm_isdst = -1; /* let mktime resolve DST, else pinned summer dates shift +1h */
    return mktime(&tm);
}

/* Apply a time_t as file mtime via utime(). */
/* role: (unlisted) cli stamp - set a restored file's mtime (utime, both times)
 * interface: path = the restored file's path [in]; t = its Unix time [in]; returns nothing;
 *            sets both times via utime. */
static void apply_mtime(const char *path, time_t t) {
    struct utimbuf tb;
    tb.actime = t;
    tb.modtime = t;
    utime(path, &tb);
}

/* -- native 1.17a catalog stamp --------------------------------------------- */

#define ACB_STAMP_ATTR_NORMAL 0x08u   /* fat attr 0x20 -> P bit 3 */

/* role: (unlisted) cli stamp - pack DOS date/time + attr into the 4-byte catalog stamp (1.17a layout)
 * interface: dos_date = the DOS date word (bits 9-14 year-1980, 5-8 month, 0-4 day) [in];
 *            dos_time = the DOS time word (bits 11-15 hour, 5-10 minute) [in]; fat_attr = the
 *            FAT attribute byte (low nibble kept) [in]; returns the packed 4-byte catalogue stamp
 *            (1.17a layout). */
static u32 pack_117a_stamp(u16 dos_date, u16 dos_time, u8 fat_attr) {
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
 * interface: stamp = the packed 4-byte catalogue stamp [in]; date_out = out slot for the DOS date
 *            word [out]; time_out = out slot for the DOS time word [out]; returns nothing. */
static void unpack_117a_stamp(u32 stamp, u16 *date_out, u16 *time_out) {
    u16 d = 0, t = 0;
    d |= (u16)(((stamp >> 4)  & 0x3f) << 9);  /* year -> DATE bits 9..14 */
    d |= (u16)(((stamp >> 10) & 0x0f) << 5);  /* month -> DATE bits 5..8 */
    d |= (u16)(((stamp >> 14) & 0x1f)      );  /* day -> DATE bits 0..4 */
    t |= (u16)(((stamp >> 19) & 0x1f) << 11); /* hour -> TIME bits 11..15 */
    t |= (u16)(((stamp >> 24) & 0x3f) << 5);  /* minute -> TIME bits 5..10 */
    *date_out = d;
    *time_out = t;
}

enum { ACB_LADDER_NONE = 0, ACB_LADDER_FAST = 1, ACB_LADDER_MAX = 2 };

/* -- b: compress ----------------------------------------------------------- */
#define ACB_MIN_SIZE 257u

#define ACB_SCAN_MAX_RECS      2048u
#define ACB_SCAN_MAX_SIZE      67108864u

#define ACB_SCAN_PREFIX_MAX    1804u
#define ACB_SCAN_ATTR_BASE     0x27u
#define ACB_SCAN_STAMP_BYTES   4
#define ACB_SCAN_PACK_STAMP(d,t,a) pack_117a_stamp((d),(t),(a))
/* the FindFirst search attribute the key selected: 0x27 | (0x10 for
 * `b`, 0 for `bf`) on this rung -- see the transcription block. */
static u32 acb_scan_attr = 0;
#define ACB_NOTHING_EOL  "\r\r\n"
#define ACB_TOO_SMALL_FMT "\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
/* -- scanner state (transcription block above) ---------------------------- */
struct acb_scan_rec {
    char path0[ACB_SCAN_PREFIX_MAX]; /* FIELD 0 = the native's strdup(arg2): */
                       /* the ACCUMULATED SUBDIRECTORY path, "" at the top */
                       /* level. It is NOT a mask; it holds the */
                       /* literal "*.*". */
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
                 ;                             /* no dot in pattern: base only */
    if (!acb_dos_field_match(pat, nd ? name : name + strlen(name)))
        return 0;
    return acb_dos_field_match(pd + 1, nd ? nd + 1 : name + strlen(name));
}

/* role: (unlisted) cli scanner - suffix compare against a literal (the. / .. entry skip)
 * interface: name = the entry name [in]; lit = the literal to compare [in]; returns 1 when
 *            the name equals the literal (the "."/".." entry skip), 0 otherwise. */
static int acb_tail_is(const char *name, const char *lit) {
    size_t ln = strlen(name), ll = strlen(lit);
    return ln >= ll && memcmp(name + ln - ll, lit, ll) == 0;
}

static int acb_cat_cmp(const void *pa, const void *pb);

/* ---- injected: the NATIVE quicksort, copied from port/v200c_acb/acb.c ----
 * libc qsort is a STABLE merge sort; the native's is not (it stops the scan on the
 * first zero compare, threshold 7, median-of-three).  On the pinned MASK oracle 20 of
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

/* role: (unlisted) cli sort - record comparator: extension key first, then size (native order)
 * interface: pa = first record [in]; pb = second record [in]; returns <0/0/>0 with the
 *            native order: extension key first, then size. */
static int acb_cat_cmp(const void *pa, const void *pb) {
    const struct acb_scan_rec *a = (const struct acb_scan_rec *)pa;
    const struct acb_scan_rec *b = (const struct acb_scan_rec *)pb;
    const char *ea = strchr(a->name, '.');
    const char *eb = strchr(b->name, '.');
    size_t na, nb, n, i;
    ea = ea ? ea + 1 : a->name + strlen(a->name);
    eb = eb ? eb + 1 : b->name + strlen(b->name);
    na = strlen(ea); nb = strlen(eb); n = nb + 1;
    for (i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)(i <= na ? ea[i] : 0);
        unsigned char cb = (unsigned char)(i <= nb ? eb[i] : 0);
        if (ca != cb) return ca > cb ? 1 : -1;
    }
    return (a->size > b->size) - (a->size < b->size);
}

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

/* One directory level. Returns 1 when the count guard tripped:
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
     * rung's limit; capping the number of DIRECTORY ENTRIES read at
     * the same number would stop after the first 2048 entries in a flat directory
     * of >2048 files (2046 files + `.` + `..`), never reach the record limit and
     * print no message at all -- while the native aborts the walk and warns.  Read
     * every entry, cap the RECORDS. */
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
                     * still stops the recursion (the native unwinds), but cmd_b_dir does
                     * not treat it as an abort. */
                    printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                           (unsigned)ACB_SCAN_MAX_RECS);
                    rc = 1;
                    break;
                }
                if (isdir) {
          /* Bound the sub-directory list: a level can hand more entries
                     * than the native's own fixed array holds (the native's list is an
                     * unchecked frame buffer, 13 bytes per entry; beyond it is native
                     * UB).  This bound equals the record cap, so it moves no reachable
                     * case. */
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

/* role: (unlisted) cli scanner - recursive walk: this level first, then sub-directories in discovery order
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

        /* No per-descent console line belongs here: printing the FindFirst
         * template once per descent (`\*.*` per sub-directory, for the "*.*" the
         * recursion passes down) is not the native's behaviour.  The native
         * statement beside this block is a BUFFER APPEND, not an output
         * routine, and prints nothing: MEASURED on all eight ranks over a
     * two-descent nested `*.*` walk (the native `*.*` walk captures
         * <tag>_STAR.LOG carry ZERO backslashes). */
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
/* E2 helper: does this argument carry a DOS wildcard? A name containing
 * neither * nor ? is a literal file; anything else is the mask form the native walks.
 * Defined above cmd_b_dir because E3 calls it from there, and cmd_b_dir precedes cmd_b. */
/* role: (unlisted) cli scanner - does an argument carry a DOS wildcard (* or ?)
 * interface: arg = an argument word [in]; returns 1 when it contains '*' or '?'. */
static int has_mask(const char *arg) {
    return arg && (strchr(arg, '*') != NULL || strchr(arg, '?') != NULL);
}

/* role: (unlisted) cli b - add one argument of a MULTI-ARGV compress to the scan state: a mask,
 *            a directory, or one plain file [in]; returns 1 when a record limit was hit
 *            (the native's warning, not an abort).  The native composes EVERY
 *            argument of `b arc a1 a2 ...` (1.17a README sec.5: `b ... f1 f2 f3` is a
 *            3-record archive; 1.23c order captures O1..O3: the RECORD ORDER is the
 *            native's extension-then-size rule, not the command line - so this helper
 *            only COLLECTS, and acb_scan_build_text's qsort places the records).  A
 *            plain file adds exactly one record (the native's FindFirst on a literal
 *            name); a name that exists on neither side adds none. */
static int acb_scan_add_arg(const char *arg) {
    struct stat st;
    char dirbuf[ACB_SCAN_PREFIX_MAX];

    if (has_mask(arg)) {
        /* the mask form: split at the LAST separator, as cmd_b_dir does */
        const char *slash = strrchr(arg, '/');
        const char *dir_in, *tmpl;
        if (slash) {
            size_t dir_len = (size_t)(slash - arg);
            if (dir_len >= sizeof(dirbuf)) dir_len = sizeof(dirbuf) - 1;
            memcpy(dirbuf, arg, dir_len); dirbuf[dir_len] = '\0';
            dir_in = dirbuf; tmpl = slash + 1;
        } else {
            dir_in = "."; tmpl = arg;
        }
        return acb_scan_walk(dir_in, tmpl, "", acb_scan_attr);
    }
    if (stat(arg, &st) == 0 && S_ISDIR(st.st_mode)) {
        /* the directory form: same guards as cmd_b_dir; in multi-argv mode an
     * existing directory is WALKED and contributes records -- measured (probe_117a_mdc CELL-D `b C:\OUT\MD.ACB C:\CORPUS\A C:\CORPUS\ABN.TXT`:
         * the 3-record archive 4e0faaed4579135cebe614b846b5595b, 6260 B, the
         * directory's A\F.TXT + A\B\F.TXT records intermixed with the plain
         * file).  A REFUSED directory (a `.`/`..` base) yields NO records for
         * that argument instead of aborting the composition (the single-arg
         * `.` refusal is DIRARG_DOT: "Nothing do"). */
        const char *base = base_of(arg);
        if (base[0] == '\0' || !strcmp(base, ".") || !strcmp(base, ".."))
            return 0;
        return acb_scan_walk(arg, "", base, acb_scan_attr);
    }
    if (stat(arg, &st) == 0 && S_ISREG(st.st_mode)) {
        /* the plain-file form: one record, with the walk's own guards (the cap
         * warning truncates, it does not abort). */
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
    /* a name with no entry at all: FindFirst finds nothing, the argument
   * contributes no record. Measured on the native (probe_117a_mdc
     * CELL-N `b C:\OUT\MN.ACB C:\CORPUS\NO_SUCH.TXT C:\CORPUS\ABN.TXT`): the
     * absent name is echoed on the `Compress :` line, prints NO message, does
     * NOT abort, and the archive holds the remaining arguments only (the
     * 1-record ABN.TXT archive 91056d46e0f3ad664dffe1e446bef1fe, 59 B). */
    return 0;
}

/* role: (unlisted) cli b on several arguments - the native composes every filespec of
 *            `b arc a1 a2 ...` into ONE archive (handing only argv[3] to cmd_b
 *            leaves M2/M4/M5 of the committed 1.17a oracle undriveable).  Collection
 *            goes through acb_scan_add_arg (mask, dir or
 *            one record per argument); placement is the native's extension-then-size
 *            qsort in acb_scan_build_text; the console line echoes the ARGUMENTS in
 *            command order (the native's echo is the command line, the record order
 *            is not - 1.23c O1/O3).  Returns 1 when an archive was written. */
static int cmd_b_multi(const char *arch_out, char **args, int nargs, int tier) {
    u32 text_len = 0, cat_len = 0;
    u8 *text;

    if (!acb117_ctx_stage_for_b()) return 1;
    acb_scan_reset();
    {
        int i, limit = 0;
        char echo[4096];
        size_t off = 0;

        for (i = 0; i < nargs; i++)
            limit |= acb_scan_add_arg(args[i]);
        (void)limit;   /* the record limit is a warning that truncates, not an abort */

        for (i = 0; i < nargs; i++) {
            /* the echo is a display line, not an oracle byte: clamping at the
             * buffer end keeps the snprintf window non-negative (the native
             * echo has no committed >4 KB form on this rung). */
            if (i && off + 1 < sizeof(echo))
                echo[off++] = ' ';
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
        printf("Compress :  \r\r\n");
        printf("%s  Data size= %-10u\r\r\n", echo, text_len);

        u32 plen;
        u8 *payload = acb117_ctx_encode_for_b(text, text_len, &plen);
        if (!payload) { free(text); printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
        u32 fmt = (tier == ACB_LADDER_MAX) ? 19u :
                  (tier == ACB_LADDER_FAST) ? 17u : 18u;
        u8 *arch = malloc(7u + plen);
        u32 hl = acb117_ctx_build_header(arch, cat_len, fmt);
        memcpy(arch + hl, payload, plen);
        int rc = dump(arch_out, arch, hl + plen);
        free(arch); free(text); free(payload);
        if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
        u32 dsize = text_len;
        printf("Code size= %u  Ratio = %u%%  Time = %u sec.       \r\r\n",
               plen, dsize ? (int)((plen + 2u) * 100u / dsize) : 0,
               (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
        if (g117_ctx_name) acb117_ctx_renew_file(g117_ctx_name);
        return rc;
    }
}

/* role: (unlisted) cli b on a directory - walk, sort, build text, encode and write the archive
 * interface: arch_out = archive path to write [in]; file_in = directory argument [in];
 *            returns 1 when an archive was written, 0 otherwise. */
static int cmd_b_dir(const char *arch_out, const char *file_in) {
    u32 text_len = 0, cat_len = 0;

    u8 *text;
    acb_scan_reset();

     /* E3: the walk takes DIRECTORY and TEMPLATE separately -- that is how v123c
       * calls it, and how the native's own FindFirst/FindNext is shaped.  Passing
       * ONE string in the directory slot stat()s a template as a directory, the
       * walk returns without a record, and the port prints the native `Nothing do`. */
      const char *dir_in = file_in, *tmpl = "", *prefix = "";
      char dirbuf[ACB_SCAN_PREFIX_MAX];
      if (has_mask(file_in)) {
     /* the argument splits at its LAST separator, as DOS
           * FindFirst does -- the text before it is the DIRECTORY the search runs
           * in, the text after it is the pattern.  MEASURED on this rank's own
      * native 1.17a forms capture:
           * `A\*.TXT` walks A, `C:\CORPUS\*.*` is the SAME archive as `*.*` from
           * inside.  All leave the walk start prefix "".  Passing dir_in "."
           * and the WHOLE argument as the template cannot match in acb_dos_match
           * -> the port prints `Nothing do`. */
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
     /* the walk's START PREFIX for a DIRECTORY argument is the
           * LAST path component of that argument, and `.`/`..` are REFUSED -- measured
      * on this rank's own native directory-argument capture
           * 117a_DIRARG_* (ABS/SUB/DOT), the same rule as v108b/v200c. */
          const char *base = base_of(file_in);
     /* a TRAILING separator leaves the last component empty --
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
    printf("Compress :  \r\r\n");
    printf("%s  Data size= %-10u\r\r\n", file_in, text_len);
    /* the header grows to 3 + the 4-byte tag when a container was
     * carried, and the encode runs the carried session.  NO v117a capture cell
     * exercises `b <mask>"<ctx>` -- an empty g117_ctx_flag reproduces the plain
     * bytes exactly, which is what every committed b-mask/`b`-dir
     * gate already pins. */
    u32 plen; u8 *payload = acb117_ctx_encode_for_b(text, text_len, &plen);
    if (!payload) { free(text); printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u8 *arch = malloc(7u + plen);
    u32 hl = acb117_ctx_build_header(arch, cat_len, 18u);
    memcpy(arch + hl, payload, plen);
    int rc = dump(arch_out, arch, hl + plen);
    free(arch); free(text); free(payload);
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u32 dsize = text_len;
    printf("Code size= %u  Ratio = %u%%  Time = %u sec.       \r\r\n",
           plen, dsize ? (int)((plen + 2u) * 100u / dsize) : 0,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
    if (g117_ctx_name) acb117_ctx_renew_file(g117_ctx_name);
    return rc;
}

/* role: (unlisted) cli b - compress one file (or dispatch a directory/mask to cmd_b_dir)
 * interface: arch_out = the archive path to write [in]; file_in = the file or mask to compress
 *            [in]; tier = the selected ladder tier (ACB_LADDER_NONE/FAST/MAX) [in]; returns 0 on
 *            success, non-zero on failure. */
static int cmd_b(const char *arch_out, const char *file_in, int tier) {
  /* The CATALOGUE NAME is the DOS 8.3 name, and DOS
     * UPPER-CASES it -- the same rule the directory-walk path below
   * applies. Storing `base_of(argv)` VERBATIM would archive
     * `C:\CORPUS\abn.txt` as `abn.txt` while the native archives `ABN.TXT`.
     * MEASURED on all eight rungs
   * (the native name-case captures): native
     * U.ACB == native L.ACB byte-for-byte, and the same equality holds with
     * the file's RAW FAT entry laid down lower-case -- so the normalisation is
     * to the UPPER 8.3 spelling, not to argv and not to the DTA's stored case.
     * The display line still echoes `file_in` AS INVOKED, which is also what
     * the native prints. */
    char namebuf[256];
    dos_name(namebuf, sizeof namebuf, base_of(file_in));
    const char *name = namebuf;
    /* the `b` context block 0x58b4 runs ONCE, early, before the
     * walk/encode -- it sets the header bit and the tag, or refuses the
     * native-fault path before the banner. */
    if (!acb117_ctx_stage_for_b()) return 1;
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

    /* 1.17a catalog format: nlen + 9 (packed stamp:4 added) */
    u32 cat_len = (u32)(nlen + 9);
    u32 text_len = cat_len + (u32)flen;

    /* Get DOS date/time from file mtime, then pack them into the native stamp */
    struct stat st;
    u16 dos_d = 0, dos_t = 0;
    if (stat(file_in, &st) == 0) {
        mtime_to_dos(&st, &dos_d, &dos_t);
    }

    u32 stamp = pack_117a_stamp(dos_d, dos_t, (u8)ACB_STAMP_ATTR_NORMAL);

    u8 *text = malloc(text_len);
    text[0] = 0x00;
    memcpy(text + 1, name, nlen);
    text[nlen + 1] = 0x00;
    text[nlen + 2] = (u8)(flen & 0xff);
    text[nlen + 3] = (u8)((flen >> 8) & 0xff);
    text[nlen + 4] = (u8)((flen >> 16) & 0xff);
    /* native 1.17a: ONE packed LE32 stamp (not a DOS date/time pair) */
    text[nlen + 5] = (u8)( stamp        & 0xff);
    text[nlen + 6] = (u8)((stamp >>  8) & 0xff);
    text[nlen + 7] = (u8)((stamp >> 16) & 0xff);
    text[nlen + 8] = (u8)((stamp >> 24) & 0xff);
    memcpy(text + text_len - flen, fdata, flen);
    free(fdata);

    clock_t c0 = clock();
    banner();

    printf("Compress :  \r\r\n");
    printf("%s  Data size= %-10u\r\r\n", file_in, text_len);

    if (tier == ACB_LADDER_MAX) {          /* F7 row 1: measured and closed */
        /* The MAX (`u`) tier was refused here until the row-emit abort at native
         * 0x9d54 was transcribed faithfully (the walk must stop where the native
         * unwinds, not fall through into the parent's sibling).  With that fixed
         * the port reproduces all 22 native MAX archives of
     * the native 1.17a max-run captures byte-exactly and restores them. */
    }

    /* encode = ONE driver call over the whole model text.  With a carried
     * container the session is the container-primed one (acb117_ctx_member runs
     * the prologue, the carry and the session with its init skipped);
     * without one it is the ordinary fresh encode. */
    u32 plen; u8 *payload = acb117_ctx_encode_for_b(text, text_len, &plen);
    if (!payload) { free(text); printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    /* 1.17a ENCODES THE MODE IN arch[2].  Measured on the live 1.17a native
     * (ABN.TXT, TZ=ABC-4): b = 0x90 (fmt 18), B = 0x88 (fmt 17), u = 0x98
     * (fmt 19) -- "own" 18 with its two neighbours, which is exactly the trio
     * the read-side gate accepts and acb117_gate_select then selects.  A literal
     * 0x90 here labels the FAST stream NORMAL, so the port's own `r` rejects
     * its own `B` archive ("catalog shape mismatch"): the stream is right, only
     * the label byte is wrong.  The MAX tier writes fmt 19 as measured on the
     * native, so the write side and the read-side gate name the same byte.  The
     * mapping is total.  Header split: arch[0] = cat_len bits 0..7, arch[1] =
     * 0x80 | bits 8..14, arch[2] = fmt<<3 | bits 15..17; the 1.17a read path
     * recovers cat_len from arch[0]/arch[1] alone, so the low 3 bits are 0 for
     * every corpus member and every measured mode byte is x8. */
    u32 fmt = (tier == ACB_LADDER_MAX) ? 19u :
              (tier == ACB_LADDER_FAST) ? 17u : 18u;
    /* 1.17a: 3 bytes, or 3 + the 4-byte tag on a context archive. */
    u8 *arch = malloc(7u + plen);
    u32 hl = acb117_ctx_build_header(arch, cat_len, fmt);
    memcpy(arch + hl, payload, plen);
    int rc = dump(arch_out, arch, hl + plen);
    free(arch); free(text);
    if (rc) {
        printf("Disk full!\r\r\nProcess aborted\r\r\n");
        return 1;
    }

    u32 dsize = text_len;
    /* Ratio: 11/12 refs fit trunc((plen+2)*100/dsize) - the +2 is a coder
     * flush-word the real counts in the ratio (refs: ABN 56->0%, REPSRC51
     * 318->60%, TEXT_EN 8774->35%). B257 (expanding, 287/274) ref shows 109%
     * vs the port's 105 - unresolved in the driver disassembly (Approach B). */
    printf("Code size= %u  Ratio = %u%%  Time = %u sec.       \r\r\n",
           plen, dsize ? (int)((plen + 2u) * 100u / dsize) : 0,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
    /* THE RENEWAL, after the ratio line -- the native gate 0x85a8/0x85ba runs it
     * only when a context NAME was given (and only on a verb whose session set
     * [0xbeb8]!=0, i.e. `b`/`r`, never `l`).  A name whose file is ABSENT is
     * CREATED here (NOFILE.Z -> R2.CTX); a Read_Only container makes
     * acb117_ctx_renew_file() fail SILENTLY (fopen("wb") is the native's AH=3Ch
     * create) and no line is printed. */
    if (g117_ctx_name) acb117_ctx_renew_file(g117_ctx_name);
    return rc;
}

/* -- l: list --------------------------------------------------------------- */
/* role: (unlisted) cli l - list the archive's 1.17a catalogue members (version gate + header trio + rows + total)
 * interface: arch_in = archive path [in]; returns 1 on success; prints the catalogue record
 *            names. */
static int cmd_l(const char *arch_in) {
    u32 alen; u8 *arch = slurp(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();
        return 1;
    }
    /* the reading prologue, the arg==0 arm of 0x509d -- read the 3
     * header bytes -> Required (bit 7 clear, no context name) -> the notice -> the
     * version window {17,18,19}.  `l` prints NO banner.  The notice is the same
     * 0x509d that `r` runs, so it belongs here too (every committed
     * 1.17a archive carries version 18). */
    int flag = 0;
    if (!ctx_read_prologue(arch, &flag)) { free(arch); return 1; }

    /* THE `l`-PATH CONTEXT BLOCK (0x63b7..0x63f9), gated on the FLAG [0xd0e8] and
     * NOT on the name -- so a plain archive never opens the context file at all.
     * The native's own body reads the context's first four bytes into [0xd0f4]
     * and treats a READ FAILURE as the Invalid pair (0x63e1); the tag COMPARE
     * itself lives in the shared copy helper 0x3f34 (`0x3f86`), whose mismatch
     * site 0x3f8e prints the byte-identical string.  The port performs the
     * compare here, flag-gated, BEFORE the listing -- which is where cells S2
     * (133 B: notice + Invalid) and S3 measure it.  No v117a cell stages a MATCHING
     * container for `l`, so the carried decode below is UNMEASURED and says so
     * on stderr. */
    u8 *cont = NULL; u32 contlen = 0;
    int chained = 0;
    if (flag) {
        u32 ctag = 0, atag = 0;
        if (!acb117_ctx_read_tag(g117_ctx_name, &cont, &contlen, &ctag)) {
            ctx_invalid();                             /* 0x63e1 */
            free(arch);
            return 1;
        }
        if (!acb117_ctx_arch_tag(arch, alen, &atag) || atag != ctag) {
            ctx_invalid();                             /* the 0x3f86 / 0x435c compare */
            free(cont); free(arch);
            return 1;
        }
        chained = acb117_ctx_load(cont, contlen);
        fprintf(stderr, "acb117: `l` on a CONTEXT archive whose container PARSES -- the "
                        "carried catalogue decode is UNMEASURED on 1.17a (the capture has "
                        "no such cell); the listing below is this port's own claim\n");
    }

    u32 cat_len = (u32)arch[0] | ((u32)(arch[1] & 0x7f) << 8);

    /* THE PAYLOAD FOLLOWS A 7-BYTE HEADER (3 + the 4-byte tag) ON A CONTEXT
     * ARCHIVE and 3 bytes otherwise. */
    if (flag && alen < 7u) { free(cont); free(arch); archive_error(); return 1; }
    const u8 *payload = arch + (flag ? 7u : 3u);
    u32 plen = alen - (flag ? 7u : 3u);

    /* The version gate is inside ctx_read_prologue now; acb117_gate_select selects
     * the tuning trio the accepted code names. */
    acb117_gate_select((u32)(arch[2] >> 3) & 0xFFu);

    u32 n1;
    u8 *cat;
    if (flag && chained) {
        /* One session whose argument is the CATALOGUE LENGTH -- a FIRST pass, so
         * the carry's no_catalog margin applies (the native's [0xbeb8] stays 0). */
        u32 fsz = cat_len;
        acb117_ctx_begin(0, payload, plen);
        acb117_ctx_carry(&fsz, 1);
        cat = acb117_ctx_run(fsz, 1, &n1);
    } else {
        acb117_core_reset_first_call();
        cat = acb117_core_decode_stream_at(payload, plen, cat_len, 0, &n1);
    }
    if (!cat || n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }
    /* 1.17a records: [0][name][0][size:3][P:4] -> len+9 */
    u32 pos = 0;
    u32 total_size = 0;
    char disp[1024];
    lc_ext_name(disp, sizeof disp, arch_in);
    printf("Contents of archive  %s:\r\r\n", disp);
    printf("Size        Date    Time   Attr  Name\r\r\n");
    printf("bytes     mm:dd:yy  hh:mm  ahrs\r\r\n\r\r\n");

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

        u32 fsize = ((u32)cat[pos + name_off + nlen + 1])
                  | ((u32)cat[pos + name_off + nlen + 2] << 8)
                  | ((u32)cat[pos + name_off + nlen + 3] << 16);
        /* native: one packed LE32 stamp at nlen+5, unpacked back to DOS words */
        u32 stamp = ((u32)cat[pos + name_off + nlen + 4])
                  | ((u32)cat[pos + name_off + nlen + 5] <<  8)
                  | ((u32)cat[pos + name_off + nlen + 6] << 16)
                  | ((u32)cat[pos + name_off + nlen + 7] << 24);
        u16 dos_date, dos_time;
        unpack_117a_stamp(stamp, &dos_date, &dos_time);

        /* Convert DOS date to mm:dd:yy */
        u8 d_day  = dos_date & 0x1f;
        u8 d_mon  = (dos_date >> 5) & 0x0f;

        u8 d_year = ((dos_date >> 9) & 0x7f) + 80;   /* year - 1900, printed as-is */
        /* Convert DOS time to hh:mm */
        u8 t_hour = (dos_time >> 11) & 0x1f;
        u8 t_min  = (dos_time >> 5) & 0x3f;

        const char *attr = (stamp & 0x8u) ? "a..." : "....";

        printf("%-10u%02u:%02u:%02u  %02u:%02u  %s  ",
               fsize, d_mon, d_day, d_year, t_hour, t_min, attr);
        if (mlen) printf("%s\\", fmask);
        printf("%s\r\r\n", fname);
        total_size += fsize;
        pos += rec_len;
    }

    printf("\r\r\nTotal ... %u bytes\r\r\n", total_size);
    free(cont); free(arch);
    return 0;
}

#define ACB_MAX_RECORDS 28   /* cat_len is ONE header byte: 255/9 = 28 max */

struct acb_rec {
    const char *sub;    /* FIELD 0: accumulated sub-directory path, "" at top */
    const char *name;   /* NUL-terminated, points into the decoded catalogue */
    u32 size;           /* 3-byte LE member size */
    u32 stamp;          /* 4-byte LE packed 1.17a stamp */
};

/* Create every level of `path`.  Used only for a NON-EMPTY record field 0, so
 * the flat case (field 0 == "") reaches no mkdir at all and stays byte-identical
 * to the pre-field-0 code. */
/* -- r: restore ------------------------------------------------------------ */
/* role: (unlisted) cli r helper - create every level of a path (non-empty field 0 only)
 * interface: path = the destination path, each of whose levels is created [in]; returns nothing. */
static void acb_mkpath(const char *path) {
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

/* role: (unlisted) cli r - restore every catalogue member into outdir (1.17a version gate + stamp mtime)
 * interface: arch_in = archive path [in]; outdir = restore directory [in]; returns 1 on
 *            success; every catalogue member is written into outdir. */
static int cmd_r(const char *arch_in, const char *outdir) {
    char disp[1024];
    strip_ext(disp, sizeof disp, arch_in);
    u32 alen; u8 *arch = slurp(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();
        return 1;
    }
    /* THE READING PROLOGUE (the arg==0 arm of 0x509d) -- read 3 header
     * bytes -> Required (bit 7 clear, NO context name) -> notice -> the version
     * window {17,18,19}.  It precedes the banner.  Cells S1/S6 abort here (the
     * 68-byte Required pair); S3 prints the notice and continues. */
    int flag = 0;
    if (!ctx_read_prologue(arch, &flag)) { free(arch); return 1; }

    /* THE BANNER IS UNCONDITIONAL AND SITS RIGHT AFTER THE PROLOGUE, BEFORE the
     * name block -- cell S3 measures notice, then banner, then the Invalid pair,
     * and cell S5 (a plain archive) carries it too. */
    banner();

    /* THE `r`-ONLY NAME BLOCK (0x5dd8..0x5e46), gated on the NAME ALONE (0x5ddf
     * `push [0x191b8]`).  Its two tests are INDEPENDENT -- the open/read answer
     * (0x351b, tested `cmp eax,-1` at 0x5dfa) and the flag [0xd0e8]:
     *   read failed  + flag -> Invalid (0x5e08) + abort
     *   read failed  + plain -> continue at 0x5e37                     [UNMEASURED]
     *   read ok      + plain -> the THIRD message (0x5e25) + abort      [UNMEASURED]
     *   read ok      + flag  -> the tag compare (the shared helper, 0x3f86) [cells S3]
     * The tag COMPARE itself is the shared copy helper 0x3f34, and both Invalid
     * strings are byte-identical, so the port performs it here for both verbs. */
    u8 *cont = NULL; u32 contlen = 0;
    int chained = 0;
    if (g117_ctx_name) {
        u32 ctag = 0, atag = 0;
        if (!acb117_ctx_read_tag(g117_ctx_name, &cont, &contlen, &ctag)) {
            if (flag) {
                ctx_invalid();                         /* 0x5e08 */
                free(arch);
                return 1;
            }
            fprintf(stderr, "acb117: `r` on a PLAIN archive whose named context file "
                            "could not be read -- UNMEASURED path (0x5e37, continue); "
                            "no native line is claimed for it\n");
        } else if (!flag) {
            ctx_plain_ctx_message();                   /* 0x5e25 -- UNMEASURED on 1.17a */
            free(cont); free(arch);
            return 1;
        } else if (!acb117_ctx_arch_tag(arch, alen, &atag) || atag != ctag) {
            ctx_invalid();                             /* the 0x3f86 / 0x435c compare */
            free(cont); free(arch);
            return 1;
        } else {
            chained = acb117_ctx_load(cont, contlen);
            fprintf(stderr, "acb117: `r` on a CONTEXT archive whose container PARSES -- "
                            "the carried decode and the renewal are UNMEASURED on 1.17a "
                            "(the capture has no such cell); the restore below is this "
                            "port's own claim\n");
        }
    }

    u32 cat_len = (u32)arch[0] | ((u32)(arch[1] & 0x7f) << 8);

    /* THE PAYLOAD FOLLOWS A 7-BYTE HEADER (3 + the 4-byte tag) ON A CONTEXT
     * ARCHIVE and 3 bytes otherwise. */
    if (flag && alen < 7u) { free(cont); free(arch); archive_error(); return 1; }
    const u8 *payload = arch + (flag ? 7u : 3u);
    u32 plen = alen - (flag ? 7u : 3u);

    /* The version gate is inside ctx_read_prologue now; acb117_gate_select selects
     * the tuning trio the accepted code names. */
    acb117_gate_select((u32)(arch[2] >> 3) & 0xFFu);

    /* Engine call 1: the catalogue at the native's `cat_len`.  A carried container
     * runs ONE session whose argument is the CATALOGUE LENGTH -- a FIRST pass, so
     * the carry's no_catalog margin applies (the native's [0xbeb8] stays 0); the
     * ordinary case resets the first-call flag and decodes fresh. */
    u32 cat_n = 0;
    u8 *cat;
    if (flag && chained) {
        u32 fsz = cat_len;
        acb117_ctx_begin(0, payload, plen);
        acb117_ctx_carry(&fsz, 1);
        cat = acb117_ctx_run(fsz, 1, &cat_n);
    } else {
        acb117_core_reset_first_call();
        cat = acb117_core_decode_stream_at(payload, plen, cat_len, 0, &cat_n);
    }
    if (!cat || cat_n < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }

    /* Walk EVERY record to the end of the catalogue: [0][name][0][size:3][P:4],
     * record length = len(name)+9.  Names are bounded by the catalogue, not by
     * the over-decoded buffer, so a truncated record is a shape error instead
     * of a read past cat_len. */
    struct acb_rec rec[ACB_MAX_RECORDS];
    u32 nrec = 0, sum_sizes = 0, pos = 0;
    int shape_err = 0;
    while (pos < cat_len) {
        /* Two NUL-terminated strings, FIELD 0 first -- the accumulated
         * sub-directory path, "" at the top level, NOT a mask (see cmd_l). */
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
        if (nrec >= ACB_MAX_RECORDS) { shape_err = 1; break; }
        const u8 *r = cat + pos + mlen + nlen + 2;
        rec[nrec].sub   = fmask;
        rec[nrec].name  = nm;
        rec[nrec].size  = (u32)r[0] | ((u32)r[1] << 8) | ((u32)r[2] << 16);

        rec[nrec].stamp = (u32)r[3] | ((u32)r[4] << 8)
                        | ((u32)r[5] << 16) | ((u32)r[6] << 24);
        nrec++;
        sum_sizes += rec[nrec - 1].size;
        pos += rec_len;
    }
    /* The catalogue must be consumed EXACTLY: a leftover byte means the record
     * walk and the header disagree, and sum(sizes) would then be wrong. */
    if (shape_err || nrec == 0 || pos != cat_len) {
        fprintf(stderr, "catalog shape mismatch\n");
        free(cat); free(cont); free(arch); return 1;
    }

    u32 data_size = cat_len + sum_sizes;   /* the native's "Data size" line */

    clock_t c0 = clock();
    /* The banner was already printed right after the prologue; the ordering is
     * notice -> banner -> name block -> "Decompress :" (cell S3). */
    printf("Decompress :  %s ", disp);
    printf(" Data size= %-10u\r\r\n", data_size);

    /* Engine call 2: the whole model text at cat_len + sum(sizes).  A carried
     * container re-loads and runs the member (the catalogue pass cleared the
     * model); the ordinary case re-seeds the engine itself
     * (g117_seed_image_blobs()), which is why no reset_first_call() is needed
     * here. */
    u32 n2 = 0;
    u8 *txt;
    if (flag && chained) {
        if (!acb117_ctx_load(cont, contlen)) {
            free(cat); free(cont); free(arch); archive_error(); return 1;
        }
        u32 fsz = data_size;
        txt = acb117_ctx_member(0, payload, plen, &fsz, 1, &n2);
    } else {
        txt = acb117_core_decode_stream_at(payload, plen, data_size, 0, &n2);
    }
    if (!txt || n2 < data_size) {
        fprintf(stderr, "data decode short %u<%u\n", n2, data_size);
        free(txt); free(cat); free(cont); free(arch); return 1;
    }

    /* Slice the payload per record, in record order, starting at cat_len.
     * Guarded: the decode returns exactly data_size bytes, so a catalogue whose
     * sizes overrun the payload would otherwise read past the buffer. */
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
            acb_mkpath(dirbuf);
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
        if (rc == 0) {
            u16 cat_date, cat_time;
            unpack_117a_stamp(rec[i].stamp, &cat_date, &cat_time);
            time_t restored_time = dos_to_time(cat_date, cat_time);
            if (restored_time != (time_t)-1) {
                apply_mtime(outpath, restored_time);
            }
        }
        off += rec[i].size;
    }

    printf(" Time = %u sec.       \r\r\n", (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
    /* THE RENEWAL, after the Time line -- keyed on the context NAME and present
     * only on `b`/`r` (never `l`).  A Read_Only container makes
     * acb117_ctx_renew_file() fail SILENTLY and no line is printed.  The refusal
     * cells (the Required pair, the Invalid pair, and the third message) returned
     * before the decode, so they never reach it. */
    if (g117_ctx_name) acb117_ctx_renew_file(g117_ctx_name);
    free(txt); free(cat); free(cont); free(arch);
    return rc;
}

/* -- argument glob + argv helpers (cli) ------------------------------------ */

#define ACB_PROTO acb117_core_set_progress

#include <unistd.h>   /* isatty -- only for the getch pause */

/* role: (unlisted) cli argv - upcase one ASCII character (the key-upcase rule)
 * interface: c = one character [in]; returns it upper-cased when ASCII a-z, unchanged otherwise. */
static int acb_toupper(int c) {
    return (c >= 'a' && c <= 'z') ? c - 0x20 : c;
}

/* role: (unlisted) cli argv - scan a decimal run into an unsigned long, report the digits consumed
 * interface: s = the string to scan [in]; consumed = out slot for the number of leading decimal
 *            digits [out]; returns their value as an unsigned long. */
static unsigned long acb_val_dec(const char *s, int *consumed) {
    unsigned long v = 0;
    int n = 0;
    while (s[n] >= '0' && s[n] <= '9') {
        v = v * 10ul + (unsigned long)(s[n] - '0');
        n++;
    }
    *consumed = n;
    return v;
}

#define ACB_PSW_MAX 16
struct acb_psw { char b[ACB_PSW_MAX]; int n; };

/* role: (unlisted) cli argv - take the PSW tail of the key word into the 16-byte cell (len<17)
 * interface: tail = the key tail carrying the password [in]; psw = out slot for the PSW cell (at
 *            most 16 bytes, its length set) [out]; returns nothing. */
static void acb_psw_from_tail(const char *tail, struct acb_psw *psw) {
    size_t len = strlen(tail);
    size_t take = (len < ACB_PSW_MAX) ? len : (size_t)ACB_PSW_MAX;
    if (take) memcpy(psw->b, tail, take);
    psw->n = (int)take;
}

/* role: (unlisted) cli console - the press-any-key pause between help blocks (tty only)
 * interface: no parameters; returns nothing; waits for one keypress when stdin is a tty and
 *            returns at once otherwise. */
static void acb_getch_pause(void) {
    if (isatty(0)) (void)getchar();
}
static const char ACB_HELP_H1[] =
    "                 Associative Coder by Buyanovsky\x0d\x0d\x0a" "ACB ver.1.17a Copyright (c) 1994-96  George Buyanovsky  02.15.1996         \x0d\x0d\x0aUsage: ACB <command> <[path\x5c]archive_name>[\x22" "context_name] [<[path\x5c]mask>] [...]\x0d\x0d\x0a" "Command: b -Backup files to archive with recurse subdirectories\x0d\x0d\x0aNote: command \x22" "b\x22 has 3 modifications : \x22" "B\x22 FAST, \x22" "b\x22 NORMAL, \x22u\x22 MAX.\x0d\x0d\x0a   bf      -Backup only files to archive without recurse subdirectories\x0d\x0d\x0a" "bN | bfN   -Where N is size (Kb) of Volumes (enable multiple Volumes)\x0d\x0d\x0a   r[PSW]  -Restore files from archive\x0d\x0d\x0a   l[PSW]  -List archive contents    Note: PSW -password (len<17) can be absent\x0d\x0d\x0a   p[PSW]  -Error Protection  *.acb->*.acp\x0d\x0d\x0a   c[PSW]  -Error Correction\x0d\x0d\x0a   d[PSW]  -Deprotection of archive  *.acp->*.acb\x0d\x0d\x0a" "EXAMPLES: ACB b win c:\x5cwin  -packing of the catalogue WIN with subdirectories\x0d\x0d\x0a" "ACB B360 d:\x5c" "awin c:\x5cwin\x5c*.* -FAST packing in multivolume archive (360 Kb.)\x0d\x0d\x0a" "ACB r d:\x5c" "awin e:\x5cwin3    -in catalogue WIN3 copy c:\x5cwin\x5c*.* with subdirectories\x0d\x0d\x0a" "ACB uf53pKUK wrc c:\x5cwin\x5c*.rc -MAX.packing of only files *.rc from catalogue WIN\x0d\x0d\x0ain multivolume archive (53Kb) with setting of protection mode with password=KUK\x0d\x0d\x0a" "ACB lKUK  wrc -contents of wrc.??p    Note: After r-operation wrc.??p->wrc.??b\x0d\x0d\x0a" "ACB rKUK  wrc -restore all data from wrc.??p in the current catalogue\x0d\x0d\x0a" "ACB pALmA wrc -setting of protection mode with password=ALmA  wrc.??b->wrc.??p\x0d\x0d\x0a" "ACB cALmA wrc -testing and correcting of archive wrc.??p\x0d\x0d\x0a" "ACB dALmA wrc -deprotected wrc.??p->wrc.??b\x0d\x0d\x0aIf you want to use ACB on a regular basis, transfer US $50 on the account:\x0d\x0d\x0a        S.W.I.F.T: ABKZKZKX, AT YR ALMATY BRANCH ACCOUNT 015117018\x0d\x0d\x0a                press any key to continue ......";

static const char ACB_HELP_H2[] =
    "\x0d\x0d\x0a                      \x22TAUGHT CHANNEL\x22 - MODE:\x0d\x0d\x0a\x22Taught Channel\x22 - compression of another portion of information taking into\x0d\x0d\x0a" "account all earlier compressed information -context. For example: you transmit\x0d\x0d\x0a" "by modem a corrected version of the text transmitted yesterday. In this case\x0d\x0d\x0ait's possible to expect 100-time compression, in other words, only the latest\x0d\x0d\x0ainformation was transmitted. Besides, there's a possibility to maximize\x0d\x0d\x0a" "compression of the data of a certain type. For example, create a context from\x0d\x0d\x0athe files *.txt and use this txt-context to compress txt-files. In addition,\x0d\x0d\x0asuch an approach ensures additional data protection against non-authorised\x0d\x0d\x0a" "access -it's impossible in principle without knowledge of the whole background\x0d\x0d\x0a" "data being decoded. In unpacking the context should be the same as in packing.\x0d\x0d\x0aThe context file is renewed each time it is used. For example: you packed the\x0d\x0d\x0atext of an agreement using the context, the context file was renewed and can't\x0d\x0d\x0a" "be used to unpack the received archive but the receiving party (in our example\x0d\x0d\x0a\x22office\x22) has a yesterday's context identical to yours up to the latest\x0d\x0d\x0apacking, that is why the transmitted archive in the office will be unpacked\x0d\x0d\x0a" "and the context file will be renewed and identical to yours. If you want to\x0d\x0d\x0a" "ban renewal of the context file set it in Read_Only.\x0d\x0d\x0a                        EXAMPLE:\x0d\x0d\x0a" "ACB b john\x22office.jon john.txt - John transmitted to the office a renewed text\x0d\x0d\x0a" "ACB r john\x22john.ofs            - the office unpacked the transmitted text.\x0d\x0d\x0aIn the given example the name of the context file is convenient to be\x0d\x0d\x0ainterpreted as address, for John it has the name \x22office.jon\x22 and in the\x0d\x0d\x0aoffice the name \x22john.ofs\x22.\x0d\x0d\x0a                   Press any key to continue ......";

static const char ACB_HELP_H3[] =
    "\x0d\x0d\x0a                        AGREEMENTS:\x0d\x0d\x0a" "ACB - does not have a possibility to add/take out one or several files\x0d\x0d\x0a      in/out of the archive - only all the data.\x0d\x0d\x0a- files with attributes: hidden, system, read_only are placed to archive too\x0d\x0d\x0a- Commands: l,p,c,d can be used in the \x22Tought Channel\x22-mode\x0d\x0d\x0a- sizes of the compressed data are not limited, but the maximum separate file\x0d\x0d\x0a  size is 64 Mb.\x0d\x0d\x0a- If there is not enough disk space multivolume archive is created\x0d\x0d\x0a  automatically!  (1 Kb == 1024 bytes)\x0d\x0d\x0a- name of the first volume *.00b...second *.01b...eleventh *.0ab...last *.acb\x0d\x0d\x0a- unpacking begins with *.00b\x0d\x0d\x0a- for EP-mode (Errors Protection) names *.??b are renamed *.??p\x0d\x0d\x0a- for EP-mode always \x22multivolume archive\x22 mode is set (by default size of\x0d\x0d\x0a  volume is 13 Mb, if nothing else or more than 13 Mb is set)\x0d\x0d\x0a                        TECHNICAL REQUIREMENTS:\x0d\x0d\x0a" "For work of ACB the following technical means are necessary:\x0d\x0d\x0arecommended - Pentium-133 RAM 16 Mb;  minimum - i486SX-33 RAM 16 Mb;\x0d\x0d\x0aOperational systems are MS-DOS 6.0+, WINDOWS_95.\x0d\x0d\x0aNote: Usage of archives in the background mode under WINDOWS is effective. For\x0d\x0d\x0a the ACB-algorithm it's necessary to have 15350000 bytes of FREE RAM (Cnv+Ext),\x0d\x0d\x0a or if free memory is less, the program can be executed under WINDOWS_95,\x0d\x0d\x0a as the program uses its swapping, that results in slower packing/unpacking\x0d\x0d\x0a in big sizes of data (with 3Mb free RAM, slowing down takes place with\x0d\x0d\x0a 300 Kb (or more) of nonpacked data).\x0d\x0d\x0a                press any key to continue ......";

static const char ACB_HELP_H4[] =
    "\x0d                        Terms of using ACB.EXE Ver.1.17a\x0d\x0d\x0a- This COMMERCIAL program is NOT REGISTERED for use in a business, commercial,\x0d\x0d\x0a  government, or institutional environment except for evaluation purposes.\x0d\x0d\x0a-----------------------------------------------------------------------------\x0d\x0d\x0a" "For more info, Internet e-mail: george@acb.alma-ata.su or tel:7_3272_271317";

#define ACB_HELP_NBLK 4

/* raw native byte counts of the four blocks (LF not yet translated): 5240 */
#define HELP_P_MSG "ACB Protect running...\r\r\n"
#define HELP_C_MSG "ACB Correct running...\r\r\n"
#define HELP_D_MSG "ACB Deprotect running...\r\r\n"
#define NOTHING_DO_MSG "Nothing do\r\r\n"

/* ---- 1.17a dispatch ladder + chain -------------------------------------- */

struct acb_key {
    int  cmd;            /* argv[1][0] AFTER the native's write-back (uppercased) */
    int  ladder;        /* ACB_LADDER_* */
    int  vol_valid;     /* 0 -> no suffix present, vol == -1 (auto multivolume) */
    long vol;
    int  recurse;       /* recursion cell the directory scanner reads: 0x10 / 0 */
    struct acb_psw psw;
};

/* Returns 0 on the success path, 1 when the native would print the help block. */
/* role: (unlisted) cli argv - decode argv[1] into {cmd, ladder, vol, recurse, psw}; the 1.17a B/u key ladder
 * interface: key = argv[1] [in]; k = out slot for the decoded key {cmd, ladder, vol, vol_valid,
 *            recurse, psw} [out]; returns 0 on a valid key, 1 when the caller must print the help
 *            block. */
static int acb_parse_key_117a(const char *key, struct acb_key *k) {
    const char *p = key;
    int raw;

    memset(k, 0, sizeof *k);
    raw = (unsigned char)key[0];

    if (raw == 'B') {
        k->ladder = ACB_LADDER_FAST;
    } else if (acb_toupper(raw) == 'U') {
        k->ladder = ACB_LADDER_MAX;

    } else {
        k->ladder = ACB_LADDER_NONE;
    }

    k->cmd = acb_toupper(raw);
    if (k->ladder == ACB_LADDER_MAX) k->cmd = 'B';
    /* The native writes 'B' back over argv[1][0] and then parses the REST of the
     * same string as the compress arm, so the suffix survives the rewrite:
     * "u53pKUK" becomes "B53pKUK" = volume 53 (<<10) + password "KUK".  A
     * literal "B" here dropped the tail and silently encoded with no volume and
     * no password -- measured on the v117a K03 key cell (`u53pKUK`). */
    p = key;

    switch (k->cmd) {
    case 'B': case 'L': case 'R': case 'C': case 'P': case 'D':
        break;
    default:
        return 1;                                          /* -> help block */
    }

    k->psw.n = 0;
    k->vol_valid = 0;
    k->vol = -1;
    k->recurse = 0x10;

    if (k->cmd != 'B') {

        if (p[1]) acb_psw_from_tail(p + 1, &k->psw);
        return 0;
    }

    /* --- the compress arm: 'f'/'F', then the N suffix, then [p]PSW --------- */
    {
        size_t n = strlen(p);
        size_t idx;
        if (n <= 1) { k->vol = -1; return 0; }
        idx = 1;
        if (p[1] == 'f' || p[1] == 'F') {
            k->recurse = 0;
            idx = 2;
        }
        {
            int consumed = 0;
            unsigned long val = acb_val_dec(p + idx, &consumed);
            if (consumed) { idx += (size_t)consumed; k->vol = (long)val; /* 0x358f out-cell 0xcf84: the native stores the parsed value */ k->vol_valid = 1; }
            else          { k->vol = -1; }
        }
        if (p[idx] == 'p' || p[idx] == 'P') {
            idx++;
            if (p[idx]) {
                acb_psw_from_tail(p + idx, &k->psw);
                idx += (size_t)k->psw.n;
            }
        }
        if (p[idx]) return 1;

        if (k->vol_valid) {
            if (k->vol > 0) k->vol <<= 10;
            if (k->vol == 0) k->vol = 1024;
        }
        return 0;
    }
}
/* ---- the help block ----------------------------------------------------- */

/* the native 1.17a sink PAGES its USAGE text and main returns the LAST
 * block's produced characters to exit().  MEASURED in
 * the native 1.17a sink capture: the last block runs from the byte
 * after the final "press any key to continue ......" prompt (offset 5023) to the end
 * of stdout -- 373 rendered bytes, 4 LF, so 373 - 2*4 = 365 formatted characters;
 * the native status is 365 & 0xFF = 109 on BOTH sink routes (el1 == el2 == 109). */
#define ACB_SINK_RC 365

static const char *const ACB_HELP[ACB_HELP_NBLK] = { ACB_HELP_H1, ACB_HELP_H2, ACB_HELP_H3, ACB_HELP_H4 };

/* role: (unlisted) cli console - print the four help blocks, pausing between them on a tty
 * interface: no parameters; returns nothing; prints the four help blocks, pausing between them
 *            on a tty. */
static void acb_help(void) {
    int i;
    for (i = 0; i < ACB_HELP_NBLK; i++) {
        fputs(ACB_HELP[i], stdout);
        if (i < ACB_HELP_NBLK - 1) acb_getch_pause();
    }
    fflush(stdout);

}

/* ---- p / c / d ---------------------------------------------------------- */

/* The 16 bytes the native pre-loads into the cell.  Read from the image, not
 * typed from a string in a help text: 15 digits and the NUL that ends them. */
#define ACB117_PSW_CELL_LEN 16u
static const unsigned char ACB117_PSW_CELL_DEFAULT[ACB117_PSW_CELL_LEN] =
    "123456789012345";

/* role: (unlisted) cli DPE - build the 16-byte password cell: pre-loaded default, else the PSW + NUL
 * interface: cell = out slot for the 16-byte password cell [out]; psw = the password bytes [in];
 *            psw_len = their length [in]; given = non-zero when a password was supplied [in];
 *            returns nothing; the pre-loaded default is copied first and the NUL-terminated
 *            password over it when given. */
static void acb117_psw_cell(unsigned char cell[ACB117_PSW_CELL_LEN],
                             const char *psw, unsigned psw_len, int given) {
    memcpy(cell, ACB117_PSW_CELL_DEFAULT, ACB117_PSW_CELL_LEN);
    if (!given || !psw || !psw_len) return;
    if (psw_len < ACB117_PSW_CELL_LEN) memcpy(cell, psw, psw_len + 1u);  /* + NUL */
    else                            memcpy(cell, psw, ACB117_PSW_CELL_LEN);
}

#define ACB117_CRC_MASK 4294967287u

/* role: (unlisted) cli DPE - the native CRC over the password cell (poly 0xFFFFFFF7, MSB-first)
 * interface: cell = the bytes to hash [in]; count = byte count [in]; returns the native CRC over
 *            them (poly 0xFFFFFFF7, MSB-first). */
static u32 acb117_crc(const unsigned char *cell, u32 count) {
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
            if (bit != top) c ^= ACB117_CRC_MASK;
        }
    }
    return c;
}

/* role: (unlisted) cli DPE - integer square root (binary search) for the FEC geometry
 * interface: x = the value to take the integer square root of [in]; returns floor(sqrt(x)) by
 *            binary search. */
static u32 acb117_isqrt(u32 x) {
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

struct acb117_geom { u32 acp_size; u32 block_err; int print_block; };

/* role: (unlisted) cli DPE - derive the FEC geometry chain: .acp size, block-error and stochastic-error limits
 * interface: archive_len = the .acb byte size [in]; geom = out slot for the FEC geometry
 *            {acp_size, block_err, print_block} [out]; returns nothing. */
static void acb117_fec_geometry(u32 archive_len, struct acb117_geom *geom) {
    u32 declared_len = archive_len + 8u;          /* AH=42h size, then add 8 */
    u32 q = ((declared_len << 3) / 247u) + 2u;    /* q = (declared_len*8)/247 + 2 */
    geom->acp_size       = ((255u * q - 255u) >> 3) + 1u;
    geom->block_err = acb117_isqrt(geom->acp_size * 8u) >> 3;
    geom->print_block = (geom->acp_size >= 8192u);
}

/* Opt-in self-test, INERT unless the environment names it.  An environment
 * variable, deliberately NOT a command-line flag: a new argv[1] value would
 * change what every gate sees for an unrecognised key, and the gates are the
 * thing that must not move. */
/* role: (unlisted) cli DPE - opt-in CRC self-test (inert unless ACB_SELFTEST_CRC=1)
 * interface: no parameters; returns nothing; checks the CRC of the default password cell against
 *            the native's value and exits 4 on a mismatch. */
static void acb117_crc_selftest(void) {
    u32 got = acb117_crc(ACB117_PSW_CELL_DEFAULT, ACB117_PSW_CELL_LEN);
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
/* role: (unlisted) cli DPE - p: banner + the two measured FEC numbers, then a loud refusal
 * interface: arch = the archive path [in]; psw = the password bytes [in]; psw_len = their length
 *            (0 = no password) [in]; returns the unimplemented status: the banner and the two
 *            measured FEC numbers are printed, then the .acp subsystem refuses. */
static int acb117_cmd_p(const char *arch, const char *psw, unsigned psw_len) {
    unsigned char cell[ACB117_PSW_CELL_LEN];
    struct acb117_geom g;
    struct stat st;
    u32 crc;

    printf("ACB Protect running...\r\r\n");      /* native, byte for byte */
    fflush(stdout);

    acb117_psw_cell(cell, psw, psw_len, psw_len != 0);
    crc = acb117_crc(cell, ACB117_PSW_CELL_LEN);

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

    acb117_fec_geometry((u32)st.st_size, &g);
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

/* role: (unlisted) cli DPE - stderr refusal text for the untranscribed .acp subsystem
 * interface: ext = the container extension the native would write ('*.acp') [in]; returns
 *            nothing; prints the refusal text on stderr. */
static void acb_acp_not_implemented(const char *ext) {
    fprintf(stderr,
        "acb: the .acp protect/correct/deprotect subsystem is NOT implemented "
        "in this port.\n"
        "acb: the native writes a %s container here (FEC parity + CRC guard "
        "+ repack); no native capture of this command exists on any rung, "
        "so its text, its files and its exit code are NOT reproduced.\n", ext);
}

/* role: (unlisted) cli DPE - dispatch p to the FEC geometry printer (refusal)
 * interface: k = the decoded key [in]; arch = the archive path [in]; returns acb113_cmd_p's
 *            status. */
static int acb_cmd_p(const struct acb_key *k, const char *arch) {
    /* Banner + the two measured FEC numbers, then a loud refusal.  See the
     * VERIFIED ENCRYPTION LAYER block above.  Printing only the banner and
     * returning 0 is exactly the "silently wrong" outcome this project
     * rejects: a caller cannot tell it from success. */
    return acb117_cmd_p(arch, k->psw.b, (unsigned)k->psw.n);
}

/* role: (unlisted) cli DPE - c: print the Correct banner and refuse (no .acp oracle)
 * interface: k = the decoded key (unused) [in]; arch = the archive path (unused) [in]; returns 0;
 *            prints the Correct banner and refuses. */
static int acb_cmd_c(const struct acb_key *k, const char *arch) {
    (void)k; (void)arch;
    printf("%s", HELP_C_MSG);
    fflush(stdout);
    acb_acp_not_implemented("*.acp");
    return 0;
}

/* role: (unlisted) cli DPE - d: print the Deprotect banner and refuse (no .acp oracle)
 * interface: k = the decoded key (unused) [in]; arch = the archive path (unused) [in]; returns 0;
 *            prints the Deprotect banner and refuses. */
static int acb_cmd_d(const struct acb_key *k, const char *arch) {
    (void)k; (void)arch;
    printf("%s", HELP_D_MSG);
    fflush(stdout);
    acb_acp_not_implemented("*.acb");
    return 0;
}

/* -- entry point: argv dispatch (cli) -------------------------------------- */

/* role: (unlisted) cli entry - argv dispatch: argc/key tests, then the b/l/r/c/p/d arm or the help block
 * interface: argc = argument count [in]; argv = argument vector [in]; returns the process
 *            exit code; dispatches the b/r/l arm or the sink. */
int main(int argc, char **argv) {
    /* Inert unless the environment asks for it -- see the block header. */
    { const char *st = getenv("ACB_SELFTEST_CRC");
      if (st && *st == '1') acb117_crc_selftest(); }
    struct acb_key k;

    if (argc < 3) {
        acb_help();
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
     * `b "" C:\IN2.TXT` still sinking (DROPPING the empty token makes argc 3
     * and prints `Nothing do` instead).  Without this test the
     * port prints `Nothing do` / `Error archive file` on all four empty forms
     * while the native prints this sink.
     *
     * Placed BEFORE the `"` split because the split is a no-op on an empty
     * string (the native's 0x5440 scans from len-1 down to 1). */
    if (argv[2][0] == 0) {
        acb_help();
        return ACB_SINK_RC;
    }

    /* the native splits argv[2] at its RIGHTMOST `"` in main
     * (0x5496 -> 0x5591 -> 0x5522) BEFORE the key is decoded, so the archive path
     * and the context name are both in hand for every verb. */
    acb117_ctx_arg_split(argv[2]);

    if (acb_parse_key_117a(argv[1], &k)) {
        /* unknown key, or (for b) a tail that does not parse */
        acb_help();
        return ACB_SINK_RC;
    }

    switch (k.cmd) {
    case 'B':

        if (argc < 4) {
            printf("%s", NOTHING_DO_MSG);
            fflush(stdout);
            return 0;
        }
        acb117_core_set_progress(1);
        acb117_key_select(k.ladder == ACB_LADDER_FAST ? 1 :
                                 k.ladder == ACB_LADDER_MAX  ? 2 : 0);
        {
            acb_scan_attr = (u32)(k.recurse ? 0x37u : 0x27u);
            /* the native composes EVERY filespec of
             * `b arc a1 a2 ...` into ONE archive -- 1.17a multi cells
             * M2/M4/M5 (`b out f1 f2 f3`, `b out a b c`, mask + file)
             * and 1.23c order cells O1..O3 all carry two or more args,
             * and the committed M2 archive is undriveable with only
             * argv[3] (Data size 1045 vs 7231, 1eb0f77c vs 706b286a).
             * ONE filespec keeps the single-arg path
             * untouched; two or more take the multi-argv composition
             * (records are placed by the native's extension-then-size
             * qsort, not the command line -- 1.13b N8/Y3, 1.23c O1..O3). */
            if (argc > 4)
                return cmd_b_multi(argv[2], &argv[3], argc - 3, k.ladder);
            int rc = cmd_b(argv[2], argv[3], k.ladder);
            return rc;
        }
    case 'L':
        acb117_core_set_progress(0);
        return cmd_l(argv[2]);
    case 'R':
        acb117_core_set_progress(1);
        return cmd_r(argv[2], argc >= 4 ? argv[3] : ".");
    case 'C':
        acb117_core_set_progress(1);
        return acb_cmd_c(&k, argv[2]);
    case 'P':
        acb117_core_set_progress(1);
        return acb_cmd_p(&k, argv[2]);
    case 'D':
        acb117_core_set_progress(1);
        return acb_cmd_d(&k, argv[2]);
    default:
        /* unreachable: the parser only returns 0 for the six chained keys */
        acb_help();
        return ACB_SINK_RC;
    }
}