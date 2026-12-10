#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>

#include "allocator.cpp"
#include "dynamic.cpp"

struct Occurrence {
    int value;
    int count;
};

static Dynamic<Occurrence>
count_occurrences(Slice<int> input, Allocator allocator)
{
    Dynamic<Occurrence> unique{};
    for (auto const value : input) {
        bool seen = false;

        // Iterate by reference as we need to mutate the array in-place.
        for (auto &saved : unique) {
            if (saved.value == value) {
                saved.count++;
                seen = true;
                break;
            }
        }

        // First time encountering this value?
        if (!seen) {
            unique.append({value, /*count=*/1}, allocator);
        }
    }
    return unique;
}

static void
sort_descending(Slice<Occurrence> &s)
{
    for (usize i = 0; i < s.len; i++) {
        // Assume the current position as the maximum.
        usize max_j = i;

        // Search the unsorted region. After each `i` iteration, the
        // index is known to contain the next-largest value.
        for (usize j = i + 1; j < s.len; j++) {
            if (s[j].count > s[max_j].count) {
                max_j = j;
            }
        }

        if (max_j != i) {
            swap(&s[i], &s[max_j]);
        }
    }
}

void
solve(Slice<int> input, Allocator allocator)
{
    // 1) Count how many times each unique value appears in the input.
    auto unique = count_occurrences(input, allocator);

    // 2) Sort the occurrence data in descending order of count.
    //    I.e. the most common value is in the 0th index.
    sort_descending(unique);

    //--- Part One ---
    // Multipy the three (3) IDs which appear most often.
    // Since the array is sorted in descending order, these items appear
    // at the first 3 indices.
    int product1 = 1;
    for (usize i = 0; i < 3; i++) {
        product1 *= unique[i].value;
    }
    printfln("Part One: product = %i", product1);

    //--- Part Two ---
    // Multiple the three (3) IDs which appear *least* often.
    // These items will appear in the last 3 indices.
    int product2 = 1;
    for (usize i = unique.len - 3; i < unique.len; i++) {
        product2 *= unique[i].value;
    }
    printfln("Part Two: product = %i", product2);

    //--- End ---
    unique.destroy(allocator);
}

static Dynamic<int>
read_file(char const *file_name, usize n_digits, Allocator allocator)
{
    Dynamic<int> ids{};
    std::FILE *file_ptr = std::fopen(file_name, "rb");
    if (!file_ptr) {
        eprintfln("Failed to open file '%s'.", file_name);
        return ids;
    }

    // Puzzle input is just a bunch of `n_digits`-digit integers followed by a
    // line-feed, i.e: \d\d\d\n
    for (;;) {
        usize n_read = 0;
        int   id     = 0;
        char  buffer[8];

        // Add 1 for the newline. We assume the lines only end in LF, not CRLF.
        n_read = fread(buffer, sizeof(buffer[0]), n_digits + 1, file_ptr);
        if (n_read != cast(usize)n_digits + 1) {
            break;
        }

        for (usize i = 0; i < n_digits; i++) {
            id = (id * 10) + (cast(int)buffer[i] - '0');
        }
        ids.append(id, allocator);
    }
    return ids;
}

extern int
main(int argc, char *argv[])
{
    char const *file_name = nullptr;
    usize       n_digits  = 0;
    switch (argc) {
    case 1:
        file_name = "sample.txt";
        n_digits  = 2;
        break;
    case 2:
        file_name = argv[1];
        n_digits  = 3;
        break;
    default:
        eprintfln("Usage: %s [input]", argv[0]);
        return 1;
    }

    Allocator    allocator = global_heap_allocator;
    Dynamic<int> input     = read_file(file_name, n_digits, allocator);
    solve(input, allocator);
    input.destroy(allocator);
    return 0;
}

