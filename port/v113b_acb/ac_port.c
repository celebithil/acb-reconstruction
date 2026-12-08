/* ac_port.c - ACB 1.13b kernel, byte-exact flat-memory transcription.
 * Deltas from the v102c (1.02c) kernel live in port/v113b_acb/ALGORITHM.md.
 *
 * Native data model kept: the whole 8 MiB flat image is modelled by
 * g113_mem[], indexed by the RUNTIME flat address the original uses, so every
 * byte the original touches lives at the same offset and the port is
 * structurally deterministic.  The .data blobs (code buffer + config, banner
 * + config) are re-seeded on every API entry from acb_seed.h.
 *
 * Scope notes (conscious elisions, per project policy):
 *   - the CRC gate cell is satisfied by seeding, never recomputed;
 *   - the two structurally unreachable hooks are transcribed but never fire;
 *   - progress prints are cosmetic and kept;
 *   - the two weight-adjustment rings are structural and kept;
 *   - aborts use the ctx_aborted flag plus the unwinding re-invoke.
 *
 * The measured sides of the context walkers, with their native addresses,
 * are port/v113b_acb/LABEL_ROLES.md; the rung's gates are
 * port/v113b_acb/README.md.
 *
 * Built as: gcc -m32 -O2 -Wall -DNDEBUG acb.c ac_port.c -lm
 */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

/* ---------------------------------------------------------------- trace gate
 * These ten trace sites sit inside the walk/DFS/spill
 * inner loops. Measured on a 200 KB input: 82 024 247 bytes of
 * stderr, 1 535 991 lines, every line trace text and not one byte a real
 * diagnostic.  `WALK-PLAIN enter
 * fcnt=0 abort=0` repeats identically, so it does not even carry varying data.
 *
 * The hazard is concrete: any instrument that captures stderr drowns in it.  The
 * stdout gate escapes only because it silences stderr, verified with a
 * separate 2>&1 run rather than read off the gate's own numbers.
 *
 * The trace is OFF unless ACB_TRACE is set in the environment.  The calls stay
 * in the source -- they are the instrument for the walk/DFS/spill questions --
 * but they do not fire by default.  The
 * switch is read once, so the hot loop pays one predictable branch and not a
 * getenv() per iteration.
 *
 * Falsifiable in one command:
 *   ACB_TRACE=1 ./acb ... 2>err.txt   -> trace returns, byte count as above
 *   (unset)          ./acb ... 2>err.txt   -> 0 bytes
 * and neither may move a single byte of the produced archive (66 md5 SHIFTED=0).
 */
static int acb_trace_state = -1;

/* role: (unlisted) trace gate - read ACB_TRACE once; traced paths print only when it is set
 * interface: no parameters; returns 1 when ACB_TRACE is set in the environment (read once and
 *            cached), 0 otherwise. */
static int acb_trace(void) {
    if (acb_trace_state < 0) acb_trace_state = getenv("ACB_TRACE") ? 1 : 0;
    return acb_trace_state;
}
#define ACB_TRACE(...) do { if (acb_trace()) fprintf(stderr, __VA_ARGS__); } while (0)
#include <stdarg.h>
#include <time.h>
#include "acb_seed.h"

/* -- types ---------------------------------------------------------------- */
typedef uint32_t u32;
typedef int32_t  s32;
typedef uint64_t u64;
typedef int64_t  s64;
typedef uint8_t  u8;
typedef int8_t   s8;

/* =======================================================================
 * flat-memory model
 * flat 8 MB array g113_mem (BSS-zero == EXE startup state; the two .data
 * blobs are re-seeded at every API entry exactly as the image provides
 * them). Every byte the original touches exists at the same offset here,
 * so determinism is structural - no "equivalent" rewriting.
 * ======================================================================= */

typedef uint16_t u16;

/* -- flat memory + accessors --------------------------------------------- */
static u8 g113_mem[8388608];

/* role: (unlisted) memory accessor - read one dword at a flat-image offset
 * interface: off = flat-image byte offset [in]; returns the little-endian dword stored there. */
static u32 g113_read_dword(u32 off) { u32 v; memcpy(&v, g113_mem + off, 4); return v; }
/* role: (unlisted) memory accessor - write one dword at a flat-image offset
 * interface: off = flat-image byte offset [in]; value = the dword to store [in]; returns nothing. */
static void g113_write_dword(u32 off, u32 value) {
    memcpy(g113_mem + off, &value, 4);
    if (off >= 102636 && off < 104684 && value > 1000000u)
        ACB_TRACE("BWMOD-W@%06x=%u\n", off, value);
}
/* role: (unlisted) memory accessor - read one word at a flat-image offset
 * interface: off = flat-image byte offset [in]; returns the little-endian word stored there. */
static u16 g113_read_word(u32 off) { u16 v; memcpy(&v, g113_mem + off, 2); return v; }
/* role: (unlisted) memory accessor - write one word at a flat-image offset
 * interface: off = flat-image byte offset [in]; value = the word to store [in]; returns nothing. */
static void g113_write_word(u32 off, u16 value) { memcpy(g113_mem + off, &value, 2); }
/* role: (unlisted) memory accessor - read one byte at a flat-image offset
 * interface: off = flat-image byte offset [in]; returns the byte stored there. */
static u8 g113_read_byte(u32 off) { return g113_mem[off]; }
/* role: (unlisted) memory accessor - write one byte at a flat-image offset
 * interface: off = flat-image byte offset [in]; value = the byte to store [in]; returns nothing. */
static void g113_write_byte(u32 off, u8 value) { g113_mem[off] = value; }

/* role: (unlisted) bit helper - test one bit at a flat-image offset
 * interface: bitmap = flat-image byte base of the bit map [in]; bitnum = bit index, LSB-first
 *            inside each byte [in]; returns the bit value 0/1. */

static int g113_bit_test(u32 bitmap, u32 bitnum) { return (g113_mem[bitmap + (bitnum >> 3)] >> (bitnum & 7)) & 1; }
/* role: (unlisted) bit helper - toggle one bit at a flat-image offset
 * interface: bitmap = flat-image byte base of the bit map [in]; bitnum = bit index, LSB-first
 *            inside each byte [in]; returns nothing; XORs that bit. */
