/* ac_core.c - ACB 1.02c associative coder core.
 *
 * Literal 1:1 transcription of the native coder: no logic, order, type or
 * data-model change.  Native addresses, per-instruction citations and image
 * hashes live in port/v102c_acb/ENGINE_MAP_102c.md, never in this file.
 *
 * Native data model kept: the TPC/TPL probability tables, the SC/SL
 * weight rings, the binary trie and its node pool, the context funnel, and
 * the combined text window + bitmap arena.
 */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include "acb_seed.h"

/* -- types ---------------------------------------------------------------- */
typedef uint32_t u32;
typedef int32_t  s32;
typedef uint64_t u64;
typedef int64_t  s64;
typedef uint8_t  u8;
typedef int8_t   s8;

/* -- globals ------------------------------------------------------------- */

/* TPC table: 256 x {P:u32, V:u32}; I_TPC holds pointers into TPC.
 * TPL table: 256 x {P:u32, V:u32}; I_TPL holds pointers into TPL. */
static u32 TPC[256*2];
static u32 I_TPC_raw[256];
static u32 TPL[256*2];
static u32 I_TPL_raw[256];
#define I_TPC I_TPC_raw   /* shorthands used by transcribed code */
#define I_TPL I_TPL_raw

/* SC ring: 2048 s32; SL ring: 1024 s32 (weight-adjustment history) */
static s32 SC[2048];
static s32 SL[1024];

/* Context table: 52 x {weight:s32, bytepos:s32} */
static s32 ctx_table[52*2];

/* Acc entries: 52 x {weight:s32, symbol:s32} */
static s32 acc_entries[52*2];

/* Bucket heads: 256 x s32 (hash buckets over acc_entries) */
static s32 bucket_heads[256];

/* Trie: root[2] entries then pool; nodes are 8-byte {child0,child1} u32s */
static u32 *trie_root;
static u8 *trie_pool_base;     /* pool base (arena-address model) */
static u32 *trie_alloc;        /* next free node (u32* into the pool) */

/* text_buf is the coded text window; the bitmap that marks live text byte
 * positions follows it in the same arena, so bitmap_b[0] ALIASES the end of
 * text_buf.  Model that aliasing explicitly (details: port/v102c_acb/ALGORITHM.md). */
static u8 text_buf[820224 + 102528];
#define bitmap_b (text_buf + 820224)

/* Code buffer: 2052 dwords (8208 bytes), addressed bit-wise */
static u32 code_buf_dwords[2052];

/* Scalar globals.  The name states the role. */
static u32 tpc_ring_max;        /* SC ring capacity */
static u32 tpc_ring_count;      /* SC ring write cursor */
static u32 tpc_ring_buf_ptr;    /* SC ring descriptor, 3rd field (unused) */
static u32 tpl_ring_max;        /* SL ring capacity */
static u32 tpl_ring_count;      /* SL ring write cursor */
static u32 tpl_ring_buf_ptr;    /* SL ring descriptor, 3rd field (unused) */
static u32 funnel_depth_threshold; /* shallowest trie depth that still yields
                                    * a context row; a shallower leaf is
                                    * dropped and the walk unwinds */
static u8 *window_end;          /* end of the coded window inside text_buf */
static u32 text_bits_total;     /* total text bits in the coded window */
static u32 tpc_total_weight;    /* sum of TPC weights, init 256 */
static u32 tpl_total_weight;    /* sum of TPL weights, init 256 */
static u32 trie_walk_bitpos;    /* text bit position the walk descends from */
static u32 trie_walk_shift;     /* shift that quantises the row weight */
static s32 trie_walk_depth;     /* current walk depth; -1 = depth broke */
static u32 context_row_count;   /* filled rows of ctx_table (max 52) */
static u32 collect_weight;      /* weight handed to the leaf collector for the
                                 * current sibling subtree */
static u32 window_write_pos;    /* byte position in text_buf the coded symbol
                                 * is written to */
static u32 range_coder_value;   /* sliding window of freshly shifted-in code
                                 * bits; NOT cleared between symbols */
static u32 byte_code_cost_ema;  /* EWMA (alpha 1/1024) of code bits per
                                 * byte-literal symbol, init 8192 */
static u32 lcp_code_cost_ema;   /* EWMA (alpha 1/512) of code bits per
                                 * LCP-length symbol, init 4096 */
static u32 code_bits_written;   /* code bits already flushed to the stream */
static u32 text_bits_processed; /* text bits already coded (/8 = bytes consumed;
                                 * the driver loop tests this >> 3) */
static u32 _e8a8;   /* declared but never read or written in this port; the
                     * native cell at flat 0xE8A8 is also unused (zero
                     * `a8 e8 00 00` in all four flat images), so no role
                     * is invented. */

/* Range coder state (native Bp.L / Bp.H / SubBit) */
static s32  range_lo;   /* lower bound of the interval */
static s32  range_hi;   /* upper bound of the interval */
static s32  range_sbt;  /* shift counter of the window */

/* Mode flag */
static int mode_encode; /* non-zero on the encode (B) path */

/* flags */
static u32 trie_node_count; /* number of trie nodes; ALSO the first-call marker
                             * of the R-path (0 in fresh BSS selects the
                             * over-decode branch, so call 1 peeks the
                             * catalogue and call 2 restores the file) */
static u32 print_progress_enabled = 1; /* progress-print gate; cleared via
                                        * acb_core_set_progress(0) on the
                                        * LIST path (no banner/progress) */

/* -- I/O abstraction ------------------------------------------------------ */
static const u8 *in_stream;
static u32 in_stream_len, in_stream_pos;
static u8 *out_stream;
static u32 out_stream_len, out_stream_max;

/* role: stream_write (R36) - append flat-image bytes to the output accumulator
 * interface: buf = source bytes to append [in]; n = byte count [in]; returns nothing.
 *            Appends to the global output accumulator (out_stream/out_stream_len). */
static void stream_write(const u8 *buf, u32 n) {
    if (out_stream_len + n > out_stream_max) {
        out_stream_max = (out_stream_len + n + 65535) & ~65535u;
        out_stream = realloc(out_stream, out_stream_max);
    }
    memcpy(out_stream + out_stream_len, buf, n);
    out_stream_len += n;
}

/* role: stream_read (R35) - copy input stream bytes into the flat image
 * interface: buf = flat-image destination of the bytes [out]; n = byte count to attempt [in];
 *            returns nothing; advances the shared input cursor by the bytes actually transferred. */
static void stream_read(u8 *buf, u32 n) {
    u32 avail;
    if (in_stream_pos >= in_stream_len) {
        avail = 0;
    } else {
        u32 rem = in_stream_len - in_stream_pos;
        avail = (n <= rem) ? n : rem;
    }
    if (avail) memcpy(buf, in_stream + in_stream_pos, avail);

    in_stream_pos += avail;
}

/* -- bit-level access to code buffer -------------------------------------- */

/* role: (unlisted) bit helper - toggle one bit of the code buffer
 * interface: bitnum = code-buffer bit index, LSB-first [in]; returns nothing;
 *            flips that bit of the emitted code word (the carry/flush write). */

