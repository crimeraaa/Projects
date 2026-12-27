#pragma once

#include <cstdlib> // std::{calloc, free, malloc}
#include <cstddef> // std::size_t
#include <cstdint> // std::uint32_t
#include <cstring> // std::{memcmp, memcpy}

using u32   = std::uint32_t;
using usize = std::size_t;

struct IString {
    // Range for loop shenanigans.
    class Iter;

    IString *next;
    u32      hash;
    usize    len;

public:
    static IString *
    make(IString *&head, char const *text, usize text_len, u32 hash);

    static void
    destroy(IString *p);

    static u32
    make_hash(char const *text, usize text_len);

    bool
    raw_eq(char const *text, usize text_len, u32 hash) const noexcept;

    char const *
    data(usize *out_len = nullptr) const noexcept;
};

IString *
IString::make(IString *&head, char const *text, usize text_len, u32 hash)
{
    IString * p;
    usize byte_size = sizeof(*p) + text_len + 1;

    // No need for calloc, we'll initialize all the bytes ourselves.
    p = static_cast<IString *>(std::malloc(byte_size));

    // Intrusively chain this node into the linked list. It is effectively
    // prepended.
    p->next = head;
    head    = p;

    // Header information.
    p->hash = hash;
    p->len  = text_len;

    // String data proper. This const cast is safe because the instance was
    // non-const to begin with.
    char *array = const_cast<char *>(p->data());
    array[text_len] = 0;
    std::memcpy(array, text, text_len);
    return p;
}

void
IString::destroy(IString *p)
{ std::free(p); }

u32
IString::make_hash(char const *text, usize text_len)
{
    // FNV1A hash.
    u32 h = 0x811c9dc5;
    for (usize i = 0; i < text_len; i++) {
        h = (h * 0x01000193) ^ static_cast<u32>(text[i]);
    }
    return h;
}

char const *
IString::data(usize *out_len) const noexcept
{
    if (out_len) {
        *out_len = this->len;
    }
    return reinterpret_cast<char const *>(this + 1);
}

bool
IString::raw_eq(char const *text, usize text_len, u32 hash) const noexcept
{
    usize       data_len;
    char const *data = this->data(&data_len);
    if (this->hash == hash && data_len == text_len) {
        return std::memcmp(data, text, text_len) == 0;
    }
    return false;
}

class IString::Iter {
    IString *curr;

    // This is necessary so we can allow the current node to be invalidated,
    // e.g. we free it during a loop. We wouldn't be able to access the next
    // member in that case.
    IString *next;

public:
    constexpr
    Iter();

    constexpr
    Iter(IString *node);

    constexpr bool
    operator==(Iter other) const noexcept;

    constexpr bool
    operator!=(Iter other) const noexcept;

    IString *
    operator*();

    void
    operator++();
};

constexpr
IString::Iter::Iter()
    : curr{nullptr}
    , next{nullptr}
{}

constexpr
IString::Iter::Iter(IString *node)
    : curr{node}
    , next{node ? node->next : nullptr}
{}

constexpr bool
IString::Iter::operator==(Iter other) const noexcept
{ return this->curr == other.curr; }

constexpr bool
IString::Iter::operator!=(Iter other) const noexcept
{ return !(*this == other); }

IString *
IString::Iter::operator*()
{ return this->curr; }

void
IString::Iter::operator++()
{ *this = Iter{this->next}; }

IString::Iter
begin(IString *node)
{ return IString::Iter{node}; }

IString::Iter
end(IString *node)
{
    static_cast<void>(node);
    return IString::Iter{};
}

class Intern {
    using node_type = IString *;

    // 1-dimensional array of IString linked list heads.
    node_type *data;

    // Counts how many interned strings we have currently.
    usize      used;

    // Counts how many array slots we have.
    usize      cap;

public:
    char const *
    intern(char const *text, usize text_len, usize *out_len);

private:
    void
    rehash(usize new_cap);
};

char const *
Intern::intern(char const *text, usize text_len, usize *out_len)
{
    u32         hash       = IString::make_hash(text, text_len);
    usize const curr_cap   = this->cap;
    usize const head_index = static_cast<usize>(hash) & (curr_cap - 1);

    // Try to find the string in the linked list it was hashed to.
    for (node_type node : this->data[head_index]) {
        if (node->raw_eq(text, text_len, hash)) {
            return node->data(out_len);
        }
    }

    // Use a 0.75 growth factor with only integer math.
    // used + 1 > cap *  0.75
    // used + 1 > cap * (3 / 4)
    // used + 1 > cap *  3 / 4
    if (this->used + 1 > curr_cap * 3 / 4) {
        usize new_cap = curr_cap * 2;
        this->rehash(new_cap ? new_cap : 8);
    }

    node_type &head = this->data[head_index];
    node_type  node = IString::make(head, text, text_len, hash);
    this->used++;
    return node->data(out_len);
}

void
Intern::rehash(usize const new_cap)
{
    usize      old_cap  = this->cap;
    node_type *old_data = this->data;
    node_type *new_data = static_cast<node_type *>(std::calloc(new_cap, sizeof(*new_data)));
    usize      new_used = 0;
    for (usize old_idx = 0; old_idx < old_cap; old_idx++) {
        for (node_type old_node : old_data[old_idx]) {
            // Calculate the new list head index based on the newly grown capacity.
            usize      new_idx  = static_cast<usize>(old_node->hash) & (new_cap - 1);
            node_type &new_node = new_data[new_idx];

            // Chain into the new slot.
            old_node->next = new_node;
            new_node       = old_node;
            new_used++;
        }
    }
    
    this->data = new_data;
    this->used = new_used;
    this->cap  = new_cap;

    // Do you like malloc?
    std::free(old_data);
}
