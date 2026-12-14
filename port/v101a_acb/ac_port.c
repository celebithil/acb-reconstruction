/* ac_port.c - ACB 1.01a associative coder core
 * Literal 1:1 translation of the native coder core; globals are laid out to
 * match the original's memory layout.
 * Reference binary: ACB.EXE 1.01a (md5 f5561564b8143c2b5a65f8e7dcd1ca22,
 * 55525 B, English build) - the truth this file is transcribed from; the
 * banner it emits is 1.01a / 3.09.1995 (acb.c).
 */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

/* -- types ---------------------------------------------------------------- */
typedef uint32_t u32;
typedef int32_t  s32;
typedef uint64_t u64;
typedef int64_t  s64;
typedef uint8_t  u8;
typedef int8_t   s8;

/* Trie pool node: two 32-bit child slots (8-byte nodes). */
typedef struct { s32 child[2]; } trie_node;

/* -- globals (native memory layout, flat 32-bit) -------------------------- */

/* TPC table: 256 entries x {P:u32, V:u32}.
 * I_TPC: 256 pointers into TPC.
 * TPL table: 256 entries x {P:u32, V:u32}.
 * I_TPL: 256 pointers into TPL. */
static u32 TPC[256*2];
static u32 *I_TPC_raw[256];    /* 256 pointers into TPC (entry = &TPC[i*2]) */
static u32 TPL[256*2];
static u32 *I_TPL_raw[256];    /* 256 pointers into TPL (entry = &TPL[i*2]) */
#define I_TPC I_TPC_raw   /* shorthands used by transcribed code */
#define I_TPL I_TPL_raw

/* SC ring: 0x800 s32; SL ring: 0x400 s32 */
static s32 SC[0x800];
static s32 SL[0x400];

/* Context table: 52 entries x {weight:s32, bytepos_s32} */
static s32 ctx_table[52*2];

/* Acc entries: 52 x {weight:s32, symbol:s32} */
static s32 acc_entries[52*2];

/* Bucket heads: 256 x s32 */
static s32 *bucket_heads[256];   /* 256 heads into the acc_entries chains */

/* Trie: node pool of 8-byte nodes, each = two 32-bit child slots (s32) */
static trie_node *trie_root;     /* pool node 0: the 2-slot root node */
static trie_node *trie_pool_base; /* pool base = node 0 (8-byte trie_node array) */
static trie_node *trie_alloc;    /* pool cursor: next free node */

/* Bitmap: bits mark text byte positions. The native init zeroes 0x6420
 * DWORDs = 0x19080 bytes (the 0x12C60-byte bitmap body plus the adjacent
 * 0x6420-byte area after it). */

/* Combined memory pool: in the real binary text_buf is followed immediately
 * by the bitmap, 0xC8400 bytes later, so text_buf[0xC8400] ALIASES
 * bitmap_b[0].  The W0/W1 terminal symbols read text_buf[0xC8400] (===
 * bitmap_b[0], the live XOR-incremented bitmap residue); separate
 * static arrays would make the port read 0 and diverge.  Model the shared
 * storage exactly: window text occupies [0..0xC8400), the bitmap
 * [0xC8400..0xE1480). */
static u8 text_buf[0xC8400 + 0x19080];
#define bitmap_b (text_buf + 0xC8400)

/* Code buffer: 0x2010 bytes of dwords, bit-addressed */
static u32 code_buf_dwords[0x804]; /* 0x804 dwords = 0x2010 bytes */

/* The native code buffer is 0x2010 bytes; its last 16 bytes (code_buf +
 * 0x2000 = code_buf_dwords + 0x800) hold the overflow bits once the bit
 * position exceeds 0x10000. That region IS the last 4 dwords of
 * code_buf_dwords in this port; a separate overflow shadow array would
 * never be written and would zero the chunk prefixes. */

/* Scalar globals.  The name is the ROLE; where the original has a symbolic
 * name (native / AC.C) it is kept in the trailing comment.
 * Dictionary: docs/NAMING.md */
static u32 tpc_ring_max;     /* native SC: step-ring capacity (STC=2048) */
static u32 tpc_ring_count;   /* native SC: step-ring write cursor */
static u32 tpc_ring_buf_ptr; /* native SC: 3rd dword of the ring descriptor
                              * {max,count,buf} (the ring_push call convention).
                              * Written 0 at init and never read in this port,
                              * so the "buf" role is inherited from the native
                              * struct layout, not verified here. */
static u32 tpl_ring_max;     /* native SL: step-ring capacity (STL=1024) */
static u32 tpl_ring_count;   /* native SL: step-ring write cursor */
static u32 tpl_ring_buf_ptr; /* native SL: 3rd dword of the descriptor (see
                              * tpc_ring_buf_ptr) */
static u32 funnel_depth_threshold; /* the shallowest trie depth that still
                              * yields a context row; a shallower leaf is
                              * dropped and the walk unwinds */
static u32 crc_guard_latch;  /* set to 0x14E0260E once the EXE's own CRC has
                              * matched; while it is set, main_loop skips the
                              * tpc_total_weight increment.  REMOVED in 1.02c
                              * together with executable_code_crc
                              * (port/v102c_acb/ALGORITHM.md). */
static u8 *window_end;       /* end of the coded window inside text_buf */
static u32 text_bits_total;  /* total text bits in the coded window */
static u32 tpc_total_weight; /* AC.C SmC: sum of TPC weights, init 0x100 */
static u32 tpl_total_weight; /* AC.C SmL: sum of TPL weights, init 0x100 */
static u32 trie_walk_bitpos; /* text bit position the walk descends from */
static u32 trie_walk_shift;  /* shift that quantises the row weight */
static s32 trie_walk_depth;  /* current walk depth; -1 = depth broke */
static u32 context_row_count;/* filled rows of ctx_table (max 0x34 = 52) */
static u32 collect_weight;   /* weight handed to the leaf collector for the
                              * current sibling subtree (a funnel slot's
                              * "count" field) */
static u32 window_write_pos; /* byte position in text_buf that the symbol
                              * being coded is written to */
static u32 range_coder_value; /* native V: sliding window of freshly shifted-in
                              * code bits; NOT cleared between symbols (new
                              * bits enter at bit 0) */
static u32 byte_code_cost_ema; /* EWMA (alpha 1/1024) of the code bits spent
                              * per byte-literal symbol, init 0x2000 */
static u32 lcp_code_cost_ema; /* EWMA (alpha 1/512) of the code bits spent
                              * per LCP-length symbol, init 0x1000 */
static u32 code_bits_written; /* code bits already flushed to the stream */
static u32 text_bits_processed; /* text bits already coded (/8 = bytes
                              * consumed; the driver loop tests >>3) */
static u32 _e8a8;   /* role not established: declared but neither read nor
                     * written in this port, and the native image holds no
                     * reference to it either.  Kept under its native name
                     * until a role is proven. */

/* Range coder state (AC.C: Bp.L / Bp.H / SubBit) */
static s32  range_lo;   /* AC.C Bp.L: lower bound of the interval */
static s32  range_hi;   /* AC.C Bp.H: upper bound of the interval */
static s32  range_sbt;  /* AC.C SubBit: shift counter of the window */

/* Mode flag */
static int mode_encode; /* non-zero on the encode (B) path */

/* flags */
static u32 executable_code_crc; /* truncated CRC (poly 0x10801021, seed 0) of
                                 * the EXE's own code region, compared with
                                 * 0x3EA0722B.  REMOVED in 1.02c - see
                                 * port/v102c_acb/ALGORITHM.md. */
static u32 trie_node_count; /* number of trie nodes; ALSO the first-call
                             * marker of the R-path (0 in fresh BSS selects the
                             * over-decode branch, so call 1 peeks the
                             * catalogue and call 2 restores the file) */
static u32 print_progress_enabled = 1; /* progress-print gate; the BSS default
                                     * is NONZERO in the real 1.01a; the L-path
                                     * clears it via acb_core_set_progress(0) -
                                     * see serial: LIST prints no banner/progress) */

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
        out_stream_max = (out_stream_len + n + 0xFFFF) & ~0xFFFFu;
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
    /* No zero-fill of the unfilled tail: the DOS fread() leaves the tail of
     * the destination buffer as-is (stale model data from the previous
     * window / previous chunk).  The W2 terminal symbol reads text_buf
     * [0x97300] from the unfilled tail of the final refill - the real
     * binary's stale data there is part of the encoded model, so zeroing
     * it diverged the terminal symbol.  All readers stop at the real byte
     * count, so the stale tail is never consumed except where intended. */
    /* Original semantics: the DOS read() advances the FILE cursor by the
     * actually-transferred count; on EOF the cursor stops (a subsequent
     * call returns 0). Advancing by n here pushes past-end reads so that
     * call-2 of the R-path starts BEYOND the real payload - fixing the
     * tiny-archive cursor mismatch (verified: payload 18 B, call-1 must
     * leave the cursor at 18, not 534). */
    in_stream_pos += avail;
}

