/*_ utime.h   Mon Aug 2 1993 */
/* Copyright (C) 1986-1989 by Symantec Corporation */
/* All Rights Reserved					*/
/* _utime function definitions */

#ifndef __UTIME_H
#define __UTIME_H	1

#include <sys\types.h>

#if __cplusplus
extern "C" {
#endif

struct _utimbuf 
{
   time_t actime;   /* access time -- ignored by DOS */
   time_t modtime;  /* modification time */
};

int __cdecl _utime(const char *filename, struct _utimbuf *times);

#if __cplusplus
}
#endif

#endif /* __UTIME_H */
