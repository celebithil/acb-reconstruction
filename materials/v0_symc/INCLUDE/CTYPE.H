/*_ ctype.h   Fri Apr 28 1989   Modified by: Walter Bright */

#ifndef __CTYPE_H
#define __CTYPE_H	1

#if __cplusplus
extern "C" {
#endif

#ifdef __STDC__
#define __CDECL
#define __STDCALL
#else
#define __CDECL __cdecl
#define __STDCALL __stdcall
#endif

#if __OS2__ && __INTSIZE == 4
#define __CLIB	__STDCALL
#else
#define __CLIB	__CDECL
#endif

#define _SPC	8	/* white space		*/
#define _CTL	0x20	/* control char		*/
#define _BLK	0x40	/* ' '			*/
#define _HEX	0x80	/* hex digit		*/
#define _UC	1	/* upper case letter	*/
#define _LC	2	/* lower case letter	*/
#define _PNC	0x10	/* punctuation		*/
#define _DIG	4	/* dig			*/

extern const char __CLIB _ctype[];
typedef unsigned short wchar_t;

int	__CLIB isalnum(int);
int	__CLIB isalpha(int);
int	__CLIB iscntrl(int);
int	__CLIB isdigit(int);
int	__CLIB isgraph(int);
int	__CLIB islower(int);
int	__CLIB isprint(int);
int	__CLIB ispunct(int);
int	__CLIB isspace(int);
int	__CLIB isupper(int);
int	__CLIB isxdigit(int);
int	__CLIB toupper(int);
int	__CLIB tolower(int);

#ifndef __STDC__
int	__CLIB isascii(int);
int	__CLIB __isascii(int);
int	__CLIB iscsym(int);
int	__CLIB __iscsym(int);
int	__CLIB iscsymf(int);
int	__CLIB __iscsymf(int);
int	__CLIB toascii(int);
int	__CLIB __toascii(int);
int 	__CLIB _toupper(int);
int	__CLIB _tolower(int);
#endif

#define isalnum(c)	(_ctype[(unsigned char)(c)]&(_UC|_LC|_DIG))
#define isalpha(c)	(_ctype[(unsigned char)(c)]&(_UC|_LC))
#define iscntrl(c)	(_ctype[(unsigned char)(c)]&_CTL)
#define isdigit(c)	(_ctype[(unsigned char)(c)]&_DIG)
#define isgraph(c)	(_ctype[(unsigned char)(c)]&(_UC|_LC|_DIG|_PNC))
#define islower(c)	(_ctype[(unsigned char)(c)]&_LC)
#define isprint(c)	(_ctype[(unsigned char)(c)]&(_UC|_LC|_DIG|_PNC|_BLK))
#define ispunct(c)	(_ctype[(unsigned char)(c)]&_PNC)
#define isspace(c)	(_ctype[(unsigned char)(c)]&_SPC)
#define isupper(c)	(_ctype[(unsigned char)(c)]&_UC)
#define isxdigit(c)	(_ctype[(unsigned char)(c)]&_HEX)
#define tolower(c)	(isupper(c) ? (c)+('a'-'A') : (c))
#define toupper(c)	(islower(c) ? (c)-('a'-'A') : (c))

#ifndef __STDC__
#define isascii(c)	((unsigned)(c)<0200)
#define __isascii(c)	((unsigned)(c)<0200)
#define iscsym(c)	((_ctype[(unsigned char)(c)]&(_UC|_LC|_DIG))||((c)=='_'))
#define __iscsym(c)	((_ctype[(unsigned char)(c)]&(_UC|_LC|_DIG))||((c)=='_'))
#define iscsymf(c)	((_ctype[(unsigned char)(c)]&(_UC|_LC))||((c)=='_'))
#define __iscsymf(c)	((_ctype[(unsigned char)(c)]&(_UC|_LC))||((c)=='_'))
#define toascii(c)	((c)&0x7F)
#define __toascii(c)	((c)&0x7F)
#define _tolower(c)	((c)-('a'-'A'))
#define _toupper(c)	((c)-('a'-'A'))
#endif

#if __cplusplus
}
#endif

#endif /* __CTYPE_H */
