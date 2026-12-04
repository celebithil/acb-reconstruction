/*
 * AC 1. — ядро «ассоциативного кодирования» по Буяновскому.
 *
 * Читаемый нативный порт оригинального исходника из «Монитор» 8/94
 * (restore/materials/rars/AC.C + AC_ASM.ASM). Семантика сохранена
 * ПОБИТОВО: типы повторяют 16-битную модель Symantec C++ 6.1 (-mx),
 * 6 подпрограмм AC_ASM.ASM (Dvc, Dvd, Log2int, Log2ie, GetBit, SetBit,
 * memmove4) переписаны на C инструкция-в-инструкцию.
 *
 * CLI оригинала:  AC c|d source dest [Kc] [bNN]
 *   c - сжатие, d - распаковка
 *   bNN- размер фрейма (1024..262144), по умолчанию 262144
 *        (как word 16 бит 262144 оборачивается в 0 -> фрейм = весь файл)
 *   Kc- уровень сжатия [0..9999], 0 - максимальное, по умолчанию 2.
 *
 * Сборка: см. Makefile (gcc или clang; обе дают побитово один поток).
 * Автор алгоритма и программы: Буяновский Г. (08.08.1994).
 *
 * Известные «верные оригиналу» ограничения и неопределённости порта:
 *  1. word Lo — счётчик бит сжатого потока: 16 бит -> поток >65535 бит
 *     (8191 байт) ОБОРАЧИВАЕТСЯ (Size_out=((Lo-1)>>3)+4 искажается, байты
 *     перезаписываются). Демо рассчитано на «обильную»(*) информацию
 *     (*-см. строку справки: *.asm *.dbf *.txt). На случайных данных
 *     демо НЕ является lossless — это свойство оригинала, не баг порта.
 *  2. Таблица указателей Pb выделяется malloc без инициализации; поиск
 *     может наткнуться на неинициализированный слот (в оригинале его
 *     «случайность» маскируется near/far-моделью SC -mx). Для фреймов
 *     bNN < default порт может падать/сходиться недетеминировано —
 *     вне области валидации v0 (проверяется на ступенях лестницы против
 *     реального EXE: far-модель, сегментное обёртывание указателей).
 *     InitTabAH: порядок проверки границы изменён на U>TP (безопасный,
 *     семантически идентичный оригиналу, устраняет OOB-чтение TPL[-1]).
 *  3. Сравнение слов в F_Cmp/Find/StrFrc* выполняет чтение word/
 *     указателей с арифметикой -1/+1 (симметрично для упаковки/распаковки
 *     и по-битно идентично gcc==clang); при граничных индексах это чтение
 *     отрезка [-1] буфера — UB, но детерминировано в рамках порта.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

/* ---------- 16-битная модель данных оригинала (SC -mx) ----------
 * В SC -mx: int=16, long=32 бита. word/sword/sshort/ushort=16 бит,
 * u32/s32=32 бита. Все константы и формулы воспроизводят именно
 * такую семантику (включая обёртку unsigned-умножений по модулю 2^16). */
typedef uint8_t   byte;
typedef int8_t    sbyte;
typedef uint16_t  word;    /* unsigned int (16) */
typedef int16_t   sword;   /* signed   int (16) */
typedef uint16_t  ushort;
typedef int16_t   sshort;
typedef uint32_t  u32;   /* unsigned long (32) */
typedef int32_t   s32;   /* signed   long (32) */

/* ---------- Константы алгоритма ---------- */
#define LTC     256
#define MaxLen  256
#define Wight   2048
#define StepL   10
#define StepC   10
#define STC     2048
#define STL     1024
#define LSDEF32 (word)262144  /* 262144 не помещается в 16 бит -> 0: фрейм = весь файл */
/* unsigned 16-битное умножение как в SC -mx (промоция int16 не вмещает
 * unsigned int -> остаётся unsigned int 16, произведение по модулю 2^16) */
#define MUL16(A,B) ((word)((unsigned)(A)*(B)))
#define SB(Ld)  Log2int(MUL16(Kc,Ld)/500)  /* граница «белого шума» */
#define EVR(l,p) (Log2int(l))?(((l+Lg)>>3)+\
Wight/2/(p)+((l+Lg+1)&7))*Log2int(1+((l+Lg)>>3)):0
#define EVRFB(l) (Log2int(l>>1))?MUL16(l+Lg,Log2int(l+Lg)):0
#define VT  270
#define Convert(v)  Wight/2-1+(-v)
#define DeConvert(v) ((v<=Wight/2-1)?v:Wight/2-1-v)

/* ---------- Воплощение AC_ASM.ASM ---------- */
static u32 Dvc(u32 A, u32 B, u32 C);   /* copy of DVC */
static u32 Dvd(u32 A, u32 B, u32 C);   /* copy of DVD */
static word  Log2int(word v);                  /* copy of LOG2INT */
static word  Log2ie(word v);                   /* copy of LOG2IE  */
static word  GetBit(byte *buf, word n);        /* copy of GETBIT */
static word  SetBit(byte *buf, word n);        /* copy of SETBIT */
static word  memmove4(void *dst, void *src, size_t n);  /* MEMMOVE4 */

/* Верхняя/нижняя границы арифметического кодирования */
typedef struct  {   u32   L;
                    u32   H;
                }   BND;
static  BND     Bp;

/* Ячейка таблицы вероятностей */
typedef struct  {   u32   P;      /* частота */
                    sshort  V;      /* значение */
                }   UNIT;

