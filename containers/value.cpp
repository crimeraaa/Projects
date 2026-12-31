#pragma once
#include "config.hpp" // u8
#include "hash.cpp"   // uhash

union  Object;
struct OString;
struct Table;

struct Value {
    enum class Kind : u8 {
        Nil,
        Boolean,
        Number,
        String,
        Table,
    }; // class Kind

    union As {
        Object *object;
        f64     number;
        bool    boolean;
    }; // union As

// Data members
public:
    Kind kind;
    As   as;

// Various constructors
public:
    static constexpr Value
    boolean(bool b) noexcept;

    static constexpr Value
    number(f64 n) noexcept;

// Value access
public:
    constexpr bool
    boolean() const noexcept;

    constexpr f64
    number()  const noexcept;

    constexpr Object *
    object()  const noexcept;

    constexpr OString *
    ostring() const noexcept;

    constexpr Table *
    table()   const noexcept;

// Operators
public:
    constexpr bool
    operator==(Value other) const noexcept;

    constexpr bool
    operator!=(Value other) const noexcept
    { return !(*this == other); }

// Misc. operations
public:
    constexpr uhash
    hash() const noexcept;
}; // struct Value

static constexpr Value
nil{Value::Kind::Nil, {nullptr}};

constexpr Value
Value::boolean(bool b) noexcept
{
    Value v{};
    v.kind       = Kind::Boolean;
    v.as.boolean = b;
    return v;
}

constexpr Value
Value::number(f64 n) noexcept
{
    Value v{};
    v.kind      = Kind::Number;
    v.as.number = n;
    return v;
}

#define VALUE_ENSURE_KIND(k) \
    LULU_ASSERTF(this->kind == k,     \
        "Got Value::Kind(%i)",        \
        static_cast<int>(this->kind))

constexpr bool
Value::boolean() const noexcept
{
    VALUE_ENSURE_KIND(Kind::Boolean);
    return this->as.boolean;
}

constexpr f64
Value::number() const noexcept
{
    VALUE_ENSURE_KIND(Kind::Number);
    return this->as.number;
}

constexpr Object *
Value::object() const noexcept
{
    LULU_ASSERTF(this->kind >= Kind::String,
        "Got non-object Value::Kind(%i)",
        static_cast<int>(this->kind));

    return this->as.object;
}

constexpr bool
Value::operator==(Value other) const noexcept
{
    using K = Value::Kind;
    if (this->kind == other.kind) {
        switch (other.kind) {
        case K::Nil:     return true;
        case K::Boolean: return this->boolean() == other.boolean();
        case K::Number:  return this->number()  == other.number();
        case K::String:
        case K::Table:   return this->object()  == other.object();
        }
        LULU_UNREACHABLE();
    }
    return false;
}

