/* Demonstration of the data compression stream algorithm by the
associative coding method.
The best results are achieved on heavily abundant data (*.asm *.dbf *.txt).
Author of the algorithm and the program: Buyanovsky Georgii.(08.08.1994.)
The author is looking for a highly paid job on the Information Theory,
taskes of forecast, images recognition, tasks of discrete optimization.
480082 CIS, Republic of Kazakhstan Alma-Ata, s.Valikhanova,10/2.
t.(home) 8_327_2_271317.
Format: AC c|d source dest [Kc] [bNN]
c - compressing     d - decompressing,
bNN- NN==Size of frame (1024..262144-maximum compressing),default 262144 ,
 Kc- Lavel compressing [0..9999]  0 -maximum compressing, default - 2 .
Compiling: (Symantec C++ v_6.1) SC -mx -o+time ac.c ac_asm.asm
*
* PORT V0_DOS - built with Open Watcom 2.0 (DOS16, huge -mh, i386 -3).
* From the original ONLY "extern unsigned _stack = 32767;" is removed (an
* SC-specificity; the stack size is set by the linker: wlink opt stack=32767).
* The six AC_ASM.ASM subroutines (Dvc, Dvd, Log2int, Log2ie, GetBit, SetBit,
* memmove4) are implemented BIT-EXACTLY in ac_asm_shim.c (32/64-bit arithmetic
* is emulated on a 16-bit target, the _pascal calling convention is kept).
*/
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
typedef unsigned char   byte;
typedef signed char     sbyte;
typedef unsigned int    word;
typedef signed int      sword;
typedef unsigned long   ulong;
typedef signed long     slong;
typedef signed short    sshort;
typedef unsigned short  ushort;
/* Definitions of the algorithm installation . */
/* 128 - first half of ASCII table. 256 - full*/
#define LTC     256
/* 256  Maximum length of the forecasted string */
#define MaxLen  256
/* 2048 Maximum width of the funnel of analogies */
#define Wight   2048
/* 10 Quantum of frequency distribution of lengthes */
#define StepL   10
/* 10 Quantum of frequency distribution of symbols */
#define StepC   10
/* 2048  Size of the frame of adaptable coding of symbols */
#define STC     2048
/* 1024  Size of the frame of the adaptable coding of lengths */
#define STL     1024
/* Size of the frame of associative coding 1024 ... 262144 */
#define LSDEF32 262144
/*Log2int(791*Ld/500) Boundary of white noise*/
#define SB(Ld)  Log2int(Kc*Ld/500)
/* Weight of the position in the funnel of analogies */
#define EVR(l,p) (Log2int(l))?(((l+Lg)>>3)+\
Wight/2/(p)+((l+Lg+1)&7))*Log2int(1+((l+Lg)>>3)):0
/* Weight of the final code */
#define EVRFB(l) (Log2int(l>>1))?(l+Lg)*\
Log2int(l+Lg):0
/* 270 Upper boundary of sucsessful prognoses  ??? */
#define VT  270

/* function from ac_asm.asm */
extern ulong    _pascal Dvc(ulong A,ulong B,ulong C);
extern ulong    _pascal Dvd(ulong A,ulong B,ulong C);
extern word     _pascal Log2int(word);
extern word     _pascal Log2ie(word);
extern word     _pascal SetBit(byte *,word);
extern word     _pascal GetBit(byte *,word);
extern word     _pascal memmove4(void *,void *,size_t);
// Upper and Down boundary of arithmetic compression
typedef struct  {   unsigned long L;
                    unsigned long H;
                }   BND;
static  BND     Bp;
/* Structure of description of cell of the table of probabilities */
typedef struct  {   ulong   P;  /* Frequency */
                    sshort  V;  /* Value */
                }   UNIT;
/* Symbols removed from coding */
typedef struct { word L;      /* number of removed */
                 UNIT D[LTC]; /* List of removed */
                byte M[32]; /*Byte image of the set of removed*/
               } DLCR;
/* Unchanged definitions */
#define Convert(v)  Wight/2-1+(-v)
#define DeConvert(v) ((v<=Wight/2-1)?v:Wight/2-1-v)

static  byte    *In,*Out,*InTop,*InB;
static  byte    **PtrIn,**PtrTop;
static  sword    Swch;
static  word    Kc,Sbt,LS;
static  sword   Sucsess;
static  word    TypeDanI,TypeDanNI;

/* POINTER V0_DOS: the OW16 huge model computes the difference of far pointers as
 * a 16-bit value (offset only), which breaks the count for tables > 64K. For
 * elements of the same type the difference is counted as (seg*16+ofs)/sizeof,
 * which is correct for normalized pointers into one array. */
#define PTRDIFF_ELEMS(a,b,type) \
    (word)(((unsigned long)(a) - (unsigned long)(b)) / sizeof(type))

