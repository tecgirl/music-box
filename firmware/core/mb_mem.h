/* Music Box v1.9.5 - the two C library functions the core uses. The FM-1 has no C library headers: there they are
 * felucca-bsp's own (chip/libc.c), and the linker finds them. */
#pragma once
#ifdef MB_FM1
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
#else
#include <string.h>
#endif