/* Исключённые из кодирования символы */
typedef struct { word L;            /* сколько исключено */
                 UNIT D[LTC];       /* список исключённых */
                 byte M[32];       /* битовый образ множества */
               } DLCR;

/* ---------- Глобальное состояние кодера ---------- */
static  byte    *In,*Out,*InTop,*InB;
static  byte    **PtrIn,**PtrTop;
static  sword    Swch;
static  word    Kc,Sbt,LS;
static  sword   Sucsess;
static  word    TypeDanI,TypeDanNI;
static  u32   P;

/* ---------- 16/32-битные невыровненные обращения к памяти ---------- */
static word  rd16(const void *p){ word v; memcpy(&v, p, 2); return v; }
static u32 rd32(const void *p){ u32 v; memcpy(&v, p, 4); return v; }
static void  wr32(void *p, u32 v){ memcpy(p, &v, 4); }

/* ---------- MEMMOVE4 (ac_asm.asm) ----------
 * Копия n 32-битных слов «хвостом вперёд» (STD + REP MOVSD):
 * eax=n-1; ea<<=2; esi+=ea; edi+=ea;  -> начало с последнего dword,
 * чтобы корректно обрабатывались пересечения при смещении вперёд.
 */
static word memmove4(void *dst, void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst + n * 4;
    unsigned char *s = (unsigned char *)src + n * 4;
    while (n--) { d -= 4; s -= 4; memcpy(d, s, 4); }
    return (word)0;
}

/* ---------- DVC (ac_asm.asm):  Dvc(A,B,C) = ((B+1)*A)/C - 1 ----------
 * eax=B; inc; jz Zr;  mul A; div C;   ng: dec eax; ret 12
 * Zr: edx=A; cmp A,C; jz ng; div C; jump ng
 */
static u32 Dvc(u32 A, u32 B, u32 C)
{
    u32 eax = B + 1;
    if (eax == 0) {                              /* B == 0xFFFFFFFF */
        if (A == C) return (u32)(-1);          /* ng: eax был 0 -> dec */
        eax = (u32)(((uint64_t)A << 32) / C);  /* edx=A, eax=0 */
    } else {
        eax = (u32)(((uint64_t)eax * A) / C);
    }
    return eax - 1;
}

/* ---------- DVD (ac_asm.asm):  Dvd(A,B,C) = ((A+1)*B - 1)/(C+1) ----------
 * Делимое (edx:eax)= (A+1)*B-1 в 64 битах; делитель=C+1; если C+1==0
 * (sr) возвращается старшая половина делимого.
 */
static u32 Dvd(u32 A, u32 B, u32 C)
{
    uint64_t dv = (uint64_t)(A + 1) * B - 1;
    u32 dvC = C + 1;
    if (dvC == 0) return (u32)(dv >> 32);
    return (u32)(dv / dvC);
}

/* LOG2INT (ac_asm.asm): положение старшего установленного бита, 0 при нуле */
static word Log2int(word v)
{
    return v ? (word)(31 - __builtin_clz((unsigned)v)) : 0;
}
/* LOG2IE (ac_asm.asm): то же, но -1 при нуле */
static word Log2ie(word v)
{
    return v ? (word)(31 - __builtin_clz((unsigned)v)) : (word)(-1);
}

/* GETBIT (ac_asm.asm): бит номер n буфера buf, возвращает 0/1 */
static word GetBit(byte *buf, word n)
{
    return (buf[n >> 3] >> (n & 7)) & 1;
}
/* SETBIT (ac_asm.asm): ИНВЕРСИЯ бита n (btc у оригинала!) */
static word SetBit(byte *buf, word n)
{
    buf[n >> 3] ^= (byte)(1u << (n & 7));
    return 0;
}

/* ---------- CRC (циклический код) оригинала ---------- */
word crc(word sz, byte *buf, word nl, word gp)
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

/* Длина совпадения строк в битах. y>x */
sword BitCmpLn(byte *x, byte *y, word bnd)
{
    word t;
    x -= sizeof(word) - sizeof(byte);
    y -= sizeof(word) - sizeof(byte);
    if ((sword)(t = (unsigned)((sizeof(word) << 3) -
            Log2ie(rd16(x) ^ rd16(y)) - 1)) < bnd || x < InB)
        return 0;
    if (t != (sizeof(word) * 8)) return (sword)(t - bnd);
    /* По-словный проход назад: *--x == *--y, затем x>=InB и t<MaxLen/2 */
    t = 1;
    for (;;) {
        x -= sizeof(word); y -= sizeof(word);
        if (rd16(x) != rd16(y)) break;
        if (x < InB) break;
        if (t >= MaxLen / sizeof(word)) break;
        t++;
    }
    bnd = (word)((t << 5) + (sizeof(word) << 3) -
                 Log2ie(rd16(x) ^ rd16(y)) - 1 - bnd);
    if ((sword)bnd < 0) return 0;
    return (sword)bnd;
}

/* Сравнение строк. key > *elem */
int F_Cmp(const void *key, const void *elem)
{
    word *a, *b;
    a = (word *)(*(byte **)elem - sizeof(word) + sizeof(byte));
    b = (word *)((byte *)key - sizeof(word) + sizeof(byte));
    if ((byte **)elem < PtrIn)  return 1;
    if ((byte **)elem > PtrTop) return -1;
    while (*b == *a && (void *)a > (void *)In) { --a; --b; }
    if (*b < *a) return -1;
    if (*b > *a) return  1;
    return 0;
}