static void btc_codebuf(u32 bitnum) {
    u32 word_idx = bitnum >> 5;
    u32 bit_idx  = bitnum & 31;
    code_buf_dwords[word_idx] ^= (1u << bit_idx);
}

/* role: (unlisted) bit helper - test one bit of the code buffer
 * interface: bitnum = code-buffer bit index, LSB-first [in]; returns the bit value 0/1. */

static int bt_codebuf(u32 bitnum) {
    u32 word_idx = bitnum >> 5;
    u32 bit_idx  = bitnum & 31;
    return (code_buf_dwords[word_idx] >> bit_idx) & 1;
}

/* role: (unlisted) bit helper - test one bit of the trie bitmap
 * interface: bytepos = window byte position [in]; returns 1 when that position is marked
 *            in the context bitmap (it belongs to the trie), else 0. */

static int bt_bitmap(u32 bytepos) {
    u32 word_idx = bytepos >> 5;
    u32 bit_idx  = bytepos & 31;
    return (bitmap_b[word_idx * 4 + (bit_idx >> 3)] >> (bit_idx & 7)) & 1;
}

/* role: (unlisted) bit helper - test one bit of the text window
 * interface: bitnum = text-window bit index [in]; returns the bit value 0/1;
 *            the bit is the trie descent direction at that position. */

static int bt_textbit(u32 bitnum) {
    u32 word_idx = bitnum >> 5;
    u32 bit_idx  = bitnum & 31;
    return (text_buf[word_idx * 4 + (bit_idx >> 3)] >> (bit_idx & 7)) & 1;
}

/* role: (unlisted) memory accessor - read one dword at a flat-image offset
 * interface: offset = flat-image byte offset [in]; returns the dword stored there. */
/* Arena node access: node offsets are host pointers in the port model; the
 * lowercase names match the g113_m32 / g113_m32w memory abstraction of the
 * 1.13b-2.00c ports. */
static u32 mem32(u32 offset) {
    return *(u32 *)(uintptr_t)offset;
}
/* role: (unlisted) memory accessor - read one signed dword at a flat-image offset
 * interface: offset = flat-image byte offset [in]; returns the dword stored there,
 *            read as a signed 32-bit value. */
static s32 mem32_signed(u32 offset) {
    return *(s32 *)(uintptr_t)offset;
}
/* role: (unlisted) memory accessor - write one dword at a flat-image offset
 * interface: offset = flat-image byte offset [in]; value = the dword to store [in];
 *            returns nothing. */
static void mem32_set(u32 offset, u32 value) {
    *(u32 *)(uintptr_t)offset = value;
}

/* role: movsd_words (R32) - copy a run of dwords forward; the counter is in dwords
 * interface: dst = destination [out]; src = source [in]; ndwords = dword count [in]; returns nothing. */
static void memcopy_dwords(void *dst, const void *src, u32 ndwords) {
    memcpy(dst, src, ndwords * 4);
}

/* role: stosd_zero_words (R33) - store zeroes; the counter is in dwords
 * interface: p = destination [out]; ndwords = dword count [in]; returns nothing. */
static void zero_dwords(void *p, u32 ndwords) {
    memset(p, 0, ndwords * 4);
}

/* role: (unlisted) bit helper - return the index of the highest set bit
 * interface: value = a 32-bit value [in]; returns the index of its highest set bit (0 for value == 0):
 *            the trie depth limit is derived from it. */

static u32 bsr32(u32 value) {
    if (value == 0) return 0;
    u32 r = 0;
    while (value >>= 1) r++;
    return r;
}

/* role: (unlisted) step-adjust ring - push one value, return the evicted one
 * interface: value = value to push [in]; capacity = ring length [in]; cursor = ring write
 *            cursor [in/out]; ring = ring storage [in/out]; returns the value evicted from
 *            the written slot (a negative sentinel when the slot was never filled). */

static s32 ring_push(s32 value, u32 capacity, u32 *cursor, s32 *ring) {
    u32 c = *cursor;
    s32 old = ring[c];
    ring[c] = value;
    c++;
    if (c >= capacity) c = 0;
    *cursor = c;
    return old;
}

/* role: (unlisted) match counter - count the equal run at x+1 / y+1, bounded by 0xff and the window tail
 * interface: pos_a = first window byte position [in]; pos_b = second window byte position [in];
 *            returns the common run length at pos+1, capped by 0xff and the window tail;
 *            the caller has already checked text[pos_a] == text[pos_b] (counted implicitly). */

static s32 match_length(s32 pos_a, s32 pos_b) {
    s32 limit = 0xff;
    s32 max_xy = ((u32)pos_a > (u32)pos_b) ? pos_a : pos_b;
    s32 room = (s32)((u32)window_write_pos - (u32)max_xy);
    if ((u32)room < 0xffu) limit = room;

    s32 count = limit;
    s32 i = pos_a + 1;
    s32 j = pos_b + 1;
    while (count > 0 && text_buf[i] == text_buf[j]) {
        i++; j++; count--;
    }
    if (count > 0) return limit - count + 1;
    return limit;
}

/* role: copy_match_run (R21) - copy a restored run into the window
 * interface: run_len = number of bytes to copy [in]; room = window space left after the run
 *            (window-1) [in]; out_byte = out slot: the byte past the run, or -1 when room
 *            reached 0 [out]; src_pos = source window position [in]; returns run_len. */

static s32 copy_match_run(s32 run_len, s32 room, s32 *out_byte, s32 src_pos) {
    s32 d = (s32)window_write_pos;
    s32 s = src_pos;
    for (s32 i = 0; i < run_len; i++) {
        text_buf[d] = text_buf[s];
        d++; s++;
        room--;
    }
    if (room == 0) *out_byte = -1;
    else        *out_byte = text_buf[s];
    return run_len;
}

/* role: measure_match_run (R20) - measure the match length of a restored run
 * interface: max_match = cap on the measured length (window-1) [in]; out_byte = out slot:
 *            the first differing source byte, or -1 on a full match [out]; src_pos = source
 *            window position [in]; returns the matched run length. */

static s32 measure_match_run(s32 max_match, s32 *out_byte, s32 src_pos) {
    s32 d = (s32)window_write_pos;
    s32 s = src_pos;
    s32 matched = 0;
    for (;;) {
        u8 db = text_buf[d];
        d++;
        u8 sb = text_buf[s];
        s++;
        if (db != sb) break;
        if (max_match == 0) break;
        matched++;
        max_match--;
    }
    if (max_match != 0) *out_byte = text_buf[s - 1];
    else            *out_byte = -1;
    return matched;
}

/* role: range_mul_div (R28) - encode scale (range+1)*val/total - 1
 * interface: total = model total weight [in]; range = current range span (Hi-Lo) [in];
 *            val = cumulative weight up to the entry [in]; returns the scaled interval
 *            width (range+1)*val/total - 1 (encode side). */

static s32 range_mul_div(s32 total, s32 range, s32 val) {

    if (range == -1) {
        if (val == total) return -1;
        return (s32)(((u64)(u32)val << 32) / (u64)(u32)total) - 1;
    }
    return (s32)(((u64)(u32)(range + 1) * (u64)(u32)val) / (u64)(u32)total) - 1;
}

