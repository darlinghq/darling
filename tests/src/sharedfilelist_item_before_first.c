// CFLAGS: -framework CoreServices -framework CoreFoundation
// Observed via clean-room black-box probe (in6-probe8-20261226, p-qt-cs) on macOS 26:
// sym_same=0, val_nonnull=1/1, val_same=1.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlopen CoreServices failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    dlerror();
    LSSharedFileListItemRef *sym1 = (LSSharedFileListItemRef *)dlsym(lib, "kLSSharedFileListItemBeforeFirst");
    if (!sym1) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym kLSSharedFileListItemBeforeFirst failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    dlerror();
    LSSharedFileListItemRef *sym2 = (LSSharedFileListItemRef *)dlsym(lib, "_kLSSharedFileListItemBeforeFirst");
    if (!sym2) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym _kLSSharedFileListItemBeforeFirst failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    dlerror();
    LSSharedFileListItemRef *last = (LSSharedFileListItemRef *)dlsym(lib, "kLSSharedFileListItemLast");
    if (!last) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym kLSSharedFileListItemLast failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    if (sym1 == sym2) {
        fprintf(stderr, "FAIL: expected distinct exported pointer slots (sym_same=0)\n");
        return 1;
    }
    if (*sym1 == NULL || *sym2 == NULL) {
        fprintf(stderr, "FAIL: sentinel value is NULL\n");
        return 1;
    }
    if (*sym1 != *sym2) {
        fprintf(stderr, "FAIL: sentinel value mismatch (*sym1=%p *sym2=%p)\n", (void *)*sym1, (void *)*sym2);
        return 1;
    }
    if (*sym1 == *last) {
        fprintf(stderr, "FAIL: ItemBeforeFirst equals ItemLast\n");
        return 1;
    }
    printf("PASS: sharedfilelist-item-before-first\n");
    return 0;
}
