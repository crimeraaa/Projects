#include "poople.hpp"

#include "map.cpp"

enum class Error {
    None,
    Cannot_Open_File,
    Invalid_Line_Length,
    Invalid_Read,
};

using Dict = Map<Word, int>;

static int
file_error(char const *file_name, char const *action)
{
    int err = errno;
    char const *info = std::strerror(err);
    std::fprintf(stderr, "Failed to %s file '%s' (%s).\n", action, file_name, info);
    return err;
}

static Error
init_valid_words(Dict &d, char const *file_name)
{
    std::FILE *file_ptr = std::fopen(file_name, "rb");
    if (!file_ptr) {
        file_error(file_name, "open");
        return Error::Cannot_Open_File;
    }

    int line = 1;
    for (;;) {
        char buf[BUFSIZ];
        // Assumes that each word is on its own line.
        if (!std::fgets(buf, sizeof(buf), file_ptr)) {
            Error err = Error::None;
            if (!std::feof(file_ptr)) {
                file_error(file_name, "get line from");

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
        } else if (n != WORD_LEN) {
            std::fprintf(stderr, "Invalid length=%zu at line %i.\n", n, line);
            break;
        }
        line++;

        // Insert the key without associating a value with it.
        d.insert(Word{buf, n});
    }

    std::fclose(file_ptr);
    return Error::None;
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
    case Error::None:                break;
    case Error::Cannot_Open_File:
    case Error::Invalid_Line_Length: return 1;
    case Error::Invalid_Read:        return 2;
    }

    for (auto [k, v] : d) {
        std::printf("\"%.*s\": %i\n", cast(int)WORD_LEN, k.data, v);
    }

    d.destroy();
    return 0;
}
