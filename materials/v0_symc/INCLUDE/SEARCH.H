/*_ search.h */
/* Copyright (C) 1986-1993 by Symantec		*/
/* All Rights Reserved				*/
/* $Revision:   1.0  $ */

#ifndef __SEARCH_H
#define __SEARCH_H	1

#if __cplusplus
extern "C" {
#endif

typedef unsigned size_t;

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

void *	__CLIB bsearch(const void *,const void *,size_t,size_t,
	int (__CLIB *)(const void *,const void *));
void	__CLIB qsort(void *,size_t,size_t,
	int (__CLIB *)(const void *,const void *));
	
#if __cplusplus
}
#endif
#endif /* __SEARCH_H */
