#pragma once
#include "config.hpp"
#include "hash.cpp"
#include "value.cpp"
#include "table_ctrl.cpp"

#define OBJECT_HEADER \
    Object *    next; \
    Value::Kind kind; \
    u8          flags \

struct OString {
    OBJECT_HEADER;
    uhash hash;
    usize len;
};

struct Table {
    struct Entry;

    OBJECT_HEADER;
    u8     log2_cap; // Note that zero is reserved to indicate no array.
    usize  used;
    Entry *entries;

public:
    bool
    get(Value key, Value *out = nullptr) const noexcept;

    void
    insert(Value key, Value value);

    bool
    remove(Value key);

public:
    struct Iter;

    Iter
    begin();

    Iter
    end() const noexcept;

// High-level implementation details
private:
    void
    insert_entry(Entry const &entry);

    void
    rehash(u8 new_log2_cap, usize new_cap, usize old_cap);

    usize
    find_mut_index(Value key, Hash hash, bool &is_empty);

    usize
    find_exact_index(Value key, Hash hash, bool &found) const noexcept;

// Low-level implementation details
private:
    Ctrl const *
    ctrls() const noexcept
    {
        // Entries is the end pointer of the control bytes array.
        return reinterpret_cast<Ctrl const *>(this->entries) - this->entry_cap();
    }

    Ctrl *
    ctrls()
    {
        // Defer to const overload.
        return const_cast<Ctrl *>(static_cast<Table const *>(this)->ctrls());
    }

    constexpr usize
    entry_cap() const noexcept
    { return static_cast<usize>(1u) << this->log2_cap; }

    constexpr usize
    entry_mask() const noexcept
    { return this->entry_cap() - 1; }

    constexpr usize
    entry_index(uhash h1) const noexcept
    {
        // The hash is almost always much larger than the actual capacity.
        // So we clamp it to the actual allocated array size to ensure the
        // resulting index is within bounds.
        return static_cast<usize>(h1) & this->entry_mask();
    }

    constexpr usize
    group_cap() const noexcept
    { return this->entry_cap() / Group::CTRLS_PER_GROUP; }

    constexpr usize
    group_mask() const noexcept
    { return this->group_cap() - 1; }

    constexpr usize
    group_number(uhash h1) const noexcept
    { return this->entry_index(h1) / Group::CTRLS_PER_GROUP; }

    constexpr usize
    max_load() const noexcept
    {
        // 0.875 load factor. The assumption is that, since entries are quite large,
        // e.g. 32 bytes, we will never need the full size_t range as it will be
        // impossible to allocate SIZE_MAX / sizeof(Entry) entries.
        //
        // So we assume that multiplying by some small factor will not overflow.
        return this->entry_cap() * 7 / 8;
    }
};

struct Table::Entry {
    Value key;
    Value value;
};

bool
Table::get(Value key, Value *out) const noexcept
{
    if (this->used > 0) {
        bool  ok;
        usize i = this->find_exact_index(key, Hash::make(key.hash()), ok);
        if (ok && out) {
            *out = this->entries[i].value;
        }
        return ok;
    }

    if (out) {
        *out = nil;
    }
    return false;
}

void
Table::insert(Value key, Value value)
{
    Entry entry{key, value};
    this->insert_entry(entry);
}

bool
Table::remove(Value key)
{
    if (this->used == 0) {
        return false;
    }

    bool  found = false;
    usize i     = this->find_exact_index(key, Hash::make(key.hash()), found);
    if (found) {
        Ctrl &ctrl = this->ctrls()[i];
        ASSERTF(!ctrl.is_sentinel(), "Sentinel ctrl[%zu] is immutable", i);
        ctrl.set_meta(Ctrl::Deleted);
        this->used--;
    }
    return found;
}

