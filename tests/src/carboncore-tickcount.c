// Copyright (C) 2026 Lubos Dolezel
//
// TickCount is a CarbonCore function (OSUtils.h) on macOS: an application that links only
// ApplicationServices or only CoreServices, never Carbon, must still resolve it. The count is the
// number of 1/60 s ticks since startup: about 60 per second and monotonic.
//
// Build once with -framework ApplicationServices and once with -framework CoreServices, nothing else
// (-fno-autolink, so that the headers do not link another umbrella implicitly).
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    UInt32 a = TickCount();
    usleep(500000);
    UInt32 b = TickCount();
    UInt32 d = b - a;
    printf("ticks in 0.5 s: %u\n", d);
    if (d < 24 || d > 40) { printf("FAIL: tick rate\n"); return 1; }

    // The symbol comes from CarbonCore, whichever umbrella the program links.
    Dl_info info;
    if (!dladdr((void*) &TickCount, &info) || !info.dli_fname) { printf("FAIL: dladdr\n"); return 1; }
    printf("TickCount image: %s\n", info.dli_fname);
    const char* tail = "CarbonCore.framework/Versions/A/CarbonCore";
    size_t n = 0, t = 0;
    while (info.dli_fname[n]) n++;
    while (tail[t]) t++;
    if (n < t || __builtin_memcmp(info.dli_fname + n - t, tail, t) != 0) { printf("FAIL: not in CarbonCore\n"); return 1; }
    printf("PASS\n");
    return 0;
}