// Cyclic code calculation (CRC)
/* role: (unlisted) checksum - compute the bit-serial cyclic code of a buffer */
word crc(word sz,byte *buf,word nl,word gp)
{   byte    a;
    word    i,j;
for(i=0;i<sz;i++)
 for(a=*(buf+i),j=8;j;j--,a<<=1)
  if(((sbyte)a<0 && (sword)nl>=0) ||
     ((sbyte)a>=0 && (sword)nl<0)) {nl<<=1;nl^=gp;}
  else  nl<<=1;
return(nl);
}
/* role: (unlisted) match counter - measure the backward match length in bits */
/* Return the length of strings coincidence in bits. y>x */
sword _pascal BitCmpLn(register byte *x,
                       register byte *y,word bnd)
{   register word   t;
x-=sizeof(word)-sizeof(byte);
y-=sizeof(word)-sizeof(byte);
if((sword)(t=(sizeof(word)<<3)-
    Log2ie(*(word *)x^*(word *)y)-1)<bnd || x<InB)
                        return(0);
if(t!=(sizeof(word)*8)) return(t-bnd);
t=1; while(*--(word *)x==*--(word *)y && x>=InB &&
                        t<MaxLen/sizeof(word)) t++;
bnd=(t<<5)+(sizeof(word)<<3)-
               Log2ie(*(word *)x^*(word *)y)-1-bnd;
if((sword)bnd<0)    return(0);
return(bnd);
}
/* role: (unlisted) list comparator - order one list element against a key by its front string */
/* Comparison of strings. key > *elem */
int _pascal F_Cmp(const void *key,const void *elem)
{   register word *a;
    register word *b;
a=(word *)(*(byte **)elem-sizeof(word)+sizeof(byte));
b=(word *)((byte *)key-sizeof(word)+sizeof(byte));
if((byte **)elem<PtrIn)  return(1);
if((byte **)elem>PtrTop) return(-1);
while(*b==*a && (void *)a>(void *)In) {--a;--b;}
if(*b<*a)  return(-1);
if(*b>*a)   return(1);
return(0);
}
/* role: (unlisted) list search - find the insertion slot of a string in a sorted pointer list */
/* Dihotomy. A quick search in the list of sorted pointers */
byte **Find(byte **Base,word Len,byte *str)
{
word    bot,top,dim,a,b;
bot=NULL;top=Len-1;
while(top!=bot+1)
 { dim=(bot+top)>>1;
  if(str==*(Base+dim)) return(Base+dim);
   if((a=*(word *)(str-sizeof(word)+1))>
      (b=*(word *)(*(Base+dim)-sizeof(word)+1)))
                bot=dim;
   else if(a<b) top=dim;
        else    if(F_Cmp(str,Base+dim)>0) bot=dim;
                    else top=dim;
    }
return(Base+bot);
}
typedef struct  {   byte    **Ip;
                    byte     *Vl;
                }   TB_tag;
/* role: (unlisted) list comparator - order two pointer/value pairs by pointer, then by value */
int FcmpTB(const void *a,const void *b)
{   byte    *x,*y,**Ix,**Iy;
    Ix=((TB_tag *)a)->Ip;
    Iy=((TB_tag *)b)->Ip;
    if(Ix>Iy)   return(1);
    if(Ix<Iy)   return(-1);
    y=((TB_tag *)b)->Vl;
    x=((TB_tag *)a)->Vl;
    if(x>y) return(F_Cmp(x,&y));
    return(-F_Cmp(y,&x));
}
word  _pascal StrFrcL(byte *,byte *,byte *);
/* role: (unlisted) list insert - merge the new window positions into the sorted pointer list */
/* Insertion of new pointers */
word InsPtr(word Ld,sshort Ln,word *Ltp)
{   TB_tag  TB[MaxLen+1];
    byte    **top;
    sshort  LnO;
    word    i,l1,l2;
   { FILE *df=fopen("DBGLOG.TXT","a");
     if(df){fprintf(df,"INS-E Ld=%u Ln=%d Ltp=%u\n",(unsigned)Ld,(int)Ln,(unsigned)*Ltp);fclose(df);} }
   LnO=Ln;l1=Log2int(*Ltp);
   if(Ln==0){ FILE *df=fopen("DBGLOG.TXT","a");
              if(df){fprintf(df,"INSPTR LN=0 at Ld=%u Ltp=%u\n",(unsigned)Ld,(unsigned)*Ltp);fclose(df);} }
 if(Ln>=l1+(l1<<1)) Ln=1;
for(PtrTop=PtrIn+*Ltp-1,i=0;i<Ln;i++)
  { TB[i].Ip=Find(PtrIn-1,*Ltp+2,In+Ld+i);
    TB[i].Vl=In+Ld+i;
  }
if(Ln>1)    qsort(TB,Ln,sizeof(TB_tag),FcmpTB);
if(*Ltp<=LS)
  for(top=PtrTop,*Ltp=*Ltp+Ln,PtrTop=PtrIn+*Ltp-1,
                                i=Ln;i--;top=TB[i].Ip)
   {  memmove4(TB[i].Ip+i+2,TB[i].Ip+1,
         PTRDIFF_ELEMS(top,TB[i].Ip,byte **));
      *(TB[i].Ip+i+1)=TB[i].Vl;

   }
else for(i=1;i<Ln;i++)
      {
     if(TB[i].Ip==PtrTop) {*PtrTop=TB[i].Vl;continue;}
     if(TB[i].Ip<PtrIn)   {*PtrIn =TB[i].Vl;continue;}
     if((l1=StrFrcL(In+Ld,TB[i].Vl,*TB[i].Ip))<
        (l2=StrFrcL(In+Ld,TB[i].Vl,*(TB[i].Ip+1))))
                        {*TB[i].Ip=TB[i].Vl;continue;}
     if(l1!=l2)  {*(TB[i].Ip+1)=TB[i].Vl;continue;}
     if(*TB[i].Ip<*(TB[i].Ip+1)) *TB[i].Ip=TB[i].Vl;
     else                    *(TB[i].Ip+1)=TB[i].Vl;
      }
return(Ld+LnO);
}
//-------arithmetic compression-------
/* role: (unlisted) coder renormalise - shift the bounds and emit the carry bits of the interval */
word    WriteEnd(word Lo)
{   word    a,b,sb;
sb=Sbt;a=b=1;Bp.L<<=1;Bp.H<<=1;
while(sb--) {a++;if((slong)Bp.L>=0L) break; Bp.L<<=1;}
sb=Sbt;
while(sb--) {b++;if((slong)Bp.H< 0L) break; Bp.H<<=1;}
Bp.L=0x7fffffffL;if(a>b)    {a=b;Bp.L=~Bp.L;}
while(a--)  {   if((slong)Bp.L<0L) SetBit(Out,Lo);
                Lo++;Bp.L<<=1;Sbt--;
            }
Bp.L=0L;Bp.H=-1L;
return(Lo);
}

