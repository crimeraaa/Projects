#include <cstddef>  // std::{size_t}
#include <cstdint>  // std::{uint8_t}
#include <limits.h> // CHAR_BIT

#if defined(__clang__)
#   define UNREACHABLE()    __builtin_unreachable()
#   define ASSUME(expr)     __builtin_assume(expr)
#elif defined(__GNUC__)
#   define UNREACHABLE()    __builtin_unreachable()
#   define ASSUME(expr)     do if (!(expr)) __builtin_unreachable(); while (0)
#elif defined(_MSC_VER)
#   define UNREACHABLE()    __assume(0)
#   define ASSUME(expr)     __assume(expr)
#else
#   define UNREACHABLE()    ((void)0)
#   define ASSUME(expr)     ((void)0)
#endif

// Unsigned integers
using u64   = std::uint64_t;

// Convenience typedefs
using uint  = unsigned int;
using ulong = unsigned long;
using usize = std::size_t;

struct alignas(sizeof(u64) * 2) u128 {
    using WORD = u64;

    static constexpr WORD
    WORD_BITS  = sizeof(WORD) * CHAR_BIT,
    WORD_MAX   = ~WORD(0),
    TOTAL_BITS = 128;

private: // Members
    WORD lo, hi;

public: // Factory functions

    /// Description:
    ///     Creates a new `u128` from 2 `Word`s. Regardless of the desired
    ///     arrangement of the members (to optimize for little-endian vs.
    ///     big-endian), we have 2 `Word`s that we *always* conceptually
    ///     construct in a low-to-high fashion.
    explicit constexpr
    u128(WORD lo, WORD hi = 0)
        : lo{lo}
        , hi{hi}
    {}

public: // Operators with no arguments or Word argument
    using Self = u128;

    explicit
    operator WORD()      const noexcept;

    Self 
    operator~ ()         const noexcept;

    Self
    operator& (WORD rhs) const noexcept;

    Self
    operator| (WORD rhs) const noexcept;

    Self
    operator^ (WORD rhs) const noexcept;

    Self
    operator<<(uint rhs) const noexcept;

    Self
    operator>>(uint rhs) const noexcept;

    bool
    operator==(WORD rhs) const noexcept;

    bool
    operator!=(WORD rhs) const noexcept;

    explicit
    operator bool()      const noexcept;

    bool
    operator< (WORD rhs) const noexcept;

    bool
    operator>=(WORD rhs) const noexcept;

    bool
    operator<=(WORD rhs) const noexcept;

    bool
    operator> (WORD rhs) const noexcept;

    Self
    operator+ (WORD rhs) const noexcept;

    Self
    operator- (WORD rhs) const noexcept;

    Self &
    operator++()               noexcept;

    Self &
    operator--()               noexcept;

    Self
    operator++(int)            noexcept;

    Self
    operator--(int)            noexcept;


public: // Operators with Self arguments
    /// Depending on calling convention, it may be more optimal
    /// to pass ourselves by value or by const reference.
    using RhsSelf = Self;

    Self
    operator& (RhsSelf rhs) const noexcept;

    Self
    operator| (RhsSelf rhs) const noexcept;

    Self
    operator^ (RhsSelf rhs) const noexcept;

    bool
    operator==(RhsSelf rhs) const noexcept;

    bool
    operator!=(RhsSelf rhs) const noexcept;

    bool
    operator< (RhsSelf rhs) const noexcept;

    bool
    operator>=(RhsSelf rhs) const noexcept;

    bool
    operator<=(RhsSelf rhs) const noexcept;

    bool
    operator> (RhsSelf rhs) const noexcept;

    Self
    operator+ (RhsSelf rhs) const noexcept;

    Self
    operator- (RhsSelf rhs) const noexcept;

public: // Misc. named operations
    uint
    find_least_sig1()    const noexcept;
};

// u128: Operators with no arguments, or a Word argument

u128::operator WORD()      const noexcept
{ return this->lo; }

u128
u128::operator~ ()         const noexcept
{ return Self(~this->lo, ~this->hi); }

u128
u128::operator& (WORD rhs) const noexcept
{ return Self(this->lo & rhs); }

u128
u128::operator| (WORD rhs) const noexcept
{ return Self(this->lo | rhs); }

u128
u128::operator^ (WORD rhs) const noexcept
{ return Self(this->lo ^ rhs, /*hi=*/WORD_MAX); }

u128
u128::operator<<(uint rhs) const noexcept
{
    if (rhs == 0) {
        return *this;
    } else if (rhs < WORD_BITS) {
        /// We are shifting by a width within the individual word's bit size.
        ///
        /// Count how many of the most-significant bits in `this->lo` would be
        /// discarded after the left-shift.
        WORD yeeted = WORD_BITS - rhs;

        /// Save the most-significant bits of `this->lo` that we need to move
        /// into the result's `hi` bits.
        WORD lo2hi  =  this->lo >> yeeted;
        WORD res_lo =  this->lo << rhs;
        WORD res_hi = (this->hi << rhs) | lo2hi;
        return Self(res_lo, res_hi);
    } else if (rhs < TOTAL_BITS) {
        /// We are shifting by a width greater than an individual word's bit
        /// size. The given width is still range though, e.g. [64,128).
        ///
        /// The resulting `lo` bits are compeltely clear, and the resulting
        /// `hi` bits are just a portion of lower `this->lo` bits shifted
        /// into position.
        WORD res_hi = this->lo << (rhs - WORD_BITS);
        return Self(/*lo=*/0, res_hi);
    }
    return Self(0);
}