/* -- bit-level access: code buffer, trie bitmap, text window ---------------
 * All three are bit-addressed arrays: bit N lives in word N/32, bit N%32,
 * LSB-first (the native bit-test order).  The trie bitmap marks coded byte
 * positions: bit i of the bitmap <-> byte position i of the window. */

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

/* role: (unlisted) arena accessor - typed 8-byte trie-pool node access
 * interface: pool_base = trie-pool base [in]; node_off = the node's pool byte offset [in];
 *            slot = child slot 0/1 [in]; returns the child link: a positive pool offset
 *            (live child node), 0 (unlinked), or a negative position anchor (leaf). */
/* The trie pool is an array of 8-byte nodes, each with two 32-bit child
 * slots.  A slot value is a positive pool byte offset (a live link to the
 * child node), 0 (unlinked), or a negative position anchor.  node_off is the
 * node's byte offset from the pool base, so its slot `slot` is child[slot]
 * of the node at index node_off/8 of the 8-byte node array. */
static s32 trie_node_child(const trie_node *pool_base, u32 node_off, u32 slot)
{
    return pool_base[node_off / 8].child[slot];
}

/* role: (unlisted) arena accessor - write a trie-pool node's child slot
 * interface: pool_base = trie-pool base [in]; node_off = the node's pool byte offset [in];
 *            slot = child slot 0/1 [in]; value = new link (offset/0/anchor) [in]; returns nothing. */
