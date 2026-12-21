#pragma once

#include "common.hpp" // Macros: assertf, cast
                      // Types:  u8, usize

template<class T>
struct Slice {
    using Self = Slice<T>;

    T *   data;
    usize len;

    T &
    operator[](usize i)
    {
        assertf(i < len, "Out of bounds index %zu / %zu", i, this->len);
        return this->data[i];
    }

    T *
    begin()
    { return this->data; }

    T *
    end()
    { return this->data + this->len; }

private:
    Self *
    unconst() const noexcept
    { return cast(Self *)this; }

public:

    T const &
    operator[](usize i) const
    { return this->unconst()->operator[](i); }

    T const *
    begin() const noexcept
    { return this->unconst()->begin(); }

    T const *
    end() const noexcept
    { return this->unconst()->end(); }

    Slice<T>
    slice(usize start, usize stop)
    {
        assertf(start <= stop, "Out of bounds range [%zu, %zu)", start, stop);
        return {this->data + start, stop - start};
    }

    Slice<T const>
    as_const() const noexcept
    { return {cast(T const *)this->data, this->len}; }

    Slice<T const>
    slice(usize start, usize stop) const
    { return this->unconst()->slice(start, stop).as_const(); }

    // Re-read the slice as its raw bytes.
    // This is always safe because all typed arrays can be read
    // into their constituent bytes.
    Slice<u8>
    as_bytes()
    { return {cast(u8 *)this->data, sizeof(T) * this->len}; }

    Slice<u8 const>
    as_bytes() const noexcept
    { return this->unconst()->as_bytes().as_const(); }

    // Reinterpret the given slice as being of type U instead,
    // with an appropriate length considering the type sizes.
    // This is a very unsafe operation!
    template<class U>
    Slice<U>
    transmute()
    {
        usize n_bytes = sizeof(T) * this->len;
        usize n_elems = n_bytes / sizeof(U);
        return {cast(U *)this->data, n_elems};
    }
};

using String = Slice<char const>;

String constexpr
operator""_s(char const *s, usize n)
{ return {s, n}; }
