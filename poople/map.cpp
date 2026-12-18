#pragma once

#include "poople.hpp"

// Tracks all the words that exist.
template<class Key, class Value>
struct Map {
    // Array of keys. The first index is also the base address of the entire
    // allocated array since the values array occurs right after.
    Key *  keys;

    // Array of values. First index thereof is located right after the last key.
    Value *values;

    // How many slots in the array are occupied. They are most likely not
    // contiguous.
    usize  used;

    // How many elements were allocated for in the array. This is the total
    // number of slots we can fill before needing reallocation. Note that for
    // quick open addressing, we require this to be a power of 2.
    usize  cap;

    void
    clear();

    void
    destroy()
    { std::free(this->keys); }

    Value *
    get(Key key);

    Value *
    insert(Key const &key);

private:
    // 0.75 growth factor using only integer math.
    usize
    cap_growth_factor() const noexcept
    { return this->cap * 3 / 4; }

    static usize
    find_slot(Key const *keys, usize cap, Key key);

    void
    rehash();
};

template<class Key, class Value>
void
Map<Key, Value>::clear()
{
    if (this->cap == 0) {
        return;
    }

    // May require tail padding to ensure the first byte of the
    // values array is appropriately aligned.
    usize keys_size = sizeof(Key) * this->cap;
    usize padding   = keys_size & (alignof(Value) - 1);
    if (padding != 0) {
        keys_size += (alignof(Value) - padding);
    }

    usize values_size = sizeof(Value) * this->cap;
    std::memset(this->keys, 0, keys_size + values_size);
    this->used = 0;
}

template<class Key, class Value>
Value *
Map<Key, Value>::insert(Key const &key)
{
    if (this->used + 1 > this->cap_growth_factor()) {
        this->rehash();
    }

    usize i = this->find_slot(this->keys, this->cap, key);
    // Empty slot now (about to be) occupied?
    if (this->keys[i].hash == 0) {
        this->used += 1;
    }
    this->keys[i] = key;
    return &this->values[i];
}

template<class Key, class Value>
Value *
Map<Key, Value>::get(Key key)
{
    if (this->used == 0) {
        return nullptr;
    }

    usize i = this->find_slot(this->keys, this->cap, key);
    return (this->keys[i] == key) ? &this->values[i] : nullptr;
}


template<class Key, class Value>
usize
Map<Key, Value>::find_slot(Key const *keys, usize cap, Key word)
{
    usize wrap = cast(usize)cap - 1;
    usize hash = cast(usize)word.hash;
    for (usize i = hash & wrap; /* empty */; i = (i + 1) & wrap) {
        Key key = keys[i];
        if (key.hash == 0 || key == word) {
            return i;
        }
    }
    // Unreachable.
    PANICLN("How did you get here?");
    return SIZE_MAX;
}

template<class Key, class Value>
void
Map<Key, Value>::rehash()
{
    usize old_cap = this->cap;
    usize new_cap = old_cap * 2;
    if (new_cap == 0) {
        new_cap = 8;
    }

    Key *  old_keys   = this->keys;
    Value *old_values = this->values;
    Key *  new_keys;
    Value *new_values;

    // May have tail padding to ensure the first byte of the values array
    // is suitably aligned.
    usize new_keys_size = sizeof(Key) * new_cap;
    usize padding       = new_keys_size & (alignof(Value) - 1);
    if (padding != 0) {
        new_keys_size += (alignof(Value) - padding);
    }

    usize new_vals_size = sizeof(Value) * new_cap;
    new_keys = cast(Key *)std::malloc(new_keys_size + new_vals_size);
    ASSERTLN(new_keys != nullptr, "bruh");
    std::memset(new_keys, 0, new_keys_size);

    new_values = cast(Value *)(new_keys + new_cap);
    std::memset(new_values, 0, new_vals_size);

    // Rehash old array elements into the new array.
    for (usize old_i = 0; old_i < old_cap; old_i++) {
        Key   key         = old_keys[old_i];
        usize new_i       = this->find_slot(new_keys, new_cap, key);
        new_keys[new_i]   = key;
        new_values[new_i] = old_values[old_i];
    }

    // Since dict is the base address, the values arrays (guesses)
    // gets freed as well.
    std::free(old_keys);
    this->keys   = new_keys;
    this->values = new_values;
    this->cap    = new_cap;
}

