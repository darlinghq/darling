// For nsfilemanager_replace_item_faults: makes single file system calls of another image fail, or report another
// group, for paths of that test only. The test sets the bits of darlingTestFaultArmed and reads how often each
// hook fired.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

// the bits of darlingTestFaultArmed, and the indexes of darlingTestFaultFired
// (LOCKED_LINK arms all three LOCKED hooks)
enum { LINK, RENAME_TO_HIDDEN, SWAP_BACK, CHOWN, GROUP, LOCKED_LINK, LOCKED_RENAME, LOCKED_SWAP, XATTR, FAULTS };

int darlingTestFaultArmed;
int darlingTestFaultFired[FAULTS];

static int refuses(int fault, const char* path, int error) {
    if (!(darlingTestFaultArmed & (1 << fault)) || strstr(path, "/replace-item-faults.") == NULL) return 0;
    darlingTestFaultFired[fault]++;
    errno = error;
    return 1;
}

// A folder without write permission, which the guest's user may write all the same: no name in it changes.
static int locked(int hook, const char* path) {
    if (!(darlingTestFaultArmed & (1 << LOCKED_LINK)) || strstr(path, "/replace-item-faults.") == NULL ||
        strstr(path, "/locked/") == NULL) return 0;
    darlingTestFaultFired[hook]++;
    errno = EACCES;
    return 1;
}

static int my_linkat(int fromDirectory, const char* from, int toDirectory, const char* to, int flags) {
    return locked(LOCKED_LINK, to) || refuses(LINK, from, EPERM) ? -1 : linkat(fromDirectory, from, toDirectory, to, flags);
}

static int my_rename(const char* from, const char* to) {
    if (locked(LOCKED_RENAME, from) || locked(LOCKED_RENAME, to)) return -1;
    return strstr(to, "/.replaceItem.") != NULL && refuses(RENAME_TO_HIDDEN, to, EIO) ? -1 : rename(from, to);
}

// Only the swap that comes after the refused rename fails: the one that would undo the first.
static int my_renamex_np(const char* from, const char* to, unsigned int flags) {
    if (locked(LOCKED_SWAP, from) || locked(LOCKED_SWAP, to)) return -1;
    return darlingTestFaultFired[RENAME_TO_HIDDEN] > 0 && refuses(SWAP_BACK, from, EIO) ? -1 : renamex_np(from, to, flags);
}

static int my_lchown(const char* path, uid_t owner, gid_t group) {
    return refuses(CHOWN, path, EPERM) ? -1 : lchown(path, owner, group);
}

// The guest's user has no second group to give a file: report one for the original instead.
static int my_lstat(const char* path, struct stat* st) {
    int result = lstat(path, st);
    const char* end = strstr(path, "/group/doc");
    if (result == 0 && (darlingTestFaultArmed & (1 << GROUP)) && strstr(path, "/replace-item-faults.") != NULL &&
        end != NULL && strcmp(end, "/group/doc") == 0) {
        darlingTestFaultFired[GROUP]++;
        st->st_gid++;
    }
    return result;
}

// A volume with no room for an extended attribute.
static int my_setxattr(const char* path, const char* name, const void* value, size_t size, u_int32_t position, int options) {
    return refuses(XATTR, path, ENOSPC) ? -1 : setxattr(path, name, value, size, position, options);
}

#define INTERPOSE(name) { (const void*)my_##name, (const void*)name }
__attribute__((used, section("__DATA,__interpose"))) static const struct {
    const void* replacement;
    const void* replacee;
} interposers[] = { INTERPOSE(linkat), INTERPOSE(rename), INTERPOSE(renamex_np), INTERPOSE(lchown), INTERPOSE(lstat), INTERPOSE(setxattr) };