static void trie_node_set_child(trie_node *pool_base, u32 node_off, u32 slot,
                                s32 value)
{
    pool_base[node_off / 8].child[slot] = value;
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

/* role: (unlisted) bit helper - index of the highest set bit (0 for zero)
 * interface: value = a 32-bit value [in]; returns the index of its highest set bit (0 for value == 0):
 *            the trie depth limit is derived from it. */
static u32 bsr32(u32 value) {
    if (value == 0) return 0;
    u32 r = 0;
    while (value >>= 1) r++;
    return r;
}

/* The native atexit table handler is not used in the port. */


/* role: (unlisted) step-adjust ring - push one value, return the evicted one
 * interface: value = value to push [in]; capacity = ring length [in]; cursor = ring write
 *            cursor [in/out]; ring = ring storage [in/out]; returns the value evicted from
 *            the written slot (a negative sentinel when the slot was never filled). */
/* The ring is {max, count, buf}: write val at buf[count], advance count (wrap to 0
 * at max) and return the value evicted from that slot. Two such rings exist: SL
 * (tpl_ring_max/tpl_ring_count) and SC (tpc_ring_max/tpc_ring_count). */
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
/* Compares the text bytes at x+1 and y+1, capped by min(0xff, window_write_pos -
 * max(x, y)); an unsigned compare keeps 0xff as the boundary. The caller enters
 * with text[x] == text[y] already checked, so the returned run length counts that
 * pre-checked byte implicitly: a mismatch returns limit - count + 1, a full match
 * returns limit. */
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
/* Copies exactly count bytes from text_buf[src..] to text_buf[window_write_pos..],
 * decrementing k per byte moved. Afterwards: if k reached 0, *out = -1; otherwise
 * *out = text_buf[src + count] (the first byte past the run, zero-extended).
 * Returns the original count. */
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
/* Compares text_buf[window_write_pos..] against text_buf[src..]. A mismatch exits
 * with *out set to the mismatching source byte; if the count is exhausted, *out = -1.
 * Returns the matched count. A full match compares count+1 bytes but credits only
 * count (the saturation matches the original). */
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
/* Encode-side range scaling: ((range+1) * val) / total - 1. The degenerate
 * range == -1 case (range+1 wraps to 0) is computed as the 32-bit
 * left-shift of val over total, except when val == total, which yields -1. */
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
/* Decode-side range scaling: ((val+1) * total - 1) / (range+1). The product
 * is computed as a 64-bit multiply; the -1 and the multiply carry are
 * subtracted from the low word with the borrow propagated into the high
 * word. The degenerate range == -1 case returns the high word only. */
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
    /* subtract (1 + carry) from the low word; borrow into the high word
     * only when the low word is smaller than the subtractor */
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
/* Bump the LCP weight of the symbol, push it into the SL step ring, and
 * balance the total: if the push evicts nothing the total grows by the
 * bump, otherwise the evicted symbol's weight is reduced by the bump. */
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
/* Bump the byte-model weight of the symbol (located through the I_TPC
 * indirection, not its home slot) and bubble it down the ordered list,
 * updating the indirection as it moves. Push the symbol into the SC step
 * ring; if the push evicts nothing the total grows by the bump, otherwise
 * the evicted symbol's weight is reduced and it is bubbled back up. */
static void tpc_adjust(s32 sym) {
    u32 *entry = I_TPC_raw[sym];
    entry[0] += 10;

    /* Bubble DOWN (toward index 0, higher probs) */
    while (entry > TPC && entry[-2] <= entry[0]) {
        /* swap entry with predecessor */
        u32 tp = entry[0], tv = entry[1];
        entry[0] = entry[-2]; entry[1] = entry[-1];
        entry[-2] = tp; entry[-1] = tv;
        /* update indirection */
        I_TPC[entry[1]] = entry;
        I_TPC[entry[-1]] = entry - 2;
        entry -= 2;
    }

    /* Ring push */
    s32 evicted = ring_push(sym, tpc_ring_max, &tpc_ring_count, SC);
    if (evicted < 0) {
        tpc_total_weight += 10;
        return;
    }

    u32 *evicted_entry = I_TPC_raw[evicted];
    evicted_entry[0] -= 10;

    /* Bubble UP (toward index 255, lower probs) */
    while (&evicted_entry[2] < &TPC[256*2] && evicted_entry[2] > evicted_entry[0]) {
        u32 tp = evicted_entry[0], tv = evicted_entry[1];
        evicted_entry[0] = evicted_entry[2]; evicted_entry[1] = evicted_entry[3];
        evicted_entry[2] = tp; evicted_entry[3] = tv;
        I_TPC[evicted_entry[1]] = evicted_entry;
        I_TPC[evicted_entry[3]] = evicted_entry + 2;
        evicted_entry += 2;
    }
}

/* role: insert_trie_node (R22) - insert one trie node for position pos
 * interface: pos = text bit position of the byte to insert into the trie [in]; returns nothing;
 *            descends the trie from pos-1 and links a fresh leaf node when the slot is unlinked. */
/* Descends the trie of 8-byte nodes (two child slots at byte offsets 0 and 4,
 * chosen by the text bit of the probed position), starting the probe at pos-1 and
 * decrementing it. If it stops on a non-positive child slot and the distance
 * travelled does not exceed bsr(trie_node_count + 32) * 4, it toggles the
 * position's bitmap bit, creates a new node whose two slots hold the anchor
 * -(pos & ~7), links the parent slot to it by pool offset, and advances the
 * allocation pointer by one node and the node count by one. */
static void insert_trie_node(u32 pos) {
    u32 node_off = 0;          /* current node's pool byte offset (root = 0) */
    u32 last_slot = 0;         /* slot index 0/1 within the current node */
    int firstbit = -1, lastbit = -1, ndesc = 0;
    /* The probe starts at pos-1 and decrements, so the first tested position is
     * pos-1 (not pos-2). */
    s32 probe = (s32)pos;

    if (probe < 0) {
        probe++;
    } else {
        for (;;) {
            probe--;
            if (probe < 0) { probe++; break; }
            /* the text bit is the node slot index: an 8-byte node's two slots
             * are child[0] and child[1] (byte offsets 0 and 4). */
            u32 next_hop = (u32)bt_textbit((u32)probe);
            if (firstbit < 0) firstbit = probe;
            lastbit = probe;
            last_slot = next_hop;
            next_hop = (u32)trie_node_child(trie_pool_base, node_off, next_hop);
            if ((s32)next_hop <= 0) break;
            ndesc++;
            /* a live slot already holds the child's pool byte offset */
            node_off = next_hop;
        }
    }

    probe = (s32)pos - probe;

    u32 depth_limit = bsr32(trie_node_count + 0x20) << 2;

    if ((u32)probe > depth_limit) return;

    if (trie_node_child(trie_pool_base, node_off, last_slot) > 0) return;

    /* Toggle the position's bit in the context bitmap. */
    u32 anchor = pos >> 3;
    {
        u32 word_idx = anchor >> 5, bit_idx = anchor & 31;
        bitmap_b[word_idx * 4 + (bit_idx >> 3)] ^= (1u << (bit_idx & 7));
    }

    anchor = (u32)(0 - (pos & ~7u));

    /* New node: both slots hold the anchor; link the parent slot to it by pool
     * offset; advance the allocation pointer by one node (8 bytes). */
    u32 pool_off = (u32)((trie_alloc - trie_pool_base) * sizeof(trie_node));
    trie_node_set_child(trie_pool_base, pool_off, 0, (s32)anchor);
    trie_node_set_child(trie_pool_base, pool_off, 1, (s32)anchor);
    trie_node_set_child(trie_pool_base, node_off, last_slot, (s32)pool_off);
    trie_alloc += 1;
    trie_node_count++;
}

/* ===========================================================================
 * All functions below are translated from assembly 1:1
 * =========================================================================== */

static u32 range_renormalize(u32 codepos); /* forward declaration; defined below */
static u32 code_chunk_transfer(u32 bitpos); /* forward declaration; defined below */

/* role: range_step (R5) - arithmetic coder step over the table
 * interface: total = model total weight [in]; codepos_out = code bit cursor [in/out];
 *            symbol = symbol to encode (>= 0) or -1 to decode [in]; nfreqs = live entry
 *            count [in]; table = interleaved {weight, value} model table [in];
 *            returns the value field of the selected entry (the coded symbol). */
/* One arithmetic-coding step over a weight table. For encode (symbol >= 0)
 * it walks the table to the entry whose value matches the symbol; for
 * decode (symbol < 0) it pulls bits from the code buffer into the coder
 * value and walks to the entry whose cumulative weight covers the target.
 * The range coder (Lo/Hi) is then scaled from the selected entry and
 * renormalised, emitting offset bits into the code buffer. Returns the
 * value field of the selected entry. */
static s32 range_step(s32 total, s32 *codepos_out, s32 symbol, s32 nfreqs, s32 *table)
{
    /* single-symbol table: nothing to scale, return the entry value */
    if (nfreqs == 1) {
        return table[1];
    }

    s32 codepos = *codepos_out;
    s32 *tbl_ptr = table;
    s32 range = range_hi - range_lo;
    s32 accum = 0;

    /* if the range has narrowed below the table total, refill it */
    if ((u32)range < (u32)total) {
        codepos = range_renormalize((u32)codepos);
        range = -1; /* "just refilled": the next step scales from a full range */
    }

    if (symbol >= 0) {
        /* ENCODE: walk to the entry whose value matches the symbol */
        s32 *walk = tbl_ptr;
        while (walk[1] != symbol) {
            accum += walk[0];
            walk += 2;
        }
        tbl_ptr = walk;
    } else {
        /* DECODE: pull the shift-count bits from the code buffer into the
         * coder value (which is not cleared: each shift appends a stream
         * bit), then walk to the entry whose cumulative weight covers the
         * normalised target. */
        s32 pos = codepos + range_sbt;
        range_sbt = 0x21 - range_sbt;
        range_sbt--;
        while (range_sbt != 0) {
            range_coder_value = (range_coder_value << 1) | bt_codebuf((u32)pos);
            pos++;
            range_sbt--;
        }

        s32 val = range_coder_value - range_lo;
        s32 decoded_pos = range_mul_div_cf(range, total, val);

        s32 *walk = tbl_ptr;
        s32 *found = walk;
        int dbg_idx = 0; /* port guard: bound the decode walk */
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

    /* scale the new Hi and Lo from the selected entry's cumulative weight */
    s32 new_pos = accum + tbl_ptr[0];
    s32 emit_result = range_mul_div(total, range, new_pos);
    range_hi = range_lo + emit_result;

    s32 emit_lo = range_mul_div(total, range, accum);
    range_lo += emit_lo + 1;

    /* NORMALISATION: emit offset bits while Lo and Hi share a leading run,
     * shifting both down one bit per step */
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

    *codepos_out = codepos;
    return tbl_ptr[1];
}

/* role: process_symbol (R4) - literal-byte coder (byte model, EWMA, threshold ladder)
 * interface: sym = literal byte to encode, or -1 to decode [in]; codepos_ptr = code bit
 *            cursor [in/out]; text_bitpos = text bit position of the byte being coded [in];
 *            returns the coded literal byte. */
/* Processes one literal-byte symbol: remove its weight from the byte model,
 * fold the context-row weights into the byte buckets, update the two
 * code-cost EWMA values, call the range coder over the byte model, then
 * restore the transient bookkeeping. Returns the coded symbol value. */
static s32 process_symbol(s32 sym, s32 *codepos_ptr, u32 text_bitpos)
{
    s32 count_new = 0;
    s32 old_p = 0;
    s32 found = 0;
    s32 saved_total_before = 0;

    /* Phase 0: If symbol >= 0, remove its old weight from the byte model */
    if (sym >= 0) {
        u32 *tpc_entry_ptr = I_TPC_raw[sym];
        old_p = (s32)tpc_entry_ptr[0];
        tpc_total_weight -= (u32)old_p;
        tpc_entry_ptr[0] = 0;
    }

    /* Phase 1: Accumulate context bucket weights */
    s32 total_ctx_weight = 0;
    found = 0;

    if (context_row_count > 0) {
        /* Walk the context entries */
        s32 *ctx_ptr = ctx_table;
        s32 *acc_ptr = acc_entries;

        for (u32 i = 0; i < context_row_count; i++) {
            /* ctx entry: weight, then negated text bit position */
            s32 neg_bitpos = ctx_ptr[1];
            s32 byte_idx = (s32)((u32)(-neg_bitpos) >> 3);
            s32 text_byte = text_buf[byte_idx + 0];

            if (text_byte == sym) {
                /* Found matching context */
                if (found == 0) found = 1;
            } else {
                s32 ctx_weight = ctx_ptr[0];

                s32 *existing = bucket_heads[text_byte & 0xFF];
                if (existing) {
                    existing[0] += ctx_weight;
                    total_ctx_weight += ctx_weight;
                } else {
                    /* New bucket entry */
                    acc_ptr[1] = text_byte;
                    bucket_heads[text_byte & 0xFF] = acc_ptr;
                    count_new++;
                    acc_ptr[0] = ctx_weight;
                    total_ctx_weight += ctx_weight;
                    acc_ptr += 2;
                }
            }
            ctx_ptr += 2;
        }
    }

    /* Phase 1.5: CRC guard check */
    if (executable_code_crc != 0x3EA0722B) {
        lcp_code_cost_ema >>= 1;
        byte_code_cost_ema >>= 1;
    } else {
        crc_guard_latch = 0x14E0260e;
    }

    /* Phase 2: Redistribute weights if new entries were created */
    saved_total_before = tpc_total_weight;

    if (count_new > 0) {
        context_row_count -= found;
        s32 scaled_total = (s32)context_row_count * total_ctx_weight;
        s32 shift_factor = 0x1B
                         - (s32)(byte_code_cost_ema >> 9)
                         - (s32)(lcp_code_cost_ema >> 9);
        s32 remaining = (s32)context_row_count - count_new;
        s32 scaled = shift_factor * remaining;
        /* 32-bit (truncating) arithmetic, matching the native
         * multiply/divide pair */
        s32 new_count = (s32)((u32)((u32)scaled * (u32)tpc_total_weight) >> 3);
        context_row_count = (u32)new_count;

        /* Update the byte-model entries for the new bucket entries */
        s32 *acc_ptr = acc_entries;
        for (u32 i = 0; i < (u32)count_new; i++) {
            s32 acc_sym = acc_ptr[1]; /* the symbol value of the bucket */
            s32 old_tp = (s32)I_TPC_raw[acc_sym][0]; /* current weight */
            /* 32-bit (truncating) multiply then unsigned divide, matching
             * the native pair; a 64-bit product would diverge */
            u32 add_prod = (u32)acc_ptr[0] * (u32)new_count;
            s32 add_w = (s32)(add_prod / (u32)scaled_total);
            I_TPC_raw[acc_sym][0] = (u32)(old_tp + add_w);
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
        result = range_step((s32)tpc_total_weight, codepos_ptr, text_byte, 0x100, (s32*)TPC);
    } else {
        /* Decode: symbol = -1 */
        result = range_step((s32)tpc_total_weight, codepos_ptr, -1, 0x100, (s32*)TPC);
    }

    /* Phase 4: Update the code-cost funnels */
    s32 delta = *codepos_ptr - saved_codepos;
    byte_code_cost_ema = (u32)(((s64)delta * 1024 + (s64)byte_code_cost_ema * 1024 - (s64)byte_code_cost_ema) / 1024);
    lcp_code_cost_ema = (u32)(((s64)delta * 512 + (s64)lcp_code_cost_ema * 512 - (s64)lcp_code_cost_ema) / 512);

    /* Phase 5: Restore the byte-model weights if they were modified */
    if (count_new > 0) {
        tpc_total_weight = saved_total_before;
        s32 *acc_ptr = acc_entries;
        for (u32 i = 0; i < (u32)count_new; i++) {
            s32 acc_sym = acc_ptr[1];
            u32 *tpc_entry = I_TPC_raw[acc_sym];
            tpc_entry[0] = (u32)acc_ptr[0]; /* restore old weight */
            acc_ptr += 2;
        }
    }

    /* Phase 6: Restore the symbol's weight */
    if (sym >= 0) {
        I_TPC_raw[sym][0] = (u32)old_p;
        tpc_total_weight += (u32)old_p;
    }

    /* Phase 7: Adjust the byte model (no diagnostic trap in the clean port) */
    tpc_adjust(result);

    return result;
}

/* role: ctx_encode_decode (R3) - match-length symbol coder (funnel, transient, LCP, rollback)
 * interface: codepos_out = code bit cursor [in/out]; symbol_out = out slot for the match
 *            length written by the run helper [out]; text_bitpos = current text bit position
 *            [in]; returns the coded match length (0 means a literal byte follows). */
/* Encodes or decodes a match-length symbol over the collected context rows.
 * Builds the match-length buckets from the context, bumps the LCP model for
 * the new buckets, runs the range coder (small-window remainder path or the
 * full 256-entry path), rolls the transient weights back, and adjusts the
 * LCP model with the resulting match length. Returns the coded match length. */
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

    /* window = min(0x100, window_write_pos - anchor + 1, window_end - window_write_pos + 1),
     * compared unsigned */
    s32 window = 0x100;
    {   /* room from anchor */
        s32 room = (s32)((u32)window_write_pos - (u32)anchor) + 1;
        if ((u32)room < 0x100u) window = room;
    }
    {   /* room from end (window_end relative) */
        s32 room = (s32)((u8 *)window_end - (u8 *)text_buf) - (s32)window_write_pos + 1;
        if ((u32)room < (u32)window) window = room;
    }

    s32 total_ctx_weight = 0;

    /* ACCUMULATION LOOP: i = 1..context_row_count-1, ctx_ptr = &ctx_table[2],
     * acc_ptr = acc_entries. For each ctx[i]: mlen = (text[ctx_i]==text[anchor])
     * ? match_length(ctx_i,anchor) : 0. Bucket indexed by mlen. New acc entry:
     * weight = ctx_weight + (context_row_count-i)/2. */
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
            if ((u32)mlen >= (u32)window)  /* mlen already spans the window: skip */
                continue;

            s32 ctx_weight = ctx_ptr[0];

            s32 *existing = bucket_heads[mlen & 0xFF];
            if (existing) {
                existing[0] += ctx_weight;
                total_ctx_weight += ctx_weight;
            } else {
                /* new bucket entry */
                acc_ptr[1] = mlen;
                bucket_heads[mlen & 0xFF] = acc_ptr;

                /* extra = ((context_row_count - i) >> 1) + ctx_weight */
                s32 extra = ctx_weight + (s32)(((u32)context_row_count - i) >> 1);
                acc_ptr[0] = extra;
                total_ctx_weight += extra;
                acc_ptr += 2;
                acc_cnt++;
            }
        }
    }

    /* ADAPTATION PHASE: if any new acc entries, bump TPL for each by a share of
     * tpl_total_weight; save tpl_total_weight; remember old TPL values for rollback. */
    s32 saved_tpl = 0;
    if (acc_cnt != 0) {
        saved_tpl = (s32)tpl_total_weight;

        /* factor = (tpl_total_weight*5 >> 1) * (context_row_count/2 + 0x21) / 0x3b  (64-bit mul, div) */
        u32 a = (tpl_total_weight * 5u) >> 1;
        u32 b = ((u32)context_row_count >> 1) + 0x21u;
        u32 factor = (u32)(((u64)a * (u64)b) / 0x3Bu);

        for (s32 j = 0; j < acc_cnt; j++) {
            s32 *acc = &acc_entries[j * 2];
            s32 sym = acc[1];
            s32 old_tpl = (s32)TPL[sym * 2];

            /* share = zero-extended 64-bit (acc_weight * factor) / total */
            u32 share = (u32)((u64)((u32)acc[0] * (u32)factor) / (u32)total_ctx_weight);

            TPL[sym * 2] = (u32)(old_tpl + (s32)share);
            bucket_heads[sym & 0xFF] = 0;
            acc[0] = old_tpl;              /* save old value for rollback */
            tpl_total_weight += share;
        }
    }

    /* RANGE CODER STEP: small window (<0x100): remainder = tpl_total_weight -
     * sum TPL[j].P for j = window..255. Full: use tpl_total_weight and nfreqs=0x100.
     * Decode: range_step with -1 then copy_match_run. Encode: measure_match_run
     * then range_step. The match-run helpers write *symbol_out. */
    s32 result;

    if ((u32)window < 0x100u) {
        /* remainder = tpl_total_weight - sum_{j=window..255} TPL[j].P */
        u32 remainder = tpl_total_weight;
        for (u32 j = (u32)window; j < 0x100; j++)
            remainder -= TPL[j * 2];

        if (mode_encode) {
            s32 mlen = measure_match_run(window - 1, symbol_out, anchor);
            result = range_step((s32)remainder, codepos_out, mlen, window, (s32 *)TPL);
        } else {
            result = range_step((s32)remainder, codepos_out, -1, window, (s32 *)TPL);
            result = copy_match_run(result, window - 1, symbol_out, anchor);
        }
    } else {
        /* full 256-entry path (window >= 0x100) */
        if (mode_encode) {
            s32 mlen = measure_match_run(window - 1, symbol_out, anchor);
            result = range_step((s32)tpl_total_weight, codepos_out, mlen, 0x100, (s32 *)TPL);
        } else {
            result = range_step((s32)tpl_total_weight, codepos_out, -1, 0x100, (s32 *)TPL);
            result = copy_match_run(result, window - 1, symbol_out, anchor);
        }
    }

    /* ROLLBACK + TPL_ADJUST: restore tpl_total_weight from saved; for each acc,
     * TPL[sym].P = old value. Then unconditionally call tpl_adjust(matchlen). */
    if (acc_cnt != 0) {
        tpl_total_weight = (u32)saved_tpl;
        for (s32 j = 0; j < acc_cnt; j++) {
            s32 *acc = &acc_entries[j * 2];
            TPL[acc[1] * 2] = (u32)acc[0];
        }
    }
    /* adjust the match-length symbol in the LCP model */
    tpl_adjust(result);

    return result;
}