static void g113_bit_toggle(u32 bitmap, u32 bitnum) {
    u32 a = bitmap + (bitnum >> 3);
    g113_mem[a] ^= (u8)(1u << (bitnum & 7));
}

/* role: (unlisted) bit helper - return the index of the highest set bit
 * interface: v = a 32-bit value [in]; returns the index of its highest set bit (0 for 0). */

static u32 g113_log2_floor(u32 v) { u32 r = 0; while (v >>= 1) r++; return r; }

/* role: (unlisted) bit helper - rotate left through the carry, n in 1..31
 * interface: v = the value to rotate [in]; n = rotation count, 1..31 [in]; carry_bit = the carry cell,
 *            set to the last bit rotated out [in/out]; returns the rotated value. */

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

static int ctx_aborted;

/* -- walk frame helpers --------------------------------------------------- */
/* role: walk_unwind (R16) - walk/DFS unwinder: raise the abort flag
 * interface: no parameters; returns nothing; sets the abort flag (ctx_aborted) so the walk/DFS
 *            unwinds at its next checkpoint (R16). */

static void g113_walk_unwind(void) { ctx_aborted = 1; }
/* role: walk_abort_clamp (R18) - abort entry: clamp the counter, raise the flag
 * interface: no parameters; returns nothing; clamps the funnel counter cell to 0x35 and raises
 *            the abort flag (R18). */
static void g113_walk_abort_clamp(void) { g113_write_dword(118268, 0x35); ctx_aborted = 1; }

/* role: walk_frame_save (R15) - frame save for the unwinder (no-op in the port)
 * interface: no parameters; returns nothing; a no-op in the port -- the native saves its DFS
 *            frame here (R15). */

static void g113_walk_frame_save(void) { }

/* role: exit_handler_walk (R38) - exit handler table walk (no-op in the port)
 * interface: no parameters; returns nothing; a no-op in the port -- the native walks its exit
 *            handler table here (R38). */

static void g113_exit_walk(void) { }

/* role: seed_image_blobs (R37) - re-seed the image .data blobs at API entry
 * interface: no parameters; returns nothing; copies the two .data image blobs (code buffer at
 *            39840, config at 50132) back into the flat image at every API entry (R37). */
