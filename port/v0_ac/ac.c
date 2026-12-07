/*
 * AC 1. - the core of "associative coding" by Buyanovsky.
 *
 * Readable native port of the original source from "Monitor" 8/94
 * (restore/materials/rars/AC.C + AC_ASM.ASM). Semantics preserved
 * BIT-EXACT: the 6 AC_ASM.ASM subroutines (Dvc, Dvd, Log2int, Log2ie, GetBit,
 * SetBit, memmove4) are rewritten in C instruction-by-instruction.
 *
 * TWO DATA MODELS (the build switches with the WORD16 macro):
 *   - BY DEFAULT: the 32-bit model (word=unsigned int=32, like wcc386/MSVC
 *     real binary). THIS IS THE CANONICAL BUILD: byte-for-byte identical to the real
 *     32-bit DOS EXE (ow32/AC.EXE) on the whole v0 corpus (the base set AND
 *     its ext extension). IMPORTANT: the canonical build compiles ONLY as a 32-bit
 *     process (-m32, target `ac`). The 64-bit build (make ac-64) - NOT
 *     canonical: the arithmetic of the 8-byte slot addresses Pb / guard branches
 *     diverges from the real EXE on adversarial data (example: zeros.bin - 32768
 *     zero bytes: the 64-bit build gives 88 B, real and -m32 give 89 B
 *     byte-for-byte identically). On "abundant" data the 64-bit build matches
 *     real, so it long looked correct.
 *   - -DWORD16: the 16-bit SC -mx model (word=unsigned int=16) - the model of the
 *     source published in "Monitor 8/94" built with 16-bit Symantec C++ 6.1;
 *     self-consistent (gcc==clang) and useful as a side-by-side stand for the
 *     version ladder, BUT does not match the 32-bit real EXE (this is a
 *     fundamental consequence of the word width of the arithmetic coder).
 *
 * Original CLI:  AC c|d source dest [Kc] [bNN]
 *   c - compression, d - decompression
 *   bNN - frame size (1024..262144), default 262144
 *        (in the 16-bit model 262144 wraps to 0 -> frame = whole file)
 *   Kc - compression level [0..9999], 0 - maximum, default 2 (argv token; var compression_level).
 *
 * Build: see Makefile.
 *   make            -> ac         (32-bit canonical, gcc, -m32 - THE ONLY reference)
 *   make ac-clang   -> ac-clang   (32-bit canonical, clang, -m32)
 *   make ac-64      -> ac-64      (NOT canonical: 64-bit, diverges on adversarial)
 *   make ac-16      -> ac-16      (16-bit model, gcc)
 *   make ac-16-clang-> ac-16-clang (16-bit model, clang)
 * Author of the algorithm and the program: Buyanovsky G. (08.08.1994).
 *
 * Known original-faithful limitations and uncertainties of the port:
 *  1. (16-bit model only) word len_low - the bit counter of the compressed stream: 16 bits
 *     -> a stream >65535 bits (8191 bytes) WRAPS AROUND (Size_out=((len_low-1)>>3)+4
 *     gets corrupted, bytes are overwritten). The demo targets "abundant"(*)
 *     data (*-see the help line: *.asm *.dbf *.txt). On random
 *     data the demo is NOT lossless - this is a property of the original, not a bug
 *     of the port: on incompressible data the coder overflows the output buffer
 *     (out_stream = Buf+3, size len_now+3+(len_now>>6)) and CORRUPTS the heap - the run crashes/
 *     hangs, no valid archive. This reproduces the behavior of the real
 *     32-bit EXE (under QEMU it also does not finish RAND-BIN: the harness kills
 *     it by timeout, RAND.Z stays empty 0 bytes).
 *  2. The Pb pointer table is allocated by malloc without initialization; the search
 *     may hit an uninitialized slot (in the original its
 *     "randomness" is masked by the near/far SC -mx model). For frames
 *     bNN < default the port may crash / converge nondeterministically -
 *     outside the v0 validation scope (checked on the ladder steps against the
 *     real EXE: far model, segment wrapping of pointers). MEASURED
 *     and NOT observed on the corpus: 41 members at b1024, encoded twice in two
 *     directories -> 0 md5 differences, 0 encoder crashes; 39 round-trips OK, 1
 *     RAND abort, 1 BAD (snappy/urls.10K) whose decode raises the ORIGINAL's own
 *     divide error at the same marker (see ALGORITHM.md).
 *     adjust_pred_table: the boundary-check order was changed to U>TP (safe,
 *     semantically identical to the original, eliminates the OOB read of TPL[-1]).
 *  3. Word comparison in str_front_cmp/localize_slot/measure_match_run* performs word/pointer reads with
 *     -1/+1 arithmetic (symmetric for packing/unpacking and bit-identical across
 *     gcc==clang); at boundary indices this
 *     reads the [-1] slice of the buffer - UB, but deterministic within the port.
 *  4. cmp_tag_pair tie-break: the original calls str_front_cmp(x, &y) with elem=&y (the address of a
 *     stack variable), and the str_front_cmp guard branch depends on the stack/heap layout:
 *     under DOS32A the stack is below the heap -> always "elem < ptr_in_list" ->
 *     ascending order by Vl. On hosts where the stack is above the heap, the
 *     branch "elem > ptr_in_list_end -> -1", dead in the original, fires and the order silently
 *     inverts, corrupting the stream tail (the port's divergence from the real
 *     EXE in the last bytes +8 bytes on the full SRC). We reproduce
 *     the "stack-below-heap" result explicitly: (x > y) ? 1 : -1.
 *  5. ONE-BYTE input (len_now=1): pack's buffer = malloc(len_now+3) = 4 bytes, but
 *     Size_out = ((len_low-1)>>3)+4 = 5 bytes -> overflow by 1 byte AFTER the
 *     buffer. The 5th byte - allocator remainder (UB, deterministic within the
 *     environment): the real EXE (DOS32A heap) writes 0x0A, the port -m32 (glibc) -
 *     0x02. The archive is valid both ways (both coders read the other's archive),
 *     the byte comparison 1..4 matches; the comparison gate counts only
 *     the first 4 bytes (see TINY).
 *  6. adjust_pred_table called with an out-of-range Val = (sshort)(len_string - Pr).
 *     In the decode path Pr = Pr_L, the running maximum of the measures, and
 *     measure_match_run_swapped is NOT clamped to max_len (unlike
 *     measure_match_run/_bounded), so Pr reaches 256/257 on calgary/book1 and
 *     2186 on silesia/ooffice -> Val = -1, -2 and -1931. The original then reads
 *     Ix_TP[Val] unbounded: the word before the pointer array is a small integer,
 *     so U lands in the real-mode IVT (the DOS/32A log of the native book1 decode
 *     carries "real mode interrupt vector has been modified: INT 00h", i.e. the
 *     write hit address 0x00; the probe decodes that take this path more often
 *     list INT 00h/01h/02h/05h/06h = addresses 0x00-0x18), the write goes there
 *     and the loop cannot run (U <= TP). The codec state is thus unchanged and
 *     the port skips the step. Oracle: the native 32-bit EXE (OW32 dos4g under
 *     DOS/32A/QEMU) was run over the same archives; its output equals the port's
 *     byte-for-byte -- 768 771 B for book1 (9 OOB events) and 6 152 192 B for
 *     ooffice (3 events) -- while the original's own decode differs from its own
 *     input from byte 35 346 (book1) and 4 053 147 (ooffice): the kernel is
 *     non-invertible on these inputs, and the port reproduces that defect
 *     faithfully.
 *  7. bit_match_len's post-loop read. The final `rd16(x)^rd16(y)` (in the `bnd`
 *     computation) runs AFTER the backward word-walk breaks on
 *     `x < in_stream_base || y < in_stream_base`, i.e. with the cursor 1..sizeof(word)-1
 *     bytes BELOW in_stream_base - a 1..3-byte read in FRONT of the input buffer
 *     (AddressSanitizer: heap-buffer-overflow, READ of size 4, "1 bytes before" the
 *     `malloc(len+3)` region; trace rd16 -> bit_match_len -> process_symbol ->
 *     pack_unpack -> pack, reproduced on calgary/trans). The original DOS EXE read
 *     the bytes in front of its input buffer (heap-dependent). We PROVED this read
 *     is load-bearing and cannot be made in-bounds without breaking byte parity:
 *       - a front guard (bytes in front of in_stream_base) forces shifting
 *         in_stream_base forward, which changes every absolute address and breaks
 *         `canon-ext byte-exact ZEROS` (md5 flipped); a control run with TAIL-only
 *         padding (no shift) left 49/49 untouched, isolating the SHIFT (not the extra
 *         bytes) as the breaker;
 *       - zero-filling the out-of-bounds bytes of this one read (no shift) likewise
 *         breaks `canon-ext byte-exact ZEROS` AND `round-trip ZEROS` -> the pre-buffer
 *         value is NON-ZERO and the stream depends on it (the glibc baseline reads an
 *         adjacent heap chunk that happens to match the reference, which is why the
 *         unguarded build passes 49/49).
 *     The port therefore KEEPS the out-of-bounds read (faithful reproduction of the
 *     original). AddressSanitizer will report it on any input whose match walks back
 *     to the buffer start (e.g. calgary/trans); that report is expected and is not a
 *     port defect. The byte-exact gate stays 49/49. ASan cannot suppress a
 *     heap-buffer-overflow by stack (suppression files cover leaks only), so the
 *     ASan build intentionally still flags this known-faithful OOB.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64  /* host portability of fseek/ftell; does not affect the streams */
