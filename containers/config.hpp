#pragma once
#include <cstddef> // std::size_t
#include <cstdint> // std::{int8_t, uint8_t, uint32_t}
#include <cstdlib> // std::{free, malloc}}
#include <cstdio>  // std::{fprintf, stderr}
#include <cstring> // std::memset

#define LULU_ARCH_UNKNOWN  -1
#define LULU_ARCH_X86_64    1

// Architecture check.
#if defined(_M_X64)     || defined(_M_AMD64) || \
    defined(__amd64__)  || defined(__amd64)  || \
    defined(__x86_64__) || defined(__x86_64)

//  Use Intel intrinsics where possible.
#include <immintrin.h> // __m128i, tzcnt_u32

// https://stackoverflow.com/questions/18563978/detect-the-availability-of-sse-sse2-instruction-set-in-visual-studio
#   if defined(__SSE2__) || defined(_M_AMD64) || defined(_M_X64)
#       define LULU_ARCH_X86_64_HAVE_SSE2 1
#   endif
#   define LULU_ARCH  LULU_ARCH_X86_64
#endif // x86-64 and SSE2 check.


// Fallback to unknown architecture to signal we should use the portable
// implementations.
#ifndef LULU_ARCH
#   define LULU_ARCH  LULU_ARCH_UNKNOWN
#endif

// Compiler feature check.
#if defined(_MSC_VER)
//  MSVC and Clang for Windows.
#   define LULU_UNREACHABLE()   __assume(0)
#   define LULU_ASSUME(expr)    __assume(expr)
#elif defined(__clang__)
#   define LULU_UNREACHABLE()   __builtin_unreachable()
#   define LULU_ASSUME(expr)    __builtin_assume(expr)
#elif defined(__GNUC__)
#   define LULU_UNREACHABLE()   __builtin_unreachable()
#   define LULU_ASSUME(expr)    do if (!(expr)) __builtin_unreachable(); while (0)
//  Can't detect what compiler extension/s to use, if any are available.
#else
#   define LULU_UNREACHABLE()   ((void)0)
#   define LULU_ASSUME(expr)    ((void)0)
#endif // Compiler feature check.

#if 1
//  In debug mode, manually check the condition and abort if it's false.
#   define LULU_ASSERTF(expr, fmt, ...)                                        \
    do {                                                                       \
        if (!(expr)) {                                                         \
            std::fprintf(stderr,                                               \
                "%s:%i: Assertion failed: `" #expr "` (" fmt ")\n",            \
                __FILE__, __LINE__, __VA_ARGS__);                              \
            *(volatile int *)0 = 69420;                                        \
        }                                                                      \
    } while (0)
#else
//  In release mode, since we assume the condition to be true, pass that as a
//  hint to the optimizer!
#   define LULU_ASSERTF(expr, fmt, ...)     LULU_ASSUME(expr)
#endif

#define LULU_ASSERTLN(expr, msg)    LULU_ASSERTF (expr, "%s", msg)
#define LULU_ASSERT(expr)           LULU_ASSERTLN(expr, "Aborting!")

using i8     = std::int8_t;
using u8     = std::uint8_t;
using u32    = std::uint32_t;
using u64    = std::uint64_t;

using f64    = double;
using usize  = std::size_t;

