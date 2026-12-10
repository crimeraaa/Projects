#include "io.cpp"

static void
solve_part1(String program)
{
    // Repeats indefinitely.
    static String const waypoints = "roygbv"_s;

    usize steps  = 0;
    usize cursor = 0;
    for (char instruction : program) {
        if (instruction == '\r' || instruction == '\n') {
            break;
        }

        // Keep iterating over the waypoints, wrapping around as needed,
        // until we find our desired target. Note that we always check
        // the *next* waypoint, not the current one.
        for (;;) {
            cursor = (cursor + 1) % waypoints.len;
            steps += 1;
            if (waypoints[cursor] == instruction) {
                break;
            }
        }
    }

    printfln("Part One: steps = %zu", steps);
}

extern int
main(int argc, char *argv[])
{
#if 0
    solve("obbvb"_s);
    solve("roygbv"_s);
    solve("vbgyor"_s);
    solve("vvvvvv"_s);
#else
    char const *file_name;
    switch (argc) {
    // case 1:
    //     file_name = "day2-sample.txt";
    //     break;
    case 2:
        file_name = "day2-input.txt";
        break;
    default:
        eprintfln("Usage: %s [file]", argv[0]);
        return 1;
    }

    Allocator allocator = global_heap_allocator;
    String    input     = read_file(file_name, allocator);
    solve_part1(input);
    allocator.free_slice(input);
#endif
    return 0;
}
