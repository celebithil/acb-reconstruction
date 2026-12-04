/* acb.c - CLI wrapper for ac_port.c (ACB 1.23c byte-exact port), v117a CLI.
 * v123c = v117a (1.17a) with the engine layer pointed at the 1.23c twin:
 *   - banner "ACB ver.1.23c Copyright (c) 1994-96  George Buyanovsky  06.23.1996";
 *   - version gate 24 (byte2 = 0xC0);
 *   - catalog record format [0][name][0][size:LE24][P:LE32 packed stamp],
 *     len + 9 bytes: P is NOT a DOS date/time pair - bits 0..3 attr,
 *     4..9 year, 10..13 month, 14..18 day, 19..23 hour, 24..29 minute,
 *     no seconds.  1.17a/1.23c/2.00c carry the SAME stamp bytes, so the
 *     1.13b packer/unpacker applies unchanged (see the helper block below);
 *     the catalog name carries the full DOS name incl. extension
 *     ("ABN.TXT" -> cat_len 16, byte0 0x10).
 *   - listing l shows Size Date Time Attr Name columns (113b style);
 *   - restore r reproduces the member mtime from the unpacked catalog stamp.
 *
 * Core engine: ac_port.c carries the FULL 1.13b engine (p01..p06) plus the
 * appended 1.17a engine twin (p07, g117_* symbols) and the p08 exports
 * (acb117_core_*), plus the appended 1.23c engine twin (p09, g123_*
 * symbols) and the p09 exports (acb123_core_*).  This binary uses ONLY
 * the 123 twin; the 113/117 engines stay as the version-ladder reference.
 *
 * Commands:
 *   acb b ARCH FILE   compress FILE into ARCH            NORMAL
 *   acb B ARCH FILE   compress FILE into ARCH            FAST
 *   acb u ARCH FILE   compress FILE into ARCH            MAX
 *   acb l ARCH        list the catalog
 *   acb r ARCH [DIR]  restore archive
 *   acb p ARCH [PSW]  protect   *.acb -> *.acp   (FEC, NOT transcribed)
 *   acb c ARCH [PSW]  correct                      (FEC, NOT transcribed)
 *   acb d ARCH [PSW]  deprotect *.acp -> *.acb     (FEC, NOT transcribed)
 * The key is NOT just its first character: b[f][N][p[PSW]], r[PSW], l[PSW],
 * p[PSW], c[PSW], d[PSW].
 *
 * Archive layout (1.23c):
 *   [3-byte header]: byte0 = cat_len (strlen(name)+9), byte1 = 0x80,
 *                    byte2 = format<<3, format = 0x17 FAST / 0x18 NORMAL /
 *                    0x19 MAX  (i.e. byte2 = 0xB8 / 0xC0 / 0xC8)
 *   payload: range-coded stream of catalog records + file data
 *
 * Determinism: 1.23c embeds the input mtime in the catalog stamp, so every
 * encode depends on the input timestamp; the port is byte-exact against the
 * 1.23c references at the native pin 1997-04-25 02:00:00 (input name ==
 * DOS name; the 02:47 pin is the sensitivity axis of the v117a gate).
 *
 * The 1.23c address-level transcription of this wrapper lives in
 * port/v123c_acb/ALGORITHM.md, never in this file.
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
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <utime.h>
#include <unistd.h>
#include <sys/select.h>
#include <termios.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t  s32;

/* ac_core.c public API (1.23c engine) */
u8 *acb123_core_encode_stream(const u8 *data, u32 size, u32 *out_len);
u8 *acb123_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len);
u8 *acb123_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                               u32 stream_off, u32 *out_len);
void acb123_core_reset_first_call(void);
void acb123_core_set_progress(int on);
void acb123_gate_select(u32 ver);  /* the 1.23c gate selects the tuning trio */

/* ac_port.c's 1.23c context-container entries.  The CLI and the standalone
 * gates' drivers both reach them. */
void acb123_ctx_start(int encode);                 /* open a renewal / priming session */
int  acb123_ctx_load(const u8 *c, u32 clen);       /* install a carried model (the READ side) */
void acb123_ctx_carry(u32 new_len, int no_catalog); /* the carried container's window/cells */
int  acb123_ctx_place_member(const u8 *rec, u32 reclen);   /* stage an ENC member in the window */
u8  *acb123_ctx_member(int encode, const u8 *in, u32 n, u32 fsz, int chained, u32 *out_len);
int  acb123_ctx_renew_file(const char *path);      /* the renewal writer + its Read_Only ban */

#define ACB123_FMT_FAST   0x17u
#define ACB123_FMT_NORMAL 0x18u
#define ACB123_FMT_MAX    0x19u

/* -- 1.23c key parse (cli) ------------------------------------------------- */
/* role: (unlisted) cli 123c key - the tuning-trio name for a format code (FAST/NORMAL/MAX_mode)
 * interface: fmt = the format code (ACB123_FMT_FAST / _MAX / _NORMAL) [in]; returns a static name string
 *            "FAST_mode" / "MAX_mode" / "NORMAL_mode". */
static const char *acb123_mode_word(u32 fmt) {
    return fmt == ACB123_FMT_FAST ? "FAST_mode"
         : (fmt == ACB123_FMT_MAX  ? "MAX_mode"
                                   : "NORMAL_mode");
}

/* role: (unlisted) cli 123c key - upcase one ASCII character (the key-upcase rule)
 * interface: c = the raw character [in]; returns its ASCII upcase (a-z to A-Z), c itself otherwise. */
static char acb123_fold(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 0x20) : c;
}

/* role: (unlisted) cli 123c key - raw key char to format code (B FAST / u|U MAX / else NORMAL)
 * interface: raw = the raw first key character [in]; returns the format code: FAST for a raw 'B' (this arm
 *            does NOT upcase first - see the header note), MAX when the UPCASED character is 'U', NORMAL in
 *            every other case. */
static u32 acb123_format_of_cmd(char raw) {
    if (raw == 'B') return ACB123_FMT_FAST;   /* raw only - see the header note */
    if (acb123_fold(raw) == 'U') return ACB123_FMT_MAX;
    return ACB123_FMT_NORMAL;
}

#define ACB_PSW_MAX 16u

struct acb_key {
    char verb;

    u32  fmt;             /* ACB123_FMT_* */
    int  no_recurse;      /* 'f' seen: native writes 0 into the recurse cell */
    long volume_kb;       /* 0 = not given; -1 = strlen(argv[1]) <= 1 */
    char psw[ACB_PSW_MAX];
    u32  psw_len;         /* bytes the native would copy, 0..16 */
    int  has_psw;         /* the 'p'/'P' marker was present */
    int  leftover;        /* unconsumed tail: the native jumps to HELP */
};

/* role: (unlisted) cli 123c key - copy the password tail into the 16-byte cell (native does NOT NUL-terminate)
 * interface: k = the key record whose psw[] and psw_len are written [in/out]; src = the password tail of
 *            argv[1] [in]; returns nothing; copies at most ACB_PSW_MAX bytes and records the length,
 *            deliberately WITHOUT a NUL terminator (the native does not either); an empty src leaves k alone. */
static void acb123_take_psw(struct acb_key *k, const char *src) {
    size_t n = strlen(src);
    if (n == 0) return;
    k->psw_len = (u32)(n < ACB_PSW_MAX ? n : ACB_PSW_MAX);
    memcpy(k->psw, src, k->psw_len);   /* the native does not NUL-terminate */
}

/* Parse argv[1]. Returns 1 on success, 0 when the native would print HELP. */
/* role: (unlisted) cli 123c key - parse argv[1] into {verb, fmt, no_recurse, volume_kb, psw}; 1 = ok, 0 = HELP
 * interface: arg = argv[1], the whole key string [in]; k = the decoded key record {verb, fmt, no_recurse,
 *            volume_kb, has_psw, psw, psw_len}, zeroed before parsing [out]; returns 1 for a parsed key and 0
 *            when the caller must print the help block. */
static int acb123_parse_key(const char *arg, struct acb_key *k) {
    memset(k, 0, sizeof *k);
    char raw = arg[0];
    char fld = acb123_fold(raw);
    size_t len = strlen(arg);

    k->fmt = acb123_format_of_cmd(raw);
    k->volume_kb = -1;
    /* The compress arm is reachable from exactly b, B, u, U: the first test is
     * on the raw char and the MAX arm has by then already overwritten argv[1][0]
     * with 'B'.  Everything else falls through to R / L / C / P / D / HELP. */
    k->verb = (raw == 'b' || raw == 'B' || raw == 'u' || raw == 'U') ? 'B' : fld;

    if (k->verb == 'B') {
        /* ---- compress arm: the only one with a f/N/p grammar ---- */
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
                acb123_take_psw(k, arg + off);

                off += k->psw_len;
            }
        }
        if (arg[off] != 0) { k->leftover = 1; return 0; }   /* -> HELP */
        return 1;
    }
    /* ---- r / l / p / c / d: the WHOLE tail is the password ---- */
    if (arg[1]) acb123_take_psw(k, arg + 1);
    return 1;
}

#define ACB_HELP_ANCHOR_DS 41968u

/* getch() that cannot wedge a batch harness.  On a terminal the native waits
 * for one keystroke with no echo and no Enter; here the same is done through
 * termios.  When stdin is NOT a terminal (a redirected file, a pipe, /dev/null,
 * a CI pipe) the native's read would block on an empty stream, so a ZERO
 * TIMEOUT select is used instead: the pause is skipped when nothing is already
 * buffered.  This is a deliberate, documented deviation - it exists so the
 * stdout gate cannot hang - and it is the only place the port does not follow
 * the native byte for byte. */
/* -- console: help text + non-blocking pause (cli) ------------------------- */
/* role: (unlisted) cli console - getch for the help pause; non-tty uses a zero-timeout select (documented deviation, keeps the harness from hanging)
 * interface: no parameters; returns nothing; waits for one keypress: on a tty it switches to raw mode, reads
 *            one byte and restores the termios state, on a non-tty it polls with a zero-timeout select and
 *            reads at most one byte (documented deviation so a harness cannot hang). */
