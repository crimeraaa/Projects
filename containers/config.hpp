#pragma once
#include <cstddef> // std::size_t
#include <cstdint> // std::{int8_t, uint8_t, uint32_t}
#include <cstdlib> // std::{free, malloc}}
#include <cstdio>  // std::{fprintf, stderr}
#include <cstring> // std::memset

using i8     = std::int8_t;
using u8     = std::uint8_t;
using u32    = std::uint32_t;
using u64    = std::uint64_t;

using f64    = double;
using usize  = std::size_t;

#if defined(_MSC_VER)
#define unreachable()   __assume(0)
#elif defined(__GNUC__) || defined(__clang__)
#define unreachable()   __builtin_unreachable()
#else
#define unreachable()
#endif

#if 1

#define ASSERTF(expr, fmt, ...)                                                \
    do {                                                                       \
        if (!(expr)) {                                                         \
            std::fprintf(stderr,                                               \
                "%s:%i: Assertion failed: `" #expr "` (" fmt ")\n",            \
                __FILE__, __LINE__, __VA_ARGS__);                              \
            *(volatile int *)0 = 420;                                          \
        }                                                                      \
    } while (0)                                                                \

#else
#define ASSERTF(expr, fmt, ...)     ((void)0)
#endif

#define ASSERTLN(expr, msg) ASSERTF(expr, "%s", msg)
