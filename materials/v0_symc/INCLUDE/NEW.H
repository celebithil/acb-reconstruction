/*_ new.hpp   Fri Aug 10 1990   Modified by: Walter Bright */

#ifndef __NEW_H
#define __NEW_H	1

extern "C++" {

#if !__STDDEF_H
inline void *operator new(unsigned, void *p) { return p; }
#endif

typedef int (__cdecl * _PNH)( unsigned );	//for Microsoft compatibility
typedef void (* PFVV)();		//as defined in ARM


_PNH __cdecl _set_new_handler(_PNH);		//for Microsoft compatibility
PFVV set_new_handler(PFVV);			//as defined in ARM
}

#endif
