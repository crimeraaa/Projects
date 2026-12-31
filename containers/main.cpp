#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>  // std::{sprintf, printf}
#include <cstdlib> // std::rand()

#include "value.cpp"     // {Value, Value::Kind}
#include "lua_table.cpp" // Table

static char const *
tostring(Value v)
{
    using  K = Value::Kind;

    // Rotate buffers so we can call this multiple times in one go.
    static constexpr usize N = 8;
    static u32  counter = 0;
    static char bufs[N][64];

    char *p = bufs[counter];
    counter = (counter + 1) & (N - 1);

    using std::sprintf;
    switch (v.kind) {
    case K::Nil:     sprintf(p, "nil"); break;
    case K::Boolean: sprintf(p, "%s", v.boolean() ? "true" : "false"); break;
    case K::Number:  sprintf(p, "%.14g", v.number()); break;
    case K::String:  return v.ostring()->bytes();
    case K::Table:   sprintf(p, "object: %p", (void *)v.object()); break;
    }
    return p;
}

extern int
main(void)
{
    Table t{};
    t.kind = Value::Kind::Table;

    int n = 100;
    for (int i = 1; i <= n; i++) {
        auto k = Value::number(f64(i));
        Value v;
        // Key already exists, somehow...
        if (t.get(k, &v)) {
            printf("Key exists, somehow ([%s] = %s)\n", tostring(k), tostring(v));
            return 1;
        }
        v = Value::number(f64(std::rand()));
        t.insert(k, v);
    }

    printf("begin\n");
    int sum = 0;
    for (auto p : t) {
        printf("[%s] = %s\n", tostring(p.key), tostring(p.value));
        sum += (int)p.key.as.number;
    }
    printf("end\nsum=%i, expected=%i)\n", sum, (n * (n + 1)) / 2);

    printf("--------------------\n");
    for (int i = 1; i <= n; i++) {
        auto  k = Value::number(f64(i));
        Value v;
        if (!t.get(k, &v)) {
            printf("Key doesn't exist! ([%s] = %s)\n", tostring(k), tostring(v));
            return 1;
        }
        printf("[%s] = %s\n", tostring(k), tostring(v));
    }

    printf("-----------------\n");
    auto  k = Value::number(69420);
    Value v;
    bool  ok = t.get(k, &v);
    printf("t[%s] = %s (ok=%i)\n", tostring(k), tostring(v), ok);
    return 0;
}