/* Дихотомия: быстрый поиск в списке отсортированных указателей */
byte **Find(byte **Base, word Len, byte *str)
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
        else if (F_Cmp(str, Base + dim) > 0) bot = dim;
        else top = dim;
    }
    return Base + bot;
}

typedef struct  {   byte    **Ip;
                    byte     *Vl;
                }   TB_tag;

int FcmpTB(const void *a, const void *b)
{
    byte *x, *y, **Ix, **Iy;
    Ix = ((TB_tag *)a)->Ip;
    Iy = ((TB_tag *)b)->Ip;
    if (Ix > Iy)  return 1;
    if (Ix < Iy)  return -1;
    y = ((TB_tag *)b)->Vl;
    x = ((TB_tag *)a)->Vl;
    if (x > y) return F_Cmp(x, &y);
    return -F_Cmp(y, &x);
}

word StrFrcL(byte *top, byte *a, byte *b);

/* Вставка новых указателей */
word InsPtr(word Ld, sshort Ln, word *Ltp)
{
    TB_tag  TB[MaxLen + 1];
    byte    **top;
    sshort  LnO;
    word    i, l1, l2;
    LnO = Ln; l1 = Log2int(*Ltp);
    if (Ln >= l1 + (l1 << 1)) Ln = 1;
    for (PtrTop = PtrIn + *Ltp - 1, i = 0; i < Ln; i++) {
        TB[i].Ip = Find(PtrIn - 1, *Ltp + 2, In + Ld + i);
        TB[i].Vl = In + Ld + i;
    }
    if (Ln > 1) qsort(TB, Ln, sizeof(TB_tag), FcmpTB);
    if (*Ltp <= LS)
        for (top = PtrTop, *Ltp = (word)(*Ltp + Ln),
             PtrTop = PtrIn + *Ltp - 1, i = Ln;
             i--; top = TB[i].Ip) {
            memmove4(TB[i].Ip + i + 2, TB[i].Ip + 1,
                     (size_t)(top - TB[i].Ip));
            *(TB[i].Ip + i + 1) = TB[i].Vl;
        }
    else
        for (i = 1; i < Ln; i++) {
            if (TB[i].Ip == PtrTop) { *PtrTop = TB[i].Vl; continue; }
            if (TB[i].Ip < PtrIn)   { *PtrIn  = TB[i].Vl; continue; }
            if ((l1 = StrFrcL(In + Ld, TB[i].Vl, *TB[i].Ip)) <
                (l2 = StrFrcL(In + Ld, TB[i].Vl, *(TB[i].Ip + 1))))
                                        { *TB[i].Ip = TB[i].Vl; continue; }
            if (l1 != l2)               { *(TB[i].Ip + 1) = TB[i].Vl; continue; }
            if (*TB[i].Ip < *(TB[i].Ip + 1)) *TB[i].Ip = TB[i].Vl;
            else                              *(TB[i].Ip + 1) = TB[i].Vl;
        }
    return (word)(Ld + LnO);
}

/* Выравнивание и выталкивание границ */
word WriteEnd(word Lo)
{
    word a, b, sb;
    sb = Sbt; a = b = 1; Bp.L <<= 1; Bp.H <<= 1;
    while (sb--) { a++; if ((s32)Bp.L >= 0L) break; Bp.L <<= 1; }
    sb = Sbt;
    while (sb--) { b++; if ((s32)Bp.H < 0L) break; Bp.H <<= 1; }
    Bp.L = 0x7fffffffL; if (a > b) { a = b; Bp.L = ~Bp.L; }
    while (a--) { if ((s32)Bp.L < 0L) SetBit(Out, Lo);
                  Lo++; Bp.L <<= 1; Sbt--;
                }
    Bp.L = 0L; Bp.H = (u32)(-1);
    return Lo;
}

/* Арифметическое кодирование значения val по распределению TabP */
sshort CodAH(UNIT *TabP, word Lt, sshort val, word *Loc, s32 Sum)
{
    UNIT *b, *bp;
    u32 S, D, F;
    word Lo, j;
    if (Lt == 1) return TabP->V;
    Lo = *Loc; b = TabP; D = Bp.H - Bp.L; S = 0L;
    if (D < Sum) { Lo = WriteEnd(Lo); D = (u32)(-1); }
    if (val >= 0)
        while (b->V != val) S += b++->P;
    else {
        for (j = (word)(Lo + Sbt), Sbt = (word)(32 - Sbt); Sbt--;
             P <<= 1, P += GetBit(Out, j++));
        F = Dvd(P - Bp.L, Sum, D);
        for (bp = b; S <= F; S += b++->P) bp = b;
        S -= bp->P; b = bp;
    }
    Bp.H = Bp.L + Dvc(S + b->P, D, Sum);
    Bp.L = Bp.L + Dvc(S, D, Sum) + 1;
    S = Bp.H ^ Bp.L; Sbt = 32;
    while ((s32)S > 0L) {
        if ((s32)(Bp.L) < 0L) SetBit(Out, Lo);
        Lo++; Sbt--; Bp.L <<= 1; Bp.H <<= 1; Bp.H++; S <<= 1;
    }
    *Loc = Lo; return b->V;
}

/* Кольцевой стек LIFO (если не переполнен, возвращается -1) */
typedef struct  {   word    L;      /* длина стека */
                    word    O;      /* позиция в стеке */
                    sshort  *S;
                }   STACK;

