#include <cstddef> // std::size_t
#include <cstdint> // std::{uint8_t, uint32_t}
#include <cstdlib> // std::{calloc, free, malloc}}

union  Object;
struct OString;
struct Table;

using u8    = std::uint8_t;
using u32   = std::uint32_t;
using usize = std::size_t;

struct Value {
    enum class Kind : u8 {
        Nil,
        Bool,
        Number,
        String,
        Table,
    };

    union As {
        bool    boolean;
        double  number;
        Object *object;
    };

    Kind kind;
    As   as;

public:
    constexpr bool
    operator==(Value other) const noexcept;

    constexpr u32
    hash() const noexcept;

    constexpr OString *
    ostring() const noexcept;

    constexpr Table *
    table() const noexcept;
};

constexpr bool
Value::operator==(Value other) const noexcept
{
    using K = Value::Kind;
    if (this->kind == other.kind) {
        switch (other.kind) {
        case K::Nil:     return true;
        case K::Bool:    return this->as.boolean == other.as.boolean;
        case K::Number:  return this->as.number  == other.as.number;
        case K::String:
        case K::Table:   return this->as.object  == other.as.object;
        }
    }
    return false;
}

#define OBJECT_HEADER \
    Object *next; \
    u8      kind; \
    u8      flags \

struct OString {
    OBJECT_HEADER;
    u32   hash;
    usize len;
};

struct Table {
    struct HKey;
    struct Entry;

    static constexpr Value
    none{};

    OBJECT_HEADER;
    u8     log2_cap;
    usize  used;
    Entry *entries;

public:
    constexpr usize
    cap() const noexcept;

    Value const &
    get(bool &ok, Value key) const;

    void
    insert(Value key, Value value);

private:
    void
    insert_h(Entry const &e);

    Entry const &
    entry(bool &ok, HKey key) const noexcept;

    void
    rehash(u8 log2_new_cap);

    constexpr usize
    mask() const noexcept;

    constexpr usize
    index(HKey key) const noexcept;

    constexpr usize
    probe(HKey key, usize curr_index) const noexcept;
};

struct Table::HKey {
    u32         hash;
    bool        dead;
    Value::Kind kind;
    Value::As   as;

    static constexpr HKey
    from_value(Value key);

    constexpr Value
    into_value() const noexcept;

    constexpr bool
    operator==(HKey other) const noexcept;
};

struct Table::Entry {
    HKey  key;
    Value value;
};

Value const &
Table::get(bool &ok, Value key) const
{
    ok = false;
    if (this->used == 0) {
        return this->none;
    }

    Entry const &e = this->entry(ok, HKey::from_value(key));
    return ok ? e.value : this->none;
}

Table::Entry const &
Table::entry(bool &ok, HKey key) const noexcept
{
    usize curr_probe = 0;
    usize curr_index = this->index(key);
    for (;;) {
        Entry const &e = this->entries[curr_index];

        // Empty entry, meaning this key mapped to nothing.
        if (e.key.hash == 0) {
            return e;
        }
        // Rationale: We know that, when we probe an element during an
        // insertion, the element with the higher probe (i.e. the 'poorer' one)
        // gets to stay in the slot.
        //
        // Thus, if we're looking for an element that exists, then we should
        // never expect to find one with a probe count shorter than our current
        // one. If that happened, there should have been a swap.
        else if (curr_probe > this->probe(e.key, curr_index)) {
            return e;
        } else if (e.key == key) {
            ok = true;
            return e;
        }
        curr_index = (curr_index + 1) & this->mask();
        curr_probe++;
    }

#if defined(_MSC_VER)
    __assume(false);
#elif defined(__GNUC__) || defined(__clang__)
    __builtin_unreachable();
#endif
}

void
Table::insert(Value key, Value value)
{
    Entry e{HKey::from_value(key), value};
    return this->insert_h(e);
}

template<class T>
constexpr static void
swap(T *__restrict a, T *__restrict b)
{
    T tmp = *a;
    *a = *b;
    *b = tmp;
}

