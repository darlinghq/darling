// SPDX-License-Identifier: GPL-3.0-only
// The privileged look-up of the in-tree libbootstrap.c against a stand-in for the generated stub, so that the server's uid can be
// chosen: a process cannot make the kernel report a uid that is not its own. Linked with libbootstrap.c and nothing else from launchd.
// Usage: machsrv_job_uid host|plain. host: built with DARLING_HOST_XNU; plain: without it (the arm must then be absent).
#include <bootstrap_priv.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static long server_uid;
static mach_port_t made;
kern_return_t vproc_mig_look_up2(mach_port_t j, char *name, mach_port_t *sp, audit_token_t *creds, int pid, unsigned char *inst, uint64_t flags)
{
	(void)j; (void)name; (void)pid; (void)inst; (void)flags;
	mach_port_t t = mach_task_self(), p;
	if (mach_port_allocate(t, MACH_PORT_RIGHT_RECEIVE, &p) || mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND)) return KERN_FAILURE;
	mach_port_mod_refs(t, p, MACH_PORT_RIGHT_RECEIVE, -1); // a send right is left: what a reply carries
	*sp = made = p;
	memset(creds, 0, sizeof *creds);
	creds->val[1] = (unsigned)server_uid;
	return 0;
}

static int bad;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) bad = 1; }

// flags and the uid the stand-in reports; expect_kr 0 or BOOTSTRAP_NOT_PRIVILEGED
static void run(const char *what, long uid, uint64_t flags, kern_return_t expect)
{
	mach_port_t sp = MACH_PORT_NULL, t = mach_task_self();
	mach_port_type_t ty;
	uuid_t inst;
	server_uid = uid;
	kern_return_t kr = bootstrap_look_up3(MACH_PORT_NULL, "x", &sp, 0, inst, flags);
	int gone = mach_port_type(t, made, &ty) == KERN_INVALID_NAME;
	char w[160];
	snprintf(w, sizeof w, "%s: kr %d, want %d", what, kr, expect);
	check(kr == expect, w);
	if (expect) { // refused: the send right is released and the caller's copy is null
		snprintf(w, sizeof w, "%s: right released and *sp null", what);
		check(gone && sp == MACH_PORT_NULL, w);
	} else {
		snprintf(w, sizeof w, "%s: right kept", what);
		check(!gone && sp == made, w);
		mach_port_deallocate(t, sp);
	}
}

int main(int argc, char **argv)
{
	if (argc != 2) return 2;
	int host = !strcmp(argv[1], "host");
	char me[1024], full[1024];
	uint32_t n = sizeof me;
	Dl_info di;
	_NSGetExecutablePath(me, &n);
	check(dladdr((void *)bootstrap_look_up3, &di) && realpath(me, full) && !strcmp(realpath(di.dli_fname, NULL), full), "bootstrap_look_up3 is the one linked into this binary, not the host's");
	void *hostfn = dlsym(RTLD_NEXT, "bootstrap_look_up3");
	check(hostfn && hostfn != (void *)bootstrap_look_up3, "the host's own bootstrap_look_up3 is a different function");
	long me_uid = geteuid(), other = me_uid + 1;
	run("uid 0", 0, BOOTSTRAP_PRIVILEGED_SERVER, 0);
	run("own uid", me_uid, BOOTSTRAP_PRIVILEGED_SERVER, host ? 0 : BOOTSTRAP_NOT_PRIVILEGED);
	run("other uid", other, BOOTSTRAP_PRIVILEGED_SERVER, BOOTSTRAP_NOT_PRIVILEGED);
	run("uid 1 if not ours", me_uid == 1 ? 2 : 1, BOOTSTRAP_PRIVILEGED_SERVER, BOOTSTRAP_NOT_PRIVILEGED);
	run("other uid, not a privileged look-up", other, 0, 0);
	return bad;
}
