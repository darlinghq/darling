// SPDX-License-Identifier: GPL-3.0-only
// One message to our own port and back, through mach_msg. Ends with 0 when it arrives unchanged.
typedef unsigned int u;
typedef struct { u bits, size, remote, local, voucher; int id; } head;
extern u mach_task_self_;
extern int mach_port_allocate(u, int, u *), mach_port_insert_right(u, u, u, u), mach_msg(head *, int, u, u, u, u, u), printf(const char *, ...);
int main(void)
{
	u p;
	if (mach_port_allocate(mach_task_self_, 1, &p) || mach_port_insert_right(mach_task_self_, p, p, 20)) return 3;
	struct { head h; int v; } s = { { 19, sizeof s, p, 0, 0, 77 }, 4242 };
	struct { head h; int v; char trailer[64]; } r = { { 0 } };
	int a = mach_msg(&s.h, 1, sizeof s, 0, 0, 0, 0), b = mach_msg(&r.h, 2, 0, sizeof r, p, 0, 0);
	int ok = !a && !b && r.h.id == 77 && r.v == 4242;
	printf("loopback %s\n", ok ? "ok" : "BAD");
	return !ok;
}