/* role: range_mul_div_cf (R29) - decode scale ((val+1)*total-1)/(range+1)
 * interface: range = current range span (Hi-Lo) [in]; total = model total weight [in];
 *            val = coder offset from the range low bound [in]; returns the decode target
 *            ((val+1)*total-1)/(range+1) (the entry index the decoder lands on). */

static s32 range_mul_div_cf(s32 range, s32 total, s32 val) {
    uint64_t prod;
    uint32_t hi, lo, mul_carry;
    uint32_t v = (uint32_t)val + 1;
    if (v == 0) {

        hi = (uint32_t)total; lo = 0; mul_carry = 0;
    } else {
        prod = (uint64_t)v * (uint64_t)(u32)total;
        hi = (uint32_t)(prod >> 32); lo = (uint32_t)prod;
        mul_carry = (hi != 0);
    }

    {
        uint32_t sub = 1 + mul_carry;
        if (lo < sub) hi--;
        lo -= sub;
    }

    uint32_t r = (uint32_t)range + 1;
    if (r == 0) return (s32)hi;

    return (s32)((((uint64_t)hi << 32) | lo) / (uint64_t)r);
}

/* role: tpl_adjust (R25) - adjust the LCP weight and its ring
 * interface: sym = the match-length symbol whose LCP weight is bumped [in]; returns nothing;
 *            the bump is balanced against the SL step ring (evicted symbol loses the same weight). */

static void tpl_adjust(s32 sym) {
    u32 *entry = &TPL[sym * 2];
    entry[0] += 10;

    s32 evicted = ring_push(sym, tpl_ring_max, &tpl_ring_count, SL);
    if (evicted < 0) {
        tpl_total_weight += 10;
    } else {
        TPL[evicted * 2] -= 10;
    }
}

/* role: tpc_adjust (R26) - byte-model weight adjustment with list resorting
 * interface: sym = the literal byte whose byte-model weight is bumped [in]; returns nothing;
 *            the entry is bubbled down the ordered list and the bump balanced against the
 *            SC step ring (the evicted symbol is bubbled back up). */

static void tpc_adjust(s32 sym) {
    u32 *entry = (u32 *)(uintptr_t)I_TPC_raw[sym];
    entry[0] += 10;

    while (entry > TPC && entry[-2] < entry[0]) {
        /* swap entry with predecessor */
        u32 tp = entry[0], tv = entry[1];
        entry[0] = entry[-2]; entry[1] = entry[-1];
        entry[-2] = tp; entry[-1] = tv;
        /* update indirection */
        I_TPC[entry[1]] = (u32)(uintptr_t)(entry);
        I_TPC[entry[-1]] = (u32)(uintptr_t)(entry - 2);
        entry -= 2;
    }

    /* Ring push */
    s32 evicted = ring_push(sym, tpc_ring_max, &tpc_ring_count, SC);
    if (evicted < 0) {
        tpc_total_weight += 10;
        return;
    }

    u32 *evicted_entry = (u32 *)(uintptr_t)I_TPC_raw[evicted];
    evicted_entry[0] -= 10;

    /* Bubble UP (toward index 255, lower probs) */
    while (&evicted_entry[2] < &TPC[256*2] && evicted_entry[2] > evicted_entry[0]) {
        u32 tp = evicted_entry[0], tv = evicted_entry[1];
        evicted_entry[0] = evicted_entry[2]; evicted_entry[1] = evicted_entry[3];
        evicted_entry[2] = tp; evicted_entry[3] = tv;
        I_TPC[evicted_entry[1]] = (u32)(uintptr_t)(evicted_entry);
        I_TPC[evicted_entry[3]] = (u32)(uintptr_t)(evicted_entry + 2);
        evicted_entry += 2;
    }
}

/* role: insert_trie_node (R22) - trie node insert at one position
 * interface: pos = text bit position of the byte to insert into the trie [in]; returns nothing;
 *            descends the trie from pos-1 and links a fresh leaf node when the slot is unlinked. */

static void insert_trie_node(u32 pos) {
    u32 root = (u32)(uintptr_t)trie_pool_base;
    u32 walk_node = root;
    u32 slot = 0;
    int firstbit = -1, lastbit = -1, ndesc = 0;

    s32 probe = (s32)pos;

    if (probe < 0) {
        probe++;
    } else {
        for (;;) {

            probe--;
            if (probe < 0) { probe++; break; }

            u32 child = (u32)bt_textbit((u32)probe) << 2;
            if (firstbit < 0) firstbit = probe;
            lastbit = probe;
            slot = child;
            child = mem32(walk_node + child);
            if ((s32)child <= 0) break;
            ndesc++;
            /* slot stores a POOL OFFSET (small positive), like the real DOS
             * linear address; resolve to the absolute node address here */
            walk_node = (u32)(uintptr_t)(trie_pool_base + (u32)child);
        }
    }

    probe = (s32)pos - probe;

    u32 max_dist = bsr32(trie_node_count + 0x20) << 2;

    if ((u32)probe > max_dist) return;

    if ((s32)mem32(slot + walk_node) > 0) return;

    u32 ea = pos >> 3;
    {
        u32 w = ea >> 5, b = ea & 31;
        bitmap_b[w * 4 + (b >> 3)] ^= (1u << (b & 7));
    }

    ea = (u32)(0 - (pos & ~7u));

    u32 *node_ptr = trie_alloc;                        /* absolute node address */
    u32 nc = (u32)((u8 *)trie_alloc - trie_pool_base); /* offset stored in slots */
    mem32_set((u32)(uintptr_t)node_ptr, ea);
    mem32_set((u32)(uintptr_t)node_ptr + 4, ea);
    mem32_set(slot + walk_node, nc);
    trie_alloc += 2;
    trie_node_count++;
}

/* ===========================================================================
 * All functions below are translated from assembly 1:1
 * =========================================================================== */

static u32 range_renormalize(u32 codepos);
static u32 code_chunk_transfer(u32 bitpos);

/* role: range_step (R5) - arithmetic coder step over the table
 * interface: total = model total weight [in]; codepos_out = code bit cursor [in/out];
 *            symbol = symbol to encode (>= 0) or -1 to decode [in]; nfreqs = live entry
 *            count [in]; table = interleaved {weight, value} model table [in];
 *            returns the value field of the selected entry (the coded symbol). */

