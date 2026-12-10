#pragma once

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN

#include <cstddef> // std::size_t
#include <cstdint> // std::uint8_t
#include <cstdio>  // std::fprintf
#include <cstdlib> // std::abort

#define cast(T)         (T)
#define unused(expr)    (cast(void)(expr))
#define count_of(array) (sizeof(array) / sizeof((array)[0]))

#ifdef __cplusplus
#   if defined(_MSC_VER)
#       define restrict    __restrict
#   elif defined(__GNUC__) || defined(__clang__)
#       define restrict    __restrict__
#   else
#       define restrict
#   endif
#endif

#define printfln(fmt, ...)      std::printf(fmt "\n", __VA_ARGS__)
#define println(msg)            printfln   ("%s", msg)

#define fprintfln(fp, fmt, ...) std::fprintf(fp,     fmt "\n", __VA_ARGS__)
#define eprintf(fmt, ...)       std::fprintf(stderr, fmt,      __VA_ARGS__)
#define eprintfln(fmt, ...)     fprintfln   (stderr, fmt,      __VA_ARGS__)

#define assertf(cond, fmt, ...) \
    do { \
        if (!(cond)) { \
            eprintfln("Assertion failed: " #cond " (" fmt ")", __VA_ARGS__); \
            (*(volatile int *)nullptr) = 0; \
        } \
    } while (0)

using u8    = std::uint8_t;
using u16   = std::uint16_t;
using u32   = std::uint32_t;
using u64   = std::uint64_t;
using usize = std::size_t;

template<class T>
extern inline void
swap(T *restrict a, T *restrict b)
{
    T tmp = *a;
    *a = *b;
    *b = tmp;
}

template<class T>
extern inline constexpr T
min(T a, T b)
{
    return (a < b) ? a : b;
}

template<class T, class ...Args>
extern inline constexpr T
min(T a, T b, Args ...rest)
{
    // Base case should be the 2-parameter version.
    return min(a, min(b, rest...));
}

template<class T>
extern inline constexpr T
max(T a, T b)
{
    return (a > b) ? a : b;
}

template<class T, class ...Args>
extern inline constexpr T
max(T a, T b, Args ...rest)
{
    // Base case should be the 2-parameter version.
    return max(a, max(b, rest...));
}