/* ===========================================================================
 * MODEL LAYER - trie context collector chain
 * ===========================================================================
 * The leaf collector is a real DFS (not a stub), and the two context-save
 * helpers are NOT a "cache empty/flush" pair.  In the binary:
 *   * the save helper is setjmp-like: it saves the caller's context into a
 *     global slot and returns 0;
 *   * the restore helper is longjmp-like: it reloads that context and returns
 *     a flag from the save point;
 *   * the collector chain uses this pair to ABORT the trie walk when the
 *     ctx table fills (0x34 rows) or the recursion depth goes negative.
 * Port model: global `ctx_aborted` replaces the setjmp/longjmp pair;
 * every flush point sets ctx_aborted=1 and unwinds via normal returns.
 * The wrapper lets the leaf collector keep its new row count in
 * context_row_count - it does NOT restore the old count.
 * =========================================================================== */

static u32 ctx_aborted;                   /* longjmp flag (port model): raised
                                           * when the walk must abort */

static void collect_subtree_rows(u32 node_off);  /* wrapper over the leaf DFS, defined below */
static void collect_leaf_rows(u32 node_off); /* inner recursive leaf collector, defined below */
static void collect_context_rows(u32 node_off); /* trie context walker, defined below */

/* role: collect_leaf_rows (R10) - recursive in-order DFS of the funnel, with dedup (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = pool byte offset of the funnel subtree root [in]; returns nothing;
 *            appends filled funnel rows to the global ctx_table via collect_weight. */