static s32 range_step(s32 total, s32 *codepos_out, s32 symbol, s32 nfreqs, s32 *table)
{

    if (nfreqs == 1) {
        /* return I_TPL[table_ptr + 4] -> the V field of first entry */
        return table[1]; /* table[0]=P, table[1]=V of first entry */
    }

    s32 codepos = *codepos_out;
    s32 *tbl_ptr = table;
    s32 range = range_hi - range_lo;
    s32 accum = 0;

    if ((u32)range < (u32)total) {

        codepos = range_renormalize((u32)codepos);
        range = -1;
    }

    if (symbol >= 0) {
        /* -- ENCODE PATH -- */
        /* Walk table entries looking for the one whose V matches symbol */
        s32 *walk = tbl_ptr;
        while (walk[1] != symbol) {
            accum += walk[0]; /* add weight of entry just left */
            walk += 2;        /* next entry */
        }
        /* walk now points to the matching entry */
        tbl_ptr = walk;
    } else {
        /* -- DECODE PATH -- */

        s32 pos = codepos + range_sbt;
        range_sbt = 0x21 - range_sbt;
        range_sbt--;
        while (range_sbt != 0) {
            range_coder_value = (range_coder_value << 1) | bt_codebuf((u32)pos);
            pos++;
            range_sbt--;
        }

        s32 val = range_coder_value - range_lo;
        s32 decoded_pos = range_mul_div_cf(range, total, val); /* args: val,total,range_local */

        /* Walk table entries: prev=tbl; while (accum <= target) { prev=tbl;
         * tbl+=8; accum += weight_of_entry_just_left } */
        s32 *walk = tbl_ptr;
        s32 *found = walk;
        int dbg_idx = 0;
        while (accum <= decoded_pos) {
            if (dbg_idx > 300) break;
            found = walk;
            accum += walk[0];
            walk += 2;
            dbg_idx++;
        }
        accum -= found[0];
        tbl_ptr = found;
    }

    /* -- UPDATE RANGE CODER -- */
    /* emit2: new_hi = Lo + range_mul_div(total, range, accum + tbl_ptr[0]) */
    s32 new_pos = accum + tbl_ptr[0];
    s32 emit_result = range_mul_div(total, range, new_pos);
    range_hi = range_lo + emit_result;

    /* emit1: Lo += range_mul_div(total, range, accum) + 1 */
    s32 emit_lo = range_mul_div(total, range, accum);
    range_lo += emit_lo + 1;

    /* -- NORMALIZATION LOOP -- */
    s32 xor_val = range_hi ^ range_lo;
    range_sbt = 0x20;

    while (xor_val > 0) {
        if (range_lo < 0) {
            btc_codebuf((u32)codepos);
        }
        codepos++;
        range_sbt--;
        range_lo <<= 1;
        range_hi = (range_hi << 1) + 1;
        xor_val <<= 1;
    }

    /* Write back codepos */
    *codepos_out = codepos;

    /* Return the symbol value */
    return tbl_ptr[1]; /* V field of found entry */
}

/* role: process_symbol (R4) - literal-byte coder (byte model, EWMA, threshold ladder)
 * interface: sym = literal byte to encode, or -1 to decode [in]; codepos_ptr = code bit
 *            cursor [in/out]; text_bitpos = text bit position of the byte being coded [in];
 *            returns the coded literal byte. */

static s32 process_symbol(s32 sym, s32 *codepos_ptr, u32 text_bitpos)
{
    s32 count_new = 0;
    s32 old_p = 0;
    s32 found = 0;
    s32 saved_total_before = 0;

    /* Phase 0: If symbol >= 0, remove its old weight from TPC */
    if (sym >= 0) {
        u32 *tpc_entry_ptr = (u32 *)(uintptr_t)I_TPC_raw[sym];
        old_p = (s32)tpc_entry_ptr[0]; /* old weight */
        tpc_total_weight -= (u32)old_p;
        tpc_entry_ptr[0] = 0; /* zero out */
    }

    /* Phase 1: Accumulate context bucket weights */
    s32 total_ctx_weight = 0;
    found = 0;

    if (context_row_count > 0) {

        s32 *ctx_ptr = ctx_table;
        s32 *acc_ptr = acc_entries;

        for (u32 i = 0; i < context_row_count; i++) {
            /* ctx entry: ctx_ptr[0] = weight, ctx_ptr[1] = negated_bitpos */
            s32 neg_bitpos = ctx_ptr[1];
            s32 byte_idx = (s32)((u32)(-neg_bitpos) >> 3);
            s32 text_byte = text_buf[byte_idx + 0];

            if (text_byte == sym) {
                /* Found matching context */
                if (found == 0) found = 1;
            } else {
                s32 ctx_weight = ctx_ptr[0];

                s32 *existing = (s32 *)(uintptr_t)bucket_heads[text_byte & 0xFF];
                if (existing) {
                    existing[0] += ctx_weight;
                    total_ctx_weight += ctx_weight;
                } else {
                    /* New bucket entry */
                    acc_ptr[1] = text_byte;
                    bucket_heads[text_byte & 0xFF] = (s32)(uintptr_t)acc_ptr;
                    count_new++;
                    acc_ptr[0] = ctx_weight;
                    total_ctx_weight += ctx_weight;
                    acc_ptr += 2;
                }
            }
            ctx_ptr += 2;
        }
    }

    if (found) context_row_count--;

    /* Phase 2: Redistribute weights if new entries were created */
    saved_total_before = tpc_total_weight;

    if (count_new > 0) {
        s32 scaled_total = (s32)context_row_count * total_ctx_weight;
        s32 shift_factor = 0x1B
                         - (s32)(byte_code_cost_ema >> 9)
                         - (s32)(lcp_code_cost_ema >> 9);
        s32 remaining = (s32)context_row_count - count_new;
        s32 scaled = shift_factor * remaining;

        s32 new_count = (s32)((u32)((u32)scaled * (u32)tpc_total_weight) >> 3);
        context_row_count = (u32)new_count;

        /* Update TPC entries for new bucket entries */
        s32 *acc_ptr = acc_entries;
        for (u32 i = 0; i < (u32)count_new; i++) {
            s32 acc_sym = acc_ptr[1]; /* V = symbol */
            s32 old_tp = (s32)((u32 *)I_TPC_raw[acc_sym])[0]; /* current TPC weight */

            u64 add_prod = (u64)(u32)acc_ptr[0] * (u32)new_count;
            s32 add_w = (s32)(add_prod / (u32)scaled_total);
            ((u32 *)I_TPC_raw[acc_sym])[0] = (u32)(old_tp + add_w);
            bucket_heads[acc_sym & 0xFF] = 0;
            acc_ptr[0] = old_tp; /* save old for restore */
            tpc_total_weight += (u32)add_w;
            acc_ptr += 2;
        }
    }

    /* Phase 3: Call range coder */
    s32 saved_codepos = *codepos_ptr;
    s32 result; /* result symbol */

    if (mode_encode) {
        /* Encode: get the byte value at text_bitpos */
        u32 byte_idx = text_bitpos >> 3;
        s32 text_byte = text_buf[byte_idx];
        result = range_step((s32)tpc_total_weight, codepos_ptr, text_byte, 256, (s32*)TPC);
    } else {
        /* Decode: symbol = -1 */
        result = range_step((s32)tpc_total_weight, codepos_ptr, -1, 256, (s32*)TPC);
    }

    /* Phase 4: Update funnels */
    s32 delta = *codepos_ptr - saved_codepos;
    byte_code_cost_ema = (u32)(((s64)delta * 1024 + (s64)byte_code_cost_ema * 1024 - (s64)byte_code_cost_ema) / 1024);
    lcp_code_cost_ema = (u32)(((s64)delta * 512 + (s64)lcp_code_cost_ema * 512 - (s64)lcp_code_cost_ema) / 512);

    /* Phase 5: Restore TPC if modified */
    if (count_new > 0) {
        tpc_total_weight = saved_total_before;
        s32 *acc_ptr = acc_entries;
        for (u32 i = 0; i < (u32)count_new; i++) {
            s32 acc_sym = acc_ptr[1];
            u32 *tpc_entry = (u32 *)(uintptr_t)I_TPC_raw[acc_sym];
            tpc_entry[0] = (u32)acc_ptr[0]; /* restore old weight */
            acc_ptr += 2;
        }
    }

    /* Phase 6: Restore symbol's weight */
    if (sym >= 0) {
        ((u32 *)I_TPC_raw[sym])[0] = (u32)old_p;
        tpc_total_weight += (u32)old_p;
    }

    /* Phase 7: Call TPC_adjust (no diagnostic trap in clean port) */
    tpc_adjust(result);

    return result;
}

