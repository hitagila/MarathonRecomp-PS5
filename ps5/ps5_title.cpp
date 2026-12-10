// Native-title rule for the PS5 build:
// a title launched from the home screen must never exit. Returning from main
// or calling exit() dies with SIGSYS in libkernel and leaves a crash report,
// so exit, _Exit and _exit are wrapped at link time (-Wl,--wrap=...) and idle
// instead. The player closes the title from the PS button menu.

#include <os/ps5/ps5_paths.h>

#include <cstdio>
#include <unistd.h>

[[noreturn]] static void IdleForever(const char* how, int code)
{
    std::printf("[ps5] %s(%d) requested; a title must not exit, idling until it is closed\n", how, code);
    std::fflush(stdout);

    if (FILE* f = std::fopen(PS5_MARATHON_LOG, "a"))
    {
        std::fprintf(f, "[ps5] %s(%d) requested; idling until the title is closed\n", how, code);
        std::fclose(f);
    }

    for (;;)
        sleep(60);
}

extern "C" [[noreturn]] void __wrap_exit(int code) { IdleForever("exit", code); }
extern "C" [[noreturn]] void __wrap__Exit(int code) { IdleForever("_Exit", code); }
extern "C" [[noreturn]] void __wrap__exit(int code) { IdleForever("_exit", code); }