/* In-order DFS over the funnel subtree rooted at pool byte offset node_off. Each frame
 * visits both child slots: a slot holding a pool offset recurses into
 * the child node; a terminal marker (<= 0) writes a context row
 * {weight, marker}. Per frame at most one row of a pair is written:
 * the left slot's row always, the right slot's row only when the left
 * slot was a node. At the 0x34-row cap the whole walk is aborted
 * (the native flushes back to the walk-prep point). */
static void collect_leaf_rows(u32 node_off)
{
    s32 child0 = trie_node_child(trie_pool_base, node_off, 0);
    if (child0 > 0) {
        /* a live slot holds the child's pool byte offset */
        collect_leaf_rows((u32)child0);
        if (ctx_aborted) return;
    } else {
        ctx_table[context_row_count * 2] = (s32)collect_weight;  /* row: {weight, leaf value} */
        ctx_table[context_row_count * 2 + 1] = child0;
        context_row_count++;
        if (context_row_count == 0x34) {                /* row cap: abort the walk */
            ctx_aborted = 1;
            return;
        }
    }

    s32 child1 = trie_node_child(trie_pool_base, node_off, 1);
    if (child1 > 0) {
        collect_leaf_rows((u32)child1);
        if (ctx_aborted) return;
    } else if (child0 > 0) {                  /* only when the left slot was a node */
        ctx_table[context_row_count * 2] = (s32)collect_weight;  /* row: {weight, leaf value} */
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
/* Prepares and launches the trie context walk at text_bitpos: sets the
 * walk bit position, resets the depth and row counters, computes the
 * funnel depth threshold from the node count, resets the shift, clears
 * the abort flag (the native setjmp-like save point), then walks the
 * trie. Any row-cap or negative-depth flush inside the collectors sets
 * the abort flag (the native longjmps back to the save point) and
 * unwinds; context_row_count already holds the committed row count. */
static void walk_prep(u32 text_bitpos) {
    trie_walk_bitpos = text_bitpos;
    trie_walk_depth = 0;
    context_row_count = 0;

    /* threshold = bsr(trie_node_count + 4) * 500 / 0x342 */
    funnel_depth_threshold = (bsr32(trie_node_count + 4) * 500) / 0x342;

    trie_walk_shift = 4;
    ctx_aborted = 0;   /* setjmp-like save point: cleared before the walk */

    collect_context_rows(0);
    /* the walk above may abort (row cap or negative depth); on abort
     * context_row_count already holds the committed row count. */
}

/* role: collect_context_rows (R8) - context-row walk, dedup branch (last cell >= 0) (ladder label, not a direction: port/v113b_acb/LABEL_ROLES.md)
 * interface: node_off = trie node pool byte offset to descend from [in]; returns nothing;
 *            consumes one text bit per frame and appends context rows to the global ctx_table. */
/* Recursive trie context collector over the funnel, driven by the walk
 * bit position / depth / shift globals. Each frame consumes one text
 * bit: node slots are indexed by the text bit (0/1); a slot holds either
 * a node offset (recurse) or a non-positive terminal (write a weighted context
 * row, then optionally collect the sibling subtree). A row-cap or a
 * depth underflow aborts the whole walk. */
static void collect_context_rows(u32 node_off /* node pool byte offset */)
{
    u32 saved_shift = trie_walk_shift;        /* saved shift */
    trie_walk_depth++;                        /* depth */
    u32 bit_value = 0;
    s32 cell_value = 0;
    u32 saved_bitpos = trie_walk_bitpos;

    if (saved_bitpos > 0) {
        saved_bitpos--;                    /* trie_walk_bitpos - 1 */
        bit_value = (u32)bt_textbit(saved_bitpos) * 4;
        cell_value = trie_node_child(trie_pool_base, node_off, bit_value >> 2);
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
        u32 sibling = (bit_value == 0) ? 1 : 0;   /* sibling slot index */
        if (trie_node_child(trie_pool_base, node_off, sibling) > 0) {
            trie_walk_shift--;
            collect_weight = ((trie_walk_depth - funnel_depth_threshold) << ((saved_shift >> 1) & 31));
            collect_subtree_rows((u32)trie_node_child(trie_pool_base, node_off, sibling));
            if (ctx_aborted) return;       /* aborted by the subtree collector */
        }
    } else {
        /* node: descend into child */
        collect_context_rows((u32)cell_value);
        if (ctx_aborted) return;           /* aborted by a deeper flush */
        if ((s32)trie_walk_depth < 0) {              /* depth underflow: abort the walk */
            ctx_aborted = 1;
            return;
        }
        u32 sibling = (bit_value == 0) ? 1 : 0;
        cell_value = trie_node_child(trie_pool_base, node_off, sibling);
        if (cell_value < 1) {
            if (funnel_depth_threshold < trie_walk_depth) {
                ctx_table[context_row_count * 2] = (s32)((trie_walk_depth - funnel_depth_threshold) << (trie_walk_shift & 31));
                ctx_table[context_row_count * 2 + 1] = cell_value;
                context_row_count++;
                if (context_row_count == 0x34) {      /* row cap reached: abort the walk */
                    ctx_aborted = 1;
                    return;
                }
            }
        } else if (funnel_depth_threshold < trie_walk_depth) {
            collect_weight = (trie_walk_depth - funnel_depth_threshold) << ((trie_walk_shift >> 1) & 31);
            collect_subtree_rows((u32)cell_value);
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
/* Wraps the recursive leaf DFS: the native wrapper passes the write
 * pointer, weight and row counter to the leaf collector in registers
 * (fastcall) and stores the callee-updated row counter back after the
 * call (the old count is NOT restored). The port model runs
 * collect_leaf_rows over the shared globals. */
static void collect_subtree_rows(u32 node_off)
{
    collect_leaf_rows(node_off);
}

/* role: trie_rebuild_from_bitmap (R24) - trie rebuild from the bitmap
 * (once per session).  For every marked byte position the trie is walked
 * backwards from the bit just before the position; a walk that stops at an
 * unlinked slot (empty, or already carrying a leaf anchor) gets a fresh
 * leaf node - both slots = position anchor - linked into that slot.  The
 * pool allocator advances by one 8-byte node; the node count is updated
 * interface: no parameters; returns nothing; walks every marked position once per session and
 *            links a fresh leaf node where the slot is unlinked.
 * once, after the whole scan. */
static void trie_rebuild_from_bitmap(void)
{
    u32 node_count = trie_node_count;
    trie_node *pool = trie_pool_base;   /* typed pool cursor base (writes via set_child) */

    /* Scan the whole bitmap range in text-bit units (byte positions up to
     * 0x962ff), one step per byte position. */
    for (u32 bitpos = 0; bitpos < 0x4b1800u; bitpos += 8) {
        if (!bt_bitmap(bitpos >> 3)) continue;

        /* Descend from the bit just before bitpos, following the text bits
         * backwards; stop at the first unlinked child slot. */
        u32 node_off = 0;      /* the walk starts at the root row */
        u32 slot = 0;
        s32 pos = (s32)bitpos;
        while (pos > 0) {
            pos--;
            slot = (u32)bt_textbit((u32)pos);
            s32 child = trie_node_child(pool, node_off, slot);
            if (child <= 0) break;
            node_off = (u32)child;
        }

        /* Skip the position when the walked distance (in bits) exceeds the
         * depth limit derived from the current node count, or when the
         * slot already links to a live child node. */
        u32 dist = bitpos - (u32)pos;
        u32 limit = bsr32(node_count + 0x20u) << 2;
        if (dist > limit) continue;
        if (trie_node_child(pool, node_off, slot) > 0) continue;

        /* Fresh leaf node at the pool allocator: both slots carry the
         * position anchor; the parent slot points at the node by pool
         * offset (small positive, like a DOS address). */
        trie_node *node = trie_alloc;
        s32 anchor = -((s32)bitpos);
        node->child[0] = anchor;
        node->child[1] = anchor;
        u32 pool_off = (u32)((trie_alloc - trie_pool_base) * sizeof(trie_node));
        trie_node_set_child(pool, node_off, slot, (s32)pool_off);
        trie_alloc += 1;
        node_count++;
    }
    trie_node_count = node_count;
}

/* role: main_loop (R2) - walk loop: walk_prep, length/literal, trie insert, chunk tail
 * interface: codepos_ptr = code bit cursor [in/out]; total_bits = total input text bits (the
 *            progress denominator) [in]; text_bitpos = text bit position to start the walk
 *            loop at [in]; returns the finished text bit position. */
/* The main encode/decode loop over the whole input. Per step: prepare
 * the context walk, code the match-length symbol, re-walk at the end
 * of the match when non-zero, code the literal byte and store it into
 * the text buffer, run the guard increment, compute the trie-insert
 * depth limit, insert the match positions plus one extra, flush the
 * chunk when the code position crosses the 0x10000-bit edge, and print
 * progress every 0x800 symbols when progress output is enabled.
 * Returns the finished text bit position. */
static u32 main_loop(u32 *codepos_ptr, u32 total_bits, u32 text_bitpos)
{
    u32 codepos = *codepos_ptr;        /* codepos */
    u32 sym_count = 0;                   /* symbol counter */
    u32 insert_limit;                        /* bsr of runlen */

    while (text_bitpos < text_bits_total) {
        /* 1: prep context walk at current bitpos */
        walk_prep(text_bitpos);

        /* 2: match-length symbol coder over the context rows */
        s32 sym = 0;
        u32 match_bits = ctx_encode_decode((s32 *)&codepos, &sym, text_bitpos);
        if (match_bits != 0) {
            /* 3: re-walk at end of match */
            walk_prep(text_bitpos + match_bits * 8);
        }

        /* 4: literal-byte coder */
        u32 decoded_byte = process_symbol((s32)sym, (s32 *)&codepos,
                                          text_bitpos + match_bits * 8);
        /* 5: store the decoded byte into the text buffer */
        text_buf[match_bits + (text_bitpos >> 3)] = (u8)decoded_byte;

        /* 6: guard */
        if (crc_guard_latch != 0x14e0260e) tpc_total_weight++;

        /* 7: bsr((matchlen>>2)+(matchlen>>1)+matchlen+1) */
        insert_limit = bsr32((match_bits >> 2) + (match_bits >> 1) + match_bits + 1);

        /* 8: for each position of the match: insert while within the limit */
        {
            u32 match_pos = 0;
            while (match_pos < match_bits) {
                if (match_pos <= insert_limit) {
                    insert_trie_node(text_bitpos);
                }
                text_bitpos += 8;
                sym_count++;
                match_pos++;
            }
        }

        /* 9: one extra insert past the match */
        if (text_bitpos < text_bits_total) {
            insert_trie_node(text_bitpos);
            text_bitpos += 8;
            sym_count++;
        }

        /* 10: chunk flush */
        if (codepos > 0xffff) {
            codepos = code_chunk_transfer(codepos);
            code_bits_written += 0x10000;
        }

        /* 11: progress: every 0x800 symbols, if progress output is enabled */
        if ((sym_count & 0x7ff) == 0 && print_progress_enabled != 0) {
            u32 pct = (((text_bits_processed >> 3) + sym_count) * 100) / total_bits;
            /* the progress string is byte-verified against the captured
             * native output: "Passed... 7  % 
" == 20 37 20 20 25 20 0d */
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
/* Refills the range-coder window: shift Lo/Hi down over the active
 * sub-bit counter, emit offset bits into the code buffer, then reset
 * Lo/Hi. The shorter of the two shift counts determines the final state. */
static u32 range_renormalize(u32 codepos) {
    s32 cnt1 = 1;
    s32 cnt2 = 1;
    s32 sbt;

    /* shift Lo/Hi left once in the prologue, then keep shifting Lo (only)
     * for each remaining sub-bit while Lo is still negative */
    range_lo <<= 1;
    range_hi <<= 1;
    sbt = range_sbt;
    for (;;) {
        if (sbt == 0) break;
        sbt--;
        cnt1++;
        if (range_lo >= 0) break;
        range_lo <<= 1;
    }

    /* shift Hi for each remaining sub-bit while Hi is positive */
    sbt = range_sbt;
    for (;;) {
        if (sbt == 0) break;
        sbt--;
        cnt2++;
        if (range_hi < 0) break;
        range_hi <<= 1;
    }

    range_lo = 0x7FFFFFFF;
    if (cnt1 > cnt2) {
        cnt1 = cnt2;
        range_lo = 0x80000000;
    }

    /* emit the carry bit, advance the code position, shift the working
     * range down one bit per step */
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
/* Move the bit cursor across the 0x10000-bit chunk edge. The encode side
 * flushes the code buffer to the output stream and carries the overflow
 * region (the 4 dwords just past the chunk) into the buffer start,
 * zeroing the working area; the decode side carries the overflow and reads
 * the next chunk. Returns the adjusted bit position. */
static u32 code_chunk_transfer(u32 bitpos) {
    if (mode_encode) {
        stream_write((u8 *)code_buf_dwords, 0x2000);
        /* carry the overflow region into the buffer start, then zero the
         * working area beyond it */
        memcopy_dwords(code_buf_dwords, code_buf_dwords + 0x800, 4);
        zero_dwords((u8 *)code_buf_dwords + 0x10, 0x800);
    } else {
        memcopy_dwords(code_buf_dwords, code_buf_dwords + 0x800, 4);
        stream_read((u8 *)code_buf_dwords + 0x10, 0x2000);
    }
    return bitpos - 0x10000;
}

/* ===========================================================================
 * INITIALIZATION & MAIN ENTRY POINTS
 * =========================================================================== */

/* The initial TPL weight profile (6 counters; the last one is VT=270), applied
 * as StepL bumps into TPL by coder_init. */
static const u32 initial_tpl_weights[6] = {270, 33, 11, 3, 2, 1};

/* role: coder_init (R30) - reset the coder to a fresh state
 * interface: file_size = input byte size, which drives the window and text-bit bounds [in];
 *            returns nothing; initialises the byte/LCP models, the rings, the range coder
 *            and the first code chunk. */
/* One-time zeroing of the DEC window.  The native leaves DS:0x6770 as the
 * loader loaded it (the 1709-byte banner text, then zeros) and 1.01a
 * re-enters the whole init COLD for both passes, so nothing ever
 * re-initialises the window.  The port deliberately does NOT replay that static
 * image: it zeroes the window ONCE, before the first read of the process.
 * Consequence (accepted): on a TRUNCATED archive the decoder runs past the
 * real code into this window's tail, where the native still held banner bytes
 * -- the 1500-byte cut of the §F8.64 gate therefore no longer reproduces the
 * native capture (the port output is the recorded zero-window value
 * 29d057f0..); the 1712/3000/4000 cuts still match native, their tail being
 * zeros on both sides.  The ENC branch below zeroes the buffer regardless. */
static int window_seeded;


static void coder_init(u32 file_size)
{
    if (!window_seeded) {
        /* 1.01a: the native left the DEC window as the loader loaded it; the port
         * treats it as a work buffer and zeroes it once per process instead of
         * replaying the native static image.  Divergence from the native snapshot
         * is confined to truncated archives that decode into this window's tail. */
        memset((unsigned char *)code_buf_dwords, 0, 0x2010);
        window_seeded = 1;
    }

    /* SC ring init: max = 0x800, buf = SC, count = 0 */
    tpc_ring_max = 0x800;
    tpc_ring_count = 0;
    tpc_ring_buf_ptr = 0;

    /* SL ring init: max = 0x400, buf = SL, count = 0 */
    tpl_ring_max = 0x400;
    tpl_ring_count = 0;
    tpl_ring_buf_ptr = 0;

    /* TPC sum */
    tpc_total_weight = 0x100;

    /* Init TPC: 256 entries, P=1, V=identity, I_TPC points to each */
    for (u32 i = 0; i < 256; i++) {
        TPC[i*2] = 1;
        TPC[i*2+1] = i;
        I_TPC_raw[i] = &TPC[i*2];
    }

    /* Init TPL: 256 entries, P=1, V=identity */
    tpl_total_weight = 0x100;
    for (u32 i = 0; i < 256; i++) {
        TPL[i*2] = 1;
        TPL[i*2+1] = i;
        I_TPL_raw[i] = &TPL[i*2];
    }

    /* Fill SC and SL rings with -1 */
    for (u32 i = 0; i < 0x800; i++) SC[i] = -1;
    for (u32 i = 0; i < 0x400; i++) SL[i] = -1;

    /* Apply banner weights to TPL */
    for (u32 g = 0; g < 6; g++) {
        for (u32 c = 0; c < initial_tpl_weights[g]; c++) {
            tpl_adjust((s32)g);
        }
    }

    /* Range coder state: Hi = -1, Lo = 0, sbt = 0 (the bucket memset leaves the
     * low word, sbt and the two funnels at 0). sbt MUST be 0 (not 0x20): the first
     * range_step then reads 0x20 fresh bits into the window; the 0x20 reset happens
     * only inside normalize, per symbol. */
    range_hi = -1;
    range_lo = 0;
    range_sbt = 0;

    /* Initialize bucket heads */
    zero_dwords(bucket_heads, 256);

    /* Funnels */
    byte_code_cost_ema = 0x2000;
    lcp_code_cost_ema = 0x1000;
    code_bits_written = 0;
    text_bits_processed = 0;

    /* CRC guard: the original computes a CRC over the embedded code/data bytes of
     * the executable. The port cannot see those bytes, so it uses the known-good
     * constant for the mono REGULAR mode. */
    executable_code_crc = 0x3EA0722B;

    /* Text/code size setup */
    if (file_size > 0xC8400) {
        text_bits_total = 0x642000;
        /* The original sets window_end to the live bitmap base; relative to text_buf
         * that is text_buf + 0xC8400. For big files the window cap stays 0x100
         * (room2 goes negative, so the unsigned jae keeps the window). */
        window_end = text_buf + 0xC8400;
    } else {
        if (!mode_encode) {
            if (trie_node_count != 0) {
                text_bits_total = file_size * 8;
                window_end = &text_buf[file_size];
            } else {
                text_bits_total = (file_size + 0x100) * 8;
                window_end = &text_buf[file_size + 0x100];
            }
        } else {
            text_bits_total = file_size * 8;
            window_end = &text_buf[file_size];
        }
    }

    /* Trie init: allocate the node pool (root[2] + 8-byte nodes). Pool geometry
     * (from real 1.01a): nodes grow from the root up to the text_buf base -
     * exactly 0x642000 bytes = 0xC8400 nodes * 8 B. The real binary has NO bounds
     * check; the pool end equals the data-segment end. A 0x100000-byte pool
     * (0x20000 nodes) overflows on inputs above ~70KB. */
    {
        static trie_node *pool = NULL;
        if (!pool) {
            pool = (trie_node *)malloc(0xC8400 * sizeof(trie_node));   /* 0xC8400 nodes * 8 B */
            if (!pool) exit(1);
        }
        trie_root = pool;             /* root pair (pool node 0) */
        trie_root->child[0] = 0;      /* root child0 */
        trie_root->child[1] = 0;      /* root child1 */
        trie_pool_base = pool;        /* node addressing model base */
        trie_alloc = pool + 1;        /* first free node (node 1) */
    }
    context_row_count = 0;
    trie_node_count = 1;

    /* Read the text data or set up the code buffer (the driver's read step).
     * ENCODE: read the text into text_buf (file_size bytes), then zero the FULL
     *   code_buf (0x804 dwords = 0x2010 bytes).
     * DECODE: read min(text_bits_total>>2, 0x2010) BYTES of the code stream into
     *   code_buf - the first chunk of compressed bits. */
    if (!mode_encode) {
        u32 n = text_bits_total >> 2;
        if (n > 0x2010) n = 0x2010;
        stream_read((u8 *)code_buf_dwords, n);
    } else {
        /* Encode: read ONLY the first window worth of input text (text_bits_total>>3
         * bytes). For big files (>0xC8400) this is 0xC8400 bytes; the per-chunk
         * rebuild refills the window tail by 0x32100 per iteration. */
        stream_read(text_buf, text_bits_total >> 3);
        zero_dwords(code_buf_dwords, 0x804);
    }

    /* Init bitmap: zero the context bitmap (0x6420 dwords = 0x19080 bytes), then let
     * the first main_loop run against an EMPTY trie (root child0 = 0, fresh pool,
     * count = 1) and a zero bitmap. The seed memcpy + trie_build live AFTER the
     * main_loop call: that is the per-chunk REBUILD tail, executed for chunk N+1,
     * NOT an init, so for a single-chunk file it never runs. Placing it here
     * pre-builds an 8-deep chain and crashes the walk at
     * bitpos 8 (row0 V=64); the rebuild lives in the driver. */
    memset(bitmap_b, 0, 0x19080);
}

/* ===========================================================================
 * PUBLIC API
 * =========================================================================== */

/* role: (unlisted) public API - return the output accumulator and its length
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

/* role: (unlisted) state reset - zero the trie node count before the first call (the ladder's R45 reset_fresh_state is the 1.23c cell, not a 1.01a role)
 * interface: no parameters; returns nothing; zeroes trie_node_count so the next decode takes
 *            the fresh first-call (over-decode) window branch. */
/* First-call semantics: the original's trie_node_count (trie node count) is 0 in
 * fresh BSS before the first decode call, so the decoder takes the
 * (file_size+0x100)*8 over-decode branch in coder_init. Expose a resetter
 * so a multi-call sequence (R: call-1 catalog peek, call-2 data) starts
 * with the same state as the real binary. */
void acb_core_reset_first_call(void) { trie_node_count = 0; }

/* role: (unlisted) UI - set the progress-print flag cell
 * interface: on = 1 to print progress, 0 to suppress it (the L path) [in]; returns nothing. */
/* Progress print flag: the real binary's BSS default is nonzero; the L-path
 * (LIST) clears it so a listing never prints banner/progress.  cmd_b/cmd_r
 * in acb.c re-enable it explicitly. */
void acb_core_set_progress(int on) { print_progress_enabled = on ? 1 : 0; }

/* ===========================================================================
 * DRIVER: coder_init + main_loop + finalize.
 * -----------------------------------------------------------------------------
 * ENCODE: input -> text_buf; main_loop; renorm(codepos); code_bits_written += codepos2;
 *         code bytes = out_stream (0x2000-chunks) + code_buf[0 .. ceil(codepos2/8)).
 * DECODE: zero code buf; main_loop writes decoded text into text_buf;
 *         final renorm irrelevant for output; result = text_buf[0 .. file_size).
 *
 * MULTI-CHUNK WINDOW (file_size > 0xC8400): the native driver encodes a whole
 * chunk (0xC8400 bytes) per main_loop call, then runs the REBUILD loop
 * while (text_bits_processed>>3) < file_size:
 *   decode-only:  stream_write(text_buf, 0x32100)        ; flush window head
 *   memmove(text_buf, text_buf+0x32100, 0x96300)         ; shift window left
 *   memmove(bitmap_b, bitmap_b+0x6420, 0x12C60)          ; shift the bitmap
 *   memset(bitmap_b+0x12C60, 0, 0x6420)   zero bitmap tail
 *   trie reset (root=0, root2=0, alloc=fresh pool, trie_node_count=1)
 *   trie_rebuild_from_bitmap()                                   ; rebuild context tree
 *   encode-only:  stream_read(text_buf+0x96300, 0x32100) ; refill window tail
 *   last chunk (remaining < 0x32100): text_bits_total = (size+0x96300)-(text_bits_processed>>3);
 *                                     window_end = text_buf+text_bits_total; text_bits_total <<= 3
 *   main_loop(&codepos, size, 0x4b1800)                  ; text_bitpos = 0x96300
 * Repeated calls ALWAYS use text_bitpos=0x4b1800 (0x96300<<3), never the
 * previous return value.  The first call uses text_bitpos=0.
 *
 * DECODE output for big files = flushes (0x32100 each) + final window
 * text_buf[0 .. ceil(text_bitpos>>3)) - accumulated here in out_stream.
 * =========================================================================== */
/* role: (unlisted) bit helper - round a bit count up to whole bytes
 * interface: bit_count = a bit count [in]; returns the byte count rounded up. */
static u32 ceil_div8(u32 bit_count) { return (bit_count >> 3) + ((bit_count & 7) ? 1 : 0); }

/* role: (unlisted) window rebuild - rebuild the window across a chunk boundary
 * interface: no parameters; returns nothing; shifts the window and its bitmap left by one
 *            chunk step and rebuilds the trie from the shifted bitmap. */
/* The shared part of the per-chunk REBUILD loop body (everything except the
 * decode flush / encode read, which are mode specific and live in the
 * drivers).  NOT executed for a single-chunk file (the loop is entered only
 * while (text_bits_processed>>3) < file_size). */
static void chunk_rebuild(void)
{
    /* Window shift left by 0x32100 bytes: move 0x258c0 dwords (0x96300 bytes)
     * from text_buf+0x32100 to text_buf; the regions overlap and the native
     * copy runs forward, so this is a memmove. */
    memmove(text_buf, text_buf + 0x32100, 0x96300);
    /* Shift the bitmap left by 0x6420 bytes (= 0x4b18 dwords = 0x12C60 bytes;
     * the source is bitmap_b + 0x6420 itself, mirroring the text shift of
     * 0x32100 bytes = 0x32100/8 bitmap bytes).  ROOT CAUSE: the source
     * is the LIVE bitmap, not a static constant - replacing
     * this live shift with a frozen one-run memory dump would make every
     * multi-chunk file rebuild with the wrong bitmap from chunk 2 onward. */
    memmove(bitmap_b, bitmap_b + 0x6420, 0x12C60);
    /* Zero the 0x6420-byte bitmap tail past the shifted body (0x1908 dwords) */
    memset(bitmap_b + 0x12C60, 0, 0x6420);
    /* trie reset + rebuild */
    trie_root->child[0] = 0;       /* clear the root's two child slots */
    trie_root->child[1] = 0;
    trie_alloc = trie_root + 1;    /* pool cursor back to the first node */
    trie_node_count = 1;            /* one node (the root) present */
    trie_rebuild_from_bitmap();
}

/* role: (unlisted) window tail - set the tail bounds of the last chunk
 * interface: file_size = total input byte size [in]; returns nothing; narrows the coded
 *            window bounds to the final partial chunk when less than a full chunk remains. */
/* Per-chunk window-end update: shrink the coded window to the FINAL partial
 * chunk when the remaining input is less than one full chunk; otherwise keep
 * the full-window bounds.  The window end (file_size + 0x96300) is computed
 * ONCE before the loop. */
static void chunk_window_tail(u32 file_size)
{
    u32 processed = text_bits_processed >> 3;
    u32 remaining = file_size - processed;
    if (remaining < 0x32100) {
        u32 e = (file_size + 0x96300) - processed;  /* bytes */
        text_bits_total = e;
        window_end = text_buf + e;
        text_bits_total <<= 3;
    }
}

/* role: (unlisted) public API - encode with a shared input cursor and a multi-chunk loop
 * interface: data = input bytes [in]; size = input byte count [in]; stream_off = starting
 *            position of the shared input cursor [in]; out_len = out slot for the archive
 *            length [out]; returns the output accumulator (the encoded archive). */
u8 *acb_core_encode_stream_at(const u8 *data, u32 size, u32 stream_off, u32 *out_len) {
    static u8 *final_buf = NULL; static u32 final_max = 0;

    /* reset I/O + mode (the B-path: mode_encode set, streams rebound)
     * stream_off: share the input cursor across driver calls - the original
     * encodes the catalog record once (call-1) then catalog+file (call-2),
     * reading both from ONE advancing file cursor. */
    in_stream = data; in_stream_len = size; in_stream_pos = stream_off;
    if (out_stream) { free(out_stream); }
    out_stream = NULL; out_stream_len = 0; out_stream_max = 0;
    mode_encode = 1;

    coder_init(size);
    /* NOTE: coder_init with mode_encode=1 already read data into text_buf */

    u32 codepos = 0;
    u32 text_bitpos = main_loop(&codepos, size, 0);
    (void)text_bitpos;

    /* Multi-chunk rebuild loop: while (text_bits_processed>>3) < file_size:
     * [shift window, re-seed bitmap, trie rebuild] then stream_read the next
     * 0x32100 input bytes into the window tail, then
     * main_loop(&codepos, size, 0x4b1800). */
    while ((text_bits_processed >> 3) < size) {
        chunk_rebuild();
        stream_read(text_buf + 0x96300, 0x32100);
        chunk_window_tail(size);
        main_loop(&codepos, size, 0x4b1800);
    }

    /* finalize: renorm(codepos); code_bits_written += codepos2 */
    u32 codepos2 = range_renormalize(codepos);
    code_bits_written += codepos2;

    /* write final partial chunk from code_buf[0 .. ceil(codepos2/8)) */
    u32 tail_len = ceil_div8(codepos2);
    u8 *tail = (u8 *)code_buf_dwords;
    /* out_stream holds the full 0x2000 chunks */
    u32 total = out_stream_len + tail_len;
    if (total > final_max) {
        final_max = (total + 0xFFFF) & ~0xFFFFu;
        final_buf = realloc(final_buf, final_max);
    }
    if (out_stream_len) memcpy(final_buf, out_stream, out_stream_len);
    memcpy(final_buf + out_stream_len, tail, tail_len);

    (void)text_bitpos;
    *out_len = total;
    return final_buf;
}

/* ------------------------------------------------------------------
 * acb_core_last_bits -- the driver's code-bit counter.
 *
 * The `b` driver does NOT print the ratio from the payload length.  The
 * native sequence (1.01a; the same shape in 1.02c) is:
 *
 *     A = code bits written
 *     B = text bits read
 *     ratio = A / (B / 100)     ; B is divided by 100 and TRUNCATED first
 *     code size = ceil(A / 8)
 *
 * So the numerator is a BIT count, not a byte count, and the divisor is
 * already-truncated.  `code_bits_written` above IS that counter (it is fed
 * by the same two writers as the native's: the 0x10000 buffer-wrap add, and
 * the final `+= range_renormalize(codepos)`), so the driver can read it back.
 *
 * Measured on all 11 1.01a and all 11 1.02c captures: A < 8*plen in every one
 * (pad 2..7 bits), i.e. the last byte of the payload is PARTLY unused, and
 * `plen*100/dsize` is the wrong shape as well as the wrong operand.
 * ------------------------------------------------------------------ */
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

/* role: (unlisted) public API - thin wrapper: acb_core_decode_stream_at at cursor 0
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; out_len = out slot for the decoded length [out];
 *            returns the decoded buffer. */
u8 *acb_core_decode_stream(const u8 *code, u32 code_len, u32 file_size, u32 *out_len) {
    return acb_core_decode_stream_at(code, code_len, file_size, 0, out_len);
}

/* Decode with explicit stream offset: the real R-path performs TWO decode
 * calls that SHARE one code-stream cursor (call-1 reads min(text_bits/4,
 * 0x2010) = 546 bytes for the 15-byte catalog; call-2 continues at 546). */
/* role: (unlisted) public API - decode with a shared code cursor and a multi-chunk loop
 * interface: code = archive bytes [in]; code_len = archive byte count [in]; file_size =
 *            expected decoded size [in]; stream_off = starting position of the shared code
 *            cursor [in]; out_len = out slot for the decoded length [out]; returns the
 *            decoded buffer. */
u8 *acb_core_decode_stream_at(const u8 *code, u32 code_len, u32 file_size,
                              u32 stream_off, u32 *out_len) {
    in_stream = code; in_stream_len = code_len; in_stream_pos = stream_off;
    mode_encode = 0;

    coder_init(file_size);
    /* NOTE: coder_init decode branch reads min(text_bits/4, 0x2010) bytes of
     * the code stream into code_buf; code_chunk_transfer then refills it from
     * the SAME cursor as codepos crosses 0x10000. */

    u32 codepos = 0;
    u32 text_bitpos = main_loop(&codepos, file_size, 0);

    if ((text_bits_processed >> 3) < file_size) {
        /* Big-file decode: the window scrolls; decoded text leaves the
         * window via stream_write(+0x32100 per iteration) and the final
         * window head is written at the end.  Matches the real R-path loop:
         *   { stream_write(text_buf,0x32100); chunk_rebuild();
         *     chunk_window_tail(); main_loop(0x4b1800); }
         *   stream_write(text_buf, ceil(text_bitpos>>3));
         * Sum over iterations: K*0x32100 + (0x96300+R) == file_size. */
        if (out_stream) { free(out_stream); out_stream = NULL; }
        out_stream_len = 0; out_stream_max = 0;
        while ((text_bits_processed >> 3) < file_size) {
            stream_write(text_buf, 0x32100);        /* flush window head */
            chunk_rebuild();
            chunk_window_tail(file_size);
            text_bitpos = main_loop(&codepos, file_size, 0x4b1800);
        }
        /* final window head (the native driver flushes text_buf, ceil) */
        stream_write(text_buf, ceil_div8(text_bitpos));
        code_bits_written += range_renormalize(codepos);
        *out_len = out_stream_len;
        return out_stream;
    }

    /* final renorm (binary does it unconditionally; no effect on text) */
    code_bits_written += range_renormalize(codepos);

    (void)text_bitpos;
    *out_len = text_bitpos >> 3;   /* the native writes text_bits_total/8; for
                             * the first call this is (file_size+0x100) bytes,
                             * caller passes explicit size in out_len below */
    return text_buf;
}