static void acb_getch_nonblocking(void) {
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
    "                 Associative Coder by Buyanovsky\n"
    "ACB ver.1.23c Copyright (c) 1994-96  George Buyanovsky  06.23.1996         \n"
    "Usage: ACB <command> <[path\\]archive_name>[\"context_name] [<[path\\]mask>] [...]\n"
    "Command: b -Backup files to archive with recurse subdirectories\n"
    "Note: command \"b\" has 3 modifications : \"B\" FAST, \"b\" NORMAL, \"u\" MAX.\n"
    "   bf      -Backup only files to archive without recurse subdirectories\n"
    "bN | bfN   -Where N is size (Kb) of Volumes (enable multiple Volumes)\n"
    "   r[PSW]  -Restore files from archive\n"
    "   l[PSW]  -List archive contents    Note: PSW -password (len<17) can be absent\n"
    "   p[PSW]  -Error Protection  *.acb->*.acp\n"
    "   c[PSW]  -Error Correction\n"
    "   d[PSW]  -Deprotection of archive  *.acp->*.acb\n"
    "EXAMPLES: ACB b win c:\\win  -packing of the catalogue WIN with subdirectories\n"
    "ACB B360 d:\\awin c:\\win\\*.* -FAST packing in multivolume archive (360 Kb.)\n"
    "ACB r d:\\awin e:\\win3    -in catalogue WIN3 copy c:\\win\\*.* with subdirectories\n"
    "ACB uf53pKUK wrc c:\\win\\*.rc -MAX.packing of only files *.rc from catalogue WIN\n"
    "in multivolume archive (53Kb) with setting of protection mode with password=KUK\n"
    "ACB lKUK  wrc -contents of wrc.??p    Note: After r-operation wrc.??p->wrc.??b\n"
    "ACB rKUK  wrc -restore all data from wrc.??p in the current catalogue\n"
    "ACB pALmA wrc -setting of protection mode with password=ALmA  wrc.??b->wrc.??p\n"
    "ACB cALmA wrc -testing and correcting of archive wrc.??p\n"
    "ACB dALmA wrc -deprotected wrc.??p->wrc.??b\n"
    "If you want to use ACB on a regular basis, transfer US $50 on the account:\n"
    "        S.W.I.F.T: ABKZKZKX, AT YR ALMATY BRANCH ACCOUNT 015117018\n"
    "                   Press any key to continue ......";
static const char HELP_S1[] =
    "\n"
    "                        \"TAUGHT CHANNEL\" - MODE:\n"
    "\"Taught Channel\" - compression of another portion of information taking into\n"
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
    "- Commands: l,p,c,d can be used in the \"Tought Channel\"-mode\n"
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
    "Operational systems are: MS-DOS 6.0+, DOS session in WINDOWS_95 & OS/2 Warp.\n"
    "  - minimum size of swapping 8 Mb;    maximum not less than 16 Mb;\n"
    "  - size DPMI must be 16 Mb (sometimes it is sufficient to have 15 Mb)\n"
    "Note: Usage of archives in the background mode under WINDOWS is effective.\n"
    "      It can be recommended for computers with 20 Mb RAM and more.\n"
    "                   Press any key to continue ......";
static const char HELP_S3[] =
    "\rFor the ACB-algorithm it's necessary to have 1535 Kbytes of FREE RAM (Cnv+Ext),\n"
    "or if free memory is less, the program can be executed under WINDOWS_95 or\n"
    "OS/2 Warp, as the program uses its swapping, that results in dramatic slower\n"
    "packing/unpacking in big sizes of data (with 3Mb free RAM, slowing down takes\n"
    "place with 100 Kb (or more) of nonpacked data).\n"
    "                        Terms of using ACB.EXE Ver.1.23c\n"
    "- This COMMERCIAL program is NOT REGISTERED for use in a business, commercial,\n"
    "  government, or institutional environment except for evaluation purposes.\n"
    "============================================================================\n"
    "For more info, Internet e-mail: george@acb.alma-ata.su or tel:7_3272_271317";

/* Native EOL: the app writes '\n', the capture shows '\r\r\n' (see above). */
/* role: (unlisted) cli console - write a help block with the native CR CR LF line ending
 * interface: s = the NUL-terminated help text [in]; returns nothing; writes it to stdout with every '\n'
 *            translated to the native CR CR LF ending. */
static void acb_put_block(const char *s) {
    for (const char *p = s; *p; p++) {
        if (*p == '\n') fputs("\r\r\n", stdout);
        else            putchar(*p);
    }
}

/* The native 1.23c sink PAGES its USAGE text and main returns the LAST
 * block's produced characters to exit().  MEASURED in
 * the native 1.23c sink capture: the last block runs from the byte
 * after the final "Press any key to continue ......" prompt (offset 5047) to the end
 * of stdout -- 740 rendered bytes, 9 LF, so 740 - 2*9 = 722 formatted characters;
 * the native status is 722 & 0xFF = 210 on BOTH sink routes (el1 == el2 == 210). */
#define ACB_SINK_RC 722

/* role: (unlisted) cli console - print the four help blocks, pausing between them with the non-blocking getch
 * interface: no parameters; returns nothing; prints the four help blocks, pausing between them
 *            on a tty. */
static void acb_help(void) {
    static const char *const S[4] = { HELP_S0, HELP_S1, HELP_S2, HELP_S3 };
    for (int i = 0; i < 4; i++) {
        acb_put_block(S[i]);
        if (i < 3) acb_getch_nonblocking();
    }
}

#define ACB_RC_UNIMPLEMENTED 3

/* The 16 bytes the native pre-loads into the cell.  Read from the image, not
 * typed from a string in a help text: 15 digits and the NUL that ends them. */
#define ACB123_PSW_CELL_LEN 16u
static const unsigned char ACB123_PSW_CELL_DEFAULT[ACB123_PSW_CELL_LEN] =
    "123456789012345";

/* -- 1.23c DPE: password cell, CRC, FEC geometry, p/c/d (cli) -------------- */
/* role: (unlisted) cli 123c DPE - build the 16-byte password cell: pre-loaded default, else the PSW + NUL
 * interface: cell = out slot for the 16-byte password cell [out]; psw = the password bytes [in];
 *            psw_len = their length [in]; given = non-zero when a password was supplied [in];
 *            returns nothing; the pre-loaded default is copied first and the NUL-terminated
 *            password over it when given. */
static void acb123_psw_cell(unsigned char cell[ACB123_PSW_CELL_LEN],
                             const char *psw, unsigned psw_len, int given) {
    memcpy(cell, ACB123_PSW_CELL_DEFAULT, ACB123_PSW_CELL_LEN);
    if (!given || !psw || !psw_len) return;
    if (psw_len < ACB123_PSW_CELL_LEN) memcpy(cell, psw, psw_len + 1u);  /* + NUL */
    else                            memcpy(cell, psw, ACB123_PSW_CELL_LEN);
}

#define ACB123_CRC_MASK 4294967287u

/* role: (unlisted) cli 123c DPE - the native CRC over the password cell (poly 0xFFFFFFF7, MSB-first)
 * interface: cell = the bytes to hash [in]; count = byte count [in]; returns the native CRC over
 *            them (poly 0xFFFFFFF7, MSB-first). */
static u32 acb123_crc(const unsigned char *cell, u32 count) {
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
            if (bit != top) c ^= ACB123_CRC_MASK;
        }
    }
    return c;
}

/* role: (unlisted) cli 123c DPE - integer square root (binary search) for the FEC geometry
 * interface: x = the value to take the integer square root of [in]; returns floor(sqrt(x)) by
 *            binary search. */
