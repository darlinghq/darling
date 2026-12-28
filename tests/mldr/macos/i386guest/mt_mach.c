/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 guest for a receive whose buffer goes away: run by tests/mldr/macos/mt_run.sh on a harness that unmaps it between
 * the host receive and the copy. The message carries a send right; the guest then counts the rights it holds. */
typedef unsigned int u32;
extern u32 mach_task_self(void);
extern int mach_port_allocate(u32 task, u32 right, u32 *name);
extern int mach_port_insert_right(u32 task, u32 name, u32 poly, u32 disposition);
extern int mach_port_mod_refs(u32 task, u32 name, u32 right, int delta);
extern int vm_deallocate(u32 task, u32 addr, u32 size);
extern int vm_allocate(u32 task, u32 *addr, u32 size, int flags);
extern int mach_msg(void *msg, u32 option, u32 send_size, u32 rcv_size, u32 rcv_name, u32 timeout, u32 notify);

int main(void) {
	u32 self = mach_task_self(), page = 0, q = 0, r = 0;
	if (vm_allocate(self, &page, 4096, 1) || mach_port_allocate(self, 1, &q) || mach_port_allocate(self, 1, &r)) return 2;
	if (mach_port_insert_right(self, q, q, 20 /* MAKE_SEND */) || mach_port_insert_right(self, r, r, 20)) return 3;
	u32 *m = (u32 *)page;
	m[0] = 0x80000000u | 19; /* complex, COPY_SEND */
	m[1] = 40;
	m[2] = q;
	m[6] = 1; /* one port descriptor */
	m[7] = r;
	m[9] = 19u << 16; /* disposition COPY_SEND, type port */
	if (mach_msg(m, 1 /* SEND */, 40, 0, 0, 0, 0)) return 4;
	if (mach_msg(m, 2 | 0x100 /* RCV with timeout */, 0, 1024, q, 1000, 0) != 0x10004008) return 5; /* MACH_RCV_INVALID_DATA */
	int held = 0;
	while (held < 8 && mach_port_mod_refs(self, r, 0 /* SEND */, -1) == 0) held++;
	if (held != 1) return 20 + held; /* only the right made above */
	/* a result word that cannot be written: KERN_MEMORY_ERROR, and vm_allocate keeps neither the mapping nor the address */
	u32 a = 0, b = 0, next = 0;
	if (vm_allocate(self, &a, 4096, 1)) return 6;
	*(u32 *)a = 0x5a17c10e;
	if (vm_allocate(self, (u32 *)a, 4096, 1) != 10) return 7;
	if (vm_allocate(self, &next, 4096, 1) || next != a + 4096) return 8;
	if (vm_allocate(self, &b, 4096, 1)) return 9;
	*(u32 *)b = 0x5a17c10e;
	if (mach_port_allocate(self, 1, (u32 *)b) != 10) return 10;
	u32 c = 0;
	if (vm_allocate(self, &c, 3 * 4096, 1)) return 11;
	if (vm_deallocate(self, c, 3 * 4096) != 5) return 12; /* KERN_FAILURE: the harness reports it half done */
	return 0;
}
