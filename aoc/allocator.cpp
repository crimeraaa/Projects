#pragma once

#include <cstdlib> // std::{realloc, free}

#include "slice.cpp"

enum class AllocatorMode : u8 {
    Alloc,
    Resize,
    Free,

    // Arenas
    FreeAll,
};

using AllocatorFn = Slice<u8>(*)(
    AllocatorMode mode,
    void *        user_data,
    Slice<u8>     old_bytes,
    usize         new_size,
    usize         align);

struct Allocator {
    AllocatorFn fn;
    void *      user_data;

    template<class T>
    T *
    alloc_ptr(usize extra = 0)
    {
        Slice<u8> new_bytes = this->fn(AllocatorMode::Alloc,
            /*user_data=*/this->user_data,
            /*old_bytes=*/{},
            /*new_size =*/sizeof(T) + extra,
            /*align    =*/alignof(T));

        // This should be safe because the underlying allocator ensured
        // that the byte pointer is properly aligned.
        return new_bytes.transmute<T>().data;
    }

    template<class T>
    void
    free_ptr(T *ptr, usize extra = 0)
    {
        this->fn(AllocatorMode::Free,
            /*user_data=*/this->user_data,
            /*old_bytes=*/{cast(u8 *)ptr, sizeof(T) + extra},
            /*new_size =*/0,
            /*align    =*/alignof(T));
    }

    template<class T>
    Slice<T>
    alloc_slice(usize count)
    {
        Slice<u8> new_bytes = this->fn(AllocatorMode::Alloc,
            /*user_data=*/this->user_data,
            /*old_bytes=*/{},
            /*new_size =*/sizeof(T) * count,
            /*align    =*/alignof(T));

        // This is safe because the underlying allocator should ensure
        // that the byte pointer is suitably aligned.
        return new_bytes.transmute<T>();
    }

    template<class T>
    Slice<T>
    resize_slice(Slice<T> old_block, usize new_count)
    {
        Slice<u8> new_bytes = this->fn(AllocatorMode::Resize,
            /*user_data=*/this->user_data,
            /*old_bytes=*/old_block.as_bytes(),
            /*new_size =*/sizeof(T) * new_count,
            /*align    =*/alignof(T));

        return new_bytes.transmute<T>();
    }

    template<class T>
    void
    free_slice(Slice<T> old_block)
    {
        this->fn(AllocatorMode::Free,
            /*user_data=*/this->user_data,
            /*old_bytes=*/old_block.as_bytes(),
            /*new_size =*/0,
            /*align    =*/alignof(T));
    }
};

static Slice<u8>
global_heap_allocator_fn(
    AllocatorMode mode,
    void *        user_data,
    Slice<u8>     old_bytes,
    usize         new_size,
    usize         align)
{
    unused(user_data);
    unused(align);

    Slice<u8> new_bytes{};
    switch (mode) {
    case AllocatorMode::Alloc:
    case AllocatorMode::Resize:
        new_bytes.data = cast(u8 *)std::realloc(old_bytes.data, new_size);
        new_bytes.len  = (new_bytes.data) ? new_size : 0;
        break;
    case AllocatorMode::Free:
        std::free(old_bytes.data);
        break;
    case AllocatorMode::FreeAll:
        break;
    }
    return new_bytes;
}

Allocator
global_heap_allocator{global_heap_allocator_fn, nullptr};