#endif

/* ---------- Data model (switched by the WORD16 macro) ----------
 * 32-bit (canonical): word/sword = 32 bits, sshort/ushort = 16 bits - the model of the
 * real compiler of the real EXE (wcc386/MSVC 32-bit int).
 * 16-bit (SC -mx): word/sword = 16 bits, u32/s32 = 32 bits. */
#ifdef WORD16
typedef uint8_t   byte;
typedef int8_t    sbyte;
typedef uint16_t  word;    /* unsigned int (16) */
typedef int16_t   sword;   /* signed   int (16) */
typedef uint16_t  ushort;
typedef int16_t   sshort;
#else
typedef uint8_t   byte;
typedef int8_t    sbyte;
typedef uint32_t  word;    /* unsigned int (32) */
typedef int32_t   sword;   /* signed   int (32) */
typedef uint16_t  ushort;
typedef int16_t   sshort;
#endif
typedef uint32_t  u32;   /* unsigned long (32) */
typedef int32_t   s32;   /* signed   long (32) */

/* ---------- Algorithm constants ---------- */
#define LTC     256
#define max_len  256
#define funnel_width   2048
#define step_lengths   10
#define step_symbols   10
#define MaxSymbols 2048 /* KEPT: docs/NAMING.md section 1 rule 3 keeps the genuine AC.C listing name STC (=2048, 'size of the frame of adaptable coding of symbols', AC.C:41-42); this is the same class, so the name is NOT snake_case. */
#define MaxStrNodes 1024 /* KEPT: docs/NAMING.md section 1 rule 3 keeps the genuine AC.C listing name STL (=1024, 'size of the frame of the adaptable coding of lengths', AC.C:43-44); same class as MaxSymbols/STC. */
#ifdef WORD16
#define default_frame_size (word)262144  /* 262144 does not fit in 16 bits -> 0: frame = whole file */
/* unsigned 16-bit multiplication as in SC -mx (the int16 promotion cannot hold
 * unsigned int -> stays unsigned int 16, the product is modulo 2^16) */
#define MUL16(A,B) ((word)((unsigned)(A)*(B)))
#else
#define default_frame_size 262144  /* 32-bit model: default frame = whole file */
/* 32-bit unsigned multiplication (compression_level<=10016, len_data<=262144 -> no overflow) */
#define MUL16(A,B) ((word)((unsigned)(A)*(B)))
#endif
#define SB(len_data)  top_bit_pos(MUL16(compression_level,len_data)/500)  /* "white noise" boundary */
#define EVR(l,p) (top_bit_pos(l))?(((l+len_group)>>3)+\
funnel_width/2/(p)+((l+len_group+1)&7))*top_bit_pos(1+((l+len_group)>>3)):0
#define EVRFB(l) (top_bit_pos(l>>1))?MUL16(l+len_group,top_bit_pos(l+len_group)):0
#define VT  270
#define convert(v)  funnel_width/2-1+(-v)
#define deconvert(v) ((v<=funnel_width/2-1)?v:funnel_width/2-1-v)

/* ---------- Embodiment of AC_ASM.ASM ---------- */
static u32 range_mul_div(u32 A, u32 B, u32 C);   /* copy of DVC; AC.C name RangeMulDiv */
static u32 range_mul_div_cf(u32 A, u32 B, u32 C);   /* copy of DVD; AC.C name RangeMulDivCf */
static word  top_bit_pos(word v);                  /* copy of LOG2INT */
static word  top_bit_pos_m1(word v);                   /* copy of LOG2IE  */
static word  get_bit(byte *buf, word n);        /* copy of GETBIT */
static word  set_bit(byte *buf, word n);        /* copy of SETBIT */
static word  memmove_ptrs(void *dst, void *src, size_t n);  /* MEMMOVE4 */

/* Upper/lower bounds of arithmetic coding */
typedef struct  {   u32   L;
                    u32   H;
                }   range_bounds;
static  range_bounds     Bp;

/* Probability-table cell */
typedef struct  {   u32   P;      /* frequency */
                    sshort  V;      /* value */
                }   prob_cell;

/* Symbols excluded from coding */
typedef struct { word L;            /* how many excluded */
                 prob_cell D[LTC];       /* list of excluded */
                 byte M[32];       /* bit image of the set */
               } DLCR;

/* ---------- Global state of the coder ---------- */
static  byte    *in_stream,*out_stream,*in_stream_end,*in_stream_base;
static  byte    **ptr_in_list,**ptr_in_list_end;
static  sword    escape_confidence;  /* AC.C: Swch -- adaptive escape/confidence accumulator feeding TPP[0].P (AC.C:85,409-442); NOT the encode/decode direction flag (that is Rg) */
static  word    compression_level,range_sbt,frame_size;
static  sword   escape_target;  /* AC.C: Sucsess -- adaptive escape-level target in [6,14] (AC.C:87,421-441); not a boolean */
static  word    data_type_in_tab,data_type_not_tab;
/* AC.C: P -- the decoder's code-value register, kept ACROSS calls: the
 * renormalisation leaves `range_sbt` low bits still meaningful, so each
 * decode shifts those left and pulls the same number of fresh bits from
 * out_stream (CodAH's `else` branch).  Encoding never touches it. */
static  u32   P;

/* role: (unlisted) unaligned read - load one word-sized value at an unaligned address */
/* ---------- Unaligned memory accesses ----------
 * In the 32-bit model rd16 reads a whole word (4 bytes) - the XOR in str_front_cmp/localize_slot
 * runs over 32-bit words, as in the real EXE.
 * In the 16-bit model - 2 bytes. */
static word  rd16(const void *p){ word v; memcpy(&v, p, sizeof(word)); return v; }
/* role: (unlisted) unaligned read - load one dword at an unaligned address */
static u32 rd32(const void *p){ u32 v; memcpy(&v, p, 4); return v; }
/* role: (unlisted) unaligned write - store one dword at an unaligned address */
static void  wr32(void *p, u32 v){ memcpy(p, &v, 4); }

/* role: (unlisted) block move - move n pointer slots tail-first, so a forward overlap copies */
/* ---------- MEMMOVE4 (ac_asm.asm) ----------
 * Copies n elements (pointers) "tail-first" (STD + REP MOVSD):
 * eax=n-1; eax<<=2; esi+=eax; edi+=eax;  -> starts at the last dword,
 * so that overlaps are handled correctly when shifting forward.
 *
 * In the original (32-bit): element = dword (4 bytes), n dwords = n*4 bytes.
 * In the port (32/64): element = void* (4 or 8 bytes), n elements = n*sizeof(void*).
 * memmove handles the overlap correctly (copies "tail-first").
 */
