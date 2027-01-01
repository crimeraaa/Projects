#include <climits> // CHAR_BIT
#include <cstddef> // std::{size_t}
#include <cstdint> // std::{uint32_t,uint64_t}
#include <cstdlib> // std::{free}
#include <cstring> // std::{memcmp,memcpy,memset}

using u32   = std::uint32_t;
using u64   = std::uint64_t;
using i32   = std::int32_t;
using i64   = std::int64_t;
using usize = std::size_t;

struct Big_Int {
    using digit = u32;

    static constexpr usize
    DIGIT_BITS = sizeof(digit) * CHAR_BIT,
    DIGIT_BASE = ~digit(0);

public:
    digit *array;
    usize  len;
    usize  cap;

public: // Algorithms
    void
    add_digit(digit addend);

public: // Allocation API
    void
    destroy();

    void
    resize(usize desired_len);

    void
    reserve(usize extra);
};

void
Big_Int::add_digit(digit addend)
{
    // Overflow check:
    //  lhs + rhs > max(digit)
    //  lhs       > max(digit) - rhs
    digit carry = this->array[0] > DIGIT_BASE - addend;
    digit sum   = this->array[0] + addend;
    if (carry) {
        usize const n = this->len;
        for (usize i = 1; i < n; i++) {
            // lhs + rhs + carry > max(digit)
        }
    }
}

void
Big_Int::destroy()
{
    std::free(this->array);
    this->array = nullptr;
    this->len   = 0;
    this->cap   = 0;
}

void
Big_Int::resize(usize desired_len)
{
    if (desired_len > this->cap) {
        this->reserve(desired_len - this->cap);
    }
    this->len = desired_len;
}

void
Big_Int::reserve(usize extra)
{
    digit *prev_array = this->array;
    digit *next_array;
    {
        usize prev_cap  = this->cap;
        usize next_cap  = prev_cap + extra;
        usize next_size = sizeof(*next_array) * next_cap;

        next_array = static_cast<digit *>(std::realloc(prev_array, next_size));
        if (!next_array) {
            __debugbreak();
        }

        std::memset(next_array, 0, next_size);
        this->array = next_array;
        this->cap   = next_cap;
    }
}
