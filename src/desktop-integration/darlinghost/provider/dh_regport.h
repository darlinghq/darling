// SPDX-License-Identifier: GPL-3.0-only
// The provider's check-in port travels as a REGISTERED port (mach_ports_register), because the provider's own bootstrap port is the Mac's:
// VideoToolbox, AppKit and CoreAudio do not work with machsrv there. Registered ports are inherited by every child, so the launcher
// registers only around the spawn of the provider and empties the set at once (also when the spawn failed), and the provider
// clears the registration before its check-in. Our own code never registers anything else and only looks names up at the Mac's bootstrap.
#ifndef DH_REGPORT_H
#define DH_REGPORT_H
#include <mach/mach.h>

static inline void dh_regport_release(mach_port_array_t a, mach_msg_type_number_t n)
{
	for (mach_msg_type_number_t i = 0; a && i < n; i++) if (MACH_PORT_VALID(a[i])) mach_port_deallocate(mach_task_self(), a[i]);
	if (a) vm_deallocate(mach_task_self(), (vm_address_t)a, n * sizeof *a);
}
// The number of usable registered ports of this task (their rights are released again).
static inline int dh_regport_count(void)
{
	mach_port_array_t a = 0; mach_msg_type_number_t n = 0; int c = 0;
	if (mach_ports_lookup(mach_task_self(), &a, &n)) return -1;
	for (mach_msg_type_number_t i = 0; i < n; i++) c += MACH_PORT_VALID(a[i]);
	dh_regport_release(a, n);
	return c;
}
// A process inherits the registered ports of its parent, and a shell's are slot 0 = the Mac's own bootstrap port (a look-up on it reaches launchd), so
// dh-run never passes on what it got (a guest inherited it before this change too): it empties the set at its start and again right after the
// provider's spawn, and ends with an error if that fails. The launcher's set for the provider is the same port in all three slots; the provider
// accepts nothing else.
static inline int dh_regport_triple(mach_port_t p)
{
	mach_port_t t[3] = { p, p, p };
	return mach_ports_register(mach_task_self(), t, 3) ? -1 : 0;
}
// Empties the registered set and checks that it is empty. 0, or -1.
static inline int dh_regport_clear(void)
{
	return mach_ports_register(mach_task_self(), NULL, 0) || dh_regport_count() != 0 ? -1 : 0;
}
// The provider: takes the launcher's triple (one send right to the port in *p), clears the registration and releases every other right. 0, or -1
// (nothing registered, or a set that is not the launcher's triple, for example an inherited one: the registration is left as it was).
static inline int dh_regport_take(mach_port_t *p)
{
	mach_port_array_t a = 0; mach_msg_type_number_t n = 0;
	int ok;
	*p = MACH_PORT_NULL;
	if (mach_ports_lookup(mach_task_self(), &a, &n)) return -1;
	ok = n == 3 && MACH_PORT_VALID(a[0]) && a[0] == a[1] && a[0] == a[2] && a[0] != bootstrap_port; // never the Mac's own: a check-in there reaches launchd
	if (ok) *p = a[0];
	for (mach_msg_type_number_t i = ok ? 1 : 0; i < n; i++) if (MACH_PORT_VALID(a[i])) mach_port_deallocate(mach_task_self(), a[i]);
	if (a) vm_deallocate(mach_task_self(), (vm_address_t)a, n * sizeof *a);
	if (ok && dh_regport_clear()) { mach_port_deallocate(mach_task_self(), *p); *p = MACH_PORT_NULL; ok = 0; } // still registered: children would inherit it
	return ok ? 0 : -1;
}
#endif
