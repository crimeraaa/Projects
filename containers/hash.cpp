#pragma once
#include "config.hpp" // {i8, u32, u64, usize}

#define FNV1A_BITS 32

#if FNV1A_BITS == 32

using uhash = u32;

// https://en.wikipedia.org/wiki/Fowler%E2%80%93Noll%E2%80%93Vo_hash_function#FNV_hash_parameters
static constexpr uhash
FNV_OFFSET = 0x811c9dc5,
FNV_PRIME  = 0x01000193;

#elif FNV1A_BITS == 64

using uhash = u64;

static constexpr uhash
FNV_OFFSET = 0xcbf29ce484222325, 
FNV_PRIME  = 0x00000100000001b3;

#else
#error Unknown FNV1A_BITS.
#endif // FNV1A_BITS

// FNV-1a hash.
static constexpr uhash
fnv1a_hash_bytes(u8 const *bytes, usize bytes_len)
{
    uhash h = FNV_OFFSET;
    for (usize i = 0; i < bytes_len; i++) {
        uhash byte = static_cast<uhash>(bytes[i]);
        h = (h ^ byte) * FNV_PRIME;
    }
    return h;
}

template<class T>
static constexpr uhash
fnv1_hash(T const &data)
{
    // Type-punning that is valid for both C and C++.
    u8 buf[sizeof(T)];
    std::memcpy(buf, &data, sizeof(buf));
    return fnv1a_hash_bytes(buf, sizeof(buf));
}

// Logically split the full hash into the 25-bit h1 and 7-bit h2.
struct Hash {
    uhash h1;
    i8    h2;

public:
    static constexpr Hash
    make(uhash hash)
    { return{hash >> 7, static_cast<i8>(hash & 0x7f)}; }
}; // struct Hash

