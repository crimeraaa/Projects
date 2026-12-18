#include "poople.hpp"

#include "map.cpp"

enum class Error {
    None,
    Cannot_Open_File,
    Invalid_Read,
};

using Dict    = Map<Word, Guess>;
using Visited = Map<Word, int>;

static Error
init_valid_words(Dict &d, char const *file_name)
{
    std::FILE *file_ptr = std::fopen(file_name, "rb");
    if (!file_ptr) {
        char const *info = std::strerror(errno);
        std::fprintf(stderr, "Failed to open file '%s' (%s).\n", file_name, info);
        return Error::Cannot_Open_File;
    }

    for (;;) {
        char buf[BUFSIZ];
        // Assumes that each word is on its own line.
        if (!std::fgets(buf, sizeof(buf), file_ptr)) {
            Error err = Error::None;
            if (!std::feof(file_ptr)) {
                char const *info = std::strerror(errno);
                std::fprintf(stderr,
                    "Failed to get line from file '%s' (%s).\n",
                    file_name, info);

                // No other (portable) information.
                err = Error::Invalid_Read;
            }
            std::fclose(file_ptr);
            return err;
        }

        usize n = std::strcspn(buf, "\r\n");
        // Empty string? E.g. newline as the very last line as in POSIX.
        if (n == 0) {
            break;
        }

        // Insert the key but don't associate a value with it yet.
        d.insert(Word{buf, n});
    }

    std::fclose(file_ptr);
    return Error::None;
}

static void
fill_guesses(Dict &d)
{
    for (usize dict_i = 0; dict_i < d.cap; dict_i++) {
        Word const w = d.keys[dict_i];
        if (!w.hash) {
            continue;
        }

        char buf[WORD_LEN];
        std::memcpy(buf, w.data, WORD_LEN);
        for (usize word_i = 0; word_i < WORD_LEN; word_i++) {
            Guess &curr_guess = d.values[dict_i];
            char   saved      = buf[word_i];

            // Brute-force all possible letters for this slot,
            // marking which ones exist.
            for (usize letter_i = 0; letter_i < ALPHABET_LEN; letter_i++) {
                char c = 'A' + cast(char)letter_i;
                if (c == saved) {
                    continue;
                }

                buf[word_i] = c;
                Guess *next_guess = d.get(Word{buf, WORD_LEN});
                if (!next_guess) {
                    continue;
                }
                curr_guess.at(word_i, letter_i) = next_guess;
            }
            buf[word_i] = saved;
        }
    }
}

static void
traverse_dict_at(Word curr_key, Guess *curr_value, Visited &visited, int depth)
{
    // The pointer is not stable, so it should not be used beyond this point.
    {
        int *visits = visited.insert(curr_key);
        *visits += 1;

        // All keys are associated with the count of 0.
        // On our first traversal, the increment will result in a visits count of 1.
        // Subsequent visits are greater than 1 and indicate we've already processed
        // this key.
        if (*visits > 1) {
            return;
        }
    }

    for (int i = 0; i < depth - 1; i++) {
        std::printf("\t");
    }
    std::printf("\"%.*s\"\n", cast(int)WORD_LEN, curr_key.data);

    for (usize word_i = 0; word_i < WORD_LEN; word_i++) {
        for (int i = 0; i < depth - 1; i++) {
            std::printf("\t");
        }

        std::printf("|- ");
        for (usize n = 0; n < word_i; n++) {
            std::printf("%c", curr_key[n]);
        }

        std::printf("*");
        for (usize n = word_i + 1; n < WORD_LEN; n++) {
            std::printf("%c", curr_key[n]);
        }

        std::printf("\n");
        for (usize letter_i = 0; letter_i < ALPHABET_LEN; letter_i++) {
            Guess *next_value = curr_value->at(word_i, letter_i);
            if (!next_value) {
                continue;
            }

            char buf[WORD_LEN];
            std::memcpy(buf, curr_key.data, WORD_LEN);
            buf[word_i] = 'A' + cast(char)letter_i;

            Word next_word{buf, WORD_LEN};
            traverse_dict_at(next_word, next_value, visited, depth + 1);
        }
    }
}

static void
traverse_dict(Dict &d)
{
    Visited visited{};
    for (usize dict_i = 0; dict_i < d.cap; dict_i++) {
        Word const word = d.keys[dict_i];
        // This slot is empty, so nothing for us to do.
        if (!word.hash) {
            continue;
        }
        printf("[DEBUG] %.4s\n", word.data);
        traverse_dict_at(word, &d.values[dict_i], visited, /*steps=*/1);
    }
}

extern int
main(int argc, char *argv[])
{
    if (argc != 2) {
        std::fprintf(stderr, "Usage: %s <word-list>\n", argv[0]);
        return 1;
    }

    Dict d{};
    switch (init_valid_words(d, argv[1])) {
    case Error::None:             break;
    case Error::Cannot_Open_File: return 1;
    case Error::Invalid_Read:     return 2;
    }

    fill_guesses(d);
    traverse_dict(d);
    d.destroy();
    return 0;
}