/* role: ctx_encode_decode (R3) - match-length symbol coder (funnel, transient, LCP, rollback)
 * interface: codepos_out = code bit cursor [in/out]; symbol_out = out slot for the match
 *            length written by the run helper [out]; text_bitpos = current text bit position
 *            [in]; returns the coded match length (0 means a literal byte follows). */

static s32 ctx_encode_decode(s32 *codepos_out, s32 *symbol_out, u32 text_bitpos)
{
    if (context_row_count == 0) {
        *symbol_out = -1;
        return 0;
    }

    s32 acc_cnt = 0;

    /* anchor = text byte position of first context (ctx_table[1] = neg bitpos) */
    s32 anchor = (s32)((u32)(-(s32)ctx_table[1]) >> 3);
    /* window_write_pos = current text byte pos */
    window_write_pos = (text_bitpos >> 3);

    s32 window = 256;
    {
        s32 room = (s32)((u32)window_write_pos - (u32)anchor) + 1;
        if ((u32)room < 256u) window = room;
    }
    {
        s32 room = (s32)((u8 *)window_end - (u8 *)text_buf) - (s32)window_write_pos + 1;
        if ((u32)room < (u32)window) window = room;
    }

    s32 total_ctx_weight = 0;

    if ((u32)context_row_count > 1u) {
        s32 *ctx_ptr = &ctx_table[2];
        s32 *acc_ptr = acc_entries;

        for (u32 i = 1; i < context_row_count; i++, ctx_ptr += 2) {
            s32 byte_idx = (s32)((u32)(-(s32)ctx_ptr[1]) >> 3);
            s32 mlen;

            if (text_buf[byte_idx] == text_buf[anchor]) {

                mlen = match_length(byte_idx, anchor);
            } else {
                mlen = 0;
            }
            if ((u32)mlen >= (u32)window)
                continue;

            s32 ctx_weight = ctx_ptr[0];

            s32 *existing = (s32 *)(uintptr_t)bucket_heads[mlen & 0xFF];
            if (existing) {
                existing[0] += ctx_weight;
                total_ctx_weight += ctx_weight;
            } else {

                acc_ptr[1] = mlen;
                bucket_heads[mlen & 0xFF] = (s32)(uintptr_t)acc_ptr;

                /* extra = ((context_row_count - i) >> 1) + ctx_weight */
                s32 extra = ctx_weight + (s32)(((u32)context_row_count - i) >> 1);
                acc_ptr[0] = extra;
                total_ctx_weight += extra;
                acc_ptr += 2;
                acc_cnt++;
            }
        }
    }

    s32 saved_tpl = 0;
    if (acc_cnt != 0) {
        saved_tpl = (s32)tpl_total_weight;

        /* factor = (tpl_total_weight*5 >> 1) * (context_row_count/2 + 0x21) / 0x3b (64-bit mul, div) */
        u32 a = (tpl_total_weight * 5u) >> 1;
        u32 b = ((u32)context_row_count >> 1) + 0x21u;
        u32 factor = (u32)(((u64)a * (u64)b) / 0x3Bu);

        for (s32 j = 0; j < acc_cnt; j++) {
            s32 *acc = &acc_entries[j * 2];
            s32 sym = acc[1];
            s32 old_tpl = (s32)TPL[sym * 2];

            /* share = (u32)((u32)(acc_weight * factor) as 64-bit zero-extended) / total */
            u32 share = (u32)(((u64)(u32)acc[0] * (u32)factor) / (u32)total_ctx_weight);

            TPL[sym * 2] = (u32)(old_tpl + (s32)share);
            bucket_heads[sym & 0xFF] = 0;
            acc[0] = old_tpl;
            tpl_total_weight += share;
        }
    }

    s32 result;

    if ((u32)window < 256u) {
        /* remainder = tpl_total_weight - sum_{j=window..255} TPL[j].P */
        u32 remainder = tpl_total_weight;
        for (u32 j = (u32)window; j < 256; j++)
            remainder -= TPL[j * 2];

        if (mode_encode) {
            s32 mlen = measure_match_run(window - 1, symbol_out, anchor);

            result = range_step((s32)remainder, codepos_out, mlen, window, (s32 *)TPL);

        } else {
            result = range_step((s32)remainder, codepos_out, -1, window, (s32 *)TPL);

            result = copy_match_run(result, window - 1, symbol_out, anchor);

        }
    } else {

        if (mode_encode) {
            s32 mlen = measure_match_run(window - 1, symbol_out, anchor);

            result = range_step((s32)tpl_total_weight, codepos_out, mlen, 256, (s32 *)TPL);

        } else {
            result = range_step((s32)tpl_total_weight, codepos_out, -1, 256, (s32 *)TPL);

            result = copy_match_run(result, window - 1, symbol_out, anchor);

        }
    }

    if (acc_cnt != 0) {
        tpl_total_weight = (u32)saved_tpl;
        for (s32 j = 0; j < acc_cnt; j++) {
            s32 *acc = &acc_entries[j * 2];
            TPL[acc[1] * 2] = (u32)acc[0];
        }
    }

    tpl_adjust(result);

    return result;
}

static u32 ctx_aborted;

static void collect_subtree_rows(u32 node_ptr);
static void collect_leaf_rows(u32 node_ptr);
static void collect_context_rows(u32 node_ptr);

/* role: collect_leaf_rows (R10) - recursive in-order DFS of the funnel, with dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = pool byte offset of the funnel subtree root [in]; returns nothing;
 *            appends filled funnel rows to the global ctx_table via collect_weight. */

static void collect_leaf_rows(u32 node_off)
{
    s32 child0 = mem32_signed(node_off);
    if (child0 > 0) {
        /* slot = pool OFFSET -> absolute node addr before recursion */
        collect_leaf_rows((u32)(uintptr_t)(trie_pool_base + (u32)child0));
        if (ctx_aborted) return;
    } else {
        ctx_table[context_row_count * 2] = (s32)collect_weight;
        ctx_table[context_row_count * 2 + 1] = child0;
        context_row_count++;
        if (context_row_count == 0x34) {
            ctx_aborted = 1;
            return;
        }
    }

    s32 child1 = mem32_signed(node_off + 4);
    if (child1 > 0) {
        collect_leaf_rows((u32)(uintptr_t)(trie_pool_base + (u32)child1));
        if (ctx_aborted) return;
    } else if (child0 > 0) {
        ctx_table[context_row_count * 2] = (s32)collect_weight;
        ctx_table[context_row_count * 2 + 1] = child1;
        context_row_count++;
        if (context_row_count == 0x34) {
            ctx_aborted = 1;
            return;
        }
    }
}