static  ulong   P;

/* role: (unlisted) coder step - code or decode one value over a frequency table */
sshort  CodAH(UNIT *TabP,word Lt,sshort val,
              word *Loc,slong Sum)
{   UNIT    *b,*bp;
    ulong   S,D,F;
    word    Lo,j;
 if(Lt==1)   return(TabP->V);
 Lo=*Loc;b=TabP;D=Bp.H-Bp.L;S=0L;
 if(D<Sum)   {Lo=WriteEnd(Lo);D=-1L;}
 if(val>=0)  { while(b->V!=val)    {S+=b++->P;
                if(b>TabP+Lt){ FILE *df=fopen("DBGLOG.TXT","a");
                  if(df){fprintf(df,"COD-VAL-MISS val=%d Lt=%u Sum=%ld D=%lu bp=%lu\n",(int)val,(unsigned)Lt,(long)Sum,(unsigned long)D,(unsigned long)b);fclose(df);} break; } }
            }
else {  for(j=Lo+Sbt,Sbt=32-Sbt;Sbt--;
                   P<<=1,P+=GetBit(Out,j++));
        F=Dvd(P-Bp.L,Sum,D);
        for(bp=b;S<=F;S+=b++->P) { bp=b;
          if(b>TabP+Lt){ FILE *df=fopen("DBGLOG.TXT","a");
            if(df){fprintf(df,"COD-S<=F-OVER S=%lu F=%lu\n",(unsigned long)S,(unsigned long)F);fclose(df);} break; } }
        S-=bp->P;b=bp;
     }
Bp.H=Bp.L+Dvc(S+b->P,D,Sum);Bp.L+=Dvc(S,D,Sum)+1;
S=Bp.H^Bp.L;Sbt=32;
while((slong)S>0L)
 { if((slong)(Bp.L)<0L) SetBit(Out,Lo);
   Lo++;Sbt--;Bp.L<<=1;Bp.H<<=1;Bp.H++;S<<=1;
 }
*Loc=Lo; return(b->V);
}

/* Forms a ring stack LIFO
   in case if  the stack is not saturated returns -1
   otherwise displaced value
   Structure of the ring stack:
*/

typedef struct  {   word    L; /* Length of stack */
                    word    O; /* position in the stack */
                    sshort  *S;
                } STACK;
/* role: (unlisted) step-adjust ring - push one symbol onto the ring and return the evicted one */
sshort  Stk(STACK *St,sshort Ins)
{   sshort  t;
 t=*(St->S+St->O); *(St->S+St->O)=Ins; St->O++;
 if(St->O==St->L) St->O=0;
 return(t);
}
/* role: (unlisted) table update - step a symbol weight up, and the evicted one back down */
/* Modification of the  adaptive table of
   frequency distribution (lengths, codes)
*/
slong InitTabAH(STACK *Stck,UNIT **Ix_TP,UNIT *TP,
              word Lt,sshort Val,slong Sm,ulong Stp)
{   UNIT    *U,tmp;
for(U=*(Ix_TP+Val),U->P+=Stp;
                    U->P >= (U-1)->P && U>TP;U--)
    { tmp=*U;*U=*(U-1);*(U-1)=tmp; *(Ix_TP+U->V)=U;
      *(Ix_TP+(U-1)->V)=U-1;
    }
if((Val=Stk(Stck,Val))<(sshort)0)   return(Sm+Stp);
for(U=*(Ix_TP+Val),U->P-=Stp;
                 U->P < (U+1)->P && U+1<TP+Lt;U++)
    { tmp=*U;*U=*(U+1);*(U+1)=tmp; *(Ix_TP+U->V)=U;
      *(Ix_TP+(U+1)->V)=U+1;
    }
return(Sm);
}
/* role: (unlisted) run copy - copy a matched run forward into the window, clamped to MaxLen */
/* Returns the length of coinciding of two strings
   in bytes and copies b->a (a>b)
*/
sshort  _pascal CopyByte(sshort Ls,byte *a,byte *b)
{   sshort t;
for(t=0;t<Ls;t++) *(a++)=*(b++);
if(t>MaxLen)    t=MaxLen;
return(t);
}
/* role: (unlisted) match counter - measure the forward byte match length of two window positions */
/* Returns the length of coinciding of two strings in bytes (a>b) */
word _pascal StrFrc(register byte *a,register byte *b)
{   register word   t;
    byte    *top;
if(*a!=*b || b>=a || a>=InTop)  return(0);
for(top=a,t=1;*(++a)==*(++b) && b<top && a<InTop;t++);
if(t>MaxLen)   t=MaxLen;
return(t);
}
/* role: (unlisted) match counter - measure the forward byte match length up to a bound */
word _pascal StrFrcL(byte *top,byte *a,byte *b)
{   register word   t;
if(!b || *a!=*b || a>=top || b>=top) return(0);
for(t=1;*(++a)==*(++b) && b<top && a<top;t++);
if(t>MaxLen)   t=MaxLen;
return(t);
}
/* role: (unlisted) match counter - measure the forward byte match length after ordering the positions */
word _pascal StrFrc2(byte *top,byte *a,byte *b)
{   register word   t;
if(a<b) {(word)a^=(word)b;
         (word)b^=(word)a;(word)a^=(word)b;
        }
if(*a!=*b || a>=top) return(0);
for(t=1;*(++a)==*(++b) && a<top;t++);
return(t);
}

