// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers

// SLSDisplayGetPresetCount from SkyLight (no public declaration).
// Observed via clean-room black-box probes (in6-probe6-20261226 p-skylight2,
// in6-probe7-20261226 p-skylight3) on macOS 26 (arm64e shared cache):
// calling with display 0 and 0xdeadbeef returned 0 and left a second-argument
// buffer untouched. Only those non-online display IDs are tested here.
//   clang tests/src/skylight_display_preset_count.c -o skylight-display-preset-count
// Run it with `darling shell`. Exits non-zero on failure.

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlopen SkyLight failed: %s\n", err ? err : "(unknown)");
        return 1;
    }

    dlerror();
    uint32_t (*fn)(uint32_t) = (uint32_t (*)(uint32_t))dlsym(lib, "SLSDisplayGetPresetCount");
    if (!fn) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym SLSDisplayGetPresetCount failed: %s\n", err ? err : "(unknown)");
        dlclose(lib);
        return 1;
    }

    int failures = 0;
    uint32_t r0 = fn(0);
    if (r0 != 0) {
        fprintf(stderr, "FAIL: SLSDisplayGetPresetCount(0) returned %u, expected 0\n", r0);
        failures++;
    }
    uint32_t r1 = fn(0xdeadbeefU);
    if (r1 != 0) {
        fprintf(stderr, "FAIL: SLSDisplayGetPresetCount(0xdeadbeef) returned %u, expected 0\n", r1);
        failures++;
    }

    dlclose(lib);
    if (failures)
        return 1;
    puts("PASS: skylight-display-preset-count");
    return 0;
}
