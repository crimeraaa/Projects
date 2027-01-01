#pragma once
#include "config.hpp"  // i8, u32, usize

// Since we're using x86 instructions, we are also assuming 2's complement.
// The MSB (pictured in big-endian) is the sign bit. If it's toggled, then
// it means that the slot is not a valid key. These are the following states,
// showing their most significant to least significant bits:
//
// empty    : 1 0 0 0 0 0 0 0
// deleted  : 1 1 1 1 1 1 1 0
// full     : 0 h h h h h h h // Where h represents the h2 hash bits.
// sentinel : 1 1 1 1 1 1 1 1
//
struct Ctrl {
    i8 ctrl;

public:
    enum Flag : i8 {
        Empty    = -128, // 0b10000000 (also a mask for non-full entries)
        Deleted  =   -2, // 0b11111110
        Sentinel =   -1, // 0b11111111
        Full     =  127, // 0b01111111 (use this as a mask)
    };

    constexpr bool
    is_sentinel()          const noexcept
    { return this->ctrl == Sentinel; }

    constexpr bool
    is_empty_or_deleted() const noexcept
    { return this->ctrl < Sentinel; }

    constexpr bool
    is_full()             const noexcept
    { return (this->ctrl & Full) != 0; }

    constexpr void
    set_hash(i8 hash)
    {
        LULU_ASSERTF(hash >= 0, "Invalid hash(%x)", hash);
        this->ctrl = hash;
    }

    constexpr void
    set_meta(Flag flag)
    {
        LULU_ASSERTF(flag < 0, "Invalid flag(%x)", flag);
        this->ctrl = flag;
    }
}; // struct Ctrl

// Define the function which gets the bit index of the least significant 1-bit.
#if defined(__GNUC__) || defined(__clang__)

static inline u32
find_least_sig1(u32 n)
{
    LULU_ASSUME(n != 0);

    // The number of trailing zeroes is also the 0-based bit index of the
    // least significant 1-bit.
    return __builtin_ctz(n);
}

#elif defined(_MSC_VER)

#include <intrin.h> // _BitScanForward

static inline u32
find_least_sig1(u32 n)
{
    LULU_ASSUME(n != 0);
    unsigned long i;

    // Scans from LSB to MSB for the first occurrence of a 1-bit.
    _BitScanForward(&i, static_cast<unsigned long>(n));
    return static_cast<u32>(i);
}

#else

// This is correct and always works, but is much slower than any builtin
// or intrinsic.
static constexpr u32
find_least_sig1(u32 n)
{
    u32 i = 0;
    LULU_ASSUME(n != 0);
    // Minor optimization: skip the initial zero check.
    do {
        n >>= 1;
        i  += 1;
    } while ((n & 1) == 0);
    return i;
}

#endif

// A bit set that lets you iterate over bit indexes of 1-bits.
struct BitMask {
    u32 bits;

public:
    static BitMask
    make(u32 mask)
    {
        LULU_ASSERTF(mask <= 0xffff, "Bit mask %x too large", mask);
        return BitMask{mask};
    }

    constexpr bool
    is_empty() const noexcept
    { return this->bits == 0; }

// ranged for iteration
public:
    constexpr BitMask
    begin()                   const noexcept
    { return *this; }

    BitMask
    end()                     const noexcept
    { return BitMask::make(0); }

    constexpr bool
    operator!=(BitMask other) const noexcept
    { return this->bits != other.bits; }

    usize
    operator*()               const noexcept
    {
        LULU_ASSERTF(this->bits != 0, "No more 1-bits to scan for");
        return static_cast<usize>(find_least_sig1(this->bits));
    }

    void
    operator++()
    {
        LULU_ASSERTLN(this->bits != 0, "No more 1-bits to unset");

        // Subtracting by 1 and getting the bitwise AND will clear the least
        // significant 1-bit while preserving all the remaining 1-bits.
        //
        // Visualization:
        // Input     11101101  |    11011100  |    11011000 |    11010000 |
        // Minus  -         1  | -         1  | -         1 | -         1 |
        // ====================+==============+=============+=============+
        // And    &  11101100  | &  11011011  | &  11010110 | &  11001110 |
        // ====================+==============+=============+=============+
        // Result    11101100  |    11011000  |    11010000 |    11000000 |
        this->bits &= (this->bits - 1);
    }
}; // struct BitMask

#if LULU_ARCH == LULU_ARCH_X86_64 && LULU_ARCH_X86_64_HAVE_SSE2

// Taken from:
//  https://abseil.io/about/design/swisstables#metadata-information
struct Group {
    __m128i ctrls;

public:
    static constexpr usize
    CTRLS_PER_GROUP = sizeof(__m128i) / sizeof(Ctrl);

    static Group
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

Group
Group::make(Ctrl const *pos)
{
    // `loadu_si128` is an unaligned load of the 128-bit memory location
    // pointed to by `pos`. Since we are assuming x86-64, this type punning
    // is valid and the hardware will handle the lack of alignment anyway.
    return Group{_mm_loadu_si128(reinterpret_cast<__m128i const *>(pos))};
}

// Returns a bit mask containing the indexes within the group that have
// controls bytes which exactly match the given byte.
BitMask
Group::match(i8 byte) const noexcept
{
    // Initialize a 128-bit vector of 16 x 8-bit values. We will use this to
    // repeat the given byte 16 times so that we can compare this many bytes
    // in the vector all at once.
    __m128i match_mask = _mm_set1_epi8(byte);

    // Compare the bits of the matcher and the control bytes vector.
    // The result is stored in a 128-bit mask where the bits line up.
    // 0xff indicates a byte matched a corresponding one, else 0x00.
    __m128i eq_mask    = _mm_cmpeq_epi8(match_mask, this->ctrls);

    // Retrieve only the high bits of each 8-bit value. We expect to receive a
    // 16-bit mask. This tells us *which* of the 16 bytes contained the mask.
    u32     res_mask   = static_cast<u32>(_mm_movemask_epi8(eq_mask));
    return BitMask::make(res_mask);
}

// Returns a bit mask containing the positions of the empty slots.
BitMask
Group::match_empty() const noexcept
{ return this->match(Ctrl::Empty); }

BitMask
Group::match_full() const noexcept
{
    // 16-bit mask of the 8-bit bytes from above that have the sign
    // bit toggled.
    u32 res_mask = static_cast<u32>(_mm_movemask_epi8(this->ctrls));

    // Flip the bits to get the bit indexes where the sign bit isn't toggled.
    // We could use a bitwise NOT, but because we also want to get *only* the
    // lower 16 bits, it's faster to XOR with a mask.
    return BitMask::make(res_mask ^ 0xffff);
}

BitMask
Group::match_empty_or_deleted() const noexcept
{
    __m128i in_mask  = _mm_set1_epi8(Ctrl::Sentinel);

    // We can quickly determine empty/deleted slots if their flag is less than
    // the sentinel.
    //
    // 0xff (true) will be returned for each signed byte in the range
    // [0b10000000, 0b11111110].
    __m128i cmp_mask = _mm_cmpgt_epi8(in_mask, this->ctrls);
    u32     res_mask = static_cast<u32>(_mm_movemask_epi8(cmp_mask));
    return BitMask::make(res_mask);
}

#else
#error Don't have SSE2.
#endif // arch x86-64 + SSE2