/* role: (unlisted) table normalise - halve a weight table until its sum is non-negative */
slong   NormSum(UNIT *Tmp,word Lg,slong SmC)
{   word    i;
while(SmC<0L) for(SmC=0L,i=0;i<Lg;i++)
                {   (Tmp+i)->P=((Tmp+i)->P>>1)+1;
                    SmC+=(Tmp+i)->P;
                }
return(SmC);
}
/* role: (unlisted) funnel walk - code the analogy walk, and the predicted run on the pack path */
/* Building a funnel of analogies with the search of
   maximum prognosis
*/
sshort LoadLst(DLCR *Dc,UNIT **I_TPL,UNIT *TPL,
               word Ld,word Ltp,slong SmL,word *Lo,
               sshort Rg,sshort *Pr)
{   word Lg,l1,l2,bl1,bl2;
    byte    **ptr,**ptr1,**ptr2,**bptr;
    word    Lf,Max,Lt,Pr_L,f;
    slong   SmP;
    sshort  rk,pz1,pz2,pzs1,pzs2;
    UNIT    TPP[Wight];
    UNIT    TmL[MaxLen];
/* clear the excluded-symbol set */
Dc->L=0;memset(Dc->M,0,32);
/* too few bytes behind: no context to walk */
if(Ld<4)    return(-1);
/* dichotomy: where the current position belongs in the pointer list */
bptr=ptr=Find(PtrIn-1,Ltp+2,In+Ld-1);
Lg=SB(Ltp);
pzs1=pzs2=0;bl1=bl2=l1=l2=0;
if(ptr>PtrIn)
     {l1=BitCmpLn(*(ptr-1),In+Ld-1,Lg);pzs1=-1;}
if(ptr<PtrTop)
     {l2=BitCmpLn(*(ptr+1),In+Ld-1,Lg);pzs2= 1;}
if(!(l1+l2))    return(-1);
if(pzs1)    bl1=l1=EVR(l1,-pzs1);
if(pzs2)    bl2=l2=EVR(l2,pzs2);
if(!(l1+l2))    return(-1);
/* the two-sided walk: always the heavier of l1 (below) and l2 (above) */
memset(TmL,0,MaxLen*sizeof(UNIT));
ptr2=ptr+1;ptr1=ptr-1;
 for(SmP=0L,Lt=1,Pr_L=Lf=Max=0,pz1=pz2=rk=0;
                                   l1 || l2;Lt++)
  { if(Wight<Lt){ FILE *df=fopen("DBGLOG.TXT","a");
      if(df){fprintf(df,"LL-LOOP-OVER Lt=%u l1=%u l2=%u\n",(unsigned)Lt,(unsigned)l1,(unsigned)l2);fclose(df);} break; }
  if(l2>=l1)
    { pz2=pzs2;TPP[Lt].V=pzs2; TPP[Lt].P=l2; SmP+=l2;
      if(Rg>0)
        if((Lf=StrFrc(In+Ld,*ptr2+1))>Max)
         { Pr_L=Max,rk=pzs2;ptr=ptr2;Max=Lf;
           Dc->L=0;memset(Dc->M,0,32);
           memset(TmL,0,MaxLen*sizeof(UNIT));
           if(*ptr2+1+Lf<In+Ld)
            { SetBit(Dc->M,Dc->D[Dc->L].V=
                     (sshort)*(*ptr2+1+Lf));
              Dc->L++;
            }
         }
        else
         {if(Lf==Max && !GetBit(Dc->M,*(*ptr2+1+Lf))
                                 && *ptr2+1+Lf<In+Ld)
           { SetBit(Dc->M,Dc->D[Dc->L].V=
                         (sshort)*(*ptr2+1+Lf));
             Dc->L++;
           }
          if((Lf=StrFrcL(In+Ld,*ptr2+1,*ptr+1))>Pr_L)
              TmL[*(I_TPL+Lf-Pr_L-1)-TPL].P++;
         }
      if(pzs2<(Wight/2-1))    pzs2++;
      else    {l2=0;continue;}
      if(++ptr2>PtrTop)   l2=0;
      else {l2=BitCmpLn(*ptr2,In+Ld-1,Lg);
            l2=EVR(l2,pzs2);
           }
    }
   else
    { pz1=pzs1;TPP[Lt].V=Convert(pzs1);
      TPP[Lt].P=l1; SmP+=l1;
      if(Rg>0)
        if((Lf=StrFrc(In+Ld,*ptr1+1))>Max)
          { Pr_L=Max,rk=Convert(pzs1);ptr=ptr1;
            Max=Lf;Dc->L=0;memset(Dc->M,0,32);
            memset(TmL,0,MaxLen*sizeof(UNIT));
            if(*ptr1+1+Lf<In+Ld)
             {   SetBit(Dc->M,Dc->D[Dc->L].V=
                           (sshort)*(*ptr1+1+Lf));
                 Dc->L++;
             }
          }
        else
          { if(Lf==Max && !GetBit(Dc->M,*(*ptr1+1+Lf))
                       && *ptr1+1+Lf<In+Ld)
             {   SetBit(Dc->M,Dc->D[Dc->L].V=
                               (sshort)*(*ptr1+1+Lf));
                 Dc->L++;
             }
           if((Lf=StrFrcL(In+Ld,*ptr1+1,*ptr+1))>Pr_L)
                TmL[*(I_TPL+Lf-Pr_L-1)-TPL].P++;
          }
      if(pzs1>(-Wight/2))      pzs1--;
      else {l1=0;continue;}
      if(--ptr1<PtrIn) l1=0;
      else { l1=BitCmpLn(*ptr1,In+Ld-1,Lg);
             l1=EVR(l1,-pzs1);
           }
    }
 }
/* the escape symbol (V=0) carries the prior weight */
if(SmP<0L)  SmP=NormSum(TPP,Lt,SmP);
TPP[0].V=0;
//printf("Swch= %-9d Sucsess= %-9d\n",Swch,Sucsess);
TPP[0].P=(Sucsess/2+Sucsess-Swch)*(SmP/Lt+(Sucsess-Swch)/
                        Log2int(Lt+1)+Sucsess-Swch);
SmP+=TPP[0].P;
if(SmP<0L)  SmP=NormSum(TPP,Lt,SmP);
if(Rg<0)    rk=-1;
else    if(Max==MaxLen) {Dc->L=0;memset(Dc->M,0,32);}
/* code or decode the walk position itself */
rk=CodAH(TPP,Lt,rk,Lo,SmP);
/* a miss: walk the Swch ladder, then give up the match for this round */
if(!rk) {   if(Swch==Sucsess)    Swch=-(Sucsess/2);
            else if(Swch>0) Swch--;
                 else if(!Swch) TypeDanNI++;
if((TypeDanI<<8)/TypeDanNI>VT)
    { if(Sucsess>6) Sucsess--;
      if(Swch>Sucsess)  Swch=Sucsess;
      TypeDanI=TypeDanNI=1;
    }
else if((TypeDanNI<<8)/TypeDanI>VT)
          { if(Sucsess<14) Sucsess++;
            TypeDanI=TypeDanNI=1;
          }
            if(Rg>0)    return(-1);
            Max=0;goto m;
        }
/* a hit: walk the Swch ladder the other way */
if(Swch<Sucsess)    Swch++;
else    TypeDanI++;
if((TypeDanI<<8)/TypeDanNI>VT)
    { if(Sucsess>6) Sucsess--;
      if(Swch>Sucsess)  Swch=Sucsess;
      TypeDanI=TypeDanNI=1;
    }
else if((TypeDanNI<<8)/TypeDanI>VT)
        { if(Sucsess<14) Sucsess++;
          TypeDanI=TypeDanNI=1;
        }
/* pack path: code the length of the predicted run */
if(Rg>0)
 { *Pr=Pr_L;
   for(SmL=0L,Lg=l1=0;l1<MaxLen;l1++)
      if((TPL+l1)->V+Pr_L<In+Ld-*ptr-1)
          { if(TmL[l1].P)
              { TmL[l1].P-=TmL[l1].P>>2;
                TmL[Lg].P=(TPL+l1)->P+STL*(TmL[l1].P+
                                Log2int(TmL[l1].P+2));
                TmL[Lg].V=(TPL+l1)->V;
              }
            else  TmL[Lg]=*(TPL+l1);
            SmL+=TmL[Lg++].P;
          }
   if(SmL<0L)  SmL=NormSum(TmL,Lg,SmL);
   return(Pr_L+CodAH(TmL,Lg,CopyByte((sshort)Max,
                     In+Ld,*ptr+1)-Pr_L-1,Lo,SmL));

 }
/* unpack path: restore the coded walk position, then re-walk to the end */
ptr+=(rk=DeConvert(rk));l1=bl1;
l2=bl2;ptr2=bptr+1;ptr1=bptr-1;
 for(f=1,Pr_L=Lf=0,pzs1=-1,pzs2=1;l1 || l2 ;)
  { if(l2>=l1)
    {if(pzs2==rk) f=0;
     else if(f)
           {
           if((Lf=StrFrc2(In+Ld,*ptr+1,*ptr2+1))>Pr_L)
                                              Pr_L=Lf;
           }
          else
           if((Lf=StrFrcL(In+Ld,*ptr2+1,*ptr+1))>Pr_L)
                      TmL[*(I_TPL+Lf-Pr_L-1)-TPL].P++;
     if(pzs2<(Wight/2-1))    pzs2++;
     else    {l2=0;continue;}
     if(++ptr2>PtrTop)   l2=0;
     else { l2=BitCmpLn(*ptr2,In+Ld-1,Lg);
            l2=EVR(l2,pzs2);
          }
    }
   else
    {if(pzs1==rk) f=0;
     else if(f)
           {
           if((Lf=StrFrc2(In+Ld,*ptr+1,*ptr1+1))>Pr_L)
                                              Pr_L=Lf;
           }
          else
           if((Lf=StrFrcL(In+Ld,*ptr1+1,*ptr+1))>Pr_L)
                      TmL[*(I_TPL+Lf-Pr_L-1)-TPL].P++;
     if(pzs1>(-Wight/2))     pzs1--;
     else    {l1=0;continue;}
     if(--ptr1<PtrIn)    l1=0;
     else { l1=BitCmpLn(*ptr1,In+Ld-1,Lg);
            l1=EVR(l1,-pzs1);
          }
    }
 }
for(*Pr=Pr_L,SmL=0L,Lg=l1=0;l1<MaxLen;l1++)
  if((TPL+l1)->V+Pr_L<In+Ld-*ptr-1)
    { if(TmL[l1].P)
       { TmL[l1].P-=TmL[l1].P>>2;
         TmL[Lg].P=(TPL+l1)->P+STL*(TmL[l1].P+
                            Log2int(TmL[l1].P+2));
         TmL[Lg].V=(TPL+l1)->V;
       }
      else  TmL[Lg]=*(TPL+l1);
      SmL+=TmL[Lg++].P;
    }
if(SmL<0L)  SmL=NormSum(TmL,Lg,SmL);
Max=CopyByte(Pr_L+1+CodAH(TmL,Lg,-1,Lo,SmL),
             In+Ld,*ptr+1);
if(Max==MaxLen) {Dc->L=0;memset(Dc->M,0,32);}
else
/* collect the symbols to exclude from the literal table */
m: { while(pz1)
      { if(StrFrc(In+Ld,*(bptr+pz1)+1)>=Max)
         if(!GetBit(Dc->M,*(*(bptr+pz1)+1+Max)) &&
                           *(bptr+pz1)+1+Max<In+Ld)
            { SetBit(Dc->M,Dc->D[Dc->L].V=
                     (sshort)*(*(bptr+pz1)+1+Max));
              Dc->L++;
            }
        pz1++;
      }
     while(pz2)
      { if(StrFrc(In+Ld,*(bptr+pz2)+1)>=Max)
         if(!GetBit(Dc->M,*(*(bptr+pz2)+1+Max)) &&
                           *(bptr+pz2)+1+Max<In+Ld)
            { SetBit(Dc->M,Dc->D[Dc->L].V=
                     (sshort)*(*(bptr+pz2)+1+Max));
              Dc->L++;
            }
        pz2--;
      }
   }
return(Max-1);
}
/* role: (unlisted) literal coder - code the last literal through the prediction context */
/* Coding/decoding of last symbol with prognosis */
sshort Cod_Forecast(UNIT **I_TPC,UNIT *TPC,word Ld,
       word Ltp,word Ls,word *Lo,slong SmC,sshort Rg)
{   UNIT    Tmp[LTC],*Tu;
    word    Lg,l1,l2;
    byte    **ptr,**ptr1,**ptr2;
    sshort  pzs1,pzs2;
    slong   SPr;
/* no context at all: code the literal over the plain table */
if(!Ld) return(CodAH(TPC,LTC,(Rg<0)?-1:
                        (sshort)*(In+Ld+Ls),Lo,SmC));
/* dichotomy: locate the position in the pointer list */
ptr=Find(PtrIn-1,Ltp+2,In+Ld+Ls-1);
Lg=SB(Ltp);
pzs1=pzs2=0;l1=l2=0;
if(ptr>PtrIn)
 {l1=BitCmpLn(*(ptr-1),In+Ld+Ls-1,Lg);pzs1=-1;}
if(ptr<PtrTop)
 {l2=BitCmpLn(*(ptr+1),In+Ld+Ls-1,Lg);pzs2= 1;}
if(!(l1+l2)) return(CodAH(TPC,LTC,(Rg<0)?-1:
                       (sshort)*(In+Ld+Ls),Lo,SmC));
l1=EVRFB(l1);   l2=EVRFB(l2);
/* the walk: drop each context weight into the cell of the byte it predicts */
memset(Tmp,0,LTC*sizeof(UNIT));
for(SPr=0L,ptr2=ptr+1,ptr1=ptr-1;l1 || l2;)
  { if(l2>=l1)
      { if((Tu=*(I_TPC+*(*ptr2+1)))->P)
                    {Tmp[Tu-TPC].P+=l2;SPr+=l2;}
        if(pzs2<(Wight/2-1))    pzs2++;
        else    {l2=0;continue;}
        if(++ptr2>PtrTop)   l2=0;
        else  { l2=BitCmpLn(*ptr2,In+Ld+Ls-1,Lg);
                l2=EVRFB(l2);
              }
      }
    else { if((Tu=*(I_TPC+*(*ptr1+1)))->P)
                     {Tmp[Tu-TPC].P+=l1;SPr+=l1;}
           if(pzs1>(-Wight/2))      pzs1--;
           else {l1=0;continue;}
           if(--ptr1<PtrIn) l1=0;
           else { l1=BitCmpLn(*ptr1,In+Ld+Ls-1,Lg);
                  l1=EVRFB(l1);
                }
         }
  }
  { slong Lsmc;
/* mix the context weights into the plain table, then code over the mix */
for(Lsmc=SmC,Lg=l1=0;l1<LTC;l1++)
 if((TPC+l1)->P)
  if(Tmp[l1].P)
   { SmC-=(TPC+l1)->P;
     SmC+=(Tmp[Lg].P=(TPC+l1)->P+
     (Log2int(Tmp[l1].P>>11)+1)*
     Dvc(Lsmc,Tmp[l1].P,SPr));
     Tmp[Lg++].V=(TPC+l1)->V;
   }
  else  Tmp[Lg++]=*(TPC+l1);
  }
if(SmC<0L)  SmC=NormSum(Tmp,Lg,SmC);
return(CodAH(Tmp,Lg,(Rg<0)?-1:
                  (sshort)*(In+Ld+Ls),Lo,SmC));
}
/* role: (unlisted) codec driver - run one whole pack or unpack pass over the frame */
/* Function of packing | unpacking
    if Lc==-1 packing, else +1
    Ln - size of nonpacked data (in bytes)
    Returns the length of output data (in bytes)
*/
word    pac_unpac(word Ln,word Lc)
{   word    Lo; /* length of output/input code in bits */
    word    Ld; /* number of processed bytes in packed/unpacked buffer */
    word    Ltp; /* Current size of the frame of associative coding */
    word    i;
    sshort  Pr,Ls,Lst,Rg; /* Ls - length of packed/unpacked string*/
    byte    **Pb; /* pointer to the table of pointers to the buffer */
    slong   SmC,SmL; /* Summary frequency for codes  and lengths */
    UNIT    *TPL;       /* frequencies for the lengths of the forecast strings*/
    UNIT    **I_TPL;    /* table of indices of lengths */
    UNIT    *TPC;       /* frequency distribution for codes*/
    UNIT    **I_TPC;    /* table of indices of codes */
    STACK   SC,SL;      /* Adaptive buffer of codes, lengths */
    DLCR    Dc;     /* Bit mask of excuded codes */
/* an input over 16 MB does not fit the length counter: give up */
Ld=0; if(Ln>0x00ffffff)   goto m1;
*(ulong *)InB&=0XFF000000L;
if(LS>Ln)   LS=Ln;
if(NULL==(Pb=malloc((LS+MaxLen+2)*sizeof(void **))))
        goto m1;
if(NULL==(SC.S=(sshort *)malloc(STC*sizeof(sshort))))
       goto m2;
if(NULL==(SL.S=(sshort *)malloc(STL*sizeof(sshort))))
       goto m3;
if(NULL==(TPC=(UNIT *)malloc(LTC*sizeof(UNIT))))
            goto m4;
if(NULL==(I_TPC=(UNIT **)malloc(LTC*sizeof(UNIT *))))
       goto m5;
if(NULL==(TPL=(UNIT *)malloc(MaxLen*sizeof(UNIT))))
         goto m6;
if(NULL==(I_TPL=(UNIT**)malloc(MaxLen*sizeof(UNIT*))))
    goto m7;
/* seed: flat literal table, flat length table, empty rings, full interval */
Sucsess=14;TypeDanI=TypeDanNI=1;
for(SmC=LTC,i=0;i<LTC;i++)
     {(TPC+i)->P=1L;(TPC+i)->V=i;*(I_TPC+i)=TPC+i;}
for(SmL=(slong)MaxLen,i=0;i<MaxLen;i++)
     {(TPL+i)->P=1;(TPL+i)->V=i;*(I_TPL+i)=TPL+i;}
Bp.L=0L;Bp.H=-1L;*Pb=NULL;--*Pb;InTop=In+Ln;Ls=0;
memset(SC.S,-1,STC*sizeof(sshort));
memset(SL.S,-1,STL*sizeof(sshort));
SC.L=STC;SL.L=STL;SC.O=SL.O=0;
/* seed the length table with a cheap-skew ladder: short runs dominate */
 { word b[6]={45,13,10,7,5,4};
   sshort j;
   for(j=0;j<6;j++) for(i=b[j];i;i--)
    SmL=InitTabAH(&SL,I_TPL,TPL,MaxLen,j,SmL,StepL);
 }
for(Rg=(Lc+1)?-1:1,PtrTop=PtrIn=Pb+1,
    Sbt=Swch=Ltp=Lo=Ld=0;Ld<Ln;Ld=InsPtr(Ld,Ls,&Ltp))
  { if(!(Ld & 0x3FF)){ FILE *df=fopen("DBGLOG.TXT","a");
                       if(df){fprintf(df,"Ld=%u Ln=%u\n",(unsigned)Ld,(unsigned)Ln);fclose(df);} }
    { FILE *df=fopen("DBGLOG.TXT","a");
      if(df){fprintf(df,"BEFORE-LL Ld=%u\n",(unsigned)Ld);fclose(df);} }
/* the match pass: walk the analogies, then step the length table */
    if((Ls=LoadLst(&Dc,I_TPL,TPL,Ld,Ltp,
                       SmL,&Lo,Rg,&Pr))>=(sshort)0)
    { SmL=InitTabAH(&SL,I_TPL,TPL,MaxLen,
                    Ls-Pr,SmL,StepL);
      Ls++;
    }
   else    Ls=0;
   { FILE *df=fopen("DBGLOG.TXT","a");
     if(df){fprintf(df,"AFTER-LL Ld=%u Ls=%d\n",(unsigned)Ld,(int)Ls);fclose(df);} }
/* the literal pass: with exclusions, code over the table minus them */
  if(In+Ld+Ls<InTop && (!Ls || Dc.L))
    { slong   SmC_L;
    { FILE *df=fopen("DBGLOG.TXT","a");
      if(df){fprintf(df,"O1 Ld=%u DcL=%u\n",(unsigned)Ld,(unsigned)Dc.L);fclose(df);} }
    if(Dc.L)
     { for(SmC_L=SmC,i=0;i<Dc.L;i++)
        { SmC_L-=(Dc.D[i].P=(*(I_TPC+Dc.D[i].V))->P);
          (*(I_TPC+Dc.D[i].V))->P=0L;
        }
if(!Ls)
         { FILE *df=fopen("DBGLOG.TXT","a");
           if(df){fprintf(df,"O2-AH Ld=%u val=%d\n",(unsigned)Ld,(int)((Rg<0)?-1:(sshort)*(In+Ld+Ls)));fclose(df);} 
           Lst=(sshort)(*(In+Ld+Ls)=
               (byte)CodAH(TPC,LTC,(Rg<0)?-1:
                       (sshort)*(In+Ld+Ls),&Lo,SmC_L));
         }
        else
         Lst=(sshort)(*(In+Ld+Ls)=
             (byte)Cod_Forecast(I_TPC,TPC,Ld,
                               Ltp,Ls,&Lo,SmC_L,Rg));
        for(i=0;i<Dc.L;i++)
          (*(I_TPC+Dc.D[i].V))->P=Dc.D[i].P;
     }
    else
     Lst=(sshort)(*(In+Ld+Ls)=
         (byte)CodAH(TPC,LTC,(Rg<0)?-1:
                     (sshort)*(In+Ld+Ls),&Lo,SmC));
    Ls++;
    { FILE *df=fopen("DBGLOG.TXT","a");
      if(df){fprintf(df,"O3-INIT Ld=%u Lst=%d\n",(unsigned)Ld,(int)Lst);fclose(df);} }
/* the literal is coded: step its weight, and print the progress */
    SmC=InitTabAH(&SC,I_TPC,TPC,LTC,Lst,SmC,StepC);
    { FILE *df=fopen("DBGLOG.TXT","a");
      if(df){fprintf(df,"O4-POSTINIT Ld=%u\n",(unsigned)Ld);fclose(df);} }
    }
  if(!((Lo>>3) & 0x3F))
    printf("P= %-2u D= %-8u\r",Lo*100/((Ld+Ls)<<3),
                                        Ln-(Ld+Ls));
 }
/* flush the interval, then write the plain length into the header */
Lo=WriteEnd(Lo);
if(Rg>0) *(ulong *)(Out-sizeof(ulong)+1)|=(ulong)Ln;
    free(I_TPL);
m7: free(TPL);
m6: free(I_TPC);
m5: free(TPC);
m4: free(SL.S);
m3: free(SC.S);
m2: free(Pb);
m1: if(!Ld) return(0);
if(Rg>0)    return(((Lo-1)>>3)+sizeof(ulong));
return(Ln);
}

