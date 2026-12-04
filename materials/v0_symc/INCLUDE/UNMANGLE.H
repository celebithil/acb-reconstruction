/*_ unmangle.h */
/* Copyright (C) 1986-1993 by Symantec		*/
/* All Rights Reserved				*/
/* $Revision:   1.0  $ */

#ifndef __UNMANGLE_H
#define __UNMANGLE_H	1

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

char * __CLIB unmangle_pt (char **);
char * __CLIB unmangle_ident (char *ident);
	
#if __cplusplus
}
#endif
#endif /* __UNMANGLE_H */