sshort Stk(STACK *St, sshort Ins)
{
    sshort t;
    t = *(St->S + St->O); *(St->S + St->O) = Ins; St->O++;
    if (St->O == St->L) St->O = 0;
    return t;
}

/* Адаптивная перестройка таблицы частотного распределения */
s32 InitTabAH(STACK *Stck, UNIT **Ix_TP, UNIT *TP,
                word Lt, sshort Val, s32 Sm, u32 Stp)
{
    UNIT *U, tmp;
    for (U = *(Ix_TP + Val), U->P += Stp;
         U > TP && U->P >= (U - 1)->P; U--) {
        tmp = *U; *U = *(U - 1); *(U - 1) = tmp;
        *(Ix_TP + U->V) = U;        *(Ix_TP + (U - 1)->V) = U - 1;
    }
    if ((Val = Stk(Stck, Val)) < (sshort)0) return Sm + Stp;
    for (U = *(Ix_TP + Val), U->P -= Stp;
         U + 1 < TP + Lt && U->P < (U + 1)->P; U++) {
        tmp = *U; *U = *(U + 1); *(U + 1) = tmp;
        *(Ix_TP + U->V) = U;        *(Ix_TP + (U + 1)->V) = U + 1;
    }
    return Sm;
}

/* Копирует Ls байт b->a (a>b), не более MaxLen */
sshort CopyByte(sshort Ls, byte *a, byte *b)
{
    sshort t;
    for (t = 0; t < Ls; t++) *(a++) = *(b++);
    if (t > MaxLen) t = MaxLen;
    return t;
}

/* Длина совпадения строк в байтах (a>b) */
word StrFrc(byte *a, byte *b)
{
    word t;
    byte *top;
    if (*a != *b || b >= a || a >= InTop) return 0;
    for (top = a, t = 1; *(++a) == *(++b) && b < top && a < InTop; t++);
    if (t > MaxLen) t = MaxLen;
    return t;
}

/* Длина совпадения с ограничением top */
word StrFrcL(byte *top, byte *a, byte *b)
{
    word t;
    if (!b || *a != *b || a >= top || b >= top) return 0;
    for (t = 1; *(++a) == *(++b) && b < top && a < top; t++);
    if (t > MaxLen) t = MaxLen;
    return t;
}

/* Длина совпадения после обмена a,b (в оригинале обмен младших 16 бит
 * указателей; в одной 64К сегменте он эквивалентен полному обмену) */
word StrFrc2(byte *top, byte *a, byte *b)
{
    word t;
    if (a < b) { byte *tmp = a; a = b; b = tmp; }
    if (*a != *b || a >= top) return 0;
    for (t = 1; *(++a) == *(++b) && a < top; t++);
    return t;
}

/* Нормирование сумм частот */
s32 NormSum(UNIT *Tmp, word Lg, s32 SmC)
{
    word i;
    while (SmC < 0L)
        for (SmC = 0L, i = 0; i < Lg; i++) {
            (Tmp + i)->P = ((Tmp + i)->P >> 1) + 1;
            SmC += (Tmp + i)->P;
        }
    return SmC;
}