/* role: walk_prep (R14) - walk preparation: dispatcher symbol, counters, shift, depth limit
 * interface: text_bitpos = text bit position the trie walk descends from [in]; returns nothing;
 *            resets the walk depth/row/shift state and launches the context walk. */

static void walk_prep(u32 text_bitpos) {
    trie_walk_bitpos = text_bitpos;
    trie_walk_depth = 0;
    context_row_count = 0;

    funnel_depth_threshold = (bsr32(trie_node_count + 4) * 500) / 834;

    trie_walk_shift = 4;
    ctx_aborted = 0;

    collect_context_rows((u32)(uintptr_t)trie_root);

}

/* role: collect_context_rows (R8) - context-row walk, dedup branch (last cell >= 0) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = trie node pool byte offset to descend from [in]; returns nothing;
 *            consumes one text bit per frame and appends context rows to the global ctx_table. */

static void collect_context_rows(u32 node_off /* node base ptr */)
{
    u32 saved_shift = trie_walk_shift;        /* saved shift */
    trie_walk_depth++;                        /* depth */
    u32 bit_value = 0;
    s32 cell_value = 0;
    u32 saved_bitpos = trie_walk_bitpos;

    if (saved_bitpos > 0) {
        saved_bitpos--;                    /* trie_walk_bitpos - 1 */
        bit_value = (u32)bt_textbit(saved_bitpos) * 4;
        cell_value = mem32_signed(bit_value + node_off);
        trie_walk_bitpos = saved_bitpos;
    }
    bit_value >>= 2;                    /* the bit value (0/1) */

    if (trie_walk_bitpos == 0 || cell_value < 1) {
        /* leaf / empty slot */
        if (trie_walk_depth <= funnel_depth_threshold) {
            trie_walk_depth = -1;
            return;
        }
        trie_walk_shift--;
        ctx_table[context_row_count * 2] = (s32)((trie_walk_depth - funnel_depth_threshold) << (saved_shift & 31));
        ctx_table[context_row_count * 2 + 1] = cell_value;
        context_row_count++;

        saved_shift = trie_walk_shift;
        u32 sibling_slot = node_off + ((bit_value == 0) ? 4 : 0);   /* sibling slot */
        if (mem32_signed(sibling_slot) > 0) {
            trie_walk_shift--;
            collect_weight = ((trie_walk_depth - funnel_depth_threshold) << ((saved_shift >> 1) & 31));
            collect_subtree_rows((u32)(uintptr_t)(trie_pool_base + (u32)mem32(sibling_slot)));
            if (ctx_aborted) return;
        }
    } else {
        /* node: descend into child */
        collect_context_rows((u32)(uintptr_t)(trie_pool_base + (u32)cell_value));
        if (ctx_aborted) return;
        if ((s32)trie_walk_depth < 0) {
            ctx_aborted = 1;
            return;
        }
        u32 sibling_ptr = node_off + ((bit_value == 0) ? 4 : 0);
        cell_value = mem32_signed(sibling_ptr);
        if (cell_value < 1) {
            if (funnel_depth_threshold < trie_walk_depth) {
                ctx_table[context_row_count * 2] = (s32)((trie_walk_depth - funnel_depth_threshold) << (trie_walk_shift & 31));
                ctx_table[context_row_count * 2 + 1] = cell_value;
                context_row_count++;
                if (context_row_count == 0x34) {
                    ctx_aborted = 1;       /* flush -> abort walk */
                    return;
                }
            }
        } else if (funnel_depth_threshold < trie_walk_depth) {
            collect_weight = (trie_walk_depth - funnel_depth_threshold) << ((trie_walk_shift >> 1) & 31);
            collect_subtree_rows((u32)(uintptr_t)(trie_pool_base + (u32)cell_value));
            if (trie_walk_shift != 0) {
                trie_walk_shift--;
            }
        }
    }
    trie_walk_depth--;
}

/* role: (unlisted) subtree collector - wrap the recursive leaf DFS, keep the new row count
 * interface: node_off = pool byte offset of the funnel subtree root [in]; returns nothing;
 *            wraps the recursive leaf DFS and keeps the new row count. */

static void collect_subtree_rows(u32 node_off)
{
    collect_leaf_rows(node_off);
}

/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap (once per session)
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked. */

static void trie_rebuild_from_bitmap(void)
{
    u32 count = trie_node_count;
    for (u32 bitpos = 0; bitpos < 4921344; bitpos += 8) {

        if (!bt_bitmap(bitpos >> 3)) continue;

        u32 walk_node = (u32)(uintptr_t)trie_pool_base;
        u32 probe = bitpos;
        u32 slot = 0;

        probe--;
        if ((s32)probe < 0) {
            probe++;
        } else {
            for (;;) {
                u32 bit = bt_textbit(probe);
                slot = bit;
                s32 child = (s32)mem32(walk_node + slot * 4);
                if (child <= 0) break;
                walk_node = (u32)(uintptr_t)(trie_pool_base + (u32)child); /* offset->addr */
                probe--;
                if ((s32)probe < 0) { probe++; break; }
            }
        }

        u32 dist = bitpos - probe;

        u32 limit = bsr32(count + 0x20) << 2;
        if (dist > limit) continue;
        if (mem32_signed(walk_node + slot * 4) > 0) continue;

        u32 *node = trie_alloc;
        node[0] = (u32)(-((s32)bitpos));
        node[1] = (u32)(-((s32)bitpos));
        /* link the new node via pool OFFSET (small positive, like DOS addr) */
        mem32_set(walk_node + slot * 4, (u32)((u8 *)node - trie_pool_base));
        trie_alloc += 2;
        count++;
    }
    trie_node_count = count;
}

/* role: main_loop (R2) - walk loop: walk_prep, length/literal, trie insert, chunk tail
 * interface: codepos_ptr = code bit cursor [in/out]; total_bits = total input text bits (the
 *            progress denominator) [in]; text_bitpos = text bit position to start the walk
 *            loop at [in]; returns the finished text bit position. */

