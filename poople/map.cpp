#pragma once

#include "poople.hpp"

template<class K, class V>
class Map;

static u32
hash_bytes(u8 const *s, usize n)
{
    // FNV-1A hash parameters.
    static constexpr u32
    HASH_OFFSET = 0x811c9dc5,
    HASH_PRIME  = 0x01000193;

    u32 h = HASH_PRIME;
    for (usize i = 0; i < n; i++) {
        h = (h ^ cast(u32)s[i]) * HASH_PRIME;
    }
    ASSERTLN(h != 0, "Need hash=0 to mark empty nodes");
    return h;
}

// You must provide a concrete implementation.
template<class T>
u32
hash_value(T value);

template<>
u32
hash_value<Word>(Word value)
{ return hash_bytes(cast(u8 const *)value.data, WORD_LEN); }

template<class K, class V>
class Map {
    struct MKey {
        u32 hash;
        K   data;

        constexpr bool
        operator==(MKey other) const noexcept;
    }; // struct Map_Key

    // Array of keys. The first index is also the base address of the entire
    // allocated array since the values array occurs right after.
    MKey *keys;

    // Array of values. First index thereof is located right after the last key.
    V *   values;

    // How many slots in the array are occupied. They are most likely not
    // contiguous.
    usize used;

    // How many elements were allocated for in the array. This is the total
    // number of slots we can fill before needing reallocation. Note that for
    // quick open addressing, we require this to be a power of 2.
    usize cap;

public:
    void
    clear();

    void
    destroy();

    V const *
    get(K key) const;

    V *
    get_mut(K key);

    V *
    insert(K key);

// Iterator crap
public:
    struct Pair {
        K        key;
        V const &value;
    };

    struct Iter {
        Map & parent;
        usize index;

    public:
        Iter(Map &map, usize index)
            : parent{map}
            , index{index}
        {}

        constexpr bool
        operator!=(Iter other) const noexcept;

        Pair
        operator*();

        void
        operator++();

        void
        operator--();
    }; // struct Iter

    Iter
    begin();

    Iter
    end();

private:
    usize
    find_index(MKey key);

    constexpr usize
    get_byte_count(usize elem_count) const noexcept;

    void
    rehash();
}; // struct Map

template<class K, class V>
void
Map<K, V>::clear()
{
    if (this->cap == 0) {
        return;
    }

    usize n = this->get_byte_count(this->cap);
    std::memset(this->keys, 0, n);
    this->used = 0;
}

template<class K, class V>
void
Map<K, V>::destroy()
{
    std::free(this->keys);
}

template<class K, class V>
V *
Map<K, V>::insert(K key)
{
    // 0.75 growth factor using only integer math.
    usize max_load = this->cap * 3 / 4;
    if (this->used + 1 > max_load) {
        this->rehash();
    }

    MKey  mkey{hash_value(key), key};
    usize i = this->find_index(mkey);
    // Empty slot now (about to be) occupied?
    if (this->keys[i].hash == 0) {
        this->used += 1;
    }
    this->keys[i] = mkey;
    return &this->values[i];
}

template<class K, class V>
V const *
Map<K, V>::get(K key) const
{
    if (this->used == 0) {
        return nullptr;
    }

    MKey  mkey{hash_value(key), key};
    usize i = this->find_index(key);
    return (this->keys[i] == key) ? &this->values[i] : nullptr;
}

template<class K, class V>
V *
Map<K, V>::get_mut(K key)
{
    // This is safe because we call the const function as a mutable instance.
    // So casting away the const-ness does not affect us.
    return cast(V *)this->get(key);
}

template<class K, class V>
usize
Map<K, V>::find_index(MKey key)
{
    MKey const *keys = this->keys;
    usize const wrap = cast(usize)cap - 1;
    usize const hash = cast(usize)key.hash;
    for (usize i = hash & wrap; /* empty */; i = (i + 1) & wrap) {
        MKey const &other_key = keys[i];
        if (other_key.hash == 0 || key == other_key) {
            return i;
        }
    }
    // Unreachable.
    PANICLN("How did you get here?");
    return SIZE_MAX;
}

