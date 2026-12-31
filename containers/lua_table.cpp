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

public:
    char const *
    bytes() const noexcept
    { return reinterpret_cast<char const *>(this + 1); }
};

struct Entry {
    Value key;
    Value value;
};

struct Table {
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
    rehash(u8 new_log2_cap, usize new_cap, usize old_cap);

    usize
    find_exact_index(Value key, Hash hash, bool &exists) const noexcept;

    usize
    find_mut_index(Value key, Hash hash, bool &exists);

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
}; // struct Table

bool
Table::get(Value key, Value *out) const noexcept
{
    if (this->used == 0) {
        if (out) {
            *out = nil;
        }
        return false;
    }

    bool  exists = false;
    usize index  = this->find_exact_index(key, Hash::make(key.hash()), exists);
    if (out) {
        *out = exists ? this->entries[index].value : nil;
    }
    return exists;
}

bool
Table::remove(Value key)
{
    if (this->used == 0) {
        return false;
    }

    bool  exists = false;
    usize index  = this->find_exact_index(key, Hash::make(key.hash()), exists);
    if (exists) {
        Ctrl &ctrl = this->ctrls()[index];
        LULU_ASSERTF(!ctrl.is_sentinel(), "ctrl[%zu] is immutable", index);
        ctrl.set_meta(Ctrl::Deleted);
        this->used--;
    }
    return exists;
}

void
Table::insert(Value key, Value value)
{
    LULU_ASSERTLN(key != nil, "Can't hash nil keys");
    LULU_ASSERTLN(value != nil, "Use remove() instead to map keys to nil?");

    // +1 for the value to be inserted, and +1 for the sentinel.
    if (this->used + 2 > this->max_load()) {
        // This branch should never be reached on recursive calls from rehash.
        u8 new_log2_cap = this->log2_cap + 1;

        // Minimum log2(cap) such that cap = Group::BYTE_LEN.
        if (new_log2_cap < 4) {
            new_log2_cap = 4;
        }

        // Leaky abstraction: We reserve log2_cap of 0 to indicate no entries,
        // but cap() will return a nonzero value due to the right shift.
        usize old_cap = this->entries ? this->entry_cap() : 0;
        usize new_cap = static_cast<usize>(1u) << new_log2_cap;
        this->rehash(new_log2_cap, new_cap, old_cap);
    }

    Hash   hash   = Hash::make(key.hash());
    bool   exists = false;
    usize  index  = this->find_mut_index(key, hash, exists);
    Entry &entry  = this->entries[index];

    // Update the metadata and entry key *only* if this is the first time
    // we're inserting into it (or it's a tombstone we're overwriting).
    if (!exists) {
        Ctrl &ctrl = this->ctrls()[index];
        LULU_ASSERTF(!ctrl.is_sentinel(), "ctrl[%zu] is immutable", index);
        ctrl.set_hash(hash.h2);
        entry.key = key;
        this->used++;
    }
    entry.value = value;
}

void
Table::rehash(u8 const new_log2_cap, usize const new_cap, usize const old_cap)
{
    Entry *old_entries = this->entries;

    // Leaky abstraction: If the entries array is null, then don't use ctrls()
    // because it will do pointer arithmetic on a null pointer.
    Ctrl *old_ctrls = old_entries ? this->ctrls() : nullptr;
    Ctrl *new_ctrls;
    {
        usize ctrls_size   = sizeof(*old_ctrls)   * new_cap;
        usize entries_size = sizeof(*old_entries) * new_cap;
        usize total_size   = ctrls_size + entries_size;
        new_ctrls = static_cast<Ctrl *>(std::malloc(total_size));

        // The initial state of all control bytes is the empty flag. The very
        // last control byte is reserved for the sentinel flag so that
        // iterators only need to check for it to terminate.
        std::memset(new_ctrls, Ctrl::Empty, ctrls_size);
        new_ctrls[new_cap - 1].set_meta(Ctrl::Sentinel);

        // Set up header information so that recursive calls refer to the
        // newly allocated control bytes and entries arrays.
        this->log2_cap = new_log2_cap;
        this->used     = 0;
        this->entries  = reinterpret_cast<Entry*>(new_ctrls + new_cap);
        std::memset(this->entries, 0, entries_size);
    }

    // Iterate over all valid slot indexes one group at a time.
    for (usize i = 0; i < old_cap; i += Group::CTRLS_PER_GROUP) {
        Group group = Group::make(&old_ctrls[i]);

        // Rehash only full entries, skipping empty ones *and* tombstones.
        //
        // Note: Because of our load factor, it should be highly unlikely that
        // any one group is *completely* empty. Thus we don't check for the
        // all-empty pattern, eliminating a branch.
        for (usize bit_index : group.match_full()) {
            Entry const &entry = old_entries[i + bit_index];
            this->insert(entry.key, entry.value);
        }
    }
    std::free(old_ctrls);
}

