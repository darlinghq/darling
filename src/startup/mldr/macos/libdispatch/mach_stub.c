/* SPDX-License-Identifier: GPL-3.0-only */
/* Clean-room stubs for the 16 intra-libdispatch symbols normally provided by uncompiled
 * src/mach.c (HAVE_MACH=1, DISPATCH_ALLOCATOR=0). The 7 Mach-API calls formerly stubbed
 * here now come from private libSystem.B.dylib. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* --- 16 stubs for uncompiled src/mach.c --- */
void _dispatch_mach_activate(void *dm) { (void)dm; }
void _dispatch_mach_barrier_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
size_t _dispatch_mach_debug(void *dm, char *buf, size_t bufsiz) { (void)dm; if (buf && bufsiz) buf[0] = '\0'; return 0; }
/* Bring-up no-ops: src/mach.c is uncompiled, so mach/mach_msg objects are never created. */
void _dispatch_mach_dispose(void *dm, bool *allow_free) { (void)dm; (void)allow_free; }
void _dispatch_mach_invoke(void *dm, void *dic, uint32_t flags) { (void)dm; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_ipc_handoff_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_merge_msg(void *du, uint32_t flags, void *msg, uint32_t msgsz, unsigned long msg_pp, unsigned long ovr_pp) { (void)du; (void)flags; (void)msg; (void)msgsz; (void)msg_pp; (void)ovr_pp; __builtin_trap(); }
void _dispatch_mach_msg_async_reply_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
size_t _dispatch_mach_msg_debug(void *dmsg, char *buf, size_t bufsiz) { (void)dmsg; if (buf && bufsiz) buf[0] = '\0'; return 0; }
/* Bring-up no-op: src/mach.c is uncompiled, so mach_msg objects are never created. */
void _dispatch_mach_msg_dispose(void *dmsg, bool *allow_free) { (void)dmsg; (void)allow_free; }
void _dispatch_mach_msg_invoke(void *dmsg, void *dic, uint32_t flags) { (void)dmsg; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_notification_merge_evt(void *du, uint32_t flags, uintptr_t data, unsigned long pp) { (void)du; (void)flags; (void)data; (void)pp; }
void _dispatch_mach_reply_merge_msg(void *du, uint32_t flags, void *msg, uint32_t msgsz, unsigned long msg_pp, unsigned long ovr_pp) { (void)du; (void)flags; (void)msg; (void)msgsz; (void)msg_pp; (void)ovr_pp; __builtin_trap(); }
void _dispatch_mach_send_barrier_drain_invoke(void *dc, void *dic, uint32_t flags) { (void)dc; (void)dic; (void)flags; __builtin_trap(); }
void _dispatch_mach_wakeup(void *dm, uint32_t qos, uint32_t flags) { (void)dm; (void)qos; (void)flags; }
void _dispatch_xpc_sigterm_merge_evt(void *du, uint32_t flags, uintptr_t data, unsigned long pp) { (void)du; (void)flags; (void)data; (void)pp; }
