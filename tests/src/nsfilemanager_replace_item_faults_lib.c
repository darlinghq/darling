// For nsfilemanager_replace_item_faults: makes single file system calls of another image fail, for paths of that
// test only. The test sets the bits of darlingTestFaultArmed and reads how often each hook fired.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// the bits of darlingTestFaultArmed, and the indexes of darlingTestFaultFired
enum { LINK, RENAME_TO_HIDDEN, SWAP_BACK, CHOWN };

int darlingTestFaultArmed;
int darlingTestFaultFired[4];

static int refuses(int fault, const char* path, int error) {
    if (!(darlingTestFaultArmed & (1 << fault)) || strstr(path, "/replace-item-faults.") == NULL) return 0;
    darlingTestFaultFired[fault]++;
    errno = error;
    return 1;
}

static int my_linkat(int fromDirectory, const char* from, int toDirectory, const char* to, int flags) {
    return refuses(LINK, from, EPERM) ? -1 : linkat(fromDirectory, from, toDirectory, to, flags);
}

static int my_rename(const char* from, const char* to) {
    return strstr(to, "/.replaceItem.") != NULL && refuses(RENAME_TO_HIDDEN, to, EIO) ? -1 : rename(from, to);
}

// Only the swap that comes after the refused rename fails: the one that would undo the first.
static int my_renamex_np(const char* from, const char* to, unsigned int flags) {
    return darlingTestFaultFired[RENAME_TO_HIDDEN] > 0 && refuses(SWAP_BACK, from, EIO) ? -1 : renamex_np(from, to, flags);
}

static int my_lchown(const char* path, uid_t owner, gid_t group) {
    return refuses(CHOWN, path, EPERM) ? -1 : lchown(path, owner, group);
}

#define INTERPOSE(name) { (const void*)my_##name, (const void*)name }
__attribute__((used, section("__DATA,__interpose"))) static const struct {
    const void* replacement;
    const void* replacee;
} interposers[] = { INTERPOSE(linkat), INTERPOSE(rename), INTERPOSE(renamex_np), INTERPOSE(lchown) };
