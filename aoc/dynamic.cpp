#pragma once

#include "slice.cpp"
#include "allocator.cpp"

template<class T>
struct Dynamic : public Slice<T> {
    static constexpr usize DEFAULT_CAP = 8;

    usize cap;

    void
    append(T const &value, Allocator allocator)
    {
        // We're about to assign the index at the current length and increment
        // said length. The resulting incremented length could overflow the
        // allocated capacity- we'll need to reallocate in that case.
        if (this->len + 1 > this->cap) {
            this->reserve(1, allocator);
        }
        this->data[this->len] = value;
        this->len++;
    }

    void
    destroy(Allocator allocator)
    {
        allocator.free_slice(*this);
        this->len = 0;
        this->cap = 0;
    }

    // If you _need_ to use a dynamic array for prepending, you have
    // worse problems to think about!
    void
    prepend(T const &value, Allocator allocator)
    {
        if (this->len + 1 > this->cap) {
            this->reserve(1, allocator);
        }

        // Shift all elements 1 slot to the right, starting
        // from the first free slot going backwards.
        for (usize i = this->len; i > 0; i--) {
            this->data[i] = this->data[i - 1];
        }

        this->data[0] = value;
        this->len++;
    }

    void
    resize(usize new_len, Allocator allocator)
    {
        // Need to allocate extra space?
        if (this->cap < new_len) {
            this->reserve(new_len - this->cap, allocator);
        }
        this->len = new_len;
    }

    void
    reserve(usize n_elems, Allocator allocator)
    {
        usize old_cap = this->cap;
        usize new_cap = DEFAULT_CAP;
        // Find the next greatest power of 2 that can accomodate us.
        while (new_cap < old_cap + n_elems) {
            new_cap *= 2;
        }

        // On success, the old data should be freed by the allocator.
        Slice<T> s = allocator.resize_slice(*this, new_cap);

        // Sanity check. For most home laptops/computer + operating systems,
        // this will never fail. It's good to check anyway.
        assertf(s.data != nullptr,
            "Could not allocate %zu extra elements (%zu bytes)",
            n_elems, sizeof(T) * n_elems);

        // Zero-initialize the newly allocated region.
        for (usize i = old_cap; i < new_cap; i++) {
            s[i] = {};
        }
        this->data = s.data;
        this->cap  = s.len;
    }
};

