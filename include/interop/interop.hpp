#ifndef INTEROP_H
#define INTEROP_H

#if defined(_MSC_VER)
#define SYNMER_INTEROP_CDECL __cdecl
#elif defined(__GNUC__) || defined(__clang__)
#if defined(__i386__) || defined(_M_IX86)
#define SYNMER_INTEROP_CDECL __attribute__((cdecl))
#else
#define SYNMER_INTEROP_CDECL
#endif
#else
#define SYNMER_INTEROP_CDECL
#endif

#endif
