// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: __keymgr_global, the keymgr data that programs built against
// older SDKs (GCC's exception runtime) bind from libSystem.
// Quirk (see keymgr.c): the 32-bit slices export it, the 64-bit one does not.
// Evidence: imports of third-party ppc/i386 executables; absent on macOS
// 10.14.4 and 26.7.3 (dlsym/export list).
#include <dlfcn.h>
#include <stdio.h>

// Layout of the node the third slot points to: its size, then the API version.
struct keymgr_info {
    unsigned int size;
    unsigned short major_version;
    unsigned short minor_version;
};

#if defined(__ppc__) || defined(__i386__)
extern void* __keymgr_global[3];
#endif

int main(void)
{
#if defined(__ppc__) || defined(__i386__)
    const struct keymgr_info* info = __keymgr_global[2];
    int ok = info && info->size >= sizeof(*info) && info->major_version != 0
        && dlsym(RTLD_DEFAULT, "__keymgr_global") == (void*)__keymgr_global;
#else
    int ok = dlsym(RTLD_DEFAULT, "__keymgr_global") == NULL;
#endif
    printf("%s: __keymgr_global\n", ok ? "PASS" : "FAIL");
    return !ok;
}
