#define _CRT_SECURE_NO_WARNINGS
#include <cerrno>  // errno
#include <cstring> // std::strerror

#include "allocator.cpp"

static void
read_file_error(char const *file_name, char const *action)
{
    char const *error_msg = std::strerror(errno);
    eprintfln("Failed to %s file '%s'. (%s)", action, file_name, error_msg);
}

// lol
String
read_file(char const *file_name, Allocator allocator)
{
    std::FILE * file_ptr  = std::fopen(file_name, "rb");
    int         n_seek    = 0;
    long        n_tell    = 0;
    usize       n_read    = 0;
    usize       file_size = 0;
    Slice<char> bytes{};

    if (!file_ptr) {
        read_file_error(file_name, "open");
        return bytes.as_const();
    }

    n_seek = std::fseek(file_ptr, 0L, SEEK_END);
    if (n_seek != 0) {
        read_file_error(file_name, "set file position to end of");
        goto cleanup_close_file;
    }

    n_tell = std::ftell(file_ptr);
    if (n_tell == -1L) {
        read_file_error(file_name, "determine file size of");
        goto cleanup_close_file;
    }
    file_size = cast(usize)n_tell;

    std::fseek(file_ptr, 0L, SEEK_SET);
    if (n_seek != 0) {
        read_file_error(file_name, "set file position to beginning of");
        goto cleanup_close_file;
    }

    bytes = allocator.alloc_slice<char>(file_size + 1);
    if (!bytes.data) {
        read_file_error(file_name, "allocate byte buffer for");
        goto cleanup_close_file;
    }

    n_read = std::fread(bytes.data, sizeof(bytes.data[0]), file_size, file_ptr);
    if (n_read != file_size) {
        allocator.free_slice(bytes);
        bytes = {};
        read_file_error(file_name, "read file into byte buffer");
        goto cleanup_close_file;
    }
    bytes[file_size] = 0;

cleanup_close_file:
    std::fclose(file_ptr);
    return bytes.as_const();
}