static word memmove_ptrs(void *dst, void *src, size_t n)
{
    memmove(dst, src, n * sizeof(void *));
    return (word)0;
}

/* role: (unlisted) coder scale - return ((B+1)*A)/C - 1 */
/* ---------- DVC (ac_asm.asm):  Dvc(A,B,C) = ((B+1)*A)/C - 1 ----------
 * eax=B; inc; jz Zr;  mul A; div C;   ng: dec eax; ret 12
 * Zr: edx=A; cmp A,C; jz ng; div C; jump ng
 */
static u32 range_mul_div(u32 A, u32 B, u32 C)
{
    u32 quotient = B + 1;
    if (quotient == 0) {                         /* B == 0xFFFFFFFF */
        if (A == C) return (u32)(-1);          /* ng: eax was 0 -> dec */
        quotient = (u32)(((uint64_t)A << 32) / C);  /* edx=A, eax=0 */
    } else {
        quotient = (u32)(((uint64_t)quotient * A) / C);
    }
    return quotient - 1;
}

/* role: (unlisted) coder scale - return ((A+1)*B - 1 - CF)/(C+1) */
/* ---------- DVD (ac_asm.asm):  Dvd(A,B,C) = ((A+1)*B - 1 - CF)/(C+1) ----------
 * Asm: eax=A+1; jz kr; mul B;  dc: sbb eax,1 (eax -= 1+CF); jc zm (edx--);
 *      mi: inc (C+1); jz sr; div;  sr: return edx.
 * CF after MUL = 1 if and only if the upper half (EDX) != 0,
 * i.e. the product (A+1)*B >= 2^32 - then the dividend = product - 2, otherwise product - 1.
 * kr (A==0xFFFFFFFF): edx=B, input CF (0 in practice) -> dividend = B*2^32 - 1.
 */
static u32 range_mul_div_cf(u32 A, u32 B, u32 C)
{
    uint64_t dv, prod;
    u32 dvC;
    if (A == 0xFFFFFFFFu) {
        prod = (uint64_t)B << 32;
        dv = prod - 1;                       /* kr path: input CF = 0 */
    } else {
        prod = (uint64_t)(A + 1) * B;
        dv = prod - 1 - ((prod >> 32) ? 1 : 0);   /* dc: sbb eax,1-CF(MUL) */
    }
    dvC = C + 1;
    if (dvC == 0) return (u32)(dv >> 32);    /* sr: return the upper half */
    return (u32)(dv / dvC);
}

/* role: (unlisted) bit helper - return the index of the highest set bit, 0 for zero */
/* LOG2INT (ac_asm.asm): position of the highest set bit, 0 for zero */
static word top_bit_pos(word v)
{
    return v ? (word)(31 - __builtin_clz((unsigned)v)) : 0;
}
/* role: (unlisted) bit helper - return the index of the highest set bit, -1 for zero */
/* LOG2IE (ac_asm.asm): same, but -1 for zero */
static word top_bit_pos_m1(word v)
{
    return v ? (word)(31 - __builtin_clz((unsigned)v)) : (word)(-1);
}

/* role: (unlisted) bit helper - return bit n of a byte buffer */
/* GETBIT (ac_asm.asm): bit number n of buffer buf, returns 0/1 */
static word get_bit(byte *buf, word n)
{
    return (buf[n >> 3] >> (n & 7)) & 1;
}
/* role: (unlisted) bit helper - toggle bit n of a byte buffer in place */
/* SETBIT (ac_asm.asm): INVERSION of bit n (btc in the original!) */
static word set_bit(byte *buf, word n)
{
    buf[n >> 3] ^= (byte)(1u << (n & 7));
    return 0;
}

/* role: (unlisted) checksum - compute the bit-serial cyclic code of a buffer */
/* ---------- CRC (cyclic code) of the original ----------
 * Names are AC.C's: `i` walks the bytes, `a` is the current byte shifted out
 * MSB-first, and `j` counts the eight bits of that byte. */
word calc_crc(word sz, byte *buf, word nl, word gp)
{
    byte a;
    word i, j;
    for (i = 0; i < sz; i++)
        for (a = *(buf + i), j = 8; j; j--, a <<= 1)
            if (((sbyte)a < 0 && (sword)nl >= 0) ||
                ((sbyte)a >= 0 && (sword)nl < 0)) { nl <<= 1; nl ^= gp; }
            else nl <<= 1;
    return nl;
}

/* role: (unlisted) match counter - measure the backward match length in bits */
/* Length of the string match in bits. y>x
 * Names are AC.C's: `x` and `y` are the two string cursors walked BACKWARD
 * (x stays the lower one), `bnd` is the caller's bound and becomes the
 * result, and `t` counts matched machine words in the word-wise pass. */
sword bit_match_len(byte *x, byte *y, word bnd)
{
    word t;
    x -= sizeof(word) - sizeof(byte);
    y -= sizeof(word) - sizeof(byte);
    if ((sword)(t = (unsigned)((sizeof(word) << 3) -
            top_bit_pos_m1(rd16(x) ^ rd16(y)) - 1)) < bnd || x < in_stream_base)
        return 0;
    if (t != (sizeof(word) * 8)) return (sword)(t - bnd);
    /* Word-wise backward pass: *--x == *--y, then x>=in_stream_base and t<max_len/2 */
    t = 1;
    for (;;) {
        x -= sizeof(word); y -= sizeof(word);
        if (x < in_stream_base || y < in_stream_base) break;
        if (rd16(x) != rd16(y)) break;
        if (t >= max_len / sizeof(word)) break;
        t++;
    }
    bnd = (word)((t << 5) + (sizeof(word) << 3) -
                 top_bit_pos_m1(rd16(x) ^ rd16(y)) - 1 - bnd);
    if ((sword)bnd < 0) return 0;
    return (sword)bnd;
}

/* role: (unlisted) list comparator - order one list element against a key by its front string */
/* String comparison. key > *elem
 * Names are AC.C's: `a` and `b` are the two word cursors compared, moved
 * backward until they differ; `elem` is the list element, `key` the probe. */
int str_front_cmp(const void *key, const void *elem)
{
    byte *pa, *pb;
    pa = *(byte **)elem - sizeof(word) + sizeof(byte);
    pb = (byte *)key - sizeof(word) + sizeof(byte);
    if ((byte **)elem < ptr_in_list)  return 1;
    if ((byte **)elem > ptr_in_list_end) return -1;
    while (rd16(pb) == rd16(pa) && (void *)pa > (void *)in_stream) { pa -= sizeof(word); pb -= sizeof(word); }
    if (rd16(pb) < rd16(pa)) return -1;
    if (rd16(pb) > rd16(pa)) return  1;
    return 0;
}

/* role: (unlisted) list search - find the insertion slot of a string in a sorted pointer list */
/* Dichotomy: fast search in a list of sorted pointers
 * Names are AC.C's: `bot`/`top` bracket the search, `dim` is the middle, and
 * `a`/`b` are the front words of `str` and of the probed element. */
byte **localize_slot(byte **Base, word Len, byte *str)
{
    word bot, top, dim, a, b;
    bot = 0; top = (word)(Len - 1);
    while (top != bot + 1) {
        dim = (word)((bot + top) >> 1);
        if (str == *(Base + dim)) return Base + dim;
        if ((a = rd16(str - sizeof(word) + 1)) >
            (b = rd16(*(Base + dim) - sizeof(word) + 1)))
            bot = dim;
        else if (a < b) top = dim;
        else if (str_front_cmp(str, Base + dim) > 0) bot = dim;
        else top = dim;
    }
    return Base + bot;
}

typedef struct  {   byte    **Ip;
                    byte     *Vl;
                }   tag_pair;