void
Table::insert_h(Entry const &entry)
{
    // 0.75 growth factor.
    if (this->used + 1 > this->cap() * 3 / 4) {
        // This branch should never be reached on recursive calls from rehash.
        u8 new_log2_cap = this->log2_cap + 1;

        // (1 << 3) = 8
        if (new_log2_cap < 3) {
            new_log2_cap = 3;
        }
        this->rehash(new_log2_cap);
    }

    usize  curr_probe = 0;
    usize  curr_index = this->index(entry.key);
    Entry  prev       = entry;
    for (;;) {
        Entry &curr = this->entries[curr_index];
        // Hash of 0 indicates an empty slot. Use it!
        if (curr.key.hash == 0) {
            this->used++;
            curr = prev;
            return;
        }

        usize elem_probe = this->probe(curr.key, curr_index);

        // If the element probed less than us, then we swap places with it.
        // We will now find another slot for the evicted element.
        if (elem_probe < curr_probe) {
            // The key can be overwritten in-place?
            if (curr.key.dead) {
                curr = prev;
                return;
            }
            swap(&curr, &prev);
            curr_probe = elem_probe;
        }
        curr_index = (curr_index + 1) & this->mask();
        curr_probe++;
    }
}

void
Table::rehash(u8 new_log2_cap)
{
    usize  old_cap  = this->cap();
    usize  new_cap  = (static_cast<usize>(1u) << new_log2_cap);
    Entry *old_ents = this->entries;

    this->log2_cap = new_log2_cap;
    this->used     = 0;
    this->entries  = static_cast<Entry *>(std::calloc(new_cap, sizeof(Entry)));
    for (usize i = 0; i < old_cap; i++) {
        Entry const &e = old_ents[i];
        // If empty, don't do anything as there's nothing to hash.
        // If dead, don't rehash it so the probes can be shorter.
        if (e.key.hash == 0 || e.key.dead) {
            continue;
        }
        this->insert_h(e);
    }
    std::free(old_ents);
}

constexpr bool
Table::HKey::operator==(HKey other) const noexcept
{ return this->hash == other.hash && this->into_value() == other.into_value(); }

constexpr Table::HKey
Table::HKey::from_value(Value value)
{
    HKey key{};
    key.kind = value.kind;
    key.dead = false;
    key.hash = value.hash();
    key.as   = value.as;
    return key;
}

constexpr Value
Table::HKey::into_value() const noexcept
{ return Value{this->kind, this->as}; }

constexpr usize
Table::cap() const noexcept
{ return static_cast<usize>(1) << this->log2_cap; }

constexpr usize
Table::mask() const noexcept
{ return this->cap() - 1; }

constexpr usize
Table::index(HKey key) const noexcept
{
    // The hash is almost always much larger than the actual capacity.
    // So we clamp it to the actual allocated array size to ensure the
    // resulting index is within bounds.
    return static_cast<usize>(key.hash) & this->mask();
}

constexpr usize
Table::probe(HKey key, usize curr_index) const noexcept
{
    // Get the distance between the curr and desired indexes. Since we use
    // unsigned sizes, we offset the result by the cap to ensure it's still
    // positive.
    usize dist = curr_index + this->cap() - this->index(key);

    // The result from above is almost always too large of an index, clamp it.
    return dist & this->mask();
}

union Object {
    struct { OBJECT_HEADER; };
    OString ostring;
    Table   table;
};

static constexpr u32
hash_bytes(void const *bytes, usize bytes_len) {
    u32         h = 0x811c9dc5;
    char const *s = static_cast<char const *>(bytes);
    for (usize i = 0; i < bytes_len; i++) {
        h = (h * 0x01000193) ^ static_cast<u32>(s[i]);
    }
    return h;
}

template<class T>
static constexpr u32
hash_any(T const &data)
{ return hash_bytes(&data, sizeof(T)); }

constexpr u32
Value::hash() const noexcept
{
    using K = Value::Kind;
    switch (this->kind) {
    case K::Nil:      return 0;
    case K::Bool:     return hash_any(this->as.boolean);
    case K::Number:   return hash_any(this->as.number);
    case K::String:   return this->ostring()->hash;
    case K::Table:    return hash_any(this->as.object);
    }
    return 0;
}


constexpr OString *
Value::ostring() const noexcept
{ return &this->as.object->ostring; }

constexpr Table *
Value::table() const noexcept
{ return &this->as.object->table; }