void
Table::insert_entry(Entry const &entry)
{
    ASSERTLN(entry.key != nil, "Can't hash nil keys");
    ASSERTLN(entry.value != nil, "Use remove() instead to map keys to nil?");

    // +1 for the value to be inserted, and +1 for the sentinel.
    if (this->used + 2 > this->max_load()) {
        // This branch should never be reached on recursive calls from rehash.
        u8 new_log2_cap = this->log2_cap + 1;

        // Minimum log2(cap) such that cap = Group::BYTE_LEN.
        if (new_log2_cap < 4) {
            new_log2_cap = 4;
        }

        usize old_cap = this->entries ? this->entry_cap() : 0;
        usize new_cap = static_cast<usize>(1u) << new_log2_cap;
        this->rehash(new_log2_cap, new_cap, old_cap);
    }

    Hash   hash     = Hash::make(entry.key.hash());
    bool   is_empty = false;
    usize  i        = this->find_mut_index(entry.key, hash, is_empty);
    Entry &dst      = this->entries[i];

    // Otherwise, don't waste time copying the key.
    if (is_empty) {
        Ctrl &ctrl = this->ctrls()[i];
        ASSERTF(!ctrl.is_sentinel(), "Sentinel ctrl[%zu] is immutable", i);
        ctrl.set_meta(hash.h2);
        dst.key = entry.key;
        this->used++;
    }
    dst.value = entry.value;
}

void
Table::rehash(u8 const new_log2_cap, usize const new_cap, usize const old_cap)
{
    Entry *const old_entries = this->entries;

    // If the entries array is null, then don't use ctrls() because it will
    // do pointer arithmetic on a null pointer.
    Ctrl * const old_ctrls = old_entries ? this->ctrls() : nullptr;
    usize  const bytes_len = (sizeof(Ctrl) + sizeof(Entry)) * new_cap;
    Ctrl * const new_ctrls = static_cast<Ctrl *>(std::malloc(bytes_len));
    std::memset(new_ctrls, Ctrl::Empty, sizeof(Ctrl) * (new_cap - 1));
    // Reserve this index for iterators.
    new_ctrls[new_cap - 1].set_meta(Ctrl::Sentinel);

    // Set up header information so that recursive calls refer to the
    // newly allocated entries array.
    this->log2_cap = new_log2_cap;
    this->used     = 0;
    this->entries  = reinterpret_cast<Entry*>(new_ctrls + new_cap);
    std::memset(this->entries, 0, sizeof(Entry) * new_cap);

    // Iterate over all valid slot indexes one group at a time.
    for (usize i = 0; i < old_cap; i += Group::CTRLS_PER_GROUP) {
        Group group{&old_ctrls[i]};

        // Because of our load factor, it should be highly unlikely that
        // any one group is *completely* empty. Thus we don't check for the
        // all-empty pattern, eliminating a branch.
        for (usize bit_index : group.match_full()) {
            this->insert_entry(old_entries[i + bit_index]);
        }
    }
    std::free(old_ctrls);
}

usize
Table::find_exact_index(Value key, Hash hash, bool &found) const noexcept
{
    Entry const *ents         = this->entries;
    Ctrl const * ctrls        = this->ctrls();
    usize        group_number = this->group_number(hash.h1);
    usize const  group_mask   = this->group_mask();
    for (;;) {
        usize ctrl_index = group_number * Group::CTRLS_PER_GROUP;
        Group group{&ctrls[ctrl_index]};
        for (usize bit_index : group.match(hash.h2)) {
            usize entry_index = ctrl_index + bit_index;

            // By the time we reach here, we know that h1 is a match for the
            // hash code. The same can be said for h2. This branch is highly
            // likely.
            if (ents[entry_index].key == key) {
                found = true;
                return entry_index;
            }
        }

        // If there are empty entries in this group, that means we couldn't
        // possibly find this key because it would have probed and inserted
        // into one of these empty keys.
        //
        // We only need to probe to the next group if the current group is
        // full in its entirety. Statistically, with a perfectly distributed
        // hash table, this does not happen with a 0.94 load factor.
        if (group.match_empty()) {
            found = false;
            return 0;
        }

        group_number = (group_number + 1) & group_mask;
    }
    unreachable();
}