/* Воронка аналогий + поиск максимума прогноза */
sshort LoadLst(DLCR *Dc, UNIT **I_TPL, UNIT *TPL,
               word Ld, word Ltp, s32 SmL, word *Lo,
               sshort Rg, sshort *Pr)
{
    word Lg, l1, l2, bl1, bl2;
    byte    **ptr, **ptr1, **ptr2, **bptr;
    word    Lf, Max, Lt, Pr_L, f;
    s32   SmP;
    sshort  rk, pz1, pz2, pzs1, pzs2;
    UNIT    TPP[Wight];
    UNIT    TmL[MaxLen];
    Dc->L = 0; memset(Dc->M, 0, 32);
    if (Ld < 4) return -1;
    bptr = ptr = Find(PtrIn - 1, Ltp + 2, In + Ld - 1);
    Lg = SB(Ltp);
    pzs1 = pzs2 = 0; bl1 = bl2 = l1 = l2 = 0;
    if (ptr > PtrIn) { l1 = BitCmpLn(*(ptr - 1), In + Ld - 1, Lg); pzs1 = -1; }
    if (ptr < PtrTop) { l2 = BitCmpLn(*(ptr + 1), In + Ld - 1, Lg); pzs2 = 1; }
    if (!(l1 + l2)) return -1;
    if (pzs1) bl1 = l1 = EVR(l1, -pzs1);
    if (pzs2) bl2 = l2 = EVR(l2, pzs2);
    if (!(l1 + l2)) return -1;
    memset(TmL, 0, MaxLen * sizeof(UNIT));
    ptr2 = ptr + 1; ptr1 = ptr - 1;
    for (SmP = 0L, Lt = 1, Pr_L = Lf = Max = 0, pz1 = pz2 = rk = 0;
         l1 || l2; Lt++) {
        if (l2 >= l1) {
            pz2 = pzs2; TPP[Lt].V = pzs2; TPP[Lt].P = l2; SmP += l2;
            if (Rg > 0) {
                if ((Lf = StrFrc(In + Ld, *ptr2 + 1)) > Max) {
                    Pr_L = (word)(Max), rk = pzs2; ptr = ptr2; Max = Lf;
                    Dc->L = 0; memset(Dc->M, 0, 32);
                    memset(TmL, 0, MaxLen * sizeof(UNIT));
                    if (*ptr2 + 1 + Lf < In + Ld)
                        { SetBit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr2 + 1 + Lf));
                          Dc->L++; }
                }
                else {
                    if (Lf == Max && !GetBit(Dc->M, *(*ptr2 + 1 + Lf)) &&
                        *ptr2 + 1 + Lf < In + Ld)
                        { SetBit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr2 + 1 + Lf));
                          Dc->L++; }
                    if ((Lf = StrFrcL(In + Ld, *ptr2 + 1, *ptr + 1)) > Pr_L)
                        TmL[*(I_TPL + Lf - Pr_L - 1) - TPL].P++;
                }
            }
            if (pzs2 < (Wight / 2 - 1)) pzs2++;
            else { l2 = 0; continue; }
            if (++ptr2 > PtrTop) l2 = 0;
            else { l2 = BitCmpLn(*ptr2, In + Ld - 1, Lg);
                   l2 = EVR(l2, pzs2);
                 }
        }
        else {
            pz1 = pzs1; TPP[Lt].V = Convert(pzs1);
            TPP[Lt].P = l1; SmP += l1;
            if (Rg > 0) {
                if ((Lf = StrFrc(In + Ld, *ptr1 + 1)) > Max) {
                    Pr_L = (word)(Max), rk = Convert(pzs1); ptr = ptr1; Max = Lf;
                    Dc->L = 0; memset(Dc->M, 0, 32);
                    memset(TmL, 0, MaxLen * sizeof(UNIT));
                    if (*ptr1 + 1 + Lf < In + Ld)
                        { SetBit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr1 + 1 + Lf));
                          Dc->L++; }
                }
                else {
                    if (Lf == Max && !GetBit(Dc->M, *(*ptr1 + 1 + Lf)) &&
                        *ptr1 + 1 + Lf < In + Ld)
                        { SetBit(Dc->M, Dc->D[Dc->L].V = (sshort)*(*ptr1 + 1 + Lf));
                          Dc->L++; }
                    if ((Lf = StrFrcL(In + Ld, *ptr1 + 1, *ptr + 1)) > Pr_L)
                        TmL[*(I_TPL + Lf - Pr_L - 1) - TPL].P++;
                }
            }
            if (pzs1 > (-Wight / 2)) pzs1--;
            else { l1 = 0; continue; }
            if (--ptr1 < PtrIn) l1 = 0;
            else { l1 = BitCmpLn(*ptr1, In + Ld - 1, Lg);
                   l1 = EVR(l1, -pzs1);
                 }
        }
    }
    if (SmP < 0L) SmP = NormSum(TPP, Lt, SmP);
    TPP[0].V = 0;
    TPP[0].P = (u32)((Sucsess / 2 + Sucsess - Swch) *
                (SmP / Lt + (Sucsess - Swch) / Log2int(Lt + 1) +
                 Sucsess - Swch));
    SmP += TPP[0].P;
    if (SmP < 0L) SmP = NormSum(TPP, Lt, SmP);
    if (Rg < 0) rk = -1;
    else if (Max == MaxLen) { Dc->L = 0; memset(Dc->M, 0, 32); }
    rk = CodAH(TPP, Lt, rk, Lo, SmP);
    if (!rk) {
        if (Swch == Sucsess)  Swch = (sword)(-(Sucsess / 2));
        else if (Swch > 0) Swch--;
        else if (!Swch) TypeDanNI++;
        if ((TypeDanI << 8) / TypeDanNI > VT) {
            if (Sucsess > 6) Sucsess--;
            if (Swch > Sucsess) Swch = Sucsess;
            TypeDanI = TypeDanNI = 1;
        }
        else if ((TypeDanNI << 8) / TypeDanI > VT) {
            if (Sucsess < 14) Sucsess++;
            TypeDanI = TypeDanNI = 1;
        }
        if (Rg > 0) return -1;
        Max = 0; goto m;
    }
    if (Swch < Sucsess) Swch++;
    else TypeDanI++;
    if ((TypeDanI << 8) / TypeDanNI > VT) {
        if (Sucsess > 6) Sucsess--;
        if (Swch > Sucsess) Swch = Sucsess;
        TypeDanI = TypeDanNI = 1;
    }
    else if ((TypeDanNI << 8) / TypeDanI > VT) {
        if (Sucsess < 14) Sucsess++;
        TypeDanI = TypeDanNI = 1;
    }
    if (Rg > 0) {
        *Pr = Pr_L;
        for (SmL = 0L, Lg = l1 = 0; l1 < MaxLen; l1++)
            if ((TPL + l1)->V + Pr_L < In + Ld - *ptr - 1) {
                if (TmL[l1].P) {
                    TmL[l1].P -= TmL[l1].P >> 2;
                    TmL[Lg].P = (TPL + l1)->P + STL * (TmL[l1].P +
                                    Log2int(TmL[l1].P + 2));
                    TmL[Lg].V = (TPL + l1)->V;
                }
                else TmL[Lg] = *(TPL + l1);
                SmL += TmL[Lg++].P;
            }
        if (SmL < 0L) SmL = NormSum(TmL, Lg, SmL);
        return (sshort)(Pr_L + CodAH(TmL, Lg,
                       CopyByte((sshort)Max, In + Ld, *ptr + 1) - Pr_L - 1,
                       Lo, SmL));
    }
    ptr += (rk = DeConvert(rk)); l1 = bl1; l2 = bl2;
    ptr2 = bptr + 1; ptr1 = bptr - 1;
    for (f = 1, Pr_L = Lf = 0, pzs1 = -1, pzs2 = 1; l1 || l2;) {
        if (l2 >= l1) {
            if (pzs2 == rk) f = 0;
            else if (f) {
                if ((Lf = StrFrc2(In + Ld, *ptr + 1, *ptr2 + 1)) > Pr_L)
                    Pr_L = Lf;
            }
            else if ((Lf = StrFrcL(In + Ld, *ptr2 + 1, *ptr + 1)) > Pr_L)
                TmL[*(I_TPL + Lf - Pr_L - 1) - TPL].P++;
            if (pzs2 < (Wight / 2 - 1)) pzs2++;
            else { l2 = 0; continue; }
            if (++ptr2 > PtrTop) l2 = 0;
            else { l2 = BitCmpLn(*ptr2, In + Ld - 1, Lg);
                   l2 = EVR(l2, pzs2);
                 }
        }
        else {
            if (pzs1 == rk) f = 0;
            else if (f) {
                if ((Lf = StrFrc2(In + Ld, *ptr + 1, *ptr1 + 1)) > Pr_L)
                    Pr_L = Lf;
            }
            else if ((Lf = StrFrcL(In + Ld, *ptr1 + 1, *ptr + 1)) > Pr_L)
                TmL[*(I_TPL + Lf - Pr_L - 1) - TPL].P++;
            if (pzs1 > (-Wight / 2)) pzs1--;
            else { l1 = 0; continue; }
            if (--ptr1 < PtrIn) l1 = 0;
            else { l1 = BitCmpLn(*ptr1, In + Ld - 1, Lg);
                   l1 = EVR(l1, -pzs1);
                 }
        }
    }
    for (*Pr = Pr_L, SmL = 0L, Lg = l1 = 0; l1 < MaxLen; l1++)
        if ((TPL + l1)->V + Pr_L < In + Ld - *ptr - 1) {
            if (TmL[l1].P) {
                TmL[l1].P -= TmL[l1].P >> 2;
                TmL[Lg].P = (TPL + l1)->P + STL * (TmL[l1].P +
                                Log2int(TmL[l1].P + 2));
                TmL[Lg].V = (TPL + l1)->V;
            }
            else TmL[Lg] = *(TPL + l1);
            SmL += TmL[Lg++].P;
        }
    if (SmL < 0L) SmL = NormSum(TmL, Lg, SmL);
    Max = (word)CopyByte(Pr_L + 1 + CodAH(TmL, Lg, -1, Lo, SmL),
                         In + Ld, *ptr + 1);
    if (Max == MaxLen) { Dc->L = 0; memset(Dc->M, 0, 32); }
    else m: {
        while (pz1) {
            if (StrFrc(In + Ld, *(bptr + pz1) + 1) >= Max)
                if (!GetBit(Dc->M, *(*(bptr + pz1) + 1 + Max)) &&
                    *(bptr + pz1) + 1 + Max < In + Ld) {
                    SetBit(Dc->M, Dc->D[Dc->L].V =
                        (sshort)*(*(bptr + pz1) + 1 + Max));
                    Dc->L++;
                }
            pz1++;
        }
        while (pz2) {
            if (StrFrc(In + Ld, *(bptr + pz2) + 1) >= Max)
                if (!GetBit(Dc->M, *(*(bptr + pz2) + 1 + Max)) &&
                    *(bptr + pz2) + 1 + Max < In + Ld) {
                    SetBit(Dc->M, Dc->D[Dc->L].V =
                        (sshort)*(*(bptr + pz2) + 1 + Max));
                    Dc->L++;
                }
            pz2--;
        }
    }
    return (sshort)(Max - 1);
}