// Retrieves the entry index of the key in the table, making many dangerous
// assumptions about the current state of the table.
usize
Table::find_exact_index(Value key, Hash hash, bool &exists) const noexcept
{
    Entry const *ents         = this->entries;
    Ctrl  const *ctrls        = this->ctrls();
    usize        group_number = this->group_number(hash.h1);
    usize const  group_mask   = this->group_mask();

    // We assume that this loop will always return eventually. This is only
    // possible if and only if the load factor is NOT 1.0, otherwise it is
    // possible that there are no free elements and we will end up in an
    // infinite loop.
    for (;;) {
        usize ctrl_index = group_number * Group::CTRLS_PER_GROUP;
        Group group      = Group::make(&ctrls[ctrl_index]);
        for (usize bit_index : group.match(hash.h2)) {
            usize i = ctrl_index + bit_index;
            if (ents[i].key == key) {
                exists = true;
                return i;
            }
        }

        // If this group was *completely* empty then we have nowhere to go.
        // Remember that if the key existed, it would've at least probed to
        // a suitable slot meaning this group would be non-empty.
        //
        // We don't match against deleted entries (tombstones). If we find any
        // tombstones then we would need to keep probing.
        BitMask match_empty = group.match_empty();
        if (!match_empty.is_empty()) {
            exists = false;
            return 0;
        }

        group_number = (group_number + 1) & group_mask;
    }
    LULU_UNREACHABLE();
}

usize
Table::find_mut_index(Value key, Hash hash, bool &exists)
{
    Entry const *ents         = this->entries;
    Ctrl  const *ctrls        = this->ctrls();
    usize        group_number = this->group_number(hash.h1);
    usize const  group_mask   = this->group_mask();

    // We assume the loop always terminates eventually.
    for (;;) {
        usize ctrl_index = group_number * Group::CTRLS_PER_GROUP;
        Group group      = Group::make(&ctrls[ctrl_index]);
        for (usize bit_index : group.match(hash.h2)) {
            usize i = ctrl_index + bit_index;
            if (ents[i].key == key) {
                exists = true;
                return i;
            }
        }

        // We didn't find the key, so try to find the first free slot in this
        // group. Note that we can overwrite deleted entries (tombstones).
        BitMask match_free = group.match_empty_or_deleted();
        if (!match_free.is_empty()) {
            exists = false;
            usize bit_index = *match_free;
            return ctrl_index + bit_index;
        }

        // There was no free slot in this group, so move onto the next one.
        // Note that, statistically, with a perfectly distributed hash function
        // and 0.94 load factor, this is highly unlikely.
        group_number = (group_number + 1) & group_mask;
    }
    LULU_UNREACHABLE();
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
    LULU_ASSERTF(it.ctrl->is_sentinel(), "Non-sentinel ctrl[%zu]=%i", idx, (int)it.ctrl->ctrl);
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
    case K::Nil:     LULU_UNREACHABLE();
    case K::Boolean: return fnv1_hash(this->boolean());
    case K::Number:  return fnv1_hash(this->number());
    case K::String:  return this->ostring()->hash;
    case K::Table:   return fnv1_hash(this->object());
    }
    LULU_UNREACHABLE();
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