/* role: (unlisted) public API - compress one buffer and return the coded length */
/* Function of packing Ao.  Buf - data, Ln - length (in bytes)
   kg  - compression coefficient [0..9999] 0 - maximal.
   ls  - Size of the frame of associative coding 1024 ... 262144 
   Output: Buf - data, returns the length (in bytes).
   If there is not enough free memory 0 is returned.
*/
word pac(byte *Buf,word Ln,sword kg,word ls)
{
Out=Buf+sizeof(ulong)-1;Kc=17+kg;LS=ls;
if(NULL==(InB=(byte *)malloc(Ln+sizeof(ulong)-1)))
                                         return(0);
In=InB+sizeof(ulong)-1;
memcpy(In,Buf,Ln);
memset(Buf,0,Ln+sizeof(ulong)-1+(Ln>>6));
Ln=pac_unpac(Ln,(word)(-1));
free(InB);
return(Ln);
}
/* role: (unlisted) public API - decompress one buffer, free it, and return the plain text */
/* Function of unpacking  Input.  Buf - data, *Lni - length (in bytes)
   kg  - compression coefficient [0..9999] 0 - maximal.
   ls  - Size of the frame of associative coding 1024 ... 262144 
  Output: returns the pointer to the packed data.
  If there is not enough free memory NULL is returned.
   *Lni - length of packed data (in bytes).
  Memory allocated for Buf is freed.
*/
byte * unpac(byte *Buf,word *Lni,sword kg,word ls)
{   word    Ln;
Out=Buf+sizeof(ulong)-1;Kc=17+kg;LS=ls;
Ln=0x00ffffff & *(ulong *)Buf;
if(NULL!=(InB=(byte *)malloc(Ln+sizeof(ulong)-1)))
 {In=InB+sizeof(ulong)-1;
  if(!(Ln=pac_unpac(Ln,1))) {free(InB);InB=NULL;Ln=0;}
  else    memmove(InB,In,Ln);
 }
else Ln=0;
*Lni=Ln;free(Buf);
return(InB);
}