/* Кодирование/декодирование последнего символа с прогнозом */
sshort Cod_Forecast(UNIT **I_TPC, UNIT *TPC, word Ld,
                    word Ltp, word Ls, word *Lo, s32 SmC, sshort Rg)
{
    UNIT Tmp[LTC], *Tu;
    word Lg, l1, l2;
    byte **ptr, **ptr1, **ptr2;
    sshort pzs1, pzs2;
    s32 SPr;
    if (!Ld) return CodAH(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(In + Ld + Ls),
                          Lo, SmC);
    ptr = Find(PtrIn - 1, Ltp + 2, In + Ld + Ls - 1);
    Lg = SB(Ltp);
    pzs1 = pzs2 = 0; l1 = l2 = 0;
    if (ptr > PtrIn) { l1 = BitCmpLn(*(ptr - 1), In + Ld + Ls - 1, Lg); pzs1 = -1; }
    if (ptr < PtrTop) { l2 = BitCmpLn(*(ptr + 1), In + Ld + Ls - 1, Lg); pzs2 = 1; }
    if (!(l1 + l2)) return CodAH(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(In + Ld + Ls),
                                 Lo, SmC);
    l1 = EVRFB(l1); l2 = EVRFB(l2);
    memset(Tmp, 0, LTC * sizeof(UNIT));
    for (SPr = 0L, ptr2 = ptr + 1, ptr1 = ptr - 1; l1 || l2;) {
        if (l2 >= l1) {
            if ((Tu = *(I_TPC + *(*ptr2 + 1)))->P)
                { Tmp[Tu - TPC].P += l2; SPr += l2; }
            if (pzs2 < (Wight / 2 - 1)) pzs2++;
            else { l2 = 0; continue; }
            if (++ptr2 > PtrTop) l2 = 0;
            else { l2 = BitCmpLn(*ptr2, In + Ld + Ls - 1, Lg);
                   l2 = EVRFB(l2);
                 }
        }
        else {
            if ((Tu = *(I_TPC + *(*ptr1 + 1)))->P)
                { Tmp[Tu - TPC].P += l1; SPr += l1; }
            if (pzs1 > (-Wight / 2)) pzs1--;
            else { l1 = 0; continue; }
            if (--ptr1 < PtrIn) l1 = 0;
            else { l1 = BitCmpLn(*ptr1, In + Ld + Ls - 1, Lg);
                   l1 = EVRFB(l1);
                 }
        }
    }
    { s32 Lsmc;
    for (Lsmc = SmC, Lg = l1 = 0; l1 < LTC; l1++)
        if ((TPC + l1)->P) {
            if (Tmp[l1].P) {
                SmC -= (TPC + l1)->P;
                SmC += (Tmp[Lg].P = (TPC + l1)->P +
                        (Log2int(Tmp[l1].P >> 11) + 1) *
                        Dvc(Lsmc, Tmp[l1].P, SPr));
                Tmp[Lg++].V = (TPC + l1)->V;
            }
            else Tmp[Lg++] = *(TPC + l1);
        }
    }
    if (SmC < 0L) SmC = NormSum(Tmp, Lg, SmC);
    return CodAH(Tmp, Lg, (Rg < 0) ? -1 : (sshort)*(In + Ld + Ls), Lo, SmC);
}