// Retrieves the entry index of the key in the table, making many dangerous
// assumptions. If the key is not found, we return the index of the first
// free entry.
usize
Table::find_mut_index(Value key, Hash hash, bool &is_empty)
{
    is_empty = false;
    Ctrl const *ctrls        = this->ctrls();
    usize       group_number = this->group_number(hash.h1);
    usize const group_mask   = this->group_mask();

    // We assume that this loop will always return eventually. This is only
    // possible if and only if the load factor is NOT 1.0, otherwise it is
    // possible that there are no free elements and we will end up in an
    // infinite loop.
    for (;;) {
        usize   ctrl_index = group_number * Group::CTRLS_PER_GROUP;
        Group   group{&ctrls[ctrl_index]};
        BitMask match_h2 = group.match(hash.h2);
        
        // First, try to find the key we're after.
        // If found, we get to iterate over the full keys only.
        if (match_h2) {
            for (usize bit_index : match_h2) {
                usize slot_index = ctrl_index + bit_index;
                if (this->entries[slot_index].key == key) {
                    return slot_index;
                }
            }
        }

        // We didn't find the key, so try to find the first free slot in this
        // group. Remember that we are effectively probing 16 entries at once.
        BitMask match_empty = group.match_empty();
        if (match_empty) {
            // Index of the first free slot in this group.
            usize bit_index  = *match_empty.begin();
            usize slot_index = ctrl_index + bit_index;
            is_empty = true;
            return slot_index;
        }

        // There was no free slot in this group, so move onto the
        // next one. Note that, statistically, with a perfectly distributed
        // hash function and 0.94 load factor, this is highly unlikely.
        group_number = (group_number + 1) & group_mask;
    }
    unreachable();
}

struct Table::Iter {
    Ctrl  const *ctrl;
    Entry const *entry;

public:
    static Iter
    make(Table const &parent, usize index)
    { return Iter{parent.ctrls() + index, parent.entries + index}; }

    constexpr bool
    operator!=(Iter const &other) const noexcept
    { return this->ctrl != other.ctrl; }

    Entry const &
    operator*() const noexcept
    { return *this->entry; }

    void
    operator++()
    {
        do {
            this->ctrl++;
            this->entry++;
        } while (this->ctrl->is_empty_or_deleted());
    }
};

Table::Iter
Table::begin()
{
    if (this->used == 0) {
        return Table::end();
    }

    Iter it = Iter::make(*this, 0);
    if (it.ctrl->is_empty_or_deleted()) {
        ++it;
    }
    return it;
}

Table::Iter
Table::end() const noexcept
{
    if (this->used == 0) {
        return Iter::make(*this, 0);
    }

    usize idx = this->entry_cap() - 1;
    Iter  it  = Iter::make(*this, idx);
    ASSERTF(it.ctrl->is_sentinel(), "Non-sentinel ctrl[%zu]=%i", idx, (int)it.ctrl->byte);
    return it;
}

union Object {
    struct { OBJECT_HEADER; } base;
    OString ostring;
    Table   table;
};

constexpr uhash
Value::hash() const noexcept
{
    using K = Value::Kind;
    switch (this->kind) {
    case K::Nil:     unreachable();
    case K::Boolean: return fnv1_hash(this->boolean());
    case K::Number:  return fnv1_hash(this->number());
    case K::String:  return this->ostring()->hash;
    case K::Table:   return fnv1_hash(this->object());
    }
    unreachable();
}

constexpr OString *
Value::ostring() const noexcept
{
    VALUE_ENSURE_KIND(Kind::String);
    return &this->object()->ostring;
}

constexpr Table *
Value::table() const noexcept
{
    VALUE_ENSURE_KIND(Kind::Table);
    return &this->object()->table;
}
