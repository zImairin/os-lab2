#include "proclaunch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <time.h>
#endif

static void sleep_ms(unsigned ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec t = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000L};
    while (nanosleep(&t, &t) && errno == EINTR) {}
#endif
}

static int check(const char *name, int ok)
{
    printf("[ %s ] %s\n", ok ? "OK" : "FAIL", name);
    return ok;
}

static int waited(const char *const args[], int expected)
{
    pl_process p;
    int code;
    return pl_start(args, &p) == 0 && pl_wait(&p, &code) == 0 && code == expected;
}

static int polling(const char *self)
{
    const char *args[] = {self, "--child", "42", "1000", NULL};
    pl_process p;
    int code = -1, state = 0, turns = 0, i;
    if (pl_start(args, &p)) return 0;
    for (i = 0; i < 50 && state == 0; ++i) {
        state = pl_poll(&p, &code);
        if (!state) { ++turns; sleep_ms(100); }
    }
    if (!state) (void)pl_wait(&p, &code);
    return state == 1 && code == 42 && turns > 3;
}

int main(int argc, char **argv)
{
    int ok = 1, expected;
    const char *args[5];
    if (argc >= 4 && !strcmp(argv[1], "--child")) {
        sleep_ms((unsigned)atoi(argv[3]));
        return atoi(argv[2]);
    }
    if (argc == 3 && !strcmp(argv[1], "--check-arg"))
        return strcmp(argv[2], "hello \"big\" world\\") != 0;

    ok &= check("background launch and pl_poll", polling(argv[0]));
    args[0] = argv[0]; args[1] = "--child"; args[2] = "7"; args[3] = "300";
    args[4] = NULL;
    ok &= check("pl_wait returns exit code", waited(args, 7));
    args[1] = "--check-arg"; args[2] = "hello \"big\" world\\"; args[3] = NULL;
    ok &= check("quoted argument", waited(args, 0));
    args[0] = "no_such_program"; args[1] = NULL;
    {
        pl_process p;
        ok &= check("missing program", pl_start(args, &p) == -1);
    }
    args[0] = argv[0]; args[1] = "--child"; args[2] = "300"; args[3] = "0";
    args[4] = NULL;
#ifdef _WIN32
    expected = 300;
#else
    expected = 44;
#endif
    ok &= check("exit code 300 or 44", waited(args, expected));
    return ok ? 0 : 1;
}