u128
u128::operator>>(uint rhs) const noexcept
{
    if (rhs == 0) {
        return *this;
    } else if (rhs < WORD_BITS) {
        /// Count how many of the least significant `this->hi` bits would be
        /// discarded after the right-shift.
        WORD yeeted = WORD_BITS - rhs;
        WORD mask1  = (WORD(1) << yeeted) - 1;

        /// Save the least-significant bits of `this->hi` that we need to
        /// move into the result's `lo` bits.
        WORD hi2lo  =  this->hi & mask1;
        WORD res_hi =  this->hi >> rhs;
        WORD res_lo = (this->lo >> rhs) | (hi2lo << yeeted);
        return Self(res_lo, res_hi);
    } else if (rhs < TOTAL_BITS) {
        /// We are right-shifting by a width greater than an individual word's
        /// bit size.
        ///
        /// The resulting `hi` bits are completely clear, and the resulting
        /// `lo` bits are just a portion of `this->hi` shifted into position.
        WORD res_lo = this->hi >> (rhs - WORD_BITS);
        return Self(res_lo);
    }
    return Self(0);
}

#define U128_USE_BRANCHLESS 1

bool
u128::operator==(WORD rhs) const noexcept
{
#if U128_USE_BRANCHLESS
    /// Branchless comparison.
    ///
    /// Since we are comparing with a u64, we treat `rhs` as the lower 64 bits
    /// of a `u128` argument and that the upper 64 bits of said argument is all
    /// 0-bits. Thus it is as simple as comparing against zero.
    ///
    /// If any of the the upper 64 bits of `this` are 1-bits, then that means
    /// the most significant digit (`Word`) of `this` is non-zero. In turn that
    /// means `this` is definitely greater than the argument.
    ///
    /// For the lower bits, We can quickly check for equality of 2 `Word`s via
    /// bitwise XOR using the property that XOR of a value with itself always
    /// results in 0. It is known that no other XOR will result a 0.
    ///
    /// The resulting mask is all 0-bits if all 128 bits indeed matched.
    WORD mask = (this->hi) | (this->lo ^ rhs);
    return mask == 0;
#else
    /// Portable comparison.
    ///
    /// This always works. It may be slower due to the short-circuiting of the
    /// logical AND causing jumps to be emitted.
    return (this->hi == 0) && (this->lo == lo);
#endif
}

bool
u128::operator!=(WORD rhs) const noexcept
{ return !(*this == rhs); }

u128::operator bool()      const noexcept
{ return *this != 0; }

bool
u128::operator< (WORD rhs) const noexcept
{
#if U128_USE_BRANCHLESS
    /// Branchless comparison.
    ///
    /// This follows a simliar idea as the `==` operator (see above).
    WORD mask = (this->hi) | !(this->lo < rhs);
    return mask == 0;
#else
    /// Portable comparison. See `u128::operator==()` above.
    return (this->hi == 0) && (this->lo < rhs);
#endif
}

bool
u128::operator>=(WORD rhs) const noexcept
{ return !(*this < rhs); }

bool
u128::operator<=(WORD rhs) const noexcept
{
#if U128_USE_BRANCHLESS
    /// Branchless comparison. See `u128::operator<()` above.
    WORD mask = (this->hi) | !(this->lo < rhs);
    return mask == 0;
#else
    /// Portable comparison. See `u128::operator==()` above.
    return (this->hi == 0) && (this->lo <= rhs);
#endif

}

bool
u128::operator> (WORD rhs) const noexcept
{ return !(*this <= rhs); }

u128
u128::operator+ (WORD rhs) const noexcept
{
    /// We track the carry because u64-to-u64 addition could
    /// overflow. In that case we want to add the overflow bits
    /// to the upper 64-bits of the destination.
    WORD carry, sum_lo, sum_hi;

    /// The carry bit can be found by determining if the resulting addition
    /// would overflow or not, i.e:
    ///
    ///   lhs + rhs > max
    /// = lhs       > max - rhs
    carry  = this->lo > WORD_MAX - rhs;
    sum_lo = this->lo + rhs;

    /// This final addition can overflow. That's fine, because
    /// C and C++ have well-defined unsigned integer overflow.
    /// We'll allow the upper 64 bits to wrap to zero.
    sum_hi = this->hi + carry;
    return Self(sum_lo, sum_hi);
}