static u32 main_loop(u32 *codepos_ptr, u32 total_bits, u32 text_bitpos)
{
    u32 codepos = *codepos_ptr;              /* coder position, carried in/out */
    u32 sym_count = 0;                       /* symbol counter */
    u32 runlen_bits;                         /* bsr of the run length */

    while (text_bitpos < text_bits_total) {

        walk_prep(text_bitpos);

        s32 match_symbol = 0;
        u32 match_bits = ctx_encode_decode((s32 *)&codepos, &match_symbol, text_bitpos);
        if (match_bits != 0) {

            walk_prep(text_bitpos + match_bits * 8);
        }

        u32 decoded_byte = process_symbol((s32)match_symbol, (s32 *)&codepos,
                                          text_bitpos + match_bits * 8);

        text_buf[match_bits + (text_bitpos >> 3)] = (u8)decoded_byte;

        runlen_bits = bsr32((match_bits >> 2) + (match_bits >> 1) + match_bits + 1);

        {
            u32 match_pos = 0;
            while (match_pos < match_bits) {
                if (match_pos <= runlen_bits) {
                    insert_trie_node(text_bitpos);
                }
                text_bitpos += 8;
                sym_count++;
                match_pos++;
            }
        }

        if (text_bitpos < text_bits_total) {
            insert_trie_node(text_bitpos);
            text_bitpos += 8;
            sym_count++;
        }

        if (codepos > 65535) {
            codepos = code_chunk_transfer(codepos);
            code_bits_written += 65536;
        }

        if ((sym_count & 2047) == 0 && print_progress_enabled != 0) {
            u32 pct = (((text_bits_processed >> 3) + sym_count) * 100) / total_bits;

            if (printf("Passed... %-2u %% \r", pct) < 0) { /* no-op */ }
            fflush(stdout);
        }
    }

    *codepos_ptr = codepos;
    text_bits_processed = text_bits_processed + sym_count * 8;
    return text_bitpos;
}

/* role: range_renormalize (R6) - renormalise the range and emit the carry bit
 * interface: codepos = code bit cursor [in]; returns the code bit cursor after the carry bits
 *            of the refilled window are emitted. */

static u32 range_renormalize(u32 codepos) {
    s32 cnt1 = 1;
    s32 cnt2 = 1;
    s32 sbt;

    /* phase 1 (0x19/0x1f): shift Lo,Hi left ONCE (prologue, outside loop!);
     * loop A (0x25): while old sbt != 0 and Lo < 0: cnt1++, Lo <<= 1 (Hi NOT shifted) */
    range_lo <<= 1;
    range_hi <<= 1;
    sbt = range_sbt;
    for (;;) {
        if (sbt == 0) break;
        sbt--;
        cnt1++;
        if (range_lo >= 0) break;
        range_lo <<= 1;             /* extra shift when Lo still negative */
    }

    /* phase 2: cnt2++ while old sbt != 0 and Hi >= 0 */
    sbt = range_sbt;            /* re-read global (unchanged by phase 1) */
    for (;;) {
        if (sbt == 0) break;
        sbt--;
        cnt2++;
        if (range_hi < 0) break;
        range_hi <<= 1;
    }

    range_lo = 2147483647;
    if (cnt1 > cnt2) {
        cnt1 = cnt2;
        range_lo = 2147483648;
    }

    while (cnt1 != 0) {
        if (range_lo < 0) btc_codebuf(codepos);
        codepos++;
        range_lo <<= 1;
        range_sbt--;
        cnt1--;
    }

    range_lo = 0;
    range_hi = -1;
    return codepos;
}

/* role: code_chunk_transfer (R7) - transfer the bit cursor across the 0x10000-bit chunk edge
 * interface: bitpos = code bit cursor just past the 0x10000-bit chunk edge [in]; returns the
 *            cursor shifted down by 0x10000 after the chunk is flushed/refilled. */
static u32 code_chunk_transfer(u32 bitpos) {
    if (mode_encode) {
        stream_write((u8 *)code_buf_dwords, 8192);

        memcopy_dwords(code_buf_dwords, code_buf_dwords + 2048, 4);
        zero_dwords((u8 *)code_buf_dwords + 0x10, 2048);
    } else {
        memcopy_dwords(code_buf_dwords, code_buf_dwords + 2048, 4);
        stream_read((u8 *)code_buf_dwords + 0x10, 8192);
    }
    return bitpos - 65536;
}

/* ===========================================================================
 * INITIALIZATION & MAIN ENTRY POINTS
 * =========================================================================== */

static const u32 initial_tpl_weights[6] = {270, 33, 11, 3, 2, 1};

/* role: coder_init (R30) - coder reset
 * interface: file_size = input byte size, which drives the window and text-bit bounds [in];
 *            returns nothing; initialises the byte/LCP models, the rings, the range coder
 *            and the first code chunk. */

/* One-time installation of the DEC window's static image.  The native
 * leaves DS:0x6540 as the DOS loader loaded it (banner + duplicate + zeros) and
 * 1.02c has NO fresh-session skip gate, so the window is never re-initialised by
 * the program: seed it ONCE, before the first read of the process.  Measured:
 * the native 1.02c truncation captures, tail == the flat image at 7674/7674 and
 * 5211/5211 B.  The ENC branch below zeroes the window anyway. */
static int window_seeded;

static void coder_init(u32 file_size)
{
    if (!window_seeded) {
        memcpy(code_buf_dwords, acb_seed_102c_window, sizeof acb_seed_102c_window);
        window_seeded = 1;
    }

    tpc_ring_max = 2048;
    tpc_ring_count = 0;
    tpc_ring_buf_ptr = 0;

    tpl_ring_max = 1024;
    tpl_ring_count = 0;
    tpl_ring_buf_ptr = 0;

    /* TPC sum */
    tpc_total_weight = 256;

    /* Init TPC: 256 entries, P=1, V=identity, I_TPC points to each */
    for (u32 i = 0; i < 256; i++) {
        TPC[i*2] = 1;
        TPC[i*2+1] = i;
        I_TPC_raw[i] = (u32)(uintptr_t)&TPC[i*2];
    }

    /* Init TPL: 256 entries, P=1, V=identity */
    tpl_total_weight = 256;
    for (u32 i = 0; i < 256; i++) {
        TPL[i*2] = 1;
        TPL[i*2+1] = i;
        I_TPL_raw[i] = (u32)(uintptr_t)&TPL[i*2];
    }

    /* Fill SC and SL rings with -1 */
    for (u32 i = 0; i < 2048; i++) SC[i] = -1;
    for (u32 i = 0; i < 1024; i++) SL[i] = -1;

    /* Apply banner weights to TPL */
    for (u32 g = 0; g < 6; g++) {
        for (u32 c = 0; c < initial_tpl_weights[g]; c++) {
            tpl_adjust((s32)g);
        }
    }

    range_hi = -1;
    range_lo = 0;
    range_sbt = 0;

    /* Initialize bucket heads */
    zero_dwords(bucket_heads, 256);

    /* Funnels */
    byte_code_cost_ema = 8192;
    lcp_code_cost_ema = 4096;
    code_bits_written = 0;
    text_bits_processed = 0;

    /* Text/code size setup */
    if (file_size > 820224) {
        text_bits_total = 6561792;

        window_end = text_buf + 820224;
    } else {
        if (!mode_encode) {
            if (trie_node_count != 0) {
                text_bits_total = file_size * 8;
                window_end = &text_buf[file_size];
            } else {
                text_bits_total = (file_size + 256) * 8;
                window_end = &text_buf[file_size + 256];
            }
        } else {
            text_bits_total = file_size * 8;
            window_end = &text_buf[file_size];
        }
    }

    {
        static u32 *pool = NULL;
        if (!pool) {
            pool = (u32 *)malloc(6561792);
            if (!pool) exit(1);
        }
        trie_root = pool;
        trie_root[0] = 0;             /* root child0 */
        trie_root[1] = 0;             /* root child1 */
        trie_pool_base = (u8 *)pool;  /* node addressing model base */
        trie_alloc = pool + 2;
    }
    context_row_count = 0;
    trie_node_count = 1;

    if (!mode_encode) {
        u32 n = text_bits_total >> 2;
        if (n > 8208) n = 8208;
        stream_read((u8 *)code_buf_dwords, n);
    } else {

        stream_read(text_buf, text_bits_total >> 3);
        zero_dwords(code_buf_dwords, 2052);
    }

    memset(bitmap_b, 0, 102528);
}