/* Функция упаковки/распаковки. Lc==-1 упаковка, иначе распаковка.
 * Ln - размер неупакованных данных (байт)
 * Возвращает длину выходных данных (байт) */
word pac_unpac(word Ln, word Lc)
{
    word Lo;    /* длина кода в битах */
    word Ld;    /* число обработанных байт */
    word Ltp;   /* текущий размер фрейма ассоциативного кодирования */
    word i;
    sshort Pr, Ls, Lst, Rg;
    byte **Pb;
    s32 SmC, SmL;
    UNIT *TPL, **I_TPL, *TPC, **I_TPC;
    STACK SC, SL;
    DLCR Dc;
    Ld = 0; if (Ln > 0x00ffffff) goto m1;
    wr32(InB, rd32(InB) & 0xFF000000L);
    if (LS > Ln) LS = Ln;
    if (NULL == (Pb = malloc((LS + MaxLen + 2) * sizeof(void **)))) goto m1;
    if (NULL == (SC.S = (sshort *)malloc(STC * sizeof(sshort)))) goto m2;
    if (NULL == (SL.S = (sshort *)malloc(STL * sizeof(sshort)))) goto m3;
    if (NULL == (TPC = (UNIT *)malloc(LTC * sizeof(UNIT)))) goto m4;
    if (NULL == (I_TPC = (UNIT **)malloc(LTC * sizeof(UNIT *)))) goto m5;
    if (NULL == (TPL = (UNIT *)malloc(MaxLen * sizeof(UNIT)))) goto m6;
    if (NULL == (I_TPL = (UNIT **)malloc(MaxLen * sizeof(UNIT *)))) goto m7;
    Sucsess = 14; TypeDanI = TypeDanNI = 1;
    for (SmC = LTC, i = 0; i < LTC; i++) {
        (TPC + i)->P = 1L; (TPC + i)->V = (sshort)i; *(I_TPC + i) = TPC + i;
    }
    for (SmL = (s32)MaxLen, i = 0; i < MaxLen; i++) {
        (TPL + i)->P = 1; (TPL + i)->V = (sshort)i; *(I_TPL + i) = TPL + i;
    }
    Bp.L = 0L; Bp.H = (u32)(-1); *Pb = NULL; --*Pb; InTop = In + Ln; Ls = 0;
    memset(SC.S, -1, STC * sizeof(sshort));
    memset(SL.S, -1, STL * sizeof(sshort));
    SC.L = STC; SL.L = STL; SC.O = SL.O = 0;
    {
        word b[6] = { 45, 13, 10, 7, 5, 4 };
        sshort j;
        for (j = 0; j < 6; j++)
            for (i = b[j]; i; i--)
                SmL = InitTabAH(&SL, I_TPL, TPL, MaxLen, j, SmL, StepL);
    }
    /* Rg: +1 упаковка, -1 распаковка. (Lc+1) — 16-битная обёртка оригинала:
     * для Lc=0xFFFF (word -1) сумма даёт 0 в unsigned int16, а не 65536 */
    for (Rg = (word)(Lc + 1) ? -1 : 1, PtrTop = PtrIn = Pb + 1,
         Sbt = Swch = Ltp = Lo = Ld = 0;
         Ld < Ln; Ld = InsPtr(Ld, Ls, &Ltp)) {
        if ((Ls = LoadLst(&Dc, I_TPL, TPL, Ld, Ltp, SmL, &Lo, Rg, &Pr)) >= (sshort)0) {
            SmL = InitTabAH(&SL, I_TPL, TPL, MaxLen, (sshort)(Ls - Pr), SmL, StepL);
            Ls++;
        }
        else Ls = 0;
        if (In + Ld + Ls < InTop && (!Ls || Dc.L)) {
            s32 SmC_L;
            if (Dc.L) {
                for (SmC_L = SmC, i = 0; i < Dc.L; i++) {
                    SmC_L -= (Dc.D[i].P = (*(I_TPC + Dc.D[i].V))->P);
                    (*(I_TPC + Dc.D[i].V))->P = 0L;
                }
                if (!Ls)
                    Lst = (sshort)(*(In + Ld + Ls) =
                        (byte)CodAH(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(In + Ld + Ls),
                                    &Lo, SmC_L));
                else
                    Lst = (sshort)(*(In + Ld + Ls) =
                        (byte)Cod_Forecast(I_TPC, TPC, Ld, Ltp, Ls, &Lo, SmC_L, Rg));
                for (i = 0; i < Dc.L; i++)
                    (*(I_TPC + Dc.D[i].V))->P = Dc.D[i].P;
            }
            else
                Lst = (sshort)(*(In + Ld + Ls) =
                    (byte)CodAH(TPC, LTC, (Rg < 0) ? -1 : (sshort)*(In + Ld + Ls),
                                &Lo, SmC));
            Ls++;
            SmC = InitTabAH(&SC, I_TPC, TPC, LTC, Lst, SmC, StepC);
        }
        if (!((Lo >> 3) & 0x3F))
            printf("P= %-2u D= %-8u\r", Lo * 100 / ((Ld + Ls) << 3),
                   (word)(Ln - (Ld + Ls)));
    }
    Lo = WriteEnd(Lo);
    if (Rg > 0) wr32(Out - sizeof(u32) + 1,
                     rd32(Out - sizeof(u32) + 1) | (u32)Ln);
    free(I_TPL);
m7: free(TPL);
m6: free(I_TPC);
m5: free(TPC);
m4: free(SL.S);
m3: free(SC.S);
m2: free(Pb);
m1: if (!Ld) return 0;
    if (Rg > 0) return (word)(((Lo - 1) >> 3) + sizeof(u32));
    return Ln;
}

