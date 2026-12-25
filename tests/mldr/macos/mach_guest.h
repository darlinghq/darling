/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the Mach guests: prototypes of the private libSystem's Mach calls and key=0xVALUE output (as probes/mach/e1_traps.c). */
#ifndef MACH_GUEST_H
#define MACH_GUEST_H
typedef unsigned int u32;
typedef int i32;
typedef unsigned long u64;
extern long write(int, const void *, unsigned long);
extern void _exit(int);

u32 mach_task_self(void), mach_thread_self(void), mach_host_self(void), mach_reply_port(void);
i32 mach_port_allocate(u32, u32, u32 *), mach_port_deallocate(u32, u32), mach_port_mod_refs(u32, u32, u32, i32);
i32 mach_port_insert_right(u32, u32, u32, u32), mach_port_construct(u32, const void *, u64, u32 *), mach_port_destruct(u32, u32, i32, u64);
i32 vm_allocate(u32, u64 *, u64, i32), vm_deallocate(u32, u64, u64);

i32 mach_msg(void *, i32, u32, u32, u32, u32, u32);
i32 task_get_special_port(u32, i32, u32 *), task_set_special_port(u32, i32, u32);
void mach_msg_selftest(void);
i32 bootstrap_look_up(u32, const char *, u32 *);
typedef struct { u32 bits, size, remote, local, voucher; i32 id; } hdr_t;
enum { SEND = 1, RCV = 2, SEND_TIMEOUT = 0x10, RCV_TIMEOUT = 0x100 };
enum { RIGHT_RECEIVE = 1, COPY_SEND = 19, MAKE_SEND = 20, MAKE_ONCE = 21 };
#define BITS(remote, local) ((u32)(remote) | ((u32)(local) << 8))

static void out(const char *s)
{
	unsigned long n = 0;
	while (s[n]) n++;
	write(1, s, n);
}
static void outn(const char *name, long v)
{
	char b[96];
	int i = 0, j = 0;
	while (name[j] && i < 60) b[i++] = name[j++];
	b[i++] = '='; b[i++] = '0'; b[i++] = 'x';
	for (int s = 60; s >= 0; s -= 4) b[i++] = "0123456789abcdef"[(v >> s) & 15];
	b[i++] = '\n'; b[i] = 0;
	out(b);
}
#endif
