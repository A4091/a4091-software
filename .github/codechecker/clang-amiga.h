/* Lets clang parse code for m68k-amigaos-gcc. Analysis only. */
#define __amiga__ 1
#define __amiga 1
#define __AMIGA__ 1
#define __AMIGA 1
#define AMIGA 1
#define amiga 1
#define __amigaos__ 1
#define __amigaos 1
#define amigaos 1
#define __amigaos3__ 1
#define __MCH_AMIGA__ 1
#define __MCH_AMIGA 1
#define MCH_AMIGA 1
#define __chip
#define __fast
#define __far
#define __near
#define __saveds
#define __saveallregs
#define __stackext
#define __entrypoint
#define __interrupt
#define __regargs
#define __stdargs
/* Register annotations: foo(int x __asm("d0")). "__asm volatile" is unaffected. */
#define __asm(...)
#define asm(...)

/*
 * The NDK's inline stubs clobber fp0/fp1, which clang's m68k target does not
 * know. Use the plain prototypes, also where inline/ is included directly.
 */
#define _NO_INLINE
#define _INLINE_EXEC_H
#define _INLINE_EXPANSION_H
#define _INLINE_INTUITION_H
#define _INLINE_ALIB_H
#include <clib/exec_protos.h>
#include <clib/expansion_protos.h>
#include <clib/intuition_protos.h>
#include <clib/alib_protos.h>