/* role: (unlisted) CLI - parse the command line, run the codec, write the output file */
int main(int argc,char **argv)
{   FILE *fp;
    byte    *Buf;
    word    Ln,ls;
    time_t  Tm;
    sword   kg;
    if(argc<4)  {   puts("\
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
ls=LSDEF32;kg=2;
if(argc>4)  if(*argv[4]=='b')   ls=atoi(argv[4]+1);
            else    kg=atoi(argv[4]);
if(argc==6) if(*argv[5]=='b')   ls=atoi(argv[5]+1);
            else    kg=atoi(argv[5]);
if((fp=fopen(argv[2],"rb"))==NULL)
    {puts("File source not found");return 0;}
fseek(fp,0L,2);Ln=(word)ftell(fp);rewind(fp);
if((Buf=malloc(Ln+sizeof(ulong)-1+(Ln>>6)))==NULL)
       {fclose(fp);puts("Out of memmory");return 0;}
fread(Buf,1,Ln,fp);fclose(fp);
Tm=time(NULL);
if(*argv[1]=='c')
 { printf("CRC= %-16X Ln= %-9u\n",
                crc(Ln,Buf,0,0x8005),Ln);
   if(!(Ln=pac(Buf,Ln,kg,ls)))
    { free(Buf);puts("File can't be compressed");
      return 0;
    }
 }
else { if(NULL==(Buf=unpac(Buf,&Ln,kg,ls)))
           {puts("File can't be decompressed");
            return 0;
           }
       printf("CRC= %-16X Ln= %-9u\n",
                    crc(Ln,Buf,0,0x8005),Ln);
     }
if((fp=fopen(argv[3],"wb+"))==NULL)
    {free(Buf);puts("File dest not found");return 0;}
fclose(fp);
if((fp=fopen(argv[3],"ab+"))==NULL)
    {free(Buf);puts("File dest not found");return 0;}
if(fwrite(Buf,1,Ln,fp)!=Ln) puts("Error writing to file...");
fclose(fp);
free(Buf);
printf("Size_out= %-9u Time = %-9ld sec.\n\
Processing sucsessful finished !\n",Ln,time(NULL)-Tm);
return 1;
}