/* role: (unlisted) list comparator - order two pointer/value pairs by pointer, then by value */
int cmp_tag_pair(const void *a, const void *b)
{
    byte *x, *y, **Ix, **Iy;
    Ix = ((tag_pair *)a)->Ip;
    Iy = ((tag_pair *)b)->Ip;
    if (Ix > Iy)  return 1;
    if (Ix < Iy)  return -1;
    y = ((tag_pair *)b)->Vl;
    x = ((tag_pair *)a)->Vl;
    /*
     * Tie-break: the original calls str_front_cmp(x, &y) with elem=&y (address of
     * a stack local). str_front_cmp's guard inspects the layout: under DOS32A the
     * stack (0x14xxxx) lies BELOW the heap (ptr_in_list 0x15xxxx), so the branch
     * `elem < ptr_in_list -> +1` always fires, giving the ascending-by-Vl order
     * (x > y) ? 1 : -1. On hosts whose stack sits ABOVE the heap the
     * otherwise-dead branch `elem > ptr_in_list_end -> -1` fires instead and
     * silently inverts the ordering, corrupting the tail of the stream.
     * Reproduce the original stack-below-heap result explicitly.
     */
    if (x > y) return 1;
    return -1;
}

word measure_match_run_bounded(byte *top, byte *a, byte *b);

/* role: (unlisted) list insert - merge the new window positions into the sorted pointer list */
/* Insertion of new pointers */
word insert_pointers(word len_data, sshort len_now, word *len_to_pred)
{
    tag_pair  tag_pairs[max_len + 1];
    byte    **top;
    sshort  LnO;
    word    i, l1, l2;
    LnO = len_now; l1 = top_bit_pos(*len_to_pred);
    if (len_now >= l1 + (l1 << 1)) len_now = 1;
    for (ptr_in_list_end = ptr_in_list + *len_to_pred - 1, i = 0; i < len_now; i++) {
        tag_pairs[i].Ip = localize_slot(ptr_in_list - 1, *len_to_pred + 2, in_stream + len_data + i);
        tag_pairs[i].Vl = in_stream + len_data + i;
    }
    if (len_now > 1) qsort(tag_pairs, len_now, sizeof(tag_pair), cmp_tag_pair);
    if (*len_to_pred <= frame_size)
        for (top = ptr_in_list_end, *len_to_pred = (word)(*len_to_pred + len_now),
             ptr_in_list_end = ptr_in_list + *len_to_pred - 1, i = len_now;
             i--; top = tag_pairs[i].Ip) {
            memmove_ptrs(tag_pairs[i].Ip + i + 2, tag_pairs[i].Ip + 1,
                     (size_t)(top - tag_pairs[i].Ip));
            *(tag_pairs[i].Ip + i + 1) = tag_pairs[i].Vl;
        }
    else
        for (i = 1; i < len_now; i++) {
            if (tag_pairs[i].Ip == ptr_in_list_end) { *ptr_in_list_end = tag_pairs[i].Vl; continue; }
            if (tag_pairs[i].Ip < ptr_in_list)   { *ptr_in_list  = tag_pairs[i].Vl; continue; }
            if ((l1 = measure_match_run_bounded(in_stream + len_data, tag_pairs[i].Vl, *tag_pairs[i].Ip)) <
                (l2 = measure_match_run_bounded(in_stream + len_data, tag_pairs[i].Vl, *(tag_pairs[i].Ip + 1))))
                                        { *tag_pairs[i].Ip = tag_pairs[i].Vl; continue; }
            if (l1 != l2)               { *(tag_pairs[i].Ip + 1) = tag_pairs[i].Vl; continue; }
            if (*tag_pairs[i].Ip < *(tag_pairs[i].Ip + 1)) *tag_pairs[i].Ip = tag_pairs[i].Vl;
            else                              *(tag_pairs[i].Ip + 1) = tag_pairs[i].Vl;
        }
    return (word)(len_data + LnO);
}

/* role: (unlisted) coder renormalise - shift the bounds and emit the carry bits of the interval */
/* Alignment and flushing of bounds */
word range_renormalize(word len_low)  /* AC.C: WriteEnd; the loop at 394-407 is the renormalisation */
{
    word a, b, sb;
    sb = range_sbt; a = b = 1; Bp.L <<= 1; Bp.H <<= 1;
    while (sb--) { a++; if ((s32)Bp.L >= 0L) break; Bp.L <<= 1; }
    sb = range_sbt;
    while (sb--) { b++; if ((s32)Bp.H < 0L) break; Bp.H <<= 1; }
    Bp.L = 0x7fffffffL; if (a > b) { a = b; Bp.L = ~Bp.L; }
    while (a--) { if ((s32)Bp.L < 0L) set_bit(out_stream, len_low);
                  len_low++; Bp.L <<= 1; range_sbt--;
                }
    Bp.L = 0L; Bp.H = (u32)(-1);
    return len_low;
}

/* role: (unlisted) coder step - code or decode one value over a frequency table */
/* Arithmetic coding of value val over the TabP distribution
 * Names are AC.C's, and S changes role inside the function:
 *   b    cursor into the probability table (ends on the chosen cell);
 *   D    the live range span Bp.H - Bp.L, set to -1 (full range) after a
 *        renormalisation in the D < Sum branch;
 *   S    the cumulative frequency below the current cell (sum of P over the
 *        preceding cells), then REUSED after coding as Bp.H ^ Bp.L to drive
 *        the renormalisation loop;
 *   F    the decode branch's scaled cumulative-frequency target,
 *        ((P - Bp.L) * Sum) / D, which the P-summing loop walks up to;
 *   j    the out_stream bit position where the decoder starts pulling the
 *        code value (Lo + Sbt); the loop condition reuses it as a counter. */
sshort range_step(prob_cell *TabP, word len_tag, sshort val, word *Loc, s32 Sum)
{
    prob_cell *b, *cell;
    u32 S, D, F;
    word len_low, j;
    if (len_tag == 1) return TabP->V;
    len_low = *Loc; b = TabP; D = Bp.H - Bp.L; S = 0L;
    if (D < Sum) { len_low = range_renormalize(len_low); D = (u32)(-1); }
    if (val >= 0)
        while (b->V != val) S += b++->P;
    else {
        for (j = (word)(len_low + range_sbt), range_sbt = (word)(32 - range_sbt); range_sbt--;
             P <<= 1, P += get_bit(out_stream, j++));
        F = range_mul_div_cf(P - Bp.L, Sum, D);
        for (cell = b; S <= F; S += b++->P) cell = b;
        S -= cell->P; b = cell;
    }
    Bp.H = Bp.L + range_mul_div(S + b->P, D, Sum);
    Bp.L = Bp.L + range_mul_div(S, D, Sum) + 1;
    S = Bp.H ^ Bp.L; range_sbt = 32;
    while ((s32)S > 0L) {
        if ((s32)(Bp.L) < 0L) set_bit(out_stream, len_low);
        len_low++; range_sbt--; Bp.L <<= 1; Bp.H <<= 1; Bp.H++; S <<= 1;
    }
    *Loc = len_low; return b->V;
}

/* Circular LIFO stack (returns -1 if not overflowed) */
typedef struct  {   word    L;      /* stack length */
                    word    O;      /* position in the stack */
                    sshort  *S;
                }   STACK;

/* role: (unlisted) step-adjust ring - push one symbol onto the ring and return the evicted one */
sshort ring_push(STACK *St, sshort Ins)
{
    sshort t;
    t = *(St->S + St->O); *(St->S + St->O) = Ins; St->O++;
    if (St->O == St->L) St->O = 0;
    return t;
}

/* role: (unlisted) table update - step a symbol weight up, and the evicted one back down */
/* Adaptive rebuild of the frequency-distribution table */
s32 adjust_pred_table(STACK *Stck, prob_cell **Ix_TP, prob_cell *TP,
                word len_tag, sshort Val, s32 Sm, u32 Stp)
{
    prob_cell *U, tmp;
    /* Out-of-range ladder index (see note 6 in the header). The original reads
     * Ix_TP[Val] without a bound: for Val<0 that word is the small integer
     * sitting before the pointer array, so U points into the real-mode IVT and
     * the step write lands there instead of the table (DOS/32A logs "real mode
     * interrupt vector has been modified"), leaving the codec state untouched;
     * the bubble-up loop cannot run because U <= TP. Skipping the step is
     * byte-exact against the native EXE on the two inputs that hit it. */
    if (Val >= (sshort)0 && Val < (sshort)len_tag)
    for (U = *(Ix_TP + Val), U->P += Stp;
         U > TP && U->P >= (U - 1)->P; U--) {
        tmp = *U; *U = *(U - 1); *(U - 1) = tmp;
        *(Ix_TP + U->V) = U;        *(Ix_TP + (U - 1)->V) = U - 1;
    }
    if ((Val = ring_push(Stck, Val)) < (sshort)0) return Sm + Stp;
    for (U = *(Ix_TP + Val), U->P -= Stp;
         U + 1 < TP + len_tag && U->P < (U + 1)->P; U++) {
        tmp = *U; *U = *(U + 1); *(U + 1) = tmp;
        *(Ix_TP + U->V) = U;        *(Ix_TP + (U + 1)->V) = U + 1;
    }
    return Sm;
}