/* -- seeds (.data image blobs; re-seeded at every API entry) ------------- */
static void g113_seed_image_blobs(void) {
    memcpy(g113_mem + 39840, acb_seed_v113_code, sizeof(acb_seed_v113_code)); /* 1745 B */
    memcpy(g113_mem + 50132, &acb_seed_v113_config, sizeof(acb_seed_v113_config)); /* 138 B */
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
    u32 tmp, ts, ptr, hp, cnt;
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
    ts = (text_bitpos >> 3) + 118912;
    g113_write_dword(118280, ts);                      /* compare ptr */
    cnt = 256;
    scan_len = 256;
    ts = ts - scan_start + 1;
    if (ts < cnt) scan_len = ts;
    tmp = g113_read_dword(118240) - g113_read_dword(118280) + 1;
    if (tmp < scan_len) scan_len = tmp;

    tot = 0;
    ts = 106732;
    hp = 102220;
    lim = g113_read_byte(118268);
    iter = 1;
    for (;;) {
        if (iter >= lim) break;
        ptr = g113_read_dword(hp + 4);
        ptr = (u32)0 - ptr;
        ptr >>= 3;
        ptr += 118912;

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
                tmp = g113_read_dword(hp);                  /* funnel slot count */
                g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
                tot += tmp;
            } else {
                g113_write_dword(tmp * 4 + 105708, ts);    /* head[len] = slot */
                g113_write_dword(ts + 4, tmp);              /* slot.sym = len */
                tmp = (u32)(u8)(lim - iter);
                tmp >>= 1;
                tmp += g113_read_dword(hp);
                g113_write_dword(ts, tmp);
                tot += tmp;
                ts += 8;
            }
        }
        hp += 8; iter++;
    }

    ntx = (ts - 106732) >> 3;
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
                ts = g113_read_dword(ptr + 4);
                g113_write_dword(ts * 4 + 105708, 0);
                hp = ts * 8 + 108780;
                ts = g113_read_dword(hp);
                g113_write_dword(ptr, ts);
                tmp += ts;
                g113_write_dword(hp, tmp);
                ptr += 8; cnt--;
            } while (cnt != 0);
        }
    }
    if (scan_len < 256) {
        ts = g113_read_dword(118256);
        cnt = scan_len;
        ptr = cnt * 8 + 108780;
        cnt = 256 - scan_len;
        do {
            ts -= g113_read_dword(ptr);
            ptr += 8;
            cnt--;
        } while (cnt != 0);
        leftover = ts;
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
        hp = 108780;
        cnt = ntx;
        do {
            tmp = g113_read_dword(ptr + 4);
            ts = g113_read_dword(ptr);
            g113_write_dword(hp + tmp * 8, ts);        /* LCP count = ts count */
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
    u32 e, tmp, ts, cnt, ptr, hp;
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
    ts = g113_read_dword(118304);
    if (ts >= 768) tmp <<= 1;
    if (ts >= 895) tmp <<= 1;
    if (ts >= 1111) tmp <<= 1;
    if (ts >= 1391) tmp <<= 1;
    if (ts >= 1599) tmp <<= 1;
    if (ts >= 1807) {
        tmp <<= 1;
        g113_write_dword(118300, 4096);
        g113_write_dword(118296, 8192);
        g113_write_dword(118292, 16384);
    }
    if (ts >= 2049) tmp <<= 2;
    if (tmp != g113_read_dword(118352)) {
        tmp = tmp - g113_read_dword(118352);
        g113_write_dword(118352, g113_read_dword(118352) + tmp);
        cnt = 256;
        ptr = 102636;
        ts = g113_read_dword(118252);
        do {
            ts += tmp;
            g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
            ptr += 8; cnt--;
        } while (cnt != 0);
        g113_write_dword(118252, ts);
    }

    b1 = 0; b2 = 0;
    tmp = sym;
    if ((s32)tmp >= 0) {
        hp = g113_read_dword(tmp * 4 + 104684);        /* head[sym] */
        ts = g113_read_dword(hp);
        g113_write_dword(hp, 0);                        /* count = 0 */
        b1 = ts;
        g113_write_dword(118252, g113_read_dword(118252) - ts);
    }
    if ((s32)sym < 0 || sym != g113_read_dword(118356)) {
        tmp = g113_read_dword(118356);
        if ((s32)tmp >= 0) {
            hp = g113_read_dword(tmp * 4 + 104684);
            ts = g113_read_dword(hp);
            g113_write_dword(hp, 0);
            b2 = ts;
            g113_write_dword(118252, g113_read_dword(118252) - ts);
        }
    }
    n2 = 0;
    if (g113_read_dword(118268) != 0) {
        tot2 = 0;
        ts = 106732;
        hp = 102212;
        cnt = g113_read_dword(118268);
        rem = (u8)cnt; hits = 0;
        for (;;) {
            ptr = g113_read_dword(hp + 4);
            ptr = (u32)0 - ptr;
            ptr >>= 3;
            tmp = g113_read_byte(ptr + 118912);
            if (tmp == sym) {
                hp += 8;
                hits = (u8)(hits + 1);
            } else {
                ptr = g113_read_dword(tmp * 4 + 105708);
                if (ptr != 0) {
                    tmp = g113_read_dword(hp);                  /* funnel count */
                    g113_write_dword(ptr, g113_read_dword(ptr) + tmp);
                    tot2 += tmp;
                    hp += 8;
                } else {
                    g113_write_dword(tmp * 4 + 105708, ts);
                    g113_write_dword(ts + 4, tmp);                  /* sym = byte */
                    tmp = g113_read_dword(hp);                      /* funnel count */
                    g113_write_dword(ts, tmp);                      /* count (no >>1 formula) */
                    tot2 += tmp;
                    ts += 8; hp += 8;
                }
            }
            rem = (u8)(rem - 1);
            if (rem == 0) break;
        }
        n2 = (ts - 106732) >> 3;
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
        ts = g113_read_dword(118268) - n2;
        {   u64 p1 = (u64)tmp * ts;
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
            ts = g113_read_dword(ptr + 4);
            g113_write_dword(ts * 4 + 105708, 0);
            hp = g113_read_dword(ts * 4 + 104684);
            ts = g113_read_dword(hp);
            g113_write_dword(ptr, ts);
            tmp += ts;
            g113_write_dword(hp, tmp);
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
        hp = 104684;
        cnt = n2;
        do {
            u32 head;
            tmp = g113_read_dword(ptr + 4);
            ts = g113_read_dword(ptr);
            head = g113_read_dword(hp + tmp * 4);
            g113_write_dword(head, ts);
            ptr += 8; cnt--;
        } while (cnt != 0);
    }

    tmp = sym;
    if ((s32)tmp >= 0) {
        hp = g113_read_dword(tmp * 4 + 104684);
        g113_write_dword(hp, b1);
        g113_write_dword(118252, g113_read_dword(118252) + b1);
    }
    if ((s32)sym < 0 || sym != g113_read_dword(118356)) {
        tmp = g113_read_dword(118356);
        if ((s32)tmp >= 0) {
            hp = g113_read_dword(tmp * 4 + 104684);
            g113_write_dword(hp, b2);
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

/* -- model emit + tree walks (funnel/leaf/context collectors) -------------- */
/* role: emit_funnel_slot_enc (R13) - write one funnel slot, no byte dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: slot = flat-image byte offset of the funnel row to write [in/out, advanced by 8];
 *            budget = remaining row budget cell, decremented [in/out]; marker = the row marker
 *            dword [in]; value = the row value dword [in]; returns the advanced slot (R13). */
static u32 g113_emit_funnel_slot_enc(u32 slot, u32 *budget, u32 marker, u32 value)
{

    if ((s32)*budget <= 0) { g113_walk_abort_clamp(); return slot; }
    if (slot >= 102636)
        ACB_TRACE("SPILL-PLAIN slot=%06x fcnt=%u budget=%u marker=%u value=%d\n",
                slot, g113_read_dword(118268), *budget, marker, (s32)value);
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
static u32 g113_emit_funnel_slot_dec(u32 slot, u32 *budget, u32 marker, u32 value, u32 window_base)
{
    u32 b;
    /* Funnel invariant: never write with an exhausted budget (see
     * g113_emit_funnel_slot_enc). */
    if ((s32)*budget <= 0) { g113_walk_abort_clamp(); return slot; }
    if (slot >= 102636)
        ACB_TRACE("SPILL-DEDUP slot=%06x fcnt=%u budget=%u marker=%u value=%d\n",
                slot, g113_read_dword(118268), *budget, marker, (s32)value);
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
    if (ctx_aborted) return slot;

    cur = node;
    child = g113_read_dword(cur);
    if ((s32)child <= 0) {

        slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
        if (ctx_aborted) return slot;

        child = g113_read_dword(cur + 4);
        if ((s32)child > 0) {
            right = child;
            child = g113_read_dword(right);
            if ((s32)child <= 0) {
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                if (ctx_aborted) return slot;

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
            if (ctx_aborted) return slot;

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
        if (ctx_aborted) return slot;

        child = g113_read_dword(cur + 4);
        if ((s32)child > 0) {
            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
        } else {
            if ((s32)g113_read_dword(cur) > 0) {
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                if (ctx_aborted) return slot;
            }
        }
    } else {
        slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
        if (ctx_aborted) return slot;

        child = g113_read_dword(cur + 4);
        if ((s32)child <= 0) {
            if ((s32)g113_read_dword(cur) > 0) {     /* left.left > 0 (recursed) */
                slot = g113_emit_funnel_slot_dec(slot, budget, marker, child, window_base);
                if (ctx_aborted) return slot;
            }
        } else {
            slot = g113_collect_leaf_rows(child, window_base, slot, budget, marker);
            if (ctx_aborted) return slot;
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
        if (ctx_aborted) return slot;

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
    if (ctx_aborted) return slot;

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
        if (ctx_aborted) return slot;
        c2 = g113_read_dword(node + 4);
        if ((s32)c2 > 0)
            slot = g113_collect_leaf_rows_enc(c2, slot, budget, marker);

        return slot;
    }

    slot = g113_collect_leaf_rows_enc(c1, slot, budget, marker);
    if (ctx_aborted) return slot;
    c2 = g113_read_dword(node + 4);
    if ((s32)c2 <= 0) {

        if ((s32)g113_read_dword(node) > 0)
            slot = g113_emit_funnel_slot_enc(slot, budget, marker, c2);
    } else {
        slot = g113_collect_leaf_rows_enc(c2, slot, budget, marker);
    }
    return slot;
}

/* role: collect_context_rows (R8) - context-row walk, dedup branch (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = trie node pool byte offset to descend from [in]; returns nothing;
 *            consumes one text bit per frame and appends context rows to the global ctx_table. */
static void g113_collect_context_rows(u32 node_off)
{
    u32 node, wbuf, tmp, aux, cnt, slot_sel, pos_bits, walkend;
    u8 winb;
    int step, leaf_stop;

    ACB_TRACE("WALK-DEDUP enter fcnt=%u abort=%d\n", g113_read_dword(118268), ctx_aborted);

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
            /* subtree node_off -> DFS A */
            wbuf = g113_read_dword(118272) - g113_read_dword(118236);
            cnt = g113_read_dword(118260);
            if (cnt != 0) {
                g113_write_dword(118260, g113_read_dword(118260) - 1);
                cnt >>= 1;
                wbuf <<= (cnt & 31);
            }
            cnt = 0x35 - g113_read_dword(118268);
            slot_sel = g113_read_dword(118268) * 8 + 102212;
            ACB_TRACE("DFS-DEDUP fcnt=%u budget=%u slotbase=%06x walkcnt=%u lim=%u\n",
                    g113_read_dword(118268), cnt, slot_sel, g113_read_dword(118272), g113_read_dword(118236));
            cnt = g113_collect_leaf_rows(aux, 118912, slot_sel, &cnt, wbuf);
            if (ctx_aborted) return;           /* DFS budget abort pivot */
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
                ACB_TRACE("LEAFABORT-DEDUP fcnt=%u\n", cnt);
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

    ACB_TRACE("WALK-PLAIN enter fcnt=%u abort=%d\n", g113_read_dword(118268), ctx_aborted);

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
            /* subtree root -> DFS B */
            wbuf = g113_read_dword(118272) - g113_read_dword(118236);
            cnt = g113_read_dword(118260);
            if (cnt != 0) {
                g113_write_dword(118260, g113_read_dword(118260) - 1);
                cnt >>= 1;
                wbuf <<= (cnt & 31);
            }
            cnt = 0x35 - g113_read_dword(118268);
            slot_sel = g113_read_dword(118268) * 8 + 102212;
            ACB_TRACE("DFS-PLAIN fcnt=%u budget=%u slotbase=%06x walkcnt=%u lim=%u\n",
                    g113_read_dword(118268), cnt, slot_sel, g113_read_dword(118272), g113_read_dword(118236));
            cnt = g113_collect_leaf_rows_enc(aux, slot_sel, &cnt, wbuf);
            if (ctx_aborted) return;           /* DFS budget abort pivot */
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
            ACB_TRACE("LEAFABORT-PLAIN fcnt=%u\n", cnt);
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

    ctx_aborted = 0;
    g113_walk_frame_save();
    if ((s32)last_byte >= 0) {
        g113_collect_context_rows(939136);
        if (ctx_aborted) {
            ctx_aborted = 0;
            g113_collect_context_rows(939136);
        }
    } else {
        g113_collect_context_rows_enc(939136);
        if (ctx_aborted) {
            ctx_aborted = 0;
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

/* the session runner is defined after this section (it owns session_init); the
 * context CORE resumes it, so it is forward-declared here. */
static u32 g113_engine_session(u32 file_size);

/* ==========================================================================
 * The v113b (ACB 1.13b) context container: reader, renewal writer,
 * chained-session carry and the model-init skip.
 *
 * Spec: docs/CTX_CONTAINER.md sec.1/2/5/6 and the v108b/v113b/v117a rows of its field
 * table; the committed bytes are the native 1.13b context captures
 * {R2.CTX, R3.CTX, Q2_PLAIN.ACB, Q3_CTX.ACB} and the independent re-derivation
 * is the context-anatomy probe (GREEN). FLAT convention for
 * the 1.13b flat image (65160 B, md5
 * 3a44c0ba7053c0785159bf85eac16c6b): code addresses are IDENTITY
 * (flat[a] == the code byte at a), a data cell DS:x lives at flat[0x3208 + x].
 *
 * THE GEOMETRY IS 1.13b'S OWN, NOT v123c/v129b'S.  1.13b's writer is 0x759b..0x7929
 * and its reader+carry 0x792a..0x7c62.  Both carry SEVENTEEN stamp fields
 * (the leading stamp + SZ + member + idx + fourteen tail fields) and the tail
 * is 10280 bytes (v129b: 92140; v123c: 22492).  The table below is read off that
 * writer's `push <len>; push <dest>; call 0x3538` / `call 0x6ef1` rhythm and
 * confirmed by the exact length identity 8 + (SZ>>3) + (SZ>>6) + 10280 == len
 * on the two committed containers (17732 / 25176) and by the stamp law.
 *
 * THE STAMP IS NOT VERIFIED ON THIS RUNG.  1.13b's reader (0x792a..0x7b44)
 * performs ZERO crc70ad calls -- measured by ctx_anatomy.py sec.H against the
 * image bytes, and re-measured here as a call census: the whole reader window
 * contains no `call 0x6ef1`.  Stamp verification is a v123c innovation.  The
 * reader's validity predicate is therefore the native's own: every one of its
 * seventeen fixed-length reads must return successfully (0x7969 rejects a file
 * of <= 0x100 bytes, and each field read is followed by `or eax,eax / js fail`).
 * The port states that directly, holding the bytes in a buffer: clen > 0x100
 * AND clen >= 8 + (SZ>>3) + (SZ>>6) + 10280.  There is NO member-bound gate in
 * this rung's reader either (the 0x198000-class test is a v123c gate); the only
 * cap on this rung is in the CARRY (0x7b7c, cmp [cursor],0xc8400).  What this
 * section implements is therefore exactly: the length relations plus the
 * reader's own successful reads, with the reserve that a container that is
 * long enough is accepted whatever its stamp.  The writer still PRODUCES a
 * correct stamp (the reader simply never checks it on 1.13b).
 *
 * TWO TAIL ROWS ARE POINTER CELLS.  Rows 1 and 3 (0x800 at [0x1cdcc] and
 * 0x1000 at [0x1cdd4]) name their destination through a cell, exactly as the
 * native writer does it (`push dword [0x1cdcc]`, `push dword [0x1cdd4]`);
 * 110828 / 112876 are the values the session prologue installs at 0x7ef3 /
 * 0x7efd.  g113_ctx_tail_addr() dereferences those two and nothing else.
 *
 * WHAT THIS SECTION DOES NOT DO.  It does not wire the CLI (the `"`-split,
 * b/r/l, the 4-byte tag in the archive header and the Read_Only ban), and it
 * does not read the container from a path: acb113_ctx_load() takes the bytes,
 * the same split as on v123c/v129b; the CLI seam lives in acb.c.
 * ========================================================================== */

/* 1 while a chained session runs with the fresh model init SKIPPED: the
 * native's `0x7f3b jne 0x818d` jumps over 0x7f41..0x818c when the reader
 * returned success.  The wrapper below keeps the skipped range byte-for-byte
 * the port's session_init(). */
static int g113_skip_init;

/* Container tail: fourteen fixed-length fields after [stamp][SZ][member][idx].
 * Sum == 10280 == the committed containers' (len - 8 - (SZ>>3) - (SZ>>6)). */
static const u32 g113_ctx_tail_len[14] = {
    4, 0x800, 4, 0x1000, 0x800, 0x800, 4, 4, 4, 4, 4, 4, 4, 4
};
static const u32 g113_ctx_tail_cell[14] = {
    118216, 118220, 118224, 118228, 102636, 108780, 118352,
    118288, 118292, 118296, 118300, 118304, 118252, 118256
};
#define G113_CTX_TAIL        10280u      /* the sum of g113_ctx_tail_len */
#define G113_CTX_MEMBER_CAP  0xc8400u    /* the CARRY's window cap (0x7b7c) */
#define G113_CTX_MEMBER_BASE 118912u     /* 0x1d080: the model window */
#define G113_CTX_IDX_BASE    7500928u    /* 0x727480: the index bitmap */
#define G113_CTX_SZ_CELL     118316u     /* 0x1ce2c: SZ, the coded size in bits */
#define G113_CTX_MODEL_BASE  102636u     /* 0x190ec: the model table (256*8) */
#define G113_CTX_MODEL_END   104684u     /* 0x198ec */

/* the two tail rows that name a DESTINATION through a cell */
/* role: (unlisted) container tail row - resolve one tail row's destination address */
static u32 g113_ctx_tail_addr(u32 i)
{
    if (g113_ctx_tail_cell[i] == 118220u || g113_ctx_tail_cell[i] == 118228u)
        return g113_read_dword(g113_ctx_tail_cell[i]);
    return g113_ctx_tail_cell[i];
}

/* role: (unlisted) container reader - little-endian dword from four bytes */
static u32 g113_ctx_le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

/* role: crc_reflected (R31) - the container's stamp polynomial and the image self-CRC (the native 0x6ef1)
 * interface: p = bytes [in]; n = byte count [in]; returns the 32-bit remainder.
 * MSB first, one bit at a time:  crc = 0; per byte, per bit from bit 7:
 *     c = bit ^ (crc >> 31); crc <<= 1; if (c) crc ^= 0xfffffff7.
 * The native code shape is `rcl dl,1 / rcl bl,1 / shl eax,1 / rcl bh,1 /
 * cmp bh,bl / xor eax,0xfffffff7`; hand anchors: crc(b"") == 0 and
 * crc(0x80) == 0x640.  The reader on this rung never calls it (see the block
 * header); the writer does, once per non-stamp field, in table order. */
u32 g113_crc70ad(const u8 *p, u32 n)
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

/* role: (unlisted) container writer (the native writer 0x759b) - serialize the live model
 * interface: out = destination [out]; cap = its capacity [in]; returns the byte
 *            count written, or 0 when the buffer cannot hold the container.
 * Layout: [stamp:4 LE][SZ:4 LE][member: SZ>>3][idx: SZ>>6][tail: 10280].
 * The native's rhythm is one `push <dest>; push <len>; call 0x3538` per field
 * interleaved with `push <dest>; push <len>; call 0x6ef1; xor [ebp-4],eax`;
 * after the last field it rewinds to 0 (0x78ea call 0x34b4) and rewrites the
 * 4-byte accumulator (0x78fa).  SZ is read from 0x1ce2c (0x1ce2c is the model
 * cursor's coded-size cell; on the fresh path the session stores it, on the
 * carried path the reader restores it). */
u32 acb113_ctx_write(u8 *out, u32 cap)
{
    u32 sz = g113_read_dword(G113_CTX_SZ_CELL);
    u32 m = sz >> 3, il = sz >> 6;
    u32 need = 8u + m + il + G113_CTX_TAIL, i, p, stamp = 0;

    if (!out || cap < need) return 0;

    stamp ^= g113_crc70ad(g113_mem + G113_CTX_SZ_CELL, 4);
    stamp ^= g113_crc70ad(g113_mem + G113_CTX_MEMBER_BASE, m);
    stamp ^= g113_crc70ad(g113_mem + G113_CTX_IDX_BASE, il);
    for (i = 0; i < 14; i++)
        stamp ^= g113_crc70ad(g113_mem + g113_ctx_tail_addr(i),
                              g113_ctx_tail_len[i]);

    for (i = 0; i < 4; i++) out[i] = (u8)(stamp >> (8 * i));
    p = 4;
    for (i = 0; i < 4; i++) out[p + i] = (u8)(sz >> (8 * i));
    p += 4;
    memcpy(out + p, g113_mem + G113_CTX_MEMBER_BASE, m);  p += m;
    memcpy(out + p, g113_mem + G113_CTX_IDX_BASE, il);    p += il;
    for (i = 0; i < 14; i++) {
        memcpy(out + p, g113_mem + g113_ctx_tail_addr(i),
               g113_ctx_tail_len[i]);
        p += g113_ctx_tail_len[i];
    }
    return p;
}

/* role: (unlisted) container size - the container's byte length for the live model
 * interface: no parameters; returns 8 + (SZ>>3) + (SZ>>6) + 10280. */
u32 acb113_ctx_size(void)
{
    u32 sz = g113_read_dword(G113_CTX_SZ_CELL);
    return 8u + (sz >> 3) + (sz >> 6) + G113_CTX_TAIL;
}

/* role: (unlisted) container prologue (native 0x7ef3..0x7f1f) - the session's two arena cells
 *       and the image self-CRC, which the reader's own call sits AFTER
 * interface: no parameters; returns nothing.
 *
 * WHY THIS IS A SEPARATE ENTRY.  The native session (0x7ed3) runs its prologue
 * (the arena cells 0x1cdcc/0x1cdd4 at 0x7ef3/0x7efd and the code-blob CRC at
 * 0x7f07..0x7f1f), THEN calls the reader (0x7f2d/0x7f31), THEN the integrity
 * gate (0x818d).  The CRC is taken over the PRISTINE 0x9ba0 -- the .data blob
 * the DOS loader left there -- and the reader's carry ZEROES 0x9ba0 on the
 * encode side (0x7bde).  So the CRC must be taken before the carry, or the gate
 * at 0x818d compares the CRC of 8208 zero bytes with 0xc73f38d3 and every
 * carried run refuses.  engine_session() also runs this block itself, so the
 * plain acb_core_* path keeps that order; the block is idempotent (the arena cells
 * are written to the same values and the CRC is guarded by `[0xc3bc]==0`), so
 * a caller that must interleave the reader calls it here first and gets exactly
 * the native order: prologue to reader to carry to session. */
void acb113_ctx_prologue(void)
{
    g113_write_dword(118220, 110828);                           /* 0x7ef3 */
    g113_write_dword(118228, 112876);                           /* 0x7efd */
    if (g113_read_dword(50108) == 0)                            /* 0x7f07 */
        g113_write_dword(50108, g113_crc_reflected(1745, 39840));    /* 0x7f1a */
}

/* role: (unlisted) container reader (the native reader 0x792a..0x7b44) - install a carried model
 *       from a context container's bytes
 * interface: c = the container's bytes [in]; clen = their byte count [in];
 *            returns 1 when the native's read sequence can succeed on these
 *            bytes and the model is installed, 0 when it cannot (the native's
 *            own fallback: a 0 runs the ordinary fresh init).
 *
 * ONE STEP PER LINE (FLAT convention):
 *   0x7931  edi = [ebp+8]                        ; the caller's size-argument cell
 *   0x7940  call 0x3502                          ; open the container read-only
 *   0x7953  call 0x34b4                          ; lseek(handle,0,END) to ebx = size
 *   0x795a  cmp ebx,0xffffffff / je fail
 *   0x7963  cmp ebx,0x100 / jbe fail             ; <= 256 bytes fails
 *   0x7976  read 4 to [ebp-4]                    ; the stamp (read, NEVER verified)
 *   0x798f  read 4 to 0x1ce2c                    ; SZ
 *   0x799e  [0x1ce28] = [0x1ce2c]                ; the processed-bits seed
 *   0x79b4  read SZ>>3 to 0x1d080                ; the model window
 *   0x79ce  memset(0x727480, 0x6420 dwords)      ; the index workspace
 *   0x79e4  read SZ>>6 to 0x727480               ; the index bitmap
 *   0x79fd..0x7b31  the 14 tail fields in table order
 *   0x7b49  the model map: for p in 0x190ec..0x198ec step 8,
 *           [0x198ec + [p+4]*4] = p
 *   0x7c59  return 1
 *
 * ORDER NOTE.  Every failure path returns BEFORE writing, and the caller's
 * fallback (the full session_init) re-establishes every cell this entry
 * installs, so the nesting is sound.  The two arena cells the tail rows 1/3
 * point through are the caller's (native 0x7ef3/0x7efd) and are written here
 * because in the port's order this entry can run before the session does; the
 * session's own write of them is then idempotent. */
int acb113_ctx_load(const u8 *c, u32 clen)
{
    u32 sz, m, il, p, i;

    if (!c || clen <= 0x100u) return 0;                  /* 0x795a / 0x7963 */
    sz = g113_ctx_le32(c + 4);
    m = sz >> 3; il = sz >> 6;
    if (clen < 8u + m + il + G113_CTX_TAIL) return 0;    /* every read satisfiable */

    g113_write_dword(118220, 110828);                           /* 0x7ef3 */
    g113_write_dword(118228, 112876);                           /* 0x7efd */
    g113_write_dword(G113_CTX_SZ_CELL, sz);                     /* 0x798f */
    g113_write_dword(118312, sz);                               /* 0x799e */
    memcpy(g113_mem + G113_CTX_MEMBER_BASE, c + 8, m);   /* 0x79b4 */
    g113_stosd_zero_words(25632, G113_CTX_IDX_BASE);          /* 0x79ce */
    memcpy(g113_mem + G113_CTX_IDX_BASE, c + 8 + m, il); /* 0x79e4 */
    p = 8u + m + il;
    for (i = 0; i < 14; i++) {                           /* 0x79fd..0x7b31 */
        memcpy(g113_mem + g113_ctx_tail_addr(i), c + p,
               g113_ctx_tail_len[i]);
        p += g113_ctx_tail_len[i];
    }
    for (p = G113_CTX_MODEL_BASE; p < G113_CTX_MODEL_END; p += 8)  /* 0x7b49 */
        g113_write_dword(G113_CTX_MODEL_END + g113_read_dword(p + 4) * 4, p);
    return 1;
}

/* role: (unlisted) container carry - append a member to the carried window */
/* the native reader's post-field block 0x7b49..0x7c62: the resumed
 * session's window, input arms and coder cells
 * interface: fsz = the session's size argument; the native's cursor cell IS this
 *            argument, so it is read AND written [in/out]; no_catalog = 1 while
 *            this run has NOT parsed a catalogue yet, i.e. the native's
 *            [0xbbd8]==0 [in]; returns nothing.
 *
 * ONE STEP PER LINE:
 *   0x7b63  [fsz] += SZ>>3                       ; the new member joins the window
 *   0x7b6d  cmp [0xbbd8],0 / jne 0x7b7c          ; a catalogue already parsed: no margin
 *   0x7b76  [fsz] += 0x100                       ; the reader's margin (first pass only)
 *   0x7b7c  cmp [fsz],0xc8400 / jbe 0x7b9a
 *   0x7b84  oversize: [0x1cde8]=0x642000 ; [0x1cde0]=0xe5480
 *   0x7b9a  else:     [0x1cde8]=[fsz]<<3 ; [0x1cde0]=[fsz]+0x1d080
 *   0x7bb0  cmp [0x18eb0],0 / je 0x7bef          ; the DIRECTION test
 *   0x7bb9  ENC: read (dest=0x1d080+SZ>>3, count=([0x1cde8]-SZ)>>3)
 *   0x7bde       memset(0x9ba0, 0x804 dwords)    ; the staged code buffer
 *   0x7bef  DEC: read (dest=0x9ba0, count=0x2010)
 *   0x7c01  cmp [0xbbd8],0 / jne 0x7c10 ; [fsz] -= 0x100   ; the margin comes back off
 *   0x7c10  [0x1cdc0] = -1                       ; the range high
 *   0x7c1a  memset(0x19cec, 0x100 dwords)        ; the symbol pointers
 *   0x7c29  [0x1cdbc] = [0x1ce24] = [0x1cdc4] = 0
 *   0x7c38  [0xe5484] = [0xe5480] = 0            ; the trie cells
 *   0x7c44  [0x1cdd8] = 0xe5488                  ; the trie root
 *   0x7c4e  [0xc3b8] = 1                         ; the trie counter
 *   0x7c54  call 0x7d9e                          ; the trie rebuild
 *
 * THE ENC READ IS ON THE INPUT STREAM, NOT ON THE CONTAINER: the member's own
 * record is APPENDED to the carried window by reading it out of the input
 * (count = [fsz] - SZ>>3 = the member's record length on a post-catalogue run).
 * The DEC arm stages the archive's code into 0x9ba0 - a FIXED 0x2010 bytes,
 * with no clearing first (1.13b has no memset there; the port's stream_read
 * clamps at the end of the caller's buffer).
 *
 * THE MARGIN IS LOAD-BEARING AND MUST BE STATED BY THE CALLER.  [0xbbd8] is
 * the native's "catalogue parsed / progress" cell; the native's own member path
 * runs AFTER the catalogue pass, so no_catalog = 0, and the measured R3 size
 * (25176 = 8 + 13234 + 1654 + 10280, i.e. bitlim = 13234<<3 with NO +0x100)
 * is the witness.  A control that passes no_catalog = 1 MUST move the bytes.
 * [0xbbd8] is also this port's acb_core_set_progress() cell, so the port reads
 * the SAME cell the native does and no separate flag is needed. */
void acb113_ctx_carry(u32 *fsz, int no_catalog)
{
    u32 sz = g113_read_dword(G113_CTX_SZ_CELL);
    u32 m = sz >> 3;
    u32 cursor = *fsz + m;
    /* 0x7b6d/0x7b76: the margin applies when [0xbbd8] IS ZERO (no catalogue
     * parsed yet), so no_catalog = 1 is exactly the +0x100 case. */
    u32 win = cursor + (no_catalog ? 0x100u : 0u);

    if (win > G113_CTX_MEMBER_CAP) {                     /* 0x7b7c / 0x7b84 */
        g113_write_dword(118248, 0x642000u);
        g113_write_dword(118240, 0xe5480u);
    } else {                                             /* 0x7b9a */
        g113_write_dword(118248, win << 3);
        g113_write_dword(118240, win + G113_CTX_MEMBER_BASE);
    }

    if (g113_read_dword(102064) != 0) {                         /* 0x7bb0: the ENC arm */
        g113_stream_read(G113_CTX_MEMBER_BASE + m,
                    (g113_read_dword(118248) - sz) >> 3);
        g113_stosd_zero_words(2052, 39840);
    } else {                                             /* 0x7bef: the DEC arm */
        g113_stream_read(39840, 0x2010);
    }

    g113_write_dword(118208, 0xffffffffu);                      /* 0x7c10 */
    g113_stosd_zero_words(256, 105708);                       /* 0x7c1a */
    g113_write_dword(118204, 0);                                /* 0x7c29 */
    g113_write_dword(118308, 0);
    g113_write_dword(118212, 0);
    g113_write_dword(939140, 0);                                /* 0x7c38 */
    g113_write_dword(939136, 0);
    g113_write_dword(118232, 939144);                           /* 0x7c44 */
    g113_write_dword(50104, 1);                                 /* 0x7c4e */
    g113_trie_rebuild_from_bitmap();                          /* 0x7c54 */

    *fsz = cursor;                                       /* 0x7c0a: margin off */
}

/* role: (unlisted) container session - the session prologue (seeds, the input/output streams, the
 *       direction) that must run BEFORE the carry
 * interface: encode = 1 to compress, 0 to restore [in]; in = the member's bytes
 *            (the record for encode, the archive payload for decode) [in]; n =
 *            their count [in]; returns nothing.
 * The carry consumes the member's own input stream (0x7bb9 / 0x7bef), so g113_in
 * has to point at it first.  The gate driver calls begin / carry / run
 * separately so its negative controls can perturb exactly one of them; the
 * production path is the composite acb113_ctx_member() below.
 *
 * begin() ALSO RUNS THE SESSION PROLOGUE (acb113_ctx_prologue), because the
 * native order is prologue to reader to carry to session and the carry must not
 * run before the code-blob CRC has been taken (see acb113_ctx_prologue).  The
 * blob seed the prologue's CRC covers is the DOS loader's, which this port
 * simulates with seed_image_blobs(), so the two belong together. */
void acb113_ctx_begin(int encode, const u8 *in, u32 n)
{
    g113_seed_image_blobs();
    g113_in = in; g113_inlen = n; g113_inpos = 0;
    g113_out = NULL; g113_outlen = 0; g113_outcap = 0;
    g113_write_dword(102064, encode ? 1u : 0u);
    acb113_ctx_prologue();
}

/* role: (unlisted) container session runner - run the session after the reader (the fresh init skipped when
 *       the container was carried)
 * interface: fsz = the session's size argument [in]; chained = 1 to resume the
 *            carried model, 0 to run the full model init [in]; out_len = out
 *            slot for the session's output length [out]; returns the session's
 *            output buffer. */
u8 *acb113_ctx_run(u32 fsz, int chained, u32 *out_len)
{
    u8 *r;
    g113_skip_init = chained;
    r = (g113_engine_session(fsz) == 0) ? NULL : g113_out;
    g113_skip_init = 0;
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
 *            returns the session's output buffer.
 *
 * THE NATIVE ORDER IS: set the direction, run the reader (which appends the
 * member to the carried window on the encode side and stages the code into
 * 0x9ba0 on the decode side), THEN the session with the init skipped.  The
 * carried container is installed by acb113_ctx_load() BEFORE this call, and
 * the carry runs here with g113_in already at this member's own bytes. */
u8 *acb113_ctx_member(int encode, const u8 *in, u32 n, u32 *fsz, int chained,
                      u32 *out_len)
{
    acb113_ctx_begin(encode, in, n);
    if (chained) acb113_ctx_carry(fsz, 0);
    return acb113_ctx_run(*fsz, chained, out_len);
}

/* role: (unlisted) container renewal - the native writer's create-for-write, close and message
 * interface: path = the context container's path [in]; returns 1 when the file
 *            was written and the native's line was printed, 0 otherwise.
 * The native creates/truncates (its first act at 0x75ab is `call 0x34e8`, an
 * AH=3Ch create), which is why a renewal's common prefix with the previous
 * container is 0.  The "Context is saved." line is the WRITER'S own output
 * (0x7915 push 0xc3c0; 0x791a call the line printer), so it belongs here; the
 * caller-side gate `if ([0xbbd8]!=0 && [0x18ebc]!=0) call 0x759b` is the CLI
 * seam and is NOT part of this entry. */
int acb113_ctx_renew_file(const char *path)
{
    u32 cap, n;
    u8 *buf;
    FILE *f;

    if (!path) return 0;
    cap = acb113_ctx_size();
    buf = (u8 *)malloc(cap ? cap : 1u);
    if (!buf) return 0;
    n = acb113_ctx_write(buf, cap);
    if (n != cap) { free(buf); return 0; }

    f = fopen(path, "wb");
    if (!f) { free(buf); return 0; }
    if (fwrite(buf, 1, n, f) != n) { fclose(f); free(buf); return 0; }
    if (fclose(f) != 0) { free(buf); return 0; }
    free(buf);

    printf("Context is saved.\r\r\n");                   /* 0xc3c0 */
    return 1;
}

/* role: (unlisted) container session init (native 0x7f41..0x818c) - the FRESH model, config and window init
 * interface: file_size = the session's size argument, ALREADY mutated by the context reader
 *            when a carried model is in hand [in]; returns nothing.
 * The native's context reader returns success at 0x7f3b with `jne 0x818d`, so on a carried
 * run EXACTLY this range is skipped and nothing else: the pre-reader prologue still runs (the
 * two arena cells 0x1cdcc/0x1cdd4 and the image self-CRC, native 0x7ef3..0x7f1f) and so does
 * everything from the integrity gate 0x818d onward (the walk loop).  Every cell this block
 * writes is therefore a cell the context carry must re-establish instead: the model table
 * 0x190ec, the second table 0x1a8ec, the two arena buffers, the window cells 0x1cde8/0x1cde0,
 * the weight cells 0x1ce14/0x1ce18/0x1ce1c/0x1ce20, 0x1ce50, and the trie root/counter. */
static void session_init(u32 file_size) {
    u32 i, ci, cp;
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

    /* THE DEC WINDOW'S STATIC IMAGE (DS:0x9BA0, 0x2010 B).  Inside the
     * FRESH-session init, NOT at every API entry: a chained session
     * (g113_skip_init) must keep the CARRIED window, which the native keeps by
     * jumping over this whole block (`jne 0x818d` at 0x7F3B).  A fresh process'
     * window holds the program's static .data; the session's own read then
     * overwrites the front min(bits>>2, 0x2010) bytes exactly as the native read
   * does. Measured: the native 1.13b truncation captures, tail == this image at
     * 7666/7666 and 4211/4211 B.  The ENC branch below zeroes the whole window
     * anyway. */
    memcpy(g113_mem + 39840, acb_seed_v113_window, sizeof acb_seed_v113_window);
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
}

/* role: engine_session (R1) - engine session: config, window fill, loop, tail reset
 * interface: file_size = the input (or expected output) byte size, which selects the window and
 *            text-bit bounds [in]; returns nothing; runs the whole session: model/config init,
 *            window fill, the walk loop and the tail reset (R1).
 * The fresh init is a single call; on a carried run acb113_ctx_run() sets g113_skip_init,
 * which is the port's stand-in for the native's `jne 0x818d` at 0x7f3b (see session_init). */
static u32 g113_engine_session(u32 file_size) {
    u32 cell, t0;

    if (g113_read_dword(48088) != 0)
        {

        }
    g113_write_dword(118220, 110828);
    g113_write_dword(118228, 112876);
    if (g113_read_dword(50108) == 0)
        g113_write_dword(50108, g113_crc_reflected(1745, 39840));

    if (!g113_skip_init) session_init(file_size);

    if (g113_read_dword(50108) != 3342809299u) {
    /* MEASUREMENT PROBE: the CRC gate's firing is measured, not inferred from
         * the shape of the fragments.  The probe prints the actual value, the expected magic, and
         * the byte at the error-string address, on stderr so it can never contaminate the stdout
         * comparison.  It is an instrument, not a fix. */
        ACB_TRACE("CRC-GATE-PROBE got=%08x want=%08x at_0xc3ff=\"%.24s\"\n",
                g113_read_dword(50108), 3342809299u, (const char *)(g113_mem + 50175));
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

          }
        if (g113_read_dword(48088) != 0) {

        }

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

/* role: (unlisted) public API - the driver's code-bit counter (the native cell 0x1CE24)
 * interface: no parameters; returns the number of code bits the last session wrote
 *            (the 0x10000 chunk adds plus the final `+= range_renormalize`).
 * The `b` driver prints its Ratio from this BIT count, not from the payload
 * length: 1.13b file 0x977D reads [0x1CE24] and prints ceil([0x1CE24]/8) as the
 * code size, while the ratio divides it by ([0x1CE28]-[0x1CE30])/100. */
u32 acb113_last_bits(void) { return g113_read_dword(118308); }

/* role: (unlisted) public API - the session's text-bit counter (native [0x1CE28]-[0x1CE30])
 * interface: no parameters; returns the input bits this session consumed.
 * Both cells are BIT counts: 0x1CE28 accumulates `stat << 3` and 0x1CE30 is the
 * cursor at the session's start (0 on a fresh session).  The native subtracts
 * them BEFORE dividing by 100. */
u32 acb113_last_text_bits(void)
{
    return g113_read_dword(118312) - g113_read_dword(118320);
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