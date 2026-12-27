// SPDX-License-Identifier: GPL-3.0-only
// Single-threaded guests (ppc, i386, x86_64): the locks of libsystem_lock.c are arm64 asm and these guests run one thread,
// so the lock calls that the shared glue and malloc make do nothing. The MT plan replaces this with the upstream libs.
// Compiled only into the non-arm64 guest libSystems, never into the arm64 one.
void libsystem_lock(volatile unsigned *w) { (void)w; }
void libsystem_unlock(volatile unsigned *w) { (void)w; }
void libsystem_wait_word(volatile unsigned *w, unsigned expect) { (void)w; (void)expect; }
void libsystem_wake_word(volatile unsigned *w, int all) { (void)w; (void)all; }

// The id the FILE locks store for the calling thread: there is only one.
int libsystem_thread_id(void) { return 1; }

// The guest page size, a fact of the guest arch (arm64 keeps its own 16 KiB definition in libsystem_mach.c).
unsigned long vm_page_size = 4096;

// vchroot needs the arm64 libsystem.s open/stat stubs, so these guests have none: a path is never remapped.
int vchroot_active(void) { return 0; }
int vchroot_unexpand(const char *host, char *out, unsigned long cap) { (void)host; (void)out; (void)cap; return -1; }