/* role: (unlisted) run copy - copy a matched run forward into the window, clamped to max_len */
/* Copies len_string bytes b->a (a>b), at most max_len */
sshort copy_match_run(sshort len_string, byte *a, byte *b)
{
    sshort t;
    for (t = 0; t < len_string; t++) *(a++) = *(b++);
    if (t > max_len) t = max_len;
    return t;
}

/* role: (unlisted) match counter - measure the forward byte match length of two window positions */
/* Length of the string match in bytes (a>b) */
word measure_match_run(byte *a, byte *b)
{
    word t;
    byte *top;
    if (*a != *b || b >= a || a >= in_stream_end) return 0;
    for (top = a, t = 1; *(++a) == *(++b) && b < top && a < in_stream_end; t++);
    if (t > max_len) t = max_len;
    return t;
}

/* role: (unlisted) match counter - measure the forward byte match length up to a bound */
/* Length of the match bounded by top */
word measure_match_run_bounded(byte *top, byte *a, byte *b)
{
    word t;
    if (!b || *a != *b || a >= top || b >= top) return 0;
    for (t = 1; *(++a) == *(++b) && b < top && a < top; t++);
    if (t > max_len) t = max_len;
    return t;
}

/* role: (unlisted) match counter - measure the forward byte match length after ordering the positions */
/* Length of the match after swapping a,b (in the original, the swap of the low 16 bits
 * of the pointers; within one 64K segment it is equivalent to a full swap) */
word measure_match_run_swapped(byte *top, byte *a, byte *b)
{
    word t;
    if (a < b) { byte *tmp = a; a = b; b = tmp; }
    if (*a != *b || a >= top) return 0;
    for (t = 1; *(++a) == *(++b) && a < top; t++);
    return t;
}

/* role: (unlisted) table normalise - halve a weight table until its sum is non-negative */
/* Normalization of frequency sums */
s32 normalize_sum(prob_cell *Tmp, word len_group, s32 SmC)
{
    word i;
    while (SmC < 0L)
        for (SmC = 0L, i = 0; i < len_group; i++) {
            (Tmp + i)->P = ((Tmp + i)->P >> 1) + 1;
            SmC += (Tmp + i)->P;
        }
    return SmC;
}