/* ===========================================================================
 * PUBLIC API
 * =========================================================================== */

/* role: (unlisted) public API - hand out the output accumulator and its length
 * interface: len = out slot for the accumulator length [out]; returns the output buffer. */
u8 *acb_core_get_output(u32 *len) {
    *len = out_stream_len;
    return out_stream;
}

/* role: (unlisted) public API - free the output accumulator
 * interface: no parameters; returns nothing; releases the accumulator. */
void acb_core_free_output(void) {
    free(out_stream);
    out_stream = NULL;
    out_stream_len = out_stream_max = 0;
}

/* role: (unlisted) state reset - zero the trie node count before the first call
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */

void acb_core_reset_first_call(void) { trie_node_count = 0; }

/* role: (unlisted) UI - set the progress-print flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */

void acb_core_set_progress(int on) { print_progress_enabled = on ? 1 : 0; }

/* role: (unlisted) bit helper - round a bit count up to whole bytes
 * interface: bit_count = a bit count [in]; returns the byte count rounded up. */

static u32 ceil_div8(u32 bit_count) { return (bit_count >> 3) + ((bit_count & 7) ? 1 : 0); }

/* role: (unlisted) window rebuild - rebuild the window across a chunk boundary
 * interface: no parameters; returns nothing; shifts the window and its bitmap left by one
 *            chunk step and rebuilds the trie from the shifted bitmap. */

static void chunk_rebuild(void)
{

    memmove(text_buf, text_buf + 205056, 615168);

    memmove(bitmap_b, bitmap_b + 25632, 76896);

    memset(bitmap_b + 76896, 0, 25632);

    trie_root[0] = 0;
    trie_root[1] = 0;
    trie_alloc = trie_root + 2;
    trie_node_count = 1;
    trie_rebuild_from_bitmap();
}

/* role: (unlisted) window tail - set the tail bounds of the last chunk
 * interface: file_size = total input byte size [in]; returns nothing; narrows the coded
 *            window bounds to the final partial chunk when less than a full chunk remains. */

static void chunk_window_tail(u32 file_size)
{
    u32 processed = text_bits_processed >> 3;
    u32 remaining = file_size - processed;
    if (remaining < 205056) {
        u32 e = (file_size + 615168) - processed;  /* bytes */
        text_bits_total = e;
        window_end = text_buf + e;
        text_bits_total <<= 3;
    }
}

/* role: (unlisted) public API - encode one input stream into the code stream at a cursor offset
 * interface: data = input bytes [in]; size = input byte count [in]; stream_off = starting
 *            position of the shared input cursor [in]; out_len = out slot for the archive
 *            length [out]; returns the output accumulator (the encoded archive). */
u8 *acb_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len) {
    static u8 *final_buf = NULL; static u32 final_max = 0;

    in_stream = data; in_stream_len = size; in_stream_pos = stream_off;
    if (out_stream) { free(out_stream); }
    out_stream = NULL; out_stream_len = 0; out_stream_max = 0;
    mode_encode = 1;

    coder_init(size);
    /* NOTE: coder_init with mode_encode=1 already read data into text_buf */

    u32 codepos = 0;
    u32 text_bitpos = main_loop(&codepos, size, 0);
    (void)text_bitpos;

    while ((text_bits_processed >> 3) < size) {
        chunk_rebuild();
        stream_read(text_buf + 615168, 205056);
        chunk_window_tail(size);
        main_loop(&codepos, size, 4921344);
    }

    /* finalize: renorm(codepos); code_bits_written += codepos2 */
    u32 codepos2 = range_renormalize(codepos);
    code_bits_written += codepos2;

    /* write final partial chunk from code_buf[0 .. ceil(codepos2/8)) */
    u32 tail_len = ceil_div8(codepos2);
    u8 *tail = (u8 *)code_buf_dwords;

    u32 total = out_stream_len + tail_len;
    if (total > final_max) {
        final_max = (total + 65535) & ~65535u;
        final_buf = realloc(final_buf, final_max);
    }
    if (out_stream_len) memcpy(final_buf, out_stream, out_stream_len);
    memcpy(final_buf + out_stream_len, tail, tail_len);

    (void)text_bitpos;
    *out_len = total;
    return final_buf;
}

/* role: (unlisted) public API - the code-bit counter the driver reads back for the Ratio
 * interface: no parameters; returns the number of code bits written (the Ratio numerator). */
u32 acb_core_last_bits(void) { return code_bits_written; }

/* role: (unlisted) public API - thin wrapper: acb_core_encode_stream_at at cursor 0
 * interface: data = input bytes [in]; size = input byte count [in]; out_len = out slot for
 *            the archive length [out]; returns the encoded archive. */
u8 *acb_core_encode_stream(const u8 *data, u32 size, u32 *out_len) {
    return acb_core_encode_stream_at(data, size, 0, out_len);
}

u8 *acb_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                              u32 stream_off, u32 *out_len);

/* role: (unlisted) public API - decode one code stream from cursor offset 0
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; out_len = out slot for the decoded length [out];
 *            returns the decoded buffer. */
u8 *acb_core_decode_stream(const u8 *code, u32 code_len, u32 file_size, u32 *out_len) {
    return acb_core_decode_stream_at(code, code_len, file_size, 0, out_len);
}

/* role: (unlisted) public API - decode one code stream at a cursor offset into the decoded text
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; stream_off = starting position of the shared code
 *            cursor [in]; out_len = out slot for the decoded length [out]; returns the
 *            decoded buffer. */

u8 *acb_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                              u32 stream_off, u32 *out_len) {
    in_stream = code; in_stream_len = code_len; in_stream_pos = stream_off;
    mode_encode = 0;

    coder_init(file_size);

    u32 codepos = 0;
    u32 text_bitpos = main_loop(&codepos, file_size, 0);

    if ((text_bits_processed >> 3) < file_size) {

        if (out_stream) { free(out_stream); out_stream = NULL; }
        out_stream_len = 0; out_stream_max = 0;
        while ((text_bits_processed >> 3) < file_size) {
            stream_write(text_buf, 205056);        /* flush window head */
            chunk_rebuild();
            chunk_window_tail(file_size);
            text_bitpos = main_loop(&codepos, file_size, 4921344);
        }

        stream_write(text_buf, ceil_div8(text_bitpos));
        code_bits_written += range_renormalize(codepos);
        *out_len = out_stream_len;
        return out_stream;
    }

    /* final renorm (binary does it unconditionally; no effect on text) */
    code_bits_written += range_renormalize(codepos);

    (void)text_bitpos;
    *out_len = text_bitpos >> 3;

    return text_buf;
}
