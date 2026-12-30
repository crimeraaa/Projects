#pragma once
#include "config.hpp"  // i8, u32, usize

// Since we're using x86 instructions, we are also assuming 2's complement.
// The MSB (pictured in big-endian) is the sign bit. If it's toggled, then
// it means that the slot is not a valid key. These are the following states:
//
// empty    : 1 0 0 0 0 0 0 0
// deleted  : 1 1 1 1 1 1 1 0
// full     : 0 h h h h h h h // Where h represents the h2 hash bits.
// sentinel : 1 1 1 1 1 1 1 1
//
struct Ctrl {
    enum : i8 {
        Empty    = (i8)-128, // 0b10000000 (also a mask for non-full entries)
        Deleted  = (i8)  -2, // 0b11111110
        Sentinel = (i8)  -1, // 0b11111111
        Full     = (i8) 127, // 0b01111111 (use this as a mask)
    };

public:
    i8 byte;

public:
    constexpr bool
    is_sentinel() const noexcept
    { return this->byte == Sentinel; }

    constexpr bool
    is_empty_or_deleted() const noexcept
    { return this->byte < Sentinel; }

    constexpr bool
    is_full() const noexcept
    { return (this->byte & Full) != 0; }

    constexpr void
    set_meta(int meta)
    { this->byte = (i8)meta; }
}; // struct Ctrl

#if defined(_M_X64)     || defined(_M_AMD64) || \
    defined(__amd64__)  || defined(__amd64)  || \
    defined(__x86_64__) || defined(__x86_64)

#include <immintrin.h> // __m128i, tzcnt_u32

static u32
trailing_zeroes(u32 n)
{ return _tzcnt_u32(n); }

#else // Fallback is correct but may not be optimized by the compiler.

// See: https://www.felixcloutier.com/x86/tzcnt
static constexpr u32
trailing_zeroes(u32 n)
{
    u32 count = 0;
    while ((n & 1) == 0) {
        n >>= 1;
        count += 1;
    }
    return count;
}

#endif // x86-64 check

struct BitMask {
    u32 bits;
    u32 index;

public:
    static constexpr BitMask
    make(u32 bits)
    {
        BitMask tmp{bits, 0};
        if ((tmp.bits & 1) == 0 && tmp.bits > 0) {
            ++tmp;
        }
        return tmp;
    }

// ranged for iteration
public:
    constexpr BitMask
    begin() const noexcept
    { return *this; }

    constexpr BitMask
    end()   const noexcept
    { return BitMask::make(0); }

    constexpr bool
    operator!=(BitMask other) const noexcept
    { return this->bits != other.bits; }

    constexpr usize
    operator*()               const noexcept
    { return static_cast<usize>(this->index); }

    void
    operator++()
    {
        do {
            this->bits >>= 1;
            this->index += 1;
        } while ((this->bits & 1) == 0 && this->bits > 0);
    }

    constexpr explicit
    operator bool()           const noexcept
    { return this->bits != 0; }
}; // struct BitMask

// https://stackoverflow.com/questions/18563978/detect-the-availability-of-sse-sse2-instruction-set-in-visual-studio
#if defined(__SSE2__) || defined(_M_AMD64) || defined(_M_X64)

// Taken from:
//  https://abseil.io/about/design/swisstables#metadata-information
struct GroupSSE2 {
    static constexpr usize
    CTRLS_PER_GROUP = sizeof(__m128i) / sizeof(Ctrl);

    __m128i vec;

public:
    static GroupSSE2
    make(Ctrl const *pos);

    BitMask
    match(i8 mask)           const noexcept;

    BitMask
    match_full()             const noexcept;

    BitMask
    match_empty()            const noexcept;

    BitMask
    match_empty_or_deleted() const noexcept;
}; // struct GroupSSE2

GroupSSE2
GroupSSE2::make(Ctrl const *pos)
{
    // `loadu_si128` is an unaligned load of the 128-bit memory location
    // pointed to by `pos`. Since we are assuming x86-64, this type punning
    // is valid and the hardware will handle the lack of alignment anyway.
    return GroupSSE2{_mm_loadu_si128(reinterpret_cast<__m128i const *>(pos))};
}

// Returns a bit mask containing the indexes within the group that have
// controls bytes which exactly match the given byte.
BitMask
GroupSSE2::match(i8 byte) const noexcept
{
    // Initialize a 128-bit vector of 16 x 8-bit values. We will use this to
    // repeat the given byte 16 times so that we can compare this many bytes
    // in the vector all at once.
    __m128i match_mask = _mm_set1_epi8(byte);

    // Compare the bits of the matcher and the control bytes vector.
    // The result is stored in a 128-bit mask where the bits line up.
    // 0xff indicates a byte matched a corresponding one, else 0x00.
    __m128i eq_mask    = _mm_cmpeq_epi8(match_mask, this->vec);

    // Retrieve only the high bits of each 8-bit value. We expect to receive a
    // 16-bit mask. This tells us *which* of the 16 bytes contained the mask.
    int res_mask    = _mm_movemask_epi8(eq_mask);
    return BitMask::make(static_cast<u32>(res_mask));
}

// Returns a bit mask containing the positions of the empty slots.
BitMask
GroupSSE2::match_empty() const noexcept
{ return this->match(Ctrl::Empty); }

BitMask
GroupSSE2::match_full() const noexcept
{
    // 16-bit mask of the 8-bit bytes from above that have the sign
    // bit toggled.
    u32 res_mask = static_cast<u32>(_mm_movemask_epi8(this->vec));

    // Flip the bits to get the bit indexes where the sign bit
    // isn't toggled. Note that we only want the lower 16 bits.
    return BitMask::make(res_mask ^ 0x0000ffff);
}

BitMask
GroupSSE2::match_empty_or_deleted() const noexcept
{
    __m128i in_mask  = _mm_set1_epi8(Ctrl::Sentinel);

    // We can quickly determine empty/deleted slots if their flag is less than
    // the sentinel.
    //
    // 0xff (true) will be returned for each signed byte in the range
    // [0b10000000, 0b11111110].
    __m128i cmp_mask = _mm_cmpgt_epi8(in_mask, this->vec);
    int     res_mask = _mm_movemask_epi8(cmp_mask);
    return BitMask::make(static_cast<u32>(res_mask));
}

using Group = GroupSSE2;

#else
#error Don't have SSE2.
#endif // __SSE2__