static u32 acb123_isqrt(u32 x) {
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

struct acb123_geom { u32 acp_size; u32 block_err; int print_block; };

/* role: (unlisted) cli 123c DPE - derive the FEC geometry chain: .acp size, block-error and stochastic-error limits
 * interface: archive_len = the .acb byte size [in]; geom = out slot for the FEC geometry
 *            {acp_size, block_err, print_block} [out]; returns nothing. */
static void acb123_fec_geometry(u32 archive_len, struct acb123_geom *geom) {
    u32 declared_len = archive_len + 8u;          /* AH=42h size, then add 8 */
    u32 q = ((declared_len << 3) / 247u) + 2u;    /* q = (declared_len*8)/247 + 2 */
    geom->acp_size       = ((255u * q - 255u) >> 3) + 1u;
    geom->block_err = acb123_isqrt(geom->acp_size * 8u) >> 3;
    geom->print_block = (geom->acp_size >= 8192u);
}

/* Opt-in self-test, INERT unless the environment names it.  An environment
 * variable, deliberately NOT a command-line flag: a new argv[1] value would
 * change what every gate sees for an unrecognised key, and the gates are the
 * thing that must not move. */
/* role: (unlisted) cli 123c DPE - opt-in CRC self-test (inert unless ACB_SELFTEST_CRC=1)
 * interface: no parameters; returns nothing; checks the CRC of the default password cell against
 *            the native's value and exits 4 on a mismatch. */
static void acb123_crc_selftest(void) {
    u32 got = acb123_crc(ACB123_PSW_CELL_DEFAULT, ACB123_PSW_CELL_LEN);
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
/* role: (unlisted) cli 123c DPE - p: banner + the two measured FEC numbers, then a loud refusal
 * interface: arch = the archive path [in]; psw = the password bytes [in]; psw_len = their length
 *            (0 = no password) [in]; returns the unimplemented status: the banner and the two
 *            measured FEC numbers are printed, then the .acp subsystem refuses. */
static int acb123_cmd_p(const char *arch, const char *psw, unsigned psw_len) {
    unsigned char cell[ACB123_PSW_CELL_LEN];
    struct acb123_geom g;
    struct stat st;
    u32 crc;

    printf("ACB Protect running...\r\r\n");      /* native, byte for byte */
    fflush(stdout);

    acb123_psw_cell(cell, psw, psw_len, psw_len != 0);
    crc = acb123_crc(cell, ACB123_PSW_CELL_LEN);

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

    acb123_fec_geometry((u32)st.st_size, &g);
    if (g.print_block)
        printf("Maximal permissible size of block error ......... = %-9lu bytes.\r\r\n",
               (unsigned long)g.block_err);
    printf("Maximal permissible quantity of stochastic errors = %-9lu bits.\r\r\n",
           (unsigned long)(g.acp_size >> 4));
    fflush(stdout);

    /* The printed label reads `esi` ON PURPOSE: the words "GEOMETRY: esi = "
   * are a frozen output contract (the protection gate parses them),
   * so that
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

/* role: (unlisted) cli 123c DPE - c / d: print the native banner and refuse (no .acp container transcribed)
 * interface: verb = the command letter being refused ('c' / 'd') [in]; what_not_done = the name of the
 *            missing facility, quoted back in the message [in]; returns ACB_RC_UNIMPLEMENTED; prints the
 *            native banner line and a loud not-done message on stderr. */
static int acb_ep_branches(const char *verb, const char *what_not_done) {
    printf("%s\r\r\n", verb);
    fprintf(stderr,
            "acb: '%s' printed its native banner, but the .acp error-protection "
            "container is NOT transcribed in this port\n"
            "acb: not done: %s\n", verb, what_not_done);
    return ACB_RC_UNIMPLEMENTED;
}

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
 * enough: the UPPER-CASE host spelling stores `CP.HTML` (6dd9ceb9...) against
 * that oracle. */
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

/* -- Banner (1.23c) -------------------------------------------------------- */
/* role: (unlisted) cli console - the 1.23c two-line banner (b/r success paths)
 * interface: no parameters; returns nothing; prints the two-line 125-byte banner (b/r success paths). */
static void banner(void) {
    printf("                 Associative Coder by Buyanovsky\r\r\n");
    /* B123.LOG capture: "ACB ver.1.23c ... 06.23.1996" + 9 spaces, CRCRLF */
    printf("ACB ver.1.23c Copyright (c) 1994-96  George Buyanovsky  06.23.1996         \r\r\n");
}

/* role: (unlisted) cli console - print the Error archive file and Process aborted lines (pre-banner errors)
 * interface: no parameters; returns nothing; prints the pre-banner error pair. */
static void archive_error(void) {
    printf("Error archive file\r\r\nProcess aborted\r\r\n");
}

/* role: (unlisted) cli 123c header - the context-mode test: header byte 1 bit 7 clear means a context archive
 * interface: arch = pointer to the archive header [in]; returns 1 when header byte 1 has bit 7
 *            clear (a context archive), 0 otherwise.
 * MEASURED on the 1.23c capture (docs/CTX_CONTAINER.md sec.1, EXE md5 80518b49...):
 * the plain archives carry byte 1 = 0x80 (bit 7 SET) -- P0.ACB `10 80 c0`, C6.ACB `10 80 c0`
 * -- and every context archive carries byte 1 = 0x00 (bit 7 CLEAR) followed by the 4-byte
 * context tag -- C1.ACB `10 00 c0 5a 51 58 4a` ("ZQXJ"), C2.ACB `10 00 c0 8c 29 50 4e`.
 * Same test as the 1.29b rung (port/v129b_acb/acb.c `acb129_needs_context`), which is the
 * transcribed model; the 1.23c native reaches the same conclusion through the same byte.
 * NOTE: measured only through those headers -- no 1.23c disassembly of the gate was read,
 * so the CONDITION is the rung-invariant one and the byte evidence above is what fixes it. */
static int acb123_needs_context(const u8 *arch) {
    return (arch[1] & 0x80u) == 0u;
}

/* role: (unlisted) cli console - print the Required associative model and Process aborted lines
 * interface: no parameters; returns nothing; prints the native "Required associative model
 *            (context) of data..." line and "Process aborted" (both with the CR CR LF ending).
 * MEASURED, 1.23c, verbatim from the capture (NOCTX case):
 *     Required associative model (context) of data...
 *     Process aborted
 * The guest returns rc = 0 to DOS on this path, so %ERRORLEVEL% cannot classify it. */
static void context_required(void) {
    printf("Required associative model (context) of data...\r\r\n");
    printf("Process aborted\r\r\n");
}

/* =========================================================================
 * The CLI seam -- the USAGE-line `archive_name"context_name` split (v123c only)
 *
 * MEASURED, not inferred. Source: the 1.23c flat image (1.23c),
 * FLAT convention (code addresses are IDENTITY, flat[a] == the code byte at a;
 * data cells DS:x == flat[0x3208 + x]).  Read with
 * `r2 -e asm.arch=x86 -e asm.bits=32`.
 *
 * THE ONE CALL SITE, before the key parse and before any verb dispatch:
 *   0x5503  the main-like function
 *   0x550a  mov ebx, [ebp+8]                   ; argc
 *   0x550d  cmp ebx, 3 / 0x5510 jl 0x66d9       ; argc < 3 -> the help pages
 *   0x5516  mov eax, [ebp+0xc]                 ; argv
 *   0x5519  push dword [eax+8]                 ; argv[2] = the USAGE line's
 *   0x551c  call 0x54ad                        ;   <[path\]archive_name>["context_name]
 *   0x5521  add esp, 4                         ; argv[2] is MUTATED IN PLACE
 *
 * THE SPLIT FUNCTION 0x54ad:
 *   0x54b6  mov dword [0xd7b8], 0              ; the context-name cell: "none" first
 *   0x54c0..0x54d0  `repne scasb` + `dec ecx` -> the argument length in ecx/edx
 *   0x54d2  or cl,cl / 0x54d4 je 0x54d8 / 0x54d6 dec dl
 *           ; dl = (len & 0xff) - 1 when (len & 0xff) != 0, else dl = 0
 *   0x54d8  or dl,dl / 0x54da je 0x54ff        ; dl == 0 -> NO scan at all
 *   0x54dc  movzx eax,dl / 0x54df add eax,ebx  ; eax = &arg[dl]
 *   0x54e1  cmp byte [eax], 0x22               ; the RIGHTMOST '"' wins: the scan
 *   0x54e7  jne 0x54f9                         ;   walks index len-1 DOWN to 1
 *   0x54e9  inc eax
 *   0x54ea  mov dword [0xd7b8], eax            ; the context name = the byte AFTER it
 *   0x54f2  mov byte [eax], 0                  ; and the archive name is TRUNCATED there
 *   0x54f9  dec dl / 0x54fb or dl,dl / 0x54fd jne 0x54dc   ; ...down to dl == 1
 *   0x54ff  return                             ; index 0 is NEVER tested
 *
 * So: the separator is the RIGHTMOST `"` of argv[2]; what precedes it is the
 * archive name, what follows it is the context PATH, kept exactly as typed
 * (relative, like the native's own `office.jon` / `john.ofs` example in
 * HELP_S1).  0xd7b8 is written at exactly these two sites (0x54b6 / 0x54ea) and
 * read at 0x5857, 0x5dae, 0x6396 (each `push [0xd7b8]` + `call 0x3502` =
 * open-for-read), at 0x7775 (the renewal writer) and at 0x7bba (the reader) --
 * there is no third writer and no other reader.
 *
 * NAMED LIMITS -- all three are the native's own, reproduced here rather than
 * smoothed over, and none of them is exercised by the capture's cells:
 *   (1) the scan index is 8-bit, so only indices 1..(len & 0xff)-1 are examined;
 *   (2) an argument whose length is a multiple of 256 is not scanned at all
 *       ((len & 0xff) == 0 -> dl == 0 -> the 0x54da exit);
 *   (3) index 0 is never tested, so a LEADING `"` is not a separator.
 * ========================================================================= */

/* [0xd7b8]: NULL == "no context supplied" (the native's 0), else the context
 * path.  It points INTO argv[2] (the native keeps a pointer into the argument
 * too); the argument vector outlives the dispatch, so no copy is needed. */
static const char *g123_ctx_path;

/* role: (unlisted) cli argv - split the USAGE-line context form out of argv[2], in place
 * interface: s = argv[2] [in/out]; sets g123_ctx_path; returns nothing. */
static void ctx_arg_split(char *s) {
    unsigned char name_len;

    g123_ctx_path = NULL;                       /* 0x54b6 */
    if (!s) return;
    name_len = (unsigned char)(strlen(s) & 0xffu);    /* 0x54d0 */
    if (name_len != 0u) name_len = (unsigned char)(name_len - 1u);/* 0x54d2..0x54d6 */
    while (name_len != 0u) {                          /* 0x54d8: dl == 0 -> no scan */
        if ((unsigned char)s[name_len] == '"') {      /* 0x54e1 */
            g123_ctx_path = s + name_len + 1;         /* 0x54ea */
            s[name_len] = 0;                          /* 0x54f2 */
            return;
        }
        name_len--;                                   /* 0x54f9..0x54fd: down to dl == 1 */
    }
}

/* =========================================================================
 * The container READ side + the 4-byte context tag  (v123c only)
 *
 * MEASURED, not inferred from the transcripts.  Source: the committed 1.23c
 * flat image, FLAT convention
 * (code addresses are IDENTITY, flat[a] == the code byte at a;
 * data cells DS:x == flat[0x3208 + x]).  Read with
 * `r2 -e asm.arch=x86 -e asm.bits=32` and cross-checked with capstone.
 *
 * Offset / length / width / operand order of the tag comparison:
 *   0x4323  push dword [0xd62c]        ; the archive's file handle
 *   0x4329  lea  eax, [ebp-4]
 *   0x432d  push 3
 *   0x432f  call 0x351b                ; read(handle, [ebp-4], 3) -- the 3-byte header
 *   0x4334  cmp  dword [0xd6e8], 0     ; "this archive is a context archive" (see below)
 *   0x433b  je   0x4375                ; a plain archive READS NO TAG AT ALL
 *   0x4343  push 0xd6f0                ; destination cell
 *   0x4348  push 4
 *   0x434a  call 0x351b                ; read(handle, 0xd6f0, 4) -- the tag, ARCHIVE OFFSET 3
 *   0x434f  mov  eax, [0xd6f0]         ; the archive's tag
 *   0x4354  cmp  eax, [0xd6f4]         ; vs the CONTEXT's first four bytes
 *   0x435a  je   0x436e                ; equal -> proceed
 *   0x435c  push 0xc514                ; DS:0xc514 = "Invalid associative model
 *   0x4361  call 0xa6fc                ;              (context error) !!!" (printf)
 *   0x4369  call 0x4532                ; -> 0x4532 pushes DS:0xc5b6 "Process aborted" and exits
 *   0x436e  add  dword [0xc510], -4    ; equal: unwind the 4-byte reading offset and continue
 * So: OFFSET 3, LENGTH 4, a 32-bit DWORD EQUALITY (not a memcmp, not a
 * byte-at-a-time walk; byte order is irrelevant for equality), operand order
 * archive-tag vs context-tag, and exactly two branches.  A twin of the same
 * compare sits at 0x3f7b/0x3f86 (a buffer-resident copy fed from [0xc424]).
 *
 * Where [0xd6f4] (the context side) is filled -- the context file's first four
 * bytes, NOT a checksum:
 *   0x638d  cmp  dword [0xd6e8], 0     ; only for a context archive
 *   0x6394  je   0x63cf
 *   0x6396  push dword [0xd7b8]        ; the context PATH
 *   0x639c  push 0
 *   0x639e  call 0x3502                ; OPEN(path, 0) -- `mov ah,0x3d`; edx =
 *                                      ;   [esp+8] = the path, al = [esp+4] = 0
 *   0x63a3  mov ebx,eax / 0x63a5 push ebx
 *   0x63a6  push 0xd6f4 / 0x63ab push 4 / 0x63ad call 0x351b   ; read 4 bytes
 *   0x63b2  cmp eax,0xffffffff / jne   ; short read -> "Invalid associative ..."
 *   twin:  0x5dbe  push 0xd6f4 / 0x5dc3 push 4 / 0x5dc5 call 0x351b
 * 0xd7b8 is the context PATH, not a descriptor (its "0" role is "no context
 * supplied"): the gate below reads `cmp dword [0xd7b8], 0` and only then
 * "Required associative model".
 *
 * The reading of these cells is fixed by the 1.23c flat image:
 *   0x34e8 = `b4 3c` AH=3Ch CREATE/TRUNCATE   0x3502 = `b4 3d` AH=3Dh OPEN
 *   0x351b = `b4 3f` AH=3Fh READ              0x3538 = `b4 40` AH=40h WRITE
 *   0x3555 = `b4 3e` AH=3Eh CLOSE (ebx = the handle; called at 0x63ca)
 * 0x3502's edx takes the FIRST-pushed argument, which at 0x6396 and at 0x7bba
 * is `push dword [0xd7b8]`; the writer at 0x7775 hands the SAME cell to 0x34e8.
 * One cell cannot be both a name and a handle -- it is the name.
 *
 * The two refusals, in the native's own print order:
 *   0x529c  test byte [ebp-3], 0x80    ; arch[1] bit 7 -- the context-archive test
 *   0x52a0  jne  0x52bd                ; bit 7 SET -> plain archive, skip
 *   0x52a2  cmp  dword [0xd7b8], 0     ; a context archive and NO context name
 *   0x52a9  jne  0x52bd
 *   0x52ab  push 0xc641                ; DS:0xc641 = "Required associative model (context)
 *   0x52b0  call 0xa6fc                ;              of data..."  then
 *   0x52b8  call 0x4532                ;              "Process aborted" + exit
 *   0x52bd  test byte [ebp-3], 0x80
 *   0x52c1  je   0x52cf                ; bit 7 CLEAR -> context archive
 *   0x52c3  mov  dword [0xd6e8], 0     ;   plain: the flag is 0
 *   0x52cf  mov  dword [0xd6e8], 1     ;   context: the flag is 1
 *   0x52d9  push 0xc671                ; DS:0xc671 = the NOTICE line, printed
 *   0x52de  call 0xa6fc                ;   BEFORE the banner and only when a
 *                                      ;   context was supplied (NOCTX aborts at 0x52b8)
 * Twin of the whole block at 0x6251/0x625c/0x628f (the other read-side copy).
 *
 * Strings ARE reachable from the compare site -- the flat image carries the
 * 1.23c text, so no other segment had to be used:  "Invalid associative model
 * (context error) !!!" at DS:0xc514 AND DS:0xc7a4 (2 copies), "Required
 * associative model (context) of data..." at DS:0xc641 AND DS:0xc922, the
 * notice at DS:0xc671 AND DS:0xc952, "Process aborted" at DS:0xc5b6.
 *
 * A THIRD message exists and is deliberately NOT implemented here: DS:0xc7d2 =
 * "\nThis archive was created without using associative model (context).\nFor
 * creating new associative model point out name of creating context.\n",
 * reached at 0x5dec from a context SUPPLIED FOR A PLAIN ARCHIVE.  That case is
 * absent from the capture, so its text, order and endings are
 * UNMEASURED and no port path claims it.
 * ====================================================================== */

/* The read statuses.  The caller distinguishes the native's three read-side
 * outcomes; MATCH stops at the notice + banner boundary (the priming decode is
 * the priming side). */
enum {
    ACB123_CTX_PLAIN    = 0,  /* bit 7 set: no context involvement at all */
    ACB123_CTX_NONE     = 1,  /* context archive, no context supplied: the read-only pair was printed */
    ACB123_CTX_MISMATCH = 2,  /* context archive, tag differs: notice [+banner] + the Invalid pair was printed */
    ACB123_CTX_MATCH    = 3,  /* context archive, tag equal: notice [+banner] printed; the decode is the priming side */
    ACB123_CTX_SHORT    = 4,  /* context shorter than 4 bytes -- UNMEASURED path, stderr marker only */
    ACB123_CTX_TRUNC    = 5   /* context archive shorter than 7 bytes -- UNMEASURED path, stderr marker only */
};

/* role: (unlisted) lib  the read side - the notice line of a context archive (measured, 1.23c)
 * interface: no parameters; returns nothing; prints the native's notice line with the CR CR LF
 *            ending (DS:0xc671, printed at 0x52d9 -- before the banner). */
static void ctx_notice(void) {
    printf("This archive was created with using associative model (context).\r\r\n");
}

/* role: (unlisted) lib  the read side - the mismatched-context error pair (measured, 1.23c)
 * interface: no parameters; returns nothing; prints "Invalid associative model (context
 *            error) !!!" (DS:0xc514, printed at 0x435c) + "Process aborted" (DS:0xc5b6 via 0x4532). */
static void ctx_invalid(void) {
    printf("Invalid associative model (context error) !!!\r\r\n");
    printf("Process aborted\r\r\n");
}

/* role: (unlisted) lib  the read side - the archive's 4-byte tag, at archive offset 3, little-endian
 * interface: arch/alen = the archive image [in]; tag_out = receives the LE32 tag [out];
 *            returns 1 when the image holds 3+4 bytes, 0 otherwise. */
static int acb123_ctx_tag(const u8 *arch, u32 alen, u32 *tag_out) {
    if (alen < 7u) return 0;
    *tag_out = (u32)arch[3] | ((u32)arch[4] << 8)
             | ((u32)arch[5] << 16) | ((u32)arch[6] << 24);
    return 1;
}

/* role: (unlisted) lib - the context-aware READ entry (drives the native's measured sequence)
 * interface: arch/alen = the whole archive image [in]; ctx/clen = the context file's bytes, NULL/0 when
 *            no context was supplied [in]; list_mode = 1 for `l` (no banner), 0 for `r` (the banner sits
 *            between the notice and the error) [in]; returns one of ACB123_CTX_* and prints, in the
 *            native's own order, whatever that outcome prints on the console.
 *
 * MEASURED sequence (docs/CTX_CONTAINER.md sec.8.5, and byte-identical
 * to the raw CR-CR-LF captures of the 1.13b/1.17a/1.23c read side):
 *   plain archive                  to nothing at all here (the caller runs its ordinary path)
 *   context archive, no context    to "Required associative model (context) of data...\r\r\n"
 *                                     "Process aborted\r\r\n"        (68 B, the NOCTX cell)
 *   context archive, tag mismatch  to notice, [banner], "Invalid associative model (context
 *                                     error) !!!\r\r\n" "Process aborted\r\r\n"
 *                                     (133 B for `l`; 262 B for `r` == the mismatch cell + the banner)
 *   context archive, tag equal     to notice, [banner], then the priming boundary: a loud
 *                                     stderr marker, never a claim of success on stdout.
 *
 * The notice is printed only where the native prints it: a context archive with a
 * context supplied (0x52d9).  With no context the native aborts at 0x52b8 before it.
 * The CLI reaches the same sequence through `ctx_read_begin` (`cmd_l`/`cmd_r`);
 * the acceptance harness drives THIS entry directly, exactly as the acceptance
 * cell drives the native.
 */
int acb123_ctx_read(const u8 *arch, u32 alen,
                    const u8 *ctx, u32 clen,
                    int list_mode) {
    if (!arch || alen < 3u) return ACB123_CTX_PLAIN;      /* the caller's own short-file path */
    if (!acb123_needs_context(arch)) return ACB123_CTX_PLAIN;

    if (!ctx) {                    /* context archive, no context supplied */
        context_required();
        return ACB123_CTX_NONE;
    }
    ctx_notice();                  /* 0x52d9: before the banner, context archive + context */
    if (!list_mode) banner();      /* the `r` shape; `l` prints no banner (S2.LOG vs S3.LOG) */

    if (clen < 4u) {
        fprintf(stderr, "acb123: context is %u byte(s), shorter than the 4-byte tag -- "
                        "UNMEASURED path (the native's read(4) would short-read); no "
                        "native line is claimed for it\n", (unsigned)clen);
        return ACB123_CTX_SHORT;
    }
    u32 atag = 0, ctag;
    if (!acb123_ctx_tag(arch, alen, &atag)) {
        fprintf(stderr, "acb123: context archive is %u byte(s), shorter than the 7 bytes "
                        "the tag needs -- UNMEASURED path; no native line is claimed "
                        "for it\n", (unsigned)alen);
        return ACB123_CTX_TRUNC;
    }
    ctag = (u32)ctx[0] | ((u32)ctx[1] << 8) | ((u32)ctx[2] << 16) | ((u32)ctx[3] << 24);
    if (atag != ctag) {            /* 0x4354 cmp / 0x435c the Invalid pair */
        ctx_invalid();
        return ACB123_CTX_MISMATCH;
    }
    /* the read side's boundary.  The priming decode -- the "Decompress" line, "Data size=",
     * the primed model and the context renewal -- is the priming side.  Stdout keeps exactly the
     * bytes measured up to here; the marker goes to STDERR so this half-implemented
     * state can never be mistaken for the native's success output. */
    fprintf(stderr, "acb123: context tag matches; the priming decode is not "
                    "implemented here (nothing was decoded, the context is unchanged)\n");
    return ACB123_CTX_MATCH;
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

/* -- native catalog stamp (1.13b layout, carried by 1.17a/1.23c) ----------- */

#define ACB_STAMP_ATTR_NORMAL 0x08u   /* fat attr 0x20 -> P bit 3 */

/* role: (unlisted) cli stamp - pack DOS date/time + attr into the 4-byte catalog stamp (1.13b layout, carried by 1.17a/1.23c/2.00c)
 * interface: dos_date = the DOS date word (bits 9-14 year-1980, 5-8 month, 0-4 day) [in];
 *            dos_time = the DOS time word (bits 11-15 hour, 5-10 minute) [in]; fat_attr = the
 *            FAT attribute byte (low nibble kept) [in]; returns the packed 4-byte catalogue stamp
 *            (1.17a layout). */
static u32 pack_113b_stamp(u16 dos_date, u16 dos_time, u8 fat_attr) {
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
static void unpack_113b_stamp(u32 stamp, u16 *date_out, u16 *time_out) {
    u16 d = 0, t = 0;
    d |= (u16)(((stamp >> 4)  & 0x3f) << 9);  /* year -> DATE bits 9..14 */
    d |= (u16)(((stamp >> 10) & 0x0f) << 5);  /* month -> DATE bits 5..8 */
    d |= (u16)(((stamp >> 14) & 0x1f)      );  /* day -> DATE bits 0..4 */
    t |= (u16)(((stamp >> 19) & 0x1f) << 11); /* hour -> TIME bits 11..15 */
    t |= (u16)(((stamp >> 24) & 0x3f) << 5);  /* minute -> TIME bits 5..10 */
    *date_out = d;
    *time_out = t;
}

/* cat_len is ONE header byte and record_len = len(name)+9 >= 10, so 255/10 = 25
 * records is the structural maximum; 28 leaves headroom for a malformed
 * catalogue without silently truncating the walk. */

#define ACB_MIN_REC_LEN 9u

struct acb_rec {
    const char *sub;    /* FIELD 0: accumulated sub-directory path, "" at top */
    const char *name;   /* NUL-terminated, points into the decoded catalogue */
    u32 size;           /* 3-byte LE member size */
    u32 stamp;          /* 4-byte LE packed 1.23c stamp */
};

/* -- b: compress ----------------------------------------------------------- */
#define ACB_MIN_SIZE 257u

#define ACB_SCAN_MAX_RECS      4096u
#define ACB_SCAN_MAX_SIZE      67108864u

#define ACB_SCAN_PREFIX_MAX    1804u
#define ACB_SCAN_ATTR_BASE     0x27u
#define ACB_SCAN_STAMP_BYTES   4
#define ACB_SCAN_PACK_STAMP(d,t,a) pack_113b_stamp((d),(t),(a))
/* the FindFirst search attribute the key selected: 0x27 | (0x10 for
 * `b`, 0 for `bf`) on this rung -- see the transcription block. */
static u32 acb_scan_attr = 0;
#define ACB_NOTHING_EOL  "\r\r\n"
#define ACB_TOO_SMALL_FMT "\r\r\nThe file(s) is (are) too small.\r\r\n\r\r\nYou don't need compress.\r\r\n\r\r\n"
/* -- scanner state (transcription block above) ---------------------------- */
struct acb_scan_rec {
    char path0[ACB_SCAN_PREFIX_MAX]; /* FIELD 0 = the native's strdup(arg2): */
                       /* the ACCUMULATED SUBDIRECTORY path, "" at the top */
                       /* level. It is NOT a mask; it carries the prefix the */
                       /* walk has accumulated so far. */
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

/* DOS wildcard match for the FindFirst TEMPLATE the scanner was handed -- the
 * walk's arg1.  The template is NOT always "" or "*.*": the top level of
 * `b <archive> <mask>` passes the CLI mask itself as
 * arg1 (the has_mask arm, acb.c:1505), and the native hands that mask to INT
 * 21h/4Eh UNCHANGED, so the matching is the DOS KERNEL's -- measured natively
 * for THIS rung (guest QEMU+FreeDOS, the same kernel measured for
 * 1.17a): `*.BIN` ADMITS every file whose extension is exactly "BIN" (8.3,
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

/* ---- the block above USES this port's own comparator, which is
 * defined below it, so a forward declaration is required here. ---- */
static int acb_cat_cmp(const void *pa, const void *pb);

/* ---- the NATIVE quicksort, transcribed from port/v200c_acb/acb.c ----
 * libc qsort is a STABLE merge sort; the native's is not (it stops the scan on the
 * first zero compare, threshold 7, median-of-three).  On the pinned MASK oracle 20 of
 * 23 records share a key (.BIN, 64 B, one stamp), so libc and the native disagree
 * completely in the resulting order.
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
  /* the entry lists are DYNAMIC. The native caps RECORDS at the
     * rung's limit; capping the number of DIRECTORY ENTRIES read at
     * the same number would, in a flat directory of >2048 files, read the first 2048
     * entries (2046 files + `.` + `..`), never reach the record limit, and print
     * no message at all -- while the native aborts the walk and warns.  Read every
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
                     * still stops the recursion (the native unwinds), but cmd_b_dir no
                     * longer treats it as an abort. */
                    printf("Too many files.\r\r\nCompress only %u files.\r\r\n",
                           (unsigned)ACB_SCAN_MAX_RECS);
                    rc = 1;
                    break;
                }
                if (isdir) {
          /* bound the sub-directory list -- with the entry
                     * cap gone a level can hand us more entries than the native's own
                     * fixed array could hold (the native's list is an unchecked frame
                     * buffer, 13 bytes per entry; beyond it is native UB).  This bound
                     * equals the record cap, so it moves no reachable case. */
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

        /* No console line belongs here: printing the FindFirst
         * template once per descent (`\*.*` per sub-directory, for the "*.*"
         * the recursion passes down) is not what the native does -- the native
         * statement beside this block is a BUFFER APPEND, not an output
         * routine, and prints nothing: MEASURED on all eight ranks over a
     * two-descent nested `*.*` walk (the native `*.*` walk captures
         * carry ZERO backslashes). */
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
/* helper: does this argument carry a DOS wildcard? A name containing
 * neither * nor ? is a literal file; anything else is the mask form the native walks.
 * Defined above cmd_b_dir because cmd_b_dir calls it, and cmd_b_dir precedes cmd_b. */
/* role: (unlisted) cli scanner - does an argument carry a DOS wildcard (* or ?)
 * interface: arg = an argument word [in]; returns 1 when it contains '*' or '?'. */
static int has_mask(const char *arg) {
    return arg && (strchr(arg, '*') != NULL || strchr(arg, '?') != NULL);
}

/* role: (unlisted) cli b - add one argument of a MULTI-ARGV compress to the scan state: a mask,
 *            a directory, or one plain file [in]; returns 1 when a record limit was hit
 *            (the native's warning, not an abort).  The native composes EVERY
 *            argument of `b arc a1 a2 ...` into ONE archive (the 1.23c multi cells
 *      M2/M4/M5 and the ORDER cells O1..O3 - the 1.23c multi-archive notes
 *            sec.5: the record order is the native's extension-group-then-ascending-size
 *            rule, not the command line, so this helper only COLLECTS, and
 *            acb_scan_build_text's qsort places the records).  A plain file adds exactly
 *            one record (the native's FindFirst on a literal name); a name that exists on
 *            neither side adds none. */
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
        /* the directory form: same guards as cmd_b_dir; in multi-argv mode a
         * refused directory yields NO records for that argument instead of
         * aborting the whole composition (no committed oracle exercises this
         * in multi form -- the single-arg path keeps its own messages). */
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
     * contributes no record (unmeasured: no committed multi cell passes an
     * absent name). */
    return 0;
}

/* role: (unlisted) cli b on several arguments - the native composes every filespec of
 *            `b arc a1 a2 ...` into ONE archive (handing only argv[3] to cmd_b
 *            leaves the committed 1.23c multi cells M2/M4/M5 and the
 *            order cells O1..O3 undriveable from the CLI).  Collection goes
 *            through acb_scan_add_arg (mask, dir or one record per argument);
 *            placement is the native's extension-then-size qsort in
 *            acb_scan_build_text; the console line echoes the ARGUMENTS in command
 *            order (the native's echo is the command line, the record order is not -
 *            O1/O3).  The context layer is NOT carried on the multi path, as on
 *            cmd_b_dir: the native's context behaviour on a multi-member walk was
 *            never captured, so it is not guessed.  Returns 1 when an archive was
 *            written. */
static int cmd_b_multi(const char *arch_out, char **args, int nargs, u32 fmt) {
    u32 text_len = 0, cat_len = 0;
    u8 *text;

    acb123_gate_select(fmt);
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
        printf("Compress ( %s ) :\r\r\n", acb123_mode_word(fmt));
        printf("%s  Data size= %-10u\r\r\n", echo, text_len);

        u32 plen;
        u8 *payload = acb123_core_encode_stream_at(text, text_len, 0, &plen);
        if (!payload) { free(text); printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
        u8 *arch = malloc(3 + plen);
        arch[0] = (u8)cat_len;
        arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));
        arch[2] = (u8)(fmt << 3);
        memcpy(arch + 3, payload, plen);
        int rc = dump(arch_out, arch, 3 + plen);
        free(arch); free(text); free(payload);
        if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
        u32 dsize = text_len;
    /* the native multi-arg tail is the SAME 12-space pad
         * as the single-file path - the committed M2/M4/M5 and O1..O3 logc
         * oracles all end `sec.` + 12 spaces, and so does the mask-path M3.LOG. */
        printf("Code size= %u  Ratio = %u%%  Time = %u sec.            \r\r\n",
               plen, dsize ? (int)((plen + 2u) * 100u / dsize) : 0,
               (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
        return rc;
    }
}

/* role: (unlisted) cli b on a directory - walk, sort, build text, encode and write the archive
 * interface: arch_out = the archive path to write [in]; file_in = the directory or wildcard to compress
 *            [in]; fmt_ = the selected format code (FAST / NORMAL / MAX) [in]; returns 0 on success and on
 *            the native soft refusals ("Nothing do" when the walk yields no record, "too small" when the
 *            text is <= 256 B), 1 when the archive could not be written ("Disk full!"), otherwise the
 *            encoder's code.  Keeps the trailing underscore: the body declares a local `fmt` of its own. */
static int cmd_b_dir(const char *arch_out, const char *file_in, u32 fmt_) {
    u32 text_len = 0, cat_len = 0;
    u32 fmt = fmt_;

    u8 *text;
    acb_scan_reset();

     /* the walk takes DIRECTORY and TEMPLATE separately -- that is how v123c
       * calls it, and how the native's own FindFirst/FindNext is shaped.  One
       * string in the directory slot would stat() the template as a directory, so the
       * walk returns without a record and the port prints the native `Nothing do`. */
      const char *dir_in = file_in, *tmpl = "", *prefix = "";
      char dirbuf[ACB_SCAN_PREFIX_MAX];
      if (has_mask(file_in)) {
     /* the argument splits at its LAST separator, as DOS
           * FindFirst does -- the text before it is the DIRECTORY the search runs
           * in, the text after it is the pattern.  MEASURED on this rank's own
      * native 1.23c forms capture:
           * `A\*.TXT` walks A, `C:\CORPUS\*.*` is the SAME archive as `*.*` from
           * inside.  All leave the walk start prefix "".  Passing dir_in
           * "." with the WHOLE argument as the template cannot be matched by
           * acb_dos_match and yields `Nothing do`. */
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
           * 123c_DIRARG_* (ABS/SUB/DOT), the same rule as v108b/v200c. */
          const char *base = base_of(file_in);
     /* a TRAILING separator leaves the last component empty --
           * the DOS filespec has an empty pattern, FindFirst finds nothing, and the
           * native prints `Nothing do` (13 B) and writes NO archive.  MEASURED
           * byte-identically on every rank (the native FORMS/DIR forms captures,
           * md5 c327d5c5...). */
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
    printf("Compress ( %s ) :\r\r\n", acb123_mode_word(fmt));
    printf("%s  Data size= %-10u\r\r\n", file_in, text_len);
    u32 plen; u8 *payload = acb123_core_encode_stream_at(text, text_len, 0, &plen);
    u8 *arch = malloc(3 + plen);
    arch[0] = (u8)cat_len;

        arch[1] = (u8)(0x80u | ((cat_len >> 8) & 0x7fu));;
        arch[2] = (u8)(fmt << 3);
    memcpy(arch + 3, payload, plen);
    int rc = dump(arch_out, arch, 3 + plen);
    free(arch); free(text); free(payload);
    if (rc) { printf("Disk full!\r\r\nProcess aborted\r\r\n"); return 1; }
    u32 dsize = text_len;
  /* measured against the mask-path oracle - the native `c` capture
     * (`b ... C:\CORPUS\RSRC*.BIN`, driven through THIS path)
     * ends `sec.` + 12 spaces, the same pad as every other 1.23c logc line
     * (ABN/ABN..M2..O3 all 12).  No committed gate byte-compares the
     * mask/dir compress console, so the pad moves no archive byte, only the
     * console tail. */
    printf("Code size= %u  Ratio = %u%%  Time = %u sec.            \r\r\n",
           plen, dsize ? (int)((plen + 2u) * 100u / dsize) : 0,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));
    return rc;
}

/* role: (unlisted) cli b - compress one file (or dispatch a directory/mask to cmd_b_dir)
 * interface: arch_out = the archive path to write [in]; file_in = the file or mask to compress
 *            [in]; tier = the selected ladder tier (ACB_LADDER_NONE/FAST/MAX) [in]; returns 0 on
 *            success, non-zero on failure.
 *
 * The CLI seam.  When argv[2] carried a `"` (g123_ctx_path != NULL) the pack
 * runs as a TRAINABLE-CHANNEL session: the context container named after the quote
 * is read, its first four bytes become the archive's 4-byte tag, and the container
 * is renewed at the end.  The native's three cells are reproduced byte for byte:
 *   context file ABSENT   to plain archive (byte 1 bit 7 SET, 3-byte header), the
 *                            container is still CREATED (capture cell C6);
 *   context file present  to byte 1 bit 7 CLEAR + the tag = its first 4 bytes,
 *                            but the encoder is NOT primed (the container's stamp
 *                            does not check out), so the payload equals the plain
 *                            one (capture cell C1);
 *   a valid container     to the same 7-byte header AND a primed, chained session
 *                            (capture cell C2 -- 16 B total).
 * NAMED LIMITS.  The directory/mask path (cmd_b_dir) does not carry the context
 * layer: the native's behaviour for a context on a multi-member walk was never
 * captured, so it is not guessed.  A context file shorter than 4 bytes is not in
 * the capture either; the tag is then zero-padded. */
static int cmd_b(const char *arch_out, const char *file_in, u32 tier) {
  /* the CATALOGUE NAME is the DOS 8.3 name, and DOS
     * UPPER-CASES it -- the same rule the directory-walk path below already
   * applies. Storing `base_of(argv)`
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

    acb123_gate_select(tier);
    /* ---- the directory scanner (transcription block above) --------------
     * A plain file keeps the single-file path below UNCHANGED, so nothing
     * about the 66 committed single-file archives can move. */
    {{
        struct stat sdir;
        if (has_mask(file_in))
            return cmd_b_dir(arch_out, file_in, tier);
        if (stat(file_in, &sdir) == 0 && S_ISDIR(sdir.st_mode))
            return cmd_b_dir(arch_out, file_in, tier);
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

    u32 cat_len = (u32)(nlen + 9);
    u32 text_len = cat_len + (u32)flen;

    /* Get DOS date/time from file mtime */
    struct stat st;
    u16 dos_d = 0, dos_t = 0;
    if (stat(file_in, &st) == 0) {
        mtime_to_dos(&st, &dos_d, &dos_t);
    }
    u32 stamp = pack_113b_stamp(dos_d, dos_t, ACB_STAMP_ATTR_NORMAL);

    u8 *text = malloc(text_len);
    text[0] = 0x00;
    memcpy(text + 1, name, nlen);
    text[nlen + 1] = 0x00;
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

    /* ---- the CLI seam: the context layer, ONLY when a context name was given --
     * The native branches on the NAME, not on the file: `0x82a3 cmp dword
     * [0xd7b8],0 / 0x82aa je 0x82c0` skips the container reader and runs the
     * ordinary fresh init, which is exactly the path the eight rungs' byte gates
     * already cover.  So the no-context case below is the same code, byte for byte.
     * With a name, `acb123_ctx_start(1)` opens an ENC renewal session (fresh model,
     * direction = encode) and the container is slurped: the 4-byte header tag is
     * the file's first four bytes (the native's read at 0x5867 into 0xd6f0, a
     * SUCCESSFUL read of any length -> [0xd6e8] != 0 -> bit 7 clear at 0x48f2),
     * and acb123_ctx_load() is the reader 0x7bb0 whose non-zero return is what
     * skips the fresh init (0x82b8 or eax,eax / 0x82ba jne 0x8530).  The two
     * answers are independent, which is what makes cell C1 possible: a file that
     * is there but is not a container still yields the tag, yet no priming. */
    int ctx_file_present = 0, ctx_primed = 0;
    u8 tag[4] = { 0, 0, 0, 0 };
    if (g123_ctx_path) {
        u32 contlen = 0;
        u8 *cont = slurp(g123_ctx_path, &contlen);
        acb123_ctx_start(1);
        if (cont) {
            u32 i;
            ctx_file_present = 1;
            for (i = 0; i < 4u; i++) tag[i] = (i < contlen) ? cont[i] : 0;
            ctx_primed = acb123_ctx_load(cont, contlen);
            free(cont);
        }
    }

    clock_t c0 = clock();
    banner();

    printf("Compress ( %s ) :\r\r\n", acb123_mode_word(tier));
    printf("%s  Data size= %-10u\r\r\n", file_in, text_len);

    /* encode = ONE driver call over the whole model text (or the context
     * session, which is the same call with the carried model in place). */
    u32 plen; u8 *payload;
    if (g123_ctx_path) {
        if (ctx_primed) {
            /* the chained ENC path: adopt the container's window and cells, stage
             * the member where the encoder reads it from, then run the session
             * with the init skipped -- the native's 0x80c4.. / 0x806d / 0x8092.
             * The second argument is the reader's MARGIN flag (a first pass has
             * [0xc428]==0 and takes the extra 0x100): the packer has already parsed
             * a catalogue (0x4bc9 sets the flag), so no margin is taken -- see
             * acb123_ctx_carry for the derivation and the measurement. */
            acb123_ctx_carry(text_len, 0);
            if (!acb123_ctx_place_member(text, text_len)) {
                fprintf(stderr, "context: the member does not fit the window\n");
                free(text);
                return 1;
            }
            payload = acb123_ctx_member(1, text, text_len, text_len, 1, &plen);
        } else {
            /* the container did not check out: the FULL init runs, so this session
             * is the plain one -- C1's payload is P0's payload. */
            payload = acb123_ctx_member(1, text, text_len, text_len, 0, &plen);
        }
        if (!payload) { free(text); return 1; }
    } else {
        payload = acb123_core_encode_stream_at(text, text_len, 0, &plen);
    }

    /* the header: 3 bytes with byte 1 bit 7 SET, or 7 bytes with bit 7 CLEAR and
     * the 4-byte tag -- the native's `0x48f2 cmp [0xd6e8],0 / 0x48fb or byte
     * [ebp-3],0x80` then `0x4937 ... / 0x4940..0x4951 write(handle,[0xd6f0],4)`. */
    u32 hdr = ctx_file_present ? 7u : 3u;
    u8 *arch = malloc(hdr + plen);

    arch[0] = (u8)cat_len;
    arch[1] = (u8)(((cat_len >> 8) & 0x7fu) | (ctx_file_present ? 0x00u : 0x80u));

    arch[2] = (u8)(tier << 3);
    if (ctx_file_present) { arch[3] = tag[0]; arch[4] = tag[1]; arch[5] = tag[2]; arch[6] = tag[3]; }
    memcpy(arch + hdr, payload, plen);
    int rc = dump(arch_out, arch, hdr + plen);
    free(arch); free(text);
    if (rc) {
        printf("Disk full!\r\r\nProcess aborted\r\r\n");
        return 1;
    }

    u32 dsize = text_len;
    /* Ratio: 11/12 refs fit trunc((plen+2)*100/dsize) - the +2 is a coder
     * flush-word the real counts in the ratio (refs: ABN 56->0%, REPSRC51
     * 318->60%, TEXT_EN 8774->35%). B257 (expanding, 287/274) ref shows 109%
     * vs our 105 - unresolved, see the driver disassembly (Approach B). */
    printf("Code size= %u  Ratio = %u%%  Time = %u sec.            \r\r\n",
           plen, dsize ? (int)((plen + 2u) * 100u / dsize) : 0,
           (unsigned)((clock() - c0) / CLOCKS_PER_SEC));

    /* the RENEWAL, after the ratio line -- the capture's pack transcript is
     *   Code size= 57  Ratio = 0%  Time = 1 sec.
     *   Context is saved.
     * The native's site is `0x876d cmp dword [0xd7b8],0 / 0x8774 je 0x877b /
     * 0x8776 call 0x776b`, keyed on the NAME and not on the file: a context name
     * whose file is absent is CREATED (the writer's own int 21h AH=3Ch), which is
     * the capture's C6 cell.  A Read_Only container suppresses it silently. */
    if (g123_ctx_path) acb123_ctx_renew_file(g123_ctx_path);
    return rc;
}

/* -- l: list --------------------------------------------------------------- */

/* =========================================================================
 * The READING verbs' context prologue (v123c only)
 *
 * WHAT IT IS.  The part of a context read that precedes BOTH sessions, shared by
 * `r` and `l` and measured as a sequence, not inferred: the notice line, the
 * banner on the `r` shape only, the context file, and the 4-byte tag equality.
 * It prints the native's own refusal and returns 0 when the tag differs, so the
 * caller never has to decide what the console shows.
 *
 * THE ORDER IS THE MEASUREMENT.  The captures all begin
 * "This archive was created with using associative model (context)." and put the
 * banner AFTER it -- OK, RD, MIS and the other `r` cells -- while LST (`l`) has
 * the notice and NO banner at all.  The disassembly agrees and names the site:
 *   0x52d9  push 0xc671 / call 0xa6fc   ; the notice (DS:0xc671), printed BEFORE
 *                                       ;   the banner, and only when a context
 *                                       ;   was supplied (0x52a2/0x52ab abort first)
 *   0x5d6c..0x5d89                      ; the `r` banner loop (0xa3f0..0xa46d)
 *   0x5da5..0x5e07                      ; `r`: open [0xd7b8] (0x3502), read 4 bytes
 *                                       ;   into 0xd6f4 (0x351b), close (0x3555)
 *   0x638d..0x63cf                      ; `l`: the same open/read/close, WITHOUT the
 *                                       ;   banner -- which is why LST has none
 *   0x4354  cmp eax,[0xd6f4] / 0x435a je ; the tag equality (see acb123_ctx_tag)
 *   0x435c  push 0xc514 / 0xa6fc         ; the Invalid pair, then 0x4532 exits
 *
 * NAMED LIMITS -- all UNMEASURED, and none of them is exercised by the capture:
 *   (a) a context file that cannot be opened at all (every captured context step
 *       supplies an existing file): a stderr marker, no native line claimed;
 *   (b) a context shorter than the 4 bytes the tag needs, or an archive shorter
 *       than the 7 the tag sits in: the same treatment (the native's read(4)
 *       would short-read, which is a DIFFERENT site, 0x63b2/0x5dbd);
 *   (c) where the version gate (`l`/`r`'s `arch[2] >> 3`) sits relative to the
 *       notice on a context archive: the callers keep the plain path's order.
 * None of (a)..(c) is reachable from the corpus, and each is loud on stderr. */
static int ctx_read_begin(const u8 *arch, u32 alen, int list_mode,
                          u8 **cont_out, u32 *contlen_out) {
    u32 atag, ctag, clen = 0;
    u8 *cont;

    *cont_out = NULL; *contlen_out = 0;
    ctx_notice();                       /* 0x52d9: before the banner, always here */
    if (!list_mode) banner();           /* the `r` shape only (0x5d6c..0x5d89) */

    cont = slurp(g123_ctx_path, &clen);
    if (!cont) {                        /* limit (a): unmeasured */
        fprintf(stderr, "acb123: cannot read the context file %s -- UNMEASURED path; "
                        "no native line is claimed for it\n", g123_ctx_path);
        return 0;
    }
    if (clen < 4u || !acb123_ctx_tag(arch, alen, &atag)) {   /* limit (b): unmeasured */
        fprintf(stderr, "acb123: the context has %u byte(s) or the archive has %u -- "
                        "too short for the 4-byte tag check at archive offset 3 -- "
                        "UNMEASURED path; no native line is claimed for it\n",
                (unsigned)clen, (unsigned)alen);
        free(cont);
        return 0;
    }
    ctag = (u32)cont[0] | ((u32)cont[1] << 8)
         | ((u32)cont[2] << 16) | ((u32)cont[3] << 24);
    if (atag != ctag) {                 /* 0x4354 cmp / 0x435c the Invalid pair */
        ctx_invalid();
        free(cont);
        return 0;
    }
    *cont_out = cont; *contlen_out = clen;
    return 1;
}

/* role: (unlisted) cli l - list the archive's 1.23c catalogue members (version gate + header trio + rows + total)
 * interface: arch_in = archive path [in]; returns 1 on success; prints the catalogue record
 *            names. */
static int cmd_l(const char *arch_in) {
    u32 alen; u8 *arch = slurp(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();
        return 1;
    }
    /* The context-mode entry.  Two situations share this line and
     * the native separates them by the CONTEXT NAME, not by the file (0x52a2):
     *   no context name -> the read-only refusal pair, unchanged (the capture's NOCTX);
     *   a context name  -> the notice + the tag check + the CATALOGUE session, below. */
    int ctx_mode = acb123_needs_context(arch);
    if (ctx_mode && !g123_ctx_path) {
        context_required();
        free(arch);
        return 1;
    }
    u32 packed_geometry = ((u32)(arch[2] & 7u) << 15) |
                          ((u32)(arch[1] & 0x7fu) << 8) | (u32)arch[0];
    u32 cat_len = packed_geometry & 32767;

    const u8 *payload = arch + 3; u32 plen = alen - 3;
    /* THE VERSION GATE IS ON THE `l` PATH TOO.  MEASURED on the live 1.23a native:
     * `l` of a 1.13b archive (fmt 13) prints "For decompressing use ACB 1.13." and
     * aborts, while `l` of archives this same native wrote with B (fmt 23) and u
     * (fmt 25) prints a full listing.  So `l` accepts |minor - 24| <= 1 too, and the
     * accepted code selects the trio.  The message carries the FOUND code.
     * NOTE (the CLI prologue): where this gate sits relative to the notice on a CONTEXT
     * archive is UNMEASURED -- every captured cell carries fmt 24 -- so the order
     * below is the plain path's, and no claim is made about the other order. */
    u32 ver_l = (u32)(arch[2] >> 3) & 0xFFu;
    if (ver_l < 23u || ver_l > 25u) {
        printf("For decompressing use ACB 1.%02d.\r\r\n", ver_l);
        printf("Process aborted\r\r\n");
        free(arch);
        return 1;
    }
    acb123_gate_select(ver_l);

    u32 n1;
    u8 *cat;
    u8 *cont = NULL; u32 contlen = 0;

    if (!ctx_mode) {
        acb123_core_reset_first_call();
        cat = acb123_core_decode_stream_at(payload, plen, packed_geometry, 0, &n1);
    } else {
        /* ---- `l` with a context -- the native's ONE session, its
         * argument = the catalogue length (0x5fb7 push 0 / call 0x50df -> [0xd7a8],
         * carried into the single 0x63d6 call 0x8252), i.e. a FIRST pass: [0xc428]
         * stays 0 for the whole run, which is why the capture's LST prints no
         * " Data size=", no " Time" and renews nothing -- 0x8259, 0x86ec, 0x8741 and
         * 0x8764 are ALL gated on that one flag.  The catalogue is the session's own
         * first cat_len bytes.
         * MEASURED (docs/CTX_CONTAINER.md sec.8.5, container + payload + cat_len):
         *   C2.ACB `10 00 c0` + R1.CTX -> cat_len 16, first 16 bytes
         *     `00 41 42 4e 2e 54 58 54 00 c9 19 00 18 51 16 00` == the record's
         *     own prefix; C3.ACB `11 00 c0` + R2.CTX -> cat_len 17, likewise.
         * A container the reader refuses takes the native's FRESH fallback
         * (0x82c0..0x852f) with the payload at offset 7 -- the capture's C1, whose
         * "not a container" file still yields the header's tag and a plain decode. */
        if (!ctx_read_begin(arch, alen, 1 /* list: no banner */, &cont, &contlen))
            { free(arch); return 1; }
        if (acb123_ctx_load(cont, contlen)) {
            acb123_ctx_carry(cat_len, 1 /* first pass: the reader's 0x8021 margin */);
            cat = acb123_ctx_member(0, arch + 7, alen - 7u, cat_len, 1, &n1);
        } else {
            acb123_core_reset_first_call();
            cat = acb123_core_decode_stream_at(arch + 7, alen - 7u, cat_len, 0, &n1);
        }
        if (!cat) {
            fprintf(stderr, "context: the listing session restored nothing\n");
            free(cont); free(arch); return 1;
        }
    }

    if (n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }

    u32 pos = 0;
    u32 total_size = 0;
    u32 nfiles = 0;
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
        u32 stamp = ((u32)cat[pos + name_off + nlen + 4])
                  | ((u32)cat[pos + name_off + nlen + 5] <<  8)
                  | ((u32)cat[pos + name_off + nlen + 6] << 16)
                  | ((u32)cat[pos + name_off + nlen + 7] << 24);
        u16 dos_date, dos_time;
        unpack_113b_stamp(stamp, &dos_date, &dos_time);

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
        nfiles++;
        pos += rec_len;
    }
    /* 1.23c's footer carries a FILE COUNT, which 1.13b and 1.17a do not:
     *   "Total ... 7168 bytes ( 3 file(s) )"   (native listing, 3 records)
     *   "Total ... 53278 bytes ( 2 file(s) )"  (native listing, 2 records)
     *   "Total ... 32083 bytes ( 4 file(s) )"  (native listing, 4 records)
     * The count is the record count, so a single-record corpus cannot falsify it:
     * a 1-row listing prints "( 1 file(s) )", never an empty count. */
    printf("\r\r\nTotal ... %u bytes ( %u file(s) )\r\r\n", total_size, nfiles);
    free(cont);
    free(arch);
    return 0;
}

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

/* role: (unlisted) cli r - restore every catalogue member into outdir (1.23c version gate + stamp mtime)
 * interface: arch_in = archive path [in]; outdir = restore directory [in]; returns 1 on
 *            success; every catalogue member is written into outdir. */
static int cmd_r(const char *arch_in, const char *outdir) {
    char disp[1024];
    strip_ext(disp, sizeof disp, arch_in);
    acb_mkpath(outdir);
    u32 alen; u8 *arch = slurp(arch_in, &alen);
    if (!arch || alen < 3) {
        if (arch) free(arch);
        archive_error();
        return 1;
    }
    /* The context-mode entry -- same split as cmd_l: no context
     * name keeps the read-only refusal pair (the capture's NOCTX), a context name
     * takes the notice + banner + tag check + the TWO sessions below.  The
     * refusal matters here: with byte 1 bit 7 clear the 4-byte
     * tag would be read as header/catalogue and the shape would no longer close. */
    int ctx_mode = acb123_needs_context(arch);
    if (ctx_mode && !g123_ctx_path) {
        context_required();
        free(arch);
        return 1;
    }
    u32 packed_geometry = ((u32)(arch[2] & 7u) << 15) |
                          ((u32)(arch[1] & 0x7fu) << 8) | (u32)arch[0];
    u32 cat_len = packed_geometry & 32767;

    const u8 *payload = arch + 3; u32 plen = alen - 3;

    u32 ver = (u32)(arch[2] >> 3) & 0xFFu;
    if (ver < 23u || ver > 25u) {
        printf("For decompressing use ACB 1.%02d.\r\r\n", ver);
        printf("Process aborted\r\r\n");
        free(arch);
        return 1;
    }
    acb123_gate_select(ver);

    u32 n1;
    u8 *cat;
    u8 *cont = NULL; u32 contlen = 0;

    if (!ctx_mode) {
        acb123_core_reset_first_call();
        cat = acb123_core_decode_stream_at(payload, plen, packed_geometry, 0, &n1);
    } else {
        /* ---- `r` with a context -- the native's TWO sessions and
         * the reason there are two (0x5e38 and 0x5ee6, both `call 0x8252`):
         *   call 1 (0x5e38, V = the catalogue length from 0x5d2f push 0 / call
         *   0x50df) is a FIRST pass -- [0xc428] is 0 (zeroed at 0x5d66), so the
         *   reader takes its 0x100 margin and the session STOPS after cat_len
         *   bytes: the catalogue, which is what the 0x5e74 second `0x50df(1)` then
         *   sums into data_size.  It prints nothing (0x8259 is gated on the flag)
         *   and does not renew (0x8764 likewise);
         *   call 2 (0x5ee6, argument = data_size) is a NORMAL pass -- the flag is
         *   1 by then -- and restores the whole record; it prints " Data size="
         *   and renews.
         * MEASURED (docs/CTX_CONTAINER.md sec.8.5): container R1.CTX + C2.ACB's payload
         * with cat_len 16 gives the catalogue `00 41 42 4e 2e 54 58 54 00 c9 19 00
         * 18 51 16 00`; R2.CTX + C3.ACB's payload with cat_len 17 likewise; and
         * with data_size 6617 / 6618 the record is restored byte-exactly.  A
         * container the reader refuses takes the FRESH fallback with the payload at
         * offset 7 -- the capture's C1 (`b C1.ACB"RAW.Z ABN.TXT`), whose 6605-byte
         * "not a container" file still yields the tag `5a51584a` and whose decode
         * is the plain walk. */
        if (!ctx_read_begin(arch, alen, 0 /* the `r` shape: notice, then banner */,
                            &cont, &contlen))
            { free(arch); return 1; }
        if (acb123_ctx_load(cont, contlen)) {
            acb123_ctx_carry(cat_len, 1 /* call 1 is a first pass */);
            cat = acb123_ctx_member(0, arch + 7, alen - 7u, cat_len, 1, &n1);
        } else {
            acb123_core_reset_first_call();
            cat = acb123_core_decode_stream_at(arch + 7, alen - 7u, cat_len, 0, &n1);
        }
        if (!cat) {
            fprintf(stderr, "context: the catalogue session restored nothing\n");
            free(cont); free(arch); return 1;
        }
    }
    if (n1 < cat_len) {
        free(cont); free(arch); archive_error(); return 1;
    }

    u32 rec_max = cat_len / ACB_MIN_REC_LEN + 1u;
    struct acb_rec *rec = (struct acb_rec *)malloc((size_t)rec_max * sizeof *rec);
    if (!rec) { free(cat); archive_error(); free(cont); free(arch); return 1; }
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
        if (nrec >= rec_max) { shape_err = 1; break; }
        const u8 *r = cat + pos + mlen + nlen + 2;
        rec[nrec].sub   = fmask;
        rec[nrec].name  = nm;
        rec[nrec].size  = (u32)r[0] | ((u32)r[1] << 8) | ((u32)r[2] << 16);
        /* One packed LE32 stamp (nlen+5..n+8), same 1.13b layout as 1.17a/2.00c.
         * Seconds are not in it, so the port supplies none. */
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
        free(rec);
        free(cat); free(cont); free(arch); return 1;
    }

    /* The native's "Data size" is cat_len + the SUM of every member's size -
     * NOT cat_len + the first member's size.  For one record the two are the
     * same number, so the single-record 22/22 gate cannot see the
     * difference; on the native M2 (3 records) the native log says 7231,
     * not 1087 (cat_len + the first member's size). */
    u32 data_size = cat_len + sum_sizes;

    clock_t c0 = clock();
    if (!ctx_mode) banner();    /* the context path printed it in ctx_read_begin (0x5d6c
                                 * sits BEFORE the context block 0x5da5, and the
                                 * capture's OK/MIS/RD all show notice then banner) */

    printf("Decompress ( %s ) :  %s\r\r\n", acb123_mode_word(ver), disp);
    printf(" Data size= %-10u\r\r\n", data_size);

    /* Two-call decode: first call decodes catalog (over-decode, sets flag_504=1),
     * second call decodes full model text (data_size) with flag_504=1. */
    u32 n2;
    u8 *txt;
    if (!ctx_mode) {
        u32 cat1_n;
        acb123_core_reset_first_call();
        u8 *cat1 = acb123_core_decode_stream_at(payload, plen, cat_len, 0, &cat1_n);
        u32 off2 = 0;
        /* 1.23c runs ONE engine decode per member, so every port decode call must
         * start from the fresh-process state (see acb123_core_reset_first_call):
         * the data decode below is a new call and needs its own reset. */
        acb123_core_reset_first_call();
        txt = acb123_core_decode_stream_at(payload, plen, data_size, off2, &n2);
        (void)cat1;
        free(cat1);
    } else if (acb123_ctx_load(cont, contlen)) {
        /* the native's SECOND reader pass (0x82b0, reached again inside 0x8252) and
         * call 2: re-reading the SAME container restores the container's own model
         * region while call 1's cat_len bytes -- the record's true prefix -- stay in
         * place, exactly as the native leaves them.  data_size is a NORMAL pass
         * ([0xc428] != 0), so no reader margin. */
        acb123_ctx_carry(data_size, 0);
        txt = acb123_ctx_member(0, arch + 7, alen - 7u, data_size, 1, &n2);
    } else {
        /* the context is NOT a container (the capture's C1: a 6605-byte file that
         * passes the 4-byte tag check but fails 0x7bdc..0x7fea).  The native's reader
         * then takes its FRESH fallback (0x82c0..0x852f) on BOTH passes -- no model is
         * installed, and the session decodes `arg` bytes straight out of the archive
         * payload at offset 7.  This is the plain path's data decode (a fresh
         * first-call window), so it is written the same way; the first half has
         * already done the catalogue pass, and reset_first_call() makes this second
         * pass independent of it, exactly as the plain path's pair of resets does. */
        acb123_core_reset_first_call();
        txt = acb123_core_decode_stream_at(arch + 7, alen - 7u, data_size, 0, &n2);
    }
    if (!txt || n2 < data_size) {
        fprintf(stderr, "data decode short %u<%u\n", n2, data_size);
        free(txt); free(rec); free(cat); free(cont); free(arch); return 1;
    }

    /* Slice the payload per record, in RECORD ORDER, starting at cat_len - not
     * at the first record's length H = len(name)+9.  Starting at H on the
     * native M2 (cat_len 63, H 21) would write the last 42 catalogue bytes
     * followed by the first 982 payload bytes.  Guarded: the decode returns
     * exactly data_size bytes, so a catalogue whose sizes overrun the payload
     * is a shape error rather than a read past the buffer. */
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
        /* Restore mtime from this record's own catalog stamp */
        if (rc == 0) {
            u16 cat_date, cat_time;
            unpack_113b_stamp(rec[i].stamp, &cat_date, &cat_time);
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

    free(txt); free(rec); free(cat); free(cont);

    printf(" Time = %u sec.            \r\r\n", (unsigned)((clock() - c0) / CLOCKS_PER_SEC));

    /* the RENEWAL, after the Time line -- the native's 0x8764 site, gated on the
     * "a catalogue has been parsed" flag [0xc428] and keyed on the context NAME
     * [0xd7b8].  In this handler that is exactly the ctx path: call 2 has parsed
     * the catalogue (0x5ee6, and 0x5e74 set the flag), so the reader's window is
     * a normal one and the run renews.  A PLAIN archive prints no line: the
     * native's third message (a context name
     * on a plain archive, DS:0xc7d2) is deliberately UNCLAIMED (see
     * docs/CTX_CONTAINER.md sec.8 item 6), so nothing is claimed about it here.
     * The writer itself suppresses the line on a Read_Only container (the renewal side),
     * which is why the capture's RD cell carries the OK lines MINUS this one. */
    if (ctx_mode) acb123_ctx_renew_file(g123_ctx_path);
    free(arch);
    return rc;
}

/* -- argument glob + argv helpers (cli) ------------------------------------ */

/* Diagnostics for key features this port parses but does not implement.
 * They go to STDERR on purpose: the native prints nothing extra, so putting
 * them on stdout would corrupt every capture comparison.  They exist so a
 * caller can never mistake "the key was understood and the feature ignored"
 * for "the feature worked". */
/* role: (unlisted) cli argv - stderr diagnostics for key features parsed but NOT implemented (f, volumes, password)
 * interface: k = the parsed key record [in]; returns nothing; prints one stderr line per parsed-but-not-done
 *            feature: 'f' (no directory recursion), Kb volumes (multivolume splitting) and the password
 *            (no .acp reader). */
static void warn_key_features(const struct acb_key *k) {
    if (k->no_recurse)
        fprintf(stderr, "acb: key requests 'f' (no directory recursion); this port "
                        "compresses the single named file only -- NOT DONE\n");
    if (k->volume_kb > 0)
        fprintf(stderr, "acb: key requests %ld Kb volumes (native %ld B after the "
                        "<<10); multivolume .00b/.01b splitting is NOT DONE\n",
                k->volume_kb, k->volume_kb * 1024);
    if (k->has_psw && k->psw_len)
        fprintf(stderr, "acb: key carries a %u-byte password; the native uses it "
                        "only for a protected (.acp) archive, and this port has "
                        "no .acp reader -- the password is parsed, not applied\n",
                k->psw_len);
}

/* -- entry point: argv dispatch (cli) -------------------------------------- */
/* role: (unlisted) cli entry - argv dispatch: parse the key, then the B/R/L/C/P/D arm or the help block
 * interface: argc = argument count [in]; argv = argument vector [in]; returns the process
 *            exit code; dispatches the b/r/l arm or the sink. */
int main(int argc, char **argv) {
    /* Inert unless the environment asks for it -- see the block header. */
    { const char *st = getenv("ACB_SELFTEST_CRC");
      if (st && *st == '1') acb123_crc_selftest(); }
    if (argc < 3) {

        acb_help();
        return ACB_SINK_RC;
    }
  /* MEASURED, the native empty-argv captures: a ZERO-LENGTH argv[2]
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
     * `b "" C:\IN2.TXT` still sinking (an empty token that had been DROPPED
     * would make argc 3 and print `Nothing do` instead).
     *
     * Placed BEFORE the `"` split because the split is a no-op on an empty
     * string (the native's split scans from len-1 down to 1). */
    if (argv[2][0] == 0) {
        acb_help();
        return ACB_SINK_RC;
    }

    /* the CLI seam (0x551c): the USAGE-line `archive_name"context_name` form,
     * split out of argv[2] BEFORE the key parse -- the native's single call
     * site, and argv[2] is mutated in place there. */
    ctx_arg_split(argv[2]);

    struct acb_key k;
    if (!acb123_parse_key(argv[1], &k)) {

        acb_help();
        return ACB_SINK_RC;
    }

    char fld = k.verb;
    acb123_core_set_progress(1);

    if (fld == 'B') {
        if (argc < 4) {

            printf("Nothing do\r\r\n");
            return 0;
        }
        warn_key_features(&k);
    /* the TEMPLATE goes to the walk, not the first glob hit. */
        acb_scan_attr = (u32)(k.no_recurse ? 0x27u : 0x37u);
        /* the native composes EVERY filespec of
         * `b arc a1 a2 ...` into ONE archive -- 1.23c multi cells
         * M2/M4/M5 and the order cells O1..O3 all carry two or more
         * args, and the committed M2 archive is undriveable with only
         * argv[3] (the same seam as v117a, 1.17a: `b out f1 f2 f3`
         * must give the native's Data size 7231, not 1045).
         * ONE filespec keeps the single-arg path; two or more take the
         * multi-argv composition
         * (records are placed by the native's extension-then-size
         * qsort, not the command line -- O1/O3). */
        if (argc > 4)
            return cmd_b_multi(argv[2], &argv[3], argc - 3, k.fmt);
        int rc = cmd_b(argv[2], argv[3], k.fmt);
        return rc;
    }
    if (fld == 'R') return cmd_r(argv[2], argc >= 4 ? argv[3] : ".");
    if (fld == 'L') { acb123_core_set_progress(0); return cmd_l(argv[2]); }
    if (fld == 'C') return acb_ep_branches("ACB Correct running...",
        "the Reed-Solomon/CRC .acp container is not transcribed, so the archive "
        "was neither read nor corrected");
    if (fld == 'P') return acb123_cmd_p(argv[2], k.psw, k.psw_len);
    if (fld == 'D') return acb_ep_branches("ACB Deprotect running...",
        "the Reed-Solomon/CRC .acp container is not transcribed, so no .acp was "
        "read and no .acb was written");
    acb_help();
    return ACB_SINK_RC;
}
