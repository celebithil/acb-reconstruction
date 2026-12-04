/*
 * ac_asm_shim.c - bit-exact C implementation of the six AC_ASM.ASM
 * subroutines, for the v0_dos build under Open Watcom 2.0 (DOS16 huge -mh, i386 -3).
 *
 * The original (restore/materials/rars/ac_src/AC_ASM.ASM) is 32-bit code (.386p)
 * for Symantec C++ 6.1 (-mx). On a 16-bit target the 32/64-bit arithmetic
 * (Dvc/Dvd: 32x32->64, 64/32) is emulated with bit-by-bit operations over
 * unsigned long. The _pascal calling convention is kept, so AC.C stays untouched.
 *
 * The signatures are exactly the ones in AC.C:
 *   extern ulong _pascal Dvc(ulong A,ulong B,ulong C);
 *   extern ulong _pascal Dvd(ulong A,ulong B,ulong C);
 *   extern word  _pascal Log2int(word);
 *   extern word  _pascal Log2ie(word);
 *   extern word  _pascal SetBit(byte *,word);
 *   extern word  _pascal GetBit(byte *,word);
 *   extern word  _pascal memmove4(void *,void *,size_t);
 */

#include <string.h>
#include <stdio.h>   /* size_t, memcpy */

typedef unsigned char  byte;
typedef unsigned int   word;
typedef unsigned long  ulong;

/* ---------- 32x32 -> 64 (the low (hi,lo) product) ---------- */
static void mul32x32(ulong A, ulong B, ulong *hi, ulong *lo)
{
    ulong a0 = A & 0xFFFFu, a1 = A >> 16;
    ulong b0 = B & 0xFFFFu, b1 = B >> 16;
    ulong p00 = a0 * b0;              /* < 2^32, an exact product */
    ulong p01 = a0 * b1;
    ulong p10 = a1 * b0;
    ulong p11 = a1 * b1;
    ulong h0 = p00 & 0xFFFFu;         /* bits 0..15   */
    ulong h1 = (p00 >> 16) + (p01 & 0xFFFFu) + (p10 & 0xFFFFu); /* bits 16..31 */
    ulong h2 = (p01 >> 16) + (p10 >> 16) + (p11 & 0xFFFFu);     /* bits 32..47 */
    ulong h3 = p11 >> 16;             /* bits 48..63  */
    ulong c;
    c = h1 >> 16; h1 &= 0xFFFFu; h2 += c;
    c = h2 >> 16; h2 &= 0xFFFFu; h3 += c;
    *lo = h0 | (h1 << 16);
    *hi = h2 | (h3 << 16);
}

/* ---------- 64/32, the quotient fits in 32 bits (as div in asm) ---------- */
static ulong div64by32(ulong hi, ulong lo, ulong d)
{
    ulong rhi = 0, rlo = 0;   /* the remainder r = rhi*2^32 + rlo */
    ulong q = 0;
    int bit;
    for (bit = 63; bit >= 0; bit--) {
        ulong nb = (bit >= 32) ? ((hi >> (bit - 32)) & 1u)
                               : ((lo >>  bit)       & 1u);
        rhi = (rhi << 1) | (rlo >> 31);
        rlo = (rlo << 1) | nb;
        if (rhi != 0 || rlo >= d) {         /* r >= d */
            if (rlo < d) { rhi -= 1; rlo = (rlo + 0xFFFFFFFFu) - (d - 1); }
            else           rlo -= d;
            q = (q << 1) | 1;
        } else {
            q <<= 1;
        }
    }
    return q;
}

/* ---------- DVC: ((B+1)*A)/C - 1  (AC_ASM.ASM) ---------- */
ulong _pascal Dvc(ulong A, ulong B, ulong C)
{
    ulong hi, lo;
    if (B == 0xFFFFFFFFu) {                       /* inc eax; jz Zr */
        if (A == C) return 0xFFFFFFFFu;           /* dec eax when 0 */
        return div64by32(A, 0, C) - 1;            /* (A<<32)/C - 1 */
    }
    mul32x32(B + 1, A, &hi, &lo);                 /* edx:eax = (B+1)*A */
    return div64by32(hi, lo, C) - 1;
}

/* ---------- DVD: ((A+1)*B - 1)/(C+1)  (AC_ASM.ASM) ---------- */
ulong _pascal Dvd(ulong A, ulong B, ulong C)
{
    ulong hi, lo, d;
    if (A == 0xFFFFFFFFu) { hi = B; lo = 0; }     /* edx=B; eax=0 */
    else mul32x32(A + 1, B, &hi, &lo);
    /* sbb eax,1 / jc zm / dec edx: the 64-bit dividend is -1 */
    if (lo == 0) {
        lo = 0xFFFFFFFFu;
        hi = (hi == 0) ? 0xFFFFFFFFu : hi - 1;
    } else {
        lo -= 1;
    }
    d = C + 1;
    if (d == 0) return hi;                        /* sr: the high half */
    return div64by32(hi, lo, d);
}

/* ---------- LOG2INT: the index of the highest bit (bsr), 0 on zero ---------- */
word _pascal Log2int(word v)
{
    word r = 0;
    while ((v >>= 1) != 0) r++;
    return r;
}

/* ---------- LOG2IE: bsr, -1 on zero ---------- */
word _pascal Log2ie(word v)
{
    word r = (word)-1;
    while (v) { v >>= 1; r++; }
    return r;
}

/* ---------- GETBIT: bit n of the buffer (0/1) ---------- */
word _pascal GetBit(byte *buf, word n)
{
    return (word)((buf[n >> 3] >> (n & 7)) & 1);
}

/* ---------- SETBIT: invert bit n (btc) ---------- */
word _pascal SetBit(byte *buf, word n)
{
    buf[n >> 3] ^= (byte)(1u << (n & 7));
    return 0;
}

/* ---------- MEMMOVE4: copy n 32-bit words, tail first
 * (STD + REP MOVSD). The counter is in dwords; the offset is counted in 32-bit
 * units, so that a walk with n>16383 does not wrap on a 16-bit size_t. ---------- */
word _pascal memmove4(void *dst, void *src, size_t n)
{
    ulong total = (ulong)n * 4;
    byte *d = (byte *)dst + total;
    byte *s = (byte *)src + total;
    if (n > 512) {
        FILE *df = fopen("DBGLOG.TXT", "a");
        if (df) { fprintf(df, "MM4 n=%lu dst=%lu src=%lu\n",
                (unsigned long)n, (unsigned long)dst, (unsigned long)src);
                  fclose(df); }
    }
    if (((unsigned long)dst >> 16) != ((unsigned long)((byte*)dst+((ulong)n*4)) >> 16)) {
        FILE *df = fopen("DBGLOG.TXT", "a");
        if (df) { fprintf(df, "MM4-CROSS dst=%lu n=%lu end=%lu\n",
                (unsigned long)dst, (unsigned long)n,
                (unsigned long)((byte*)dst + ((ulong)n*4))); fclose(df); }
    }
    /* log every call when n is large OR dst is near segment edge */
    if (n > 256 || ((unsigned long)dst & 0xffff) < 64 || ((unsigned long)dst & 0xffff) > 0xff80) {
        FILE *df = fopen("DBGLOG2.TXT", "a");
        if (df) { fprintf(df, "mm4 n=%lu dst=%lu\n",
                (unsigned long)n, (unsigned long)dst); fclose(df); }
    }
    while (n--) { d -= 4; s -= 4; memcpy(d, s, 4); }
    return 0;
}