template<class K, class V>
constexpr bool
Map<K, V>::MKey::operator==(MKey other) const noexcept
{
    // On average, the hashes compare unequal, so it's a faster path than
    // comparing the values (which could be arbitrarily large).
    // Only once the hashes match do we verify the equality of the values.
    return this->hash == other.hash && this->data == other.data;
}

template<class K, class V>
void
Map<K, V>::rehash()
{
    usize old_cap = this->cap;
    usize new_cap = old_cap * 2;
    if (new_cap == 0) {
        new_cap = 8;
    }

    MKey *old_keys   = this->keys;
    V *   old_values = this->values;
    usize new_size   = this->get_byte_count(new_cap);

    // We can't just call realloc because we need to recalculate
    // the hashed indexes.
    // We also can't call calloc because there are 2 possible
    // element sizes.
    this->keys = cast(MKey *)std::malloc(new_size);
    ASSERTLN(this->keys != nullptr, "bruh");

    // Zero-initialize both arrays so we never read garbage data.
    std::memset(this->keys, 0, new_size);
    this->values = cast(V *)(this->keys + new_cap);

    // Subsequent index lookups will now be in terms of the larger
    // table.
    this->cap = new_cap;

    // Rehash old array elements into the new array.
    for (usize old_i = 0; old_i < old_cap; old_i++) {
        MKey  mkey  = old_keys[old_i];
        usize new_i = this->find_index(mkey);
        this->keys[new_i]   = mkey;
        this->values[new_i] = old_values[old_i];
    }

    // Since dict is the base address, the values arrays (guesses)
    // gets freed as well.
    std::free(old_keys);
}

template<class K, class V>
constexpr usize
Map<K, V>::get_byte_count(usize elem_count) const noexcept
{
    // We allocate arrays of MKey, not of K.
    usize keys_size   = sizeof(this->keys[0]) * elem_count;
    usize values_size = sizeof(this->values[0]) * elem_count;

    // Desired element counts are always a power of two, but the element
    // sizes themselves may not be.
    //
    // The naive byte count of the keys array may result in the last byte of the
    // values array being unaligned, so add some tail padding to prevent that.
    usize padding = keys_size & (alignof(V) - 1);
    if (padding != 0) {
        keys_size += (alignof(V) - padding);
    }
    return keys_size + values_size;
}

// Iterator BS
template<class K, class V>
typename Map<K, V>::Iter
Map<K, V>::begin()
{
    Iter it{*this, 0};
    Iter last = this->end();
    if (this->used == 0) {
        return last;
    }
    
    // There's at least one element, so find it.
    while (it.index != last.index && this->keys[it.index].hash == 0) {
        it.index++;
    }
    return it;
}

template<class K, class V>
typename Map<K, V>::Iter
Map<K, V>::end()
{ return {*this, this->cap}; }

template<class K, class V>
typename Map<K, V>::Pair
Map<K, V>::Iter::operator*()
{
    Map & t = this->parent;
    usize i = this->index;
    MKey *k = &t.keys[i];
    ASSERTF(k->hash != 0, "map[%zu] is empty", i);
    return {k->data, t.values[i]};
}

template<class K, class V>
void
Map<K, V>::Iter::operator++()
{
    Map const & t    = this->parent;
    usize const n    = t.cap;
    MKey const *keys = t.keys;
    usize       i    = ++this->index;
    while (i < n && keys[i].hash == 0) {
        i++;
    }
    this->index = i;
}

template<class K, class V>
void
Map<K, V>::Iter::operator--()
{
    MKey const *keys = this->parent.keys;
    usize       i    = this->index;
    while (i > 0 && keys[i - 1].hash == 0) {
        i--;
    }
    this->index = i;
}

template<class K, class V>
constexpr bool
Map<K, V>::Iter::operator!=(Iter other) const noexcept
{ return this->index != other.index; }