u128
u128::operator- (WORD rhs) const noexcept
{
    // Carry acts more like a borrow flag here, but is named
    // that way for consistency.
    WORD carry, diff_lo, diff_hi;

    /// The carry bit can be found by determining if the resulting
    /// subtraction would overflow or not, i.e:
    ///
    ///   lhs - rhs < 0
    /// = lhs       < rhs
    carry   = this->lo < rhs;
    diff_lo = this->lo - rhs;
    diff_hi = this->hi - carry;
    return Self(diff_lo, diff_hi);
}

u128 &
u128::operator++()               noexcept
{ return *this = *this + 1; }

u128 &
u128::operator--()               noexcept
{ return *this = *this - 1; }

u128
u128::operator++(int)            noexcept
{
    Self tmp = *this;
    ++*this;
    return tmp;
}

u128
u128::operator--(int)            noexcept
{
    Self tmp = *this;
    --*this;
    return tmp;
}

/// u128: Operators with Self arguments

u128
u128::operator& (RhsSelf rhs) const noexcept
{ return Self(this->lo & rhs.lo, this->hi & rhs.hi); }

u128
u128::operator| (RhsSelf rhs) const noexcept
{ return Self(this->lo | rhs.lo, this->hi | rhs.hi); }

u128
u128::operator^ (RhsSelf rhs) const noexcept
{ return Self(this->lo ^ rhs.lo, this->hi ^ rhs.hi); }

bool
u128::operator==(RhsSelf rhs) const noexcept
{
#if U128_USE_BRANCHLESS
    WORD mask = (this->lo ^ rhs.lo) | (this->hi ^ rhs.hi);
    return mask == 0;
#else
    return (this->lo == rhs.lo) && (this->hi == rhs.hi);
#endif
}

bool
u128::operator!=(RhsSelf rhs) const noexcept
{ return !(*this == rhs); }

bool
u128::operator< (RhsSelf rhs) const noexcept
{
#if U128_USE_BRANCHLESS
    return (this->hi < rhs.hi) & (this->lo < rhs.lo);
#else
    return (this->hi < rhs.hi) && (this->lo < rhs.lo);
#endif
}

bool
u128::operator>=(RhsSelf rhs) const noexcept
{ return !(*this < rhs); }

bool
u128::operator<=(RhsSelf rhs) const noexcept
{
#if U128_USE_BRANCHLESS
    return (this->hi <= rhs.hi) & (this->lo <= rhs.lo);
#else
    return (this->hi <= rhs.hi) && (this->lo <= rhs.lo);
#endif
}

bool
u128::operator>(RhsSelf rhs) const noexcept
{ return !(*this <= rhs); }

u128
u128::operator+ (RhsSelf rhs) const noexcept
{
    WORD carry, sum_lo, sum_hi;

    //   lhs + rhs > max
    // = lhs       > max - rhs
    carry  = this->lo > WORD_MAX - rhs.lo;
    sum_lo = this->lo + rhs.lo;

    /// This addition with carry could overflow. That's fine because C and C++
    /// have well-defined unsigned integer overflow semantics.
    sum_hi = this->hi + rhs.hi + carry;
    return Self(sum_lo, sum_hi);
}

u128
u128::operator- (RhsSelf rhs) const noexcept
{
    /// Carry acts more like a borrow flag, but named this way
    /// for consistency with addition.
    WORD carry, diff_lo, diff_hi;

    // carry = this->lo - rhs.lo < 0
    //       = this->lo          < rhs.lo
    carry   = WORD(this->lo < rhs.lo);
    diff_lo = this->lo - rhs.lo;

    /// This subtraction with carry could overflow, which is fine because C and
    /// C++ have well-defined unsigned integer overflow semantics.
    diff_hi = this->hi - rhs.hi - carry;
    return Self(diff_lo, diff_hi);
}

#if defined(__GNUC__) || defined(__clang__)

uint
u128::find_least_sig1()     const noexcept
{
    WORD limb;
    uint offset;
    if (this->hi == 0) {
        limb   = this->lo;
        offset = 0;
    } else {
        limb   = this->hi;
        offset = WORD_BITS;
    }
    ASSUME(limb != 0);
    return __builtin_ctzll(limb) + offset;
}

#elif defined(_MSC_VER)

#include <intrin.h> // _BitScanForward64

uint
u128::find_least_sig1()      const noexcept
{
    Word  limb;
    ulong bit_index;
    uint  offset;
    if (this->hi == 0) {
        limb   = this->lo;
        offset = 0;
    } else {
        limb   = this->hi;
        offset = WORD_BITS;
    }
    ASSUME(limb != 0);
    _BitScanForward64(&bit_index, limb);
    return uint(bit_index) + offset;
}

#else

uint
u128::find_least_sig1()       const noexcept
{
    uint i = 0;
    Word n;
    if (this->hi == 0) {
        n = this->lo;
    } else {
        i = WORD_BITS;
        n = this->hi;
    }

    ASSUME(n != 0);
    // Minor optimization: skip the first zero-check.
    do {
        n >>= 1;
        i += 1;
    } while ((n & 1) == 0);
    return i;
}

#endif