/* role: (unlisted) funnel walk - code the analogy walk, and the predicted run on the pack path */
/* Funnel of analogies + search for the prediction maximum */
sshort funnel_analogies(DLCR *Dc, prob_cell **I_TPL, prob_cell *TPL,
               word len_data, word len_to_pred, s32 SmL, word *len_low,
               sshort Rg, sshort *Pr)
{
    word len_group, l1, l2, bl1, bl2;
    byte    **ptr, **ptr1, **ptr2, **bptr;
    word    len_freq, Max, len_tag, Pr_L, f;
    s32   SmP;
    sshort  rk, pz1, pz2, pzs1, pzs2;
    prob_cell    TPP[funnel_width];
    prob_cell    slot_freq[max_len];  /* AC.C: TmL -- per-slot frequency table for this length coder (filled, then read by both the pack and unpack paths below) */
    /* clear the excluded-symbol set */
    Dc->L = 0; memset(Dc->M, 0, 32);
    /* too few bytes behind: no context to walk */
    if (len_data < 4) return -1;
    /* dichotomy: where the current position belongs in the pointer list */
    bptr = ptr = localize_slot(ptr_in_list - 1, len_to_pred + 2, in_stream + len_data - 1);
    len_group = SB(len_to_pred);
    pzs1 = pzs2 = 0; bl1 = bl2 = l1 = l2 = 0;
    if (ptr > ptr_in_list) { l1 = bit_match_len(*(ptr - 1), in_stream + len_data - 1, len_group); pzs1 = -1; }
    if (ptr < ptr_in_list_end) { l2 = bit_match_len(*(ptr + 1), in_stream + len_data - 1, len_group); pzs2 = 1; }
    if (!(l1 + l2)) return -1;
    if (pzs1) bl1 = l1 = EVR(l1, -pzs1);
    if (pzs2) bl2 = l2 = EVR(l2, pzs2);
    if (!(l1 + l2)) return -1;
    /* the two-sided walk: always the heavier of l1 (below) and l2 (above) */
    memset(slot_freq, 0, max_len * sizeof(prob_cell));
    ptr2 = ptr + 1; ptr1 = ptr - 1;
    for (SmP = 0L, len_tag = 1, Pr_L = len_freq = Max = 0, pz1 = pz2 = rk = 0;
         l1 || l2; len_tag++) {
        if (l2 >= l1) {
            pz2 = pzs2; TPP[len_tag].V = pzs2; TPP[len_tag].P = l2; SmP += l2;
            if (Rg > 0) {
                if ((len_freq = measure_match_run(in_stream + len_data, *ptr2 + 1)) > Max) {
                    Pr_L = (word)(Max), rk = pzs2; ptr = ptr2; Max = len_freq;
                    Dc->L = 0; memset(Dc->M, 0, 32);
                    memset(slot_freq, 0, max_len * sizeof(prob_cell));
                    if (*ptr2 + 1 + len_freq < in_stream + len_data)
                        { set_bit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr2 + 1 + len_freq));
                          Dc->L++; }
                }
                else {
                    if (len_freq == Max && !get_bit(Dc->M, *(*ptr2 + 1 + len_freq)) &&
                        *ptr2 + 1 + len_freq < in_stream + len_data)
                        { set_bit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr2 + 1 + len_freq));
                          Dc->L++; }
                    if (ptr != NULL && *ptr != NULL && (len_freq = measure_match_run_bounded(in_stream + len_data, *ptr2 + 1, *ptr + 1)) > Pr_L)
                        slot_freq[*(I_TPL + len_freq - Pr_L - 1) - TPL].P++;
                }
            }
            if (pzs2 < (funnel_width / 2 - 1)) pzs2++;
            else { l2 = 0; continue; }
            if (++ptr2 > ptr_in_list_end) l2 = 0;
            else { l2 = bit_match_len(*ptr2, in_stream + len_data - 1, len_group);
                   l2 = EVR(l2, pzs2);
                 }
        }
        else {
            pz1 = pzs1; TPP[len_tag].V = convert(pzs1);
            TPP[len_tag].P = l1; SmP += l1;
            if (Rg > 0) {
                if ((len_freq = measure_match_run(in_stream + len_data, *ptr1 + 1)) > Max) {
                    Pr_L = (word)(Max), rk = convert(pzs1); ptr = ptr1; Max = len_freq;
                    Dc->L = 0; memset(Dc->M, 0, 32);
                    memset(slot_freq, 0, max_len * sizeof(prob_cell));
                    if (*ptr1 + 1 + len_freq < in_stream + len_data)
                        { set_bit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr1 + 1 + len_freq));
                          Dc->L++; }
                }
                else {
                    if (len_freq == Max && !get_bit(Dc->M, *(*ptr1 + 1 + len_freq)) &&
                        *ptr1 + 1 + len_freq < in_stream + len_data)
                        { set_bit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr1 + 1 + len_freq));
                          Dc->L++; }
                    if (ptr != NULL && *ptr != NULL && (len_freq = measure_match_run_bounded(in_stream + len_data, *ptr1 + 1, *ptr + 1)) > Pr_L)
                        slot_freq[*(I_TPL + len_freq - Pr_L - 1) - TPL].P++;
                }
            }
            if (pzs1 > (-funnel_width / 2)) pzs1--;
            else { l1 = 0; continue; }
            if (--ptr1 < ptr_in_list) l1 = 0;
            else { l1 = bit_match_len(*ptr1, in_stream + len_data - 1, len_group);
                   l1 = EVR(l1, -pzs1);
                 }
        }
    }
    /* the escape symbol (V=0) carries the prior weight */
    if (SmP < 0L) SmP = normalize_sum(TPP, len_tag, SmP);
    TPP[0].V = 0;
    TPP[0].P = (u32)((escape_target / 2 + escape_target - escape_confidence) *
                (SmP / len_tag + (escape_target - escape_confidence) / top_bit_pos(len_tag + 1) +
                 escape_target - escape_confidence));
    SmP += TPP[0].P;
    if (SmP < 0L) SmP = normalize_sum(TPP, len_tag, SmP);
    if (Rg < 0) rk = -1;
    else if (Max == max_len) { Dc->L = 0; memset(Dc->M, 0, 32); }
    /* code or decode the walk position itself */
    rk = range_step(TPP, len_tag, rk, len_low, SmP);
    /* a miss: walk the escape_confidence ladder, then give up the match for this round */
    if (!rk) {
        if (escape_confidence == escape_target)
            escape_confidence = (sword)(-(escape_target / 2));
        else if (escape_confidence > 0) escape_confidence--;
        else if (!escape_confidence) data_type_not_tab++;
        if ((data_type_in_tab << 8) / data_type_not_tab > VT) {
            if (escape_target > 6) escape_target--;
            if (escape_confidence > escape_target) escape_confidence = escape_target;
            data_type_in_tab = data_type_not_tab = 1;
        }
        else if ((data_type_not_tab << 8) / data_type_in_tab > VT) {
            if (escape_target < 14) escape_target++;
            data_type_in_tab = data_type_not_tab = 1;
        }
        if (Rg > 0) return -1;
        Max = 0;
    }
    else {
        /* a hit: walk the escape_confidence ladder the other way */
        if (escape_confidence < escape_target) escape_confidence++;
        else data_type_in_tab++;
        if ((data_type_in_tab << 8) / data_type_not_tab > VT) {
            if (escape_target > 6) escape_target--;
            if (escape_confidence > escape_target) escape_confidence = escape_target;
            data_type_in_tab = data_type_not_tab = 1;
        }
        else if ((data_type_not_tab << 8) / data_type_in_tab > VT) {
            if (escape_target < 14) escape_target++;
            data_type_in_tab = data_type_not_tab = 1;
        }
        /* pack path: code the length of the predicted run */
        if (Rg > 0) {
            *Pr = Pr_L;
            for (SmL = 0L, len_group = l1 = 0; l1 < max_len; l1++)
                if ((TPL + l1)->V + Pr_L < in_stream + len_data - *ptr - 1) {
                    if (slot_freq[l1].P) {
                        slot_freq[l1].P -= slot_freq[l1].P >> 2;
                        slot_freq[len_group].P = (TPL + l1)->P + MaxStrNodes * (slot_freq[l1].P +
                                        top_bit_pos(slot_freq[l1].P + 2));
                        slot_freq[len_group].V = (TPL + l1)->V;
                    }
                    else slot_freq[len_group] = *(TPL + l1);
                    SmL += slot_freq[len_group++].P;
                }
            if (SmL < 0L) SmL = normalize_sum(slot_freq, len_group, SmL);
            return (sshort)(Pr_L + range_step(slot_freq, len_group,
                           copy_match_run((sshort)Max, in_stream + len_data, *ptr + 1) - Pr_L - 1,
                           len_low, SmL));
        }
        /* unpack path: restore the coded walk position, then re-walk to the end */
        ptr += (rk = deconvert(rk)); l1 = bl1; l2 = bl2;
        ptr2 = bptr + 1; ptr1 = bptr - 1;
        for (f = 1, Pr_L = len_freq = 0, pzs1 = -1, pzs2 = 1; l1 || l2;) {
            if (l2 >= l1) {
                if (pzs2 == rk) f = 0;
                else if (f) {
                    if ((len_freq = measure_match_run_swapped(in_stream + len_data, *ptr + 1, *ptr2 + 1)) > Pr_L)
                        Pr_L = len_freq;
                }
                else if ((len_freq = measure_match_run_bounded(in_stream + len_data, *ptr2 + 1, *ptr + 1)) > Pr_L)
                    slot_freq[*(I_TPL + len_freq - Pr_L - 1) - TPL].P++;
                if (pzs2 < (funnel_width / 2 - 1)) pzs2++;
                else { l2 = 0; continue; }
                if (++ptr2 > ptr_in_list_end) l2 = 0;
                else { l2 = bit_match_len(*ptr2, in_stream + len_data - 1, len_group);
                       l2 = EVR(l2, pzs2);
                     }
            }
            else {
                if (pzs1 == rk) f = 0;
                else if (f) {
                    if ((len_freq = measure_match_run_swapped(in_stream + len_data, *ptr + 1, *ptr1 + 1)) > Pr_L)
                        Pr_L = len_freq;
                }
                else if ((len_freq = measure_match_run_bounded(in_stream + len_data, *ptr1 + 1, *ptr + 1)) > Pr_L)
                    slot_freq[*(I_TPL + len_freq - Pr_L - 1) - TPL].P++;
                if (pzs1 > (-funnel_width / 2)) pzs1--;
                else { l1 = 0; continue; }
                if (--ptr1 < ptr_in_list) l1 = 0;
                else { l1 = bit_match_len(*ptr1, in_stream + len_data - 1, len_group);
                       l1 = EVR(l1, -pzs1);
                     }
            }
        }
        for (*Pr = Pr_L, SmL = 0L, len_group = l1 = 0; l1 < max_len; l1++)
            if ((TPL + l1)->V + Pr_L < in_stream + len_data - *ptr - 1) {
                if (slot_freq[l1].P) {
                    slot_freq[l1].P -= slot_freq[l1].P >> 2;
                    slot_freq[len_group].P = (TPL + l1)->P + MaxStrNodes * (slot_freq[l1].P +
                                    top_bit_pos(slot_freq[l1].P + 2));
                    slot_freq[len_group].V = (TPL + l1)->V;
                }
                else slot_freq[len_group] = *(TPL + l1);
                SmL += slot_freq[len_group++].P;
            }
        if (SmL < 0L) SmL = normalize_sum(slot_freq, len_group, SmL);
        Max = (word)copy_match_run(Pr_L + 1 + range_step(slot_freq, len_group, -1, len_low, SmL),
                             in_stream + len_data, *ptr + 1);
        if (Max == max_len) {
            Dc->L = 0; memset(Dc->M, 0, 32);
            return (sshort)(Max - 1);
        }
    }
    /* collect the symbols to exclude from the literal table */
    {
        while (pz1) {
            if (measure_match_run(in_stream + len_data, *(bptr + pz1) + 1) >= Max)
                if (!get_bit(Dc->M, *(*(bptr + pz1) + 1 + Max)) &&
                    *(bptr + pz1) + 1 + Max < in_stream + len_data) {
                    set_bit(Dc->M, Dc->D[Dc->L].V =
                        (sshort)*(*(bptr + pz1) + 1 + Max));
                    Dc->L++;
                }
            pz1++;
        }
        while (pz2) {
            if (measure_match_run(in_stream + len_data, *(bptr + pz2) + 1) >= Max)
                if (!get_bit(Dc->M, *(*(bptr + pz2) + 1 + Max)) &&
                    *(bptr + pz2) + 1 + Max < in_stream + len_data) {
                    set_bit(Dc->M, Dc->D[Dc->L].V =
                        (sshort)*(*(bptr + pz2) + 1 + Max));
                    Dc->L++;
                }
            pz2--;
        }
    }
    return (sshort)(Max - 1);
}