/* Функция сжатия. Buf - данные, Ln - длина (байт),
 * kg - коэффициент сжатия [0..9999], 0 - максимальный.
 * ls - размер фрейма ассоциативного кодирования 1024..262144
 * Возвращает длину сжатых данных (байт) или 0. */
word pac(byte *Buf, word Ln, sword kg, word ls)
{
    Out = Buf + sizeof(u32) - 1; Kc = 17 + kg; LS = ls;
    if (NULL == (InB = (byte *)malloc(Ln + sizeof(u32) - 1))) return 0;
    In = InB + sizeof(u32) - 1;
    memcpy(In, Buf, Ln);
    memset(Buf, 0, Ln + sizeof(u32) - 1 + (Ln >> 6));
    Ln = pac_unpac(Ln, (word)(-1));
    free(InB);
    return Ln;
}

/* Функция распаковки. Buf - сжатые данные, *Lni - длина.
 * Возвращает указатель на распакованные данные или NULL.
 * Память Buf освобождается. */
byte * unpac(byte *Buf, word *Lni, sword kg, word ls)
{
    word Ln;
    Out = Buf + sizeof(u32) - 1; Kc = 17 + kg; LS = ls;
    Ln = (word)(0x00ffffff & rd32(Buf));
    if (NULL != (InB = (byte *)malloc(Ln + sizeof(u32) - 1))) {
        In = InB + sizeof(u32) - 1;
        if (!(Ln = pac_unpac(Ln, 1))) { free(InB); InB = NULL; Ln = 0; }
        else memmove(InB, In, Ln);
    }
    else Ln = 0;
    *Lni = Ln; free(Buf);
    return InB;
}

int main(int argc, char **argv)
{
    FILE *fp;
    byte *Buf;
    word Ln, ls;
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
    ls = LSDEF32; kg = 2;
    if (argc > 4) {
        if (*argv[4] == 'b') ls = (word)atoi(argv[4] + 1);
        else                 kg = (sword)atoi(argv[4]);
    }
    if (argc == 6) {
        if (*argv[5] == 'b') ls = (word)atoi(argv[5] + 1);
        else                 kg = (sword)atoi(argv[5]);
    }
    if ((fp = fopen(argv[2], "rb")) == NULL) { puts("File source not found"); return 0; }
    fseek(fp, 0L, 2); Ln = (word)ftell(fp); rewind(fp);
    if ((Buf = malloc(Ln + sizeof(u32) - 1 + (Ln >> 6))) == NULL) {
        fclose(fp); puts("Out of memmory"); return 0;
    }
    fread(Buf, 1, Ln, fp); fclose(fp);
    Tm = time(NULL);
    if (*argv[1] == 'c') {
        printf("CRC= %-16X Ln= %-9u\n", crc(Ln, Buf, 0, 0x8005), Ln);
        if (!(Ln = pac(Buf, Ln, kg, ls))) {
            free(Buf); puts("File can't be compressed"); return 0;
        }
    }
    else {
        if (NULL == (Buf = unpac(Buf, &Ln, kg, ls))) {
            puts("File can't be decompressed"); return 0;
        }
        printf("CRC= %-16X Ln= %-9u\n", crc(Ln, Buf, 0, 0x8005), Ln);
    }
    if ((fp = fopen(argv[3], "wb+")) == NULL) { free(Buf); puts("File dest not found"); return 0; }
    fclose(fp);
    if ((fp = fopen(argv[3], "ab+")) == NULL) { free(Buf); puts("File dest not found"); return 0; }
    if (fwrite(Buf, 1, Ln, fp) != Ln) puts("Error writing to file...");
    fclose(fp);
    free(Buf);
    printf("Size_out= %-9u Time = %-9ld sec.\n\
Processing sucsessful finished !\n", Ln, (long)(time(NULL) - Tm));
    return 1;
}