#pragma once

#define _CRT_SECURE_NO_WARNINGS
#include <cassert> // assert
#include <cstddef> // std::size_t
#include <cstdlib> // std::{free, malloc}
#include <cstdint> // SIZE_MAX, std::uint32_t
#include <cstdio>  // BUFSIZ, stderr
                   // std::{FILE, fopen, fgets, fclose, fprintf}
#include <cstring> // std::{memcpy, memset, strcspn}

#define cast(T)     (T)

#define ASSERTF(expr, fmt, ...)                                                \
    do {                                                                       \
        if (!(expr)) {                                                         \
            PANICF("Assertion failed: " #expr " (" fmt ")",  __VA_ARGS__);     \
        }                                                                      \
    } while (0)

#define PANICF(fmt, ...)                                                       \
    do {                                                                       \
        std::fprintf(stderr, fmt "\n", __VA_ARGS__);                           \
        *(volatile int *)nullptr = 0;                                          \
    } while (0)

#define ASSERTLN(expr, info)    ASSERTF(expr, "%s", info)
#define PANICLN(info)           PANICF ("%s", info)

using u8    = std::uint8_t;
using u32   = std::uint32_t;
using usize = std::size_t;

// Number of slots in a word/guess.
static constexpr usize WORD_LEN = 4;

// Number of possible characters per slot.
static constexpr usize ALPHABET_LEN = 26;

struct Word {
    char data[WORD_LEN]{};

    constexpr Word() = default;

    Word(char const *s, usize n)
    {
        ASSERTF(n == WORD_LEN, "Unsupported string length %zu", n);
        for (usize i = 0; i < WORD_LEN; i++) {
            this->data[i] = s[i];
        }
    }

    char &
    operator[](usize i)
    {
        ASSERTF(i < WORD_LEN, "Out of bounds index %zu / %zu", i, WORD_LEN);
        return this->data[i];
    }

    char const &
    operator[](usize i) const
    {
        ASSERTF(i < WORD_LEN, "Out of bounds index %zu / %zu", i, WORD_LEN);
        return this->data[i];
    }

    constexpr bool
    operator==(Word &b) const noexcept
    {
        // Hash matches, verify byte-wise equality.
        for (usize i = 0; i < WORD_LEN; i++) {
            if (this->data[i] != b[i]) {
                return false;
            }
        }
        return true;
    }

    constexpr bool
    operator!=(Word other) const noexcept
    { return !(*this == other); }
}; // struct Word