/* role: (unlisted) literal coder - code the last literal through the prediction context */
/* Coding/decoding of the last symbol with prediction */
sshort process_symbol(prob_cell **I_TPC, prob_cell *TPC, word len_data,
                    word len_to_pred, word len_string, word *len_low, s32 SmC, sshort Rg)
{
    prob_cell Tmp[LTC], *Tu;
    word len_group, l1, l2;
    byte **ptr, **ptr1, **ptr2;
    sshort pzs1, pzs2;
    s32 SPr;
    /* no context at all: code the literal over the plain table */
    if (!len_data) return range_step(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(in_stream + len_data + len_string),
                          len_low, SmC);
    /* dichotomy: locate the position in the pointer list */
    ptr = localize_slot(ptr_in_list - 1, len_to_pred + 2, in_stream + len_data + len_string - 1);
    len_group = SB(len_to_pred);
    pzs1 = pzs2 = 0; l1 = l2 = 0;
    if (ptr > ptr_in_list) { l1 = bit_match_len(*(ptr - 1), in_stream + len_data + len_string - 1, len_group); pzs1 = -1; }
    if (ptr < ptr_in_list_end) { l2 = bit_match_len(*(ptr + 1), in_stream + len_data + len_string - 1, len_group); pzs2 = 1; }
    if (!(l1 + l2)) return range_step(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(in_stream + len_data + len_string),
                                 len_low, SmC);
    l1 = EVRFB(l1); l2 = EVRFB(l2);
    /* the walk: drop each context weight into the cell of the byte it predicts */
    memset(Tmp, 0, LTC * sizeof(prob_cell));
    for (SPr = 0L, ptr2 = ptr + 1, ptr1 = ptr - 1; l1 || l2;) {
        if (l2 >= l1) {
            if ((Tu = *(I_TPC + *(*ptr2 + 1)))->P)
                { Tmp[Tu - TPC].P += l2; SPr += l2; }
            if (pzs2 < (funnel_width / 2 - 1)) pzs2++;
            else { l2 = 0; continue; }
            if (++ptr2 > ptr_in_list_end) l2 = 0;
            else { l2 = bit_match_len(*ptr2, in_stream + len_data + len_string - 1, len_group);
                   l2 = EVRFB(l2);
                 }
        }
        else {
            if ((Tu = *(I_TPC + *(*ptr1 + 1)))->P)
                { Tmp[Tu - TPC].P += l1; SPr += l1; }
            if (pzs1 > (-funnel_width / 2)) pzs1--;
            else { l1 = 0; continue; }
            if (--ptr1 < ptr_in_list) l1 = 0;
            else { l1 = bit_match_len(*ptr1, in_stream + len_data + len_string - 1, len_group);
                   l1 = EVRFB(l1);
                 }
        }
    }
    { s32 Lsmc;
    /* mix the context weights into the plain table, then code over the mix */
    for (Lsmc = SmC, len_group = l1 = 0; l1 < LTC; l1++)
        if ((TPC + l1)->P) {
            if (Tmp[l1].P) {
                SmC -= (TPC + l1)->P;
                SmC += (Tmp[len_group].P = (TPC + l1)->P +
                        (top_bit_pos(Tmp[l1].P >> 11) + 1) *
                        range_mul_div(Lsmc, Tmp[l1].P, SPr));
                Tmp[len_group++].V = (TPC + l1)->V;
            }
            else Tmp[len_group++] = *(TPC + l1);
        }
    }
    if (SmC < 0L) SmC = normalize_sum(Tmp, len_group, SmC);
    return range_step(Tmp, len_group, (Rg < 0) ? -1 : (sshort)*(in_stream + len_data + len_string), len_low, SmC);
}

/* role: (unlisted) codec driver - run one whole pack or unpack pass over the frame */
/* pack/unpack function. Lc==-1 packs, otherwise unpacks.
 * len_now - the size of the unpacked data (bytes)
 * Returns the length of the output data (bytes) */
word pack_unpack(word len_now, word Lc)
{
    word len_low;    /* code length in bits */
    word len_data;    /* number of processed bytes */
    word len_to_pred;   /* current frame size of associative coding */
    word i;
    sshort Pr, len_string, Lst, Rg;
    s32 SmC, SmL;
    prob_cell *TPL, **I_TPL, *TPC, **I_TPC;
    STACK SC, SL;
    DLCR Dc;
    /* THE 16 MiB REFUSAL IS THE ORIGINAL'S OWN LINE, not a port guard: the published
     * source opens pac_unpac with `Ld=0; if(Ln>0x00ffffff) goto m1;`
     * (port/v0_ac/raw/AC.orig.c:616), kept verbatim here. MEASURED on the native 32-bit
     * EXE (OW32 dos4g under DOS/32A/QEMU): on a 16 777 217-byte member it
     * prints `CRC= 7DF04577  Ln= 16777217` and then `File can't be compressed`, no
     * archive. That the refusal is this guard and NOT memory pressure was proven by a
     * one-immediate control build (`cmp edx,0xffffff` -> `cmp edx,0x0fffffff`, file
     * offset 0x3531 of AC.EXE): in the same 96 MB guest the control prints the same CRC
     * line and then `P= 0  D= 16769181` progress markers, i.e. both 17 MB buffers and
     * all seven tables were allocated and the coding loop ran. Evidence:
     * the native 32-bit EXE run. */
    len_data = 0;
    if (len_now > 0x00ffffff) return 0;
    /* the length header keeps only its top byte */
    wr32(in_stream_base, rd32(in_stream_base) & 0xFF000000L);
    if (frame_size > len_now) frame_size = len_now;
    /* allocate the pointer list (with an explicit guard slot at index 0),
     * the two step rings and the four tables; a later failure frees exactly
     * what the earlier steps took */
    {
        byte **Pb_base = malloc((frame_size + max_len + 2 + 1) * sizeof(void **));
        if (!Pb_base) return 0;
        Pb_base[0] = NULL;
        SC.S = (sshort *)malloc(MaxSymbols * sizeof(sshort));
        if (!SC.S) { free(Pb_base); return 0; }
        SL.S = (sshort *)malloc(MaxStrNodes * sizeof(sshort));
        if (!SL.S) { free(SC.S); free(Pb_base); return 0; }
        TPC = (prob_cell *)malloc(LTC * sizeof(prob_cell));
        if (!TPC) { free(SL.S); free(SC.S); free(Pb_base); return 0; }
        I_TPC = (prob_cell **)malloc(LTC * sizeof(prob_cell *));
        if (!I_TPC) { free(TPC); free(SL.S); free(SC.S); free(Pb_base); return 0; }
        TPL = (prob_cell *)malloc(max_len * sizeof(prob_cell));
        if (!TPL) { free(I_TPC); free(TPC); free(SL.S); free(SC.S); free(Pb_base); return 0; }
        I_TPL = (prob_cell **)malloc(max_len * sizeof(prob_cell *));
        if (!I_TPL) { free(TPL); free(I_TPC); free(TPC); free(SL.S); free(SC.S); free(Pb_base); return 0; }
        /* seed: flat literal table, flat length table, empty rings, full interval */
        escape_target = 14; data_type_in_tab = data_type_not_tab = 1;
        for (SmC = LTC, i = 0; i < LTC; i++) {
            (TPC + i)->P = 1L; (TPC + i)->V = (sshort)i; *(I_TPC + i) = TPC + i;
        }
        for (SmL = (s32)max_len, i = 0; i < max_len; i++) {
            (TPL + i)->P = 1; (TPL + i)->V = (sshort)i; *(I_TPL + i) = TPL + i;
        }
        Bp.L = 0L; Bp.H = (u32)(-1); in_stream_end = in_stream + len_now; len_string = 0;
        memset(SC.S, -1, MaxSymbols * sizeof(sshort));
        memset(SL.S, -1, MaxStrNodes * sizeof(sshort));
        SC.L = MaxSymbols; SL.L = MaxStrNodes; SC.O = SL.O = 0;
        {
            /* seed the length table with a cheap-skew ladder: short runs dominate */
            word b[6] = { 45, 13, 10, 7, 5, 4 };
            sshort j;
            for (j = 0; j < 6; j++)
                for (i = b[j]; i; i--)
                    SmL = adjust_pred_table(&SL, I_TPL, TPL, max_len, j, SmL, step_lengths);
        }
        /* Rg: +1 packs, -1 unpacks. (Lc+1) - the original's 16-bit wrap:
         * for Lc=0xFFFF (word -1) the sum gives 0 in unsigned int16, not 65536 */
        for (Rg = (word)(Lc + 1) ? -1 : 1, ptr_in_list_end = ptr_in_list = Pb_base + 1,
             range_sbt = escape_confidence = len_to_pred = len_low = len_data = 0;
             len_data < len_now; len_data = insert_pointers(len_data, len_string, &len_to_pred)) {
        /* the match pass: walk the analogies, then step the length table */
        if ((len_string = funnel_analogies(&Dc, I_TPL, TPL, len_data, len_to_pred, SmL, &len_low, Rg, &Pr)) >= (sshort)0) {
            SmL = adjust_pred_table(&SL, I_TPL, TPL, max_len, (sshort)(len_string - Pr), SmL, step_lengths);
            len_string++;
        }
        else len_string = 0;
        if (in_stream + len_data + len_string < in_stream_end && (!len_string || Dc.L)) {
            s32 SmC_L;
            /* the literal pass: with exclusions, code over the table minus them */
            if (Dc.L) {
                for (SmC_L = SmC, i = 0; i < Dc.L; i++) {
                    SmC_L -= (Dc.D[i].P = (*(I_TPC + Dc.D[i].V))->P);
                    (*(I_TPC + Dc.D[i].V))->P = 0L;
                }
                if (!len_string)
                    Lst = (sshort)(*(in_stream + len_data + len_string) =
                        (byte)range_step(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(in_stream + len_data + len_string),
                                    &len_low, SmC_L));
                else
                    Lst = (sshort)(*(in_stream + len_data + len_string) =
                        (byte)process_symbol(I_TPC, TPC, len_data, len_to_pred, len_string, &len_low, SmC_L, Rg));
                for (i = 0; i < Dc.L; i++)
                    (*(I_TPC + Dc.D[i].V))->P = Dc.D[i].P;
            }
            else
                Lst = (sshort)(*(in_stream + len_data + len_string) =
                    (byte)range_step(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(in_stream + len_data + len_string),
                                &len_low, SmC));
            len_string++;
            /* the literal is coded: step its weight, and print the progress */
            SmC = adjust_pred_table(&SC, I_TPC, TPC, LTC, Lst, SmC, step_symbols);
        }
        if (!((len_low >> 3) & 0x3F))
            printf("P= %-2u D= %-8u\r", len_low * 100 / ((len_data + len_string) << 3),
                   (word)(len_now - (len_data + len_string)));
    }
    /* flush the interval, then write the plain length into the header */
    len_low = range_renormalize(len_low);
    if (Rg > 0) wr32(out_stream - sizeof(u32) + 1,
                     rd32(out_stream - sizeof(u32) + 1) | (u32)len_now);
    /* release the whole ladder in reverse order, then the pointer list */
    free(I_TPL);
    free(TPL);
    free(I_TPC);
    free(TPC);
    free(SL.S);
    free(SC.S);
    free(Pb_base);
    }
    if (!len_data) return 0;
    if (Rg > 0) return (word)(((len_low - 1) >> 3) + sizeof(u32));
    return len_now;
}

