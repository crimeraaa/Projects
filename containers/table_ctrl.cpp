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
};

struct BitMask {
    u32 bits;
    int bit_index;

public:
    static constexpr BitMask
    make(u32 bitmask) noexcept
    { return BitMask{bitmask, 0}; }

    // Determine if we have a non-zero LSB and there
    // are non-zero bits remaining.
    constexpr bool
    need_next_bit() const noexcept
    { return (this->bits & 1) == 0 && this->bits > 0; }

// ranged for iteration
public:
    BitMask
    begin() const noexcept
    {
        BitMask tmp = *this;
        // Find the first non-zero LSB.
        if (tmp.need_next_bit()) {
            ++tmp;
        }
        return tmp;
    }

    constexpr BitMask
    end() const noexcept
    { return BitMask::make(0); }

    constexpr explicit
    operator bool() const noexcept
    { return this->bits != 0; }

    constexpr bool
    operator!=(BitMask other) const noexcept
    { return this->bits != other.bits; }

    usize
    operator*() const noexcept
    { return static_cast<usize>(this->bit_index); }

    void
    operator++()
    {
        do {
            this->bits     >>= 1;
            this->bit_index += 1;
        } while (this->need_next_bit());
    }
};

#include <immintrin.h> // __m128i

// Taken from:
//  https://abseil.io/about/design/swisstables#metadata-information
struct GroupSSE2 {
    // 128-bit packed integer vector.
    using m128 = __m128i;

    static constexpr usize
    CTRLS_PER_GROUP = sizeof(m128) / sizeof(Ctrl);

    m128 vec;

public:
    explicit
    GroupSSE2(Ctrl const *pos);

    BitMask
    match(i8 mask) const noexcept;

    BitMask
    match_full()   const noexcept;

    BitMask
    match_empty()  const noexcept;
};

GroupSSE2::GroupSSE2(Ctrl const *pos)
    // `loadu_si128` is an unaligned load of the 128-bit memory location
    // pointed to by `pos`. Since we are assuming x86-64, this type punning
    // is valid.
    : vec{_mm_loadu_si128(reinterpret_cast<m128 const *>(pos))}
{}

// Returns a bit mask containing the indexes within the group that have
// controls bytes which exactly match the given byte.
BitMask
GroupSSE2::match(i8 byte) const noexcept
{
    // Initialize a 128-bit vector of 16 x 8-bit values. We will use this to
    // repeat the given byte 16 times so that we can compare this many bytes
    // in the vector all at once.
    m128 match_mask = _mm_set1_epi8(byte);

    // Compare the bits of the matcher and the control bytes vector.
    // The result is stored in a 128-bit mask where the bits line up.
    // 0xff indicates a byte matched a corresponding one, else 0x00.
    m128 eq_mask    = _mm_cmpeq_epi8(match_mask, this->vec);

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
    m128 empty_mask  = _mm_set1_epi8(Ctrl::Empty);

    // Bit mask of all values that have their sign bit toggled. Unlike the
    // match function, we don't want to compare for strict equality.
    m128 and_mask = _mm_and_si128(empty_mask, this->vec);

    // 16-bit mask of the 8-bit bytes from above that have the sign
    // bit toggled.
    int res_mask = _mm_movemask_epi8(and_mask);

    // Flip the bits to get the bit indexes where the sign bit
    // isn't toggled. Note that we only want the lower 16 bits.
    return BitMask::make(~static_cast<u32>(res_mask) & 0x0000ffff);
}

using Group = GroupSSE2;