/* role: (unlisted) public API - compress one buffer and return the coded length */
/* Compression function. Buf - data, len_now - length (bytes),
 * kg - compression coefficient [0..9999], 0 - maximum.
 * ls - the associative-coding frame size 1024..262144
 * Returns the length of the compressed data (bytes) or 0. */
word pack(byte *Buf, word len_now, sword kg, word ls)
{
    out_stream = Buf + sizeof(u32) - 1; compression_level = 17 + kg; frame_size = ls;
    if (NULL == (in_stream_base = (byte *)malloc(len_now + sizeof(u32) - 1))) return 0;
    in_stream = in_stream_base + sizeof(u32) - 1;
    memcpy(in_stream, Buf, len_now);
    memset(Buf, 0, len_now + sizeof(u32) - 1 + (len_now >> 6));
    len_now = pack_unpack(len_now, (word)(-1));
    free(in_stream_base);
    return len_now;
}

/* role: (unlisted) public API - decompress one buffer, free it, and return the plain text */
/* Decompression function. Buf - compressed data, *Lni - length.
 * Returns a pointer to the decompressed data or NULL.
 * Buf memory is freed. */
byte * unpack(byte *Buf, word *Lni, sword kg, word ls)
{
    word len_now;
    out_stream = Buf + sizeof(u32) - 1; compression_level = 17 + kg; frame_size = ls;
    len_now = (word)(0x00ffffff & rd32(Buf));
    if (NULL != (in_stream_base = (byte *)malloc(len_now + sizeof(u32) - 1))) {
        in_stream = in_stream_base + sizeof(u32) - 1;
        if (!(len_now = pack_unpack(len_now, 1))) { free(in_stream_base); in_stream_base = NULL; len_now = 0; }
        else memmove(in_stream_base, in_stream, len_now);
    }
    else len_now = 0;
    *Lni = len_now; free(Buf);
    return in_stream_base;
}

/* role: (unlisted) CLI - parse the command line, run the codec, write the output file */
int main(int argc, char **argv)
{
    FILE *fp;
    byte *Buf;
    word len_now, ls;
    time_t Tm;
    sword kg;
    if (argc < 4) {
        puts("\
 Demonstration of the data compression stream algorithm by the\n\
associative coding method.\n\
The best results are achieved on heavily abundant data (*.asm *.dbf *.txt).\n\
Author of the algorithm and the program: Buyanovsky Georgii.(08.08.1994.)\n\
The author is looking for a highly paid job on the Information Theory,\n\
taskes of forecast, images recognition, tasks of discrete optimization.\n\
480082 CIS, Republic of Kazakhstan Alma-Ata, s.Valikhanova,10/2.\n\
t.(home) 8_327_2_271317.\n\
Format: AC c|d source dest [Kc] [bNN]\n\
c - compressing     d - decompressing,\n\
bNN- NN==Size of frame (1024..262144-maximum compressing),default 262144 ,\n\
 Kc- Lavel compressing [0..9999]  0 -maximum compressing, default - 2 .\n\
");
        return 0;
    }
    ls = default_frame_size; kg = 2;
    if (argc > 4) {
        if (*argv[4] == 'b') ls = (word)atoi(argv[4] + 1);
        else                 kg = (sword)atoi(argv[4]);
    }
    if (argc == 6) {
        if (*argv[5] == 'b') ls = (word)atoi(argv[5] + 1);
        else                 kg = (sword)atoi(argv[5]);
    }
    if ((fp = fopen(argv[2], "rb")) == NULL) { puts("File source not found"); return 0; }
    fseek(fp, 0L, SEEK_END); len_now = (word)ftell(fp); rewind(fp);
    if ((Buf = malloc(len_now + sizeof(u32) - 1 + (len_now >> 6))) == NULL) {
        fclose(fp); puts("Out of memmory"); return 0;
    }
    fread(Buf, 1, len_now, fp); fclose(fp);
    Tm = time(NULL);
    if (*argv[1] == 'c') {
        printf("CRC= %-16X Ln= %-9u\n", calc_crc(len_now, Buf, 0, 0x8005), len_now);
        if (!(len_now = pack(Buf, len_now, kg, ls))) {
            free(Buf); puts("File can't be compressed"); return 0;
        }
    }
    else {
        if (NULL == (Buf = unpack(Buf, &len_now, kg, ls))) {
            puts("File can't be decompressed"); return 0;
        }
        printf("CRC= %-16X Ln= %-9u\n", calc_crc(len_now, Buf, 0, 0x8005), len_now);
    }
    if ((fp = fopen(argv[3], "wb+")) == NULL) { free(Buf); puts("File dest not found"); return 0; }
    fclose(fp);
    if ((fp = fopen(argv[3], "ab+")) == NULL) { free(Buf); puts("File dest not found"); return 0; }
    if (fwrite(Buf, 1, len_now, fp) != len_now) puts("Error writing to file...");
    fclose(fp);
    free(Buf);
    printf("Size_out= %-9u Time = %-9ld sec.\n\
Processing sucsessful finished !\n", len_now, (long)(time(NULL) - Tm));
    return 1;
}