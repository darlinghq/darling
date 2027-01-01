// SPDX-License-Identifier: GPL-3.0-only
// dh-run: hosts the machsrv library (the seed_service.c pattern), declares the provider's service name, spawns dh-provider, proves it
// is the one that checked in (audit pid of its PING reply == the pid we spawned), then runs a guest with its pidversion in the env.
//
// Usage: dh-run [--allowlist FILE] [--test [--driver CMD [ARG...] --]] [--test-mem-cap N] [--test-conn-mem-cap N] [--offscreen]
//               --provider PATH -- LAUNCH_ARGV...
//   Options come first, in any order. --driver takes every argument up to the first lone "--" (so the driver list ends with a "--"
//   of its own), needs --test, and may appear once. The caps need --test and are passed to the provider, which validates them.
//   --allowlist FILE is machsrv_allow_load (names the guest may look up in the real launchd; see machsrv/allowlist.txt).
//   --provider PATH names the dh-provider binary. The lone "--" after it starts LAUNCH_ARGV, the guest command (normally
//   `launch --root R dyld R/app/guest`), run as machsrv's child with the service port as its bootstrap port.
//   Bad usage: exit 2.
// Environment given to the driver and the guest: first every DH_PROVIDER_* and GUEST_DH_PROVIDER_* variable is removed (launch turns
//   GUEST_X into X and keeps environ order, so an inherited copy would win), then DH_PROVIDER_PIDVERSION=<decimal audit pidversion
//   of the provider> is set; with --test also DH_PROVIDER_SERVICE=org.darlinghq.host.test and DH_PROVIDER_MODE=test. Without --test
//   the last two are absent. `launch` forwards non-DYLD_ variables unchanged.
// Steps: 1 machsrv_init + declare (org.darlinghq.host, or .test), 2 pump thread running machsrv_step, 3 spawn the provider and wait
//   for MS_CHECKED_IN, 4 raw lookup + PING with MACH_RCV_TRAILER_AUDIT, 5 (--test --driver) spawn the driver suspended, TEST_DRIVER,
//   PING (same queue, so the reply proves the naming was processed), SIGCONT, 6 spawn the guest, 7 serve until it exits, then SIGTERM
//   (SIGKILL after 2 s) the provider and driver and exit with the guest's status (128 + signal). SIGTERM/SIGINT/SIGHUP to dh-run do the
//   same teardown (guest, then provider and driver) and exit 128 + the signal.
// The provider and the driver are spawned with posix_spawn here, not machsrv_spawn, because machsrv_spawn takes no spawn attributes
//   (we need POSIX_SPAWN_SETPGROUP: each gets its own process group and teardown signals the whole group, so a script driver's
//   children die too; the driver is also START_SUSPENDED). The bootstrap port is set the same way (posix_spawnattr_setspecialport_np).
//   The guest is spawned by machsrv_spawn and stays in dh-run's process group (launch.c never calls setpgid), so it is signalled by pid.
// If the provider exits while the guest runs, everything is torn down and dh-run exits 6 ("provider exited"), so the freed name cannot
//   be registered by the guest or the driver.
// Exit codes: 2 usage, 3 setup or spawn failure, 4 provider never checked in / no PING reply, 5 audit pid mismatch (squatter),
//   6 provider exited early, 128+sig after SIGTERM/SIGINT/SIGHUP, else the guest's status: guest codes 2-6 collide with these.
// Host arch independent: no arm64 constants.
#include "dh_bootstrap_raw.h"
#include "dh_regport.h"
#include "dh_proto.h"
#include "machsrv.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static struct machsrv S;
static volatile int stop_pump;
static volatile sig_atomic_t got_sig; // set by the handler (async-safe); everything else happens in the main loop
static void on_sig(int s) { got_sig = s; }

static void *pump(void *a) { while (!stop_pump) machsrv_step(&S, 20); return a; }

static int usage(const char *why)
{
	fprintf(stderr, "dh-run: %s\nusage: dh-run [--test [--driver CMD [ARG...] --]] [--test-mem-cap N] [--test-conn-mem-cap N] [--offscreen] [--no-activate] [--app-name NAME] --provider PATH -- LAUNCH_ARGV...\n", why);
	return 2;
}

static int checked_in(const char *name)
{
	for (int i = 0; i < S.ntable; i++)
		if (!strcmp(S.table[i].name, name)) return *(volatile enum machsrv_kind *)&S.table[i].kind == MS_CHECKED_IN;
	return 0;
}

// The last line, after every process is reaped: written only if stderr takes it at once (a line of at most PIPE_BUF bytes to a pipe with room for it
// does not block), so a full stderr cannot hold dh-run back from its end.
static void say_last(const char *m)
{
	struct pollfd p = { .fd = 2, .events = POLLOUT };
	if (poll(&p, 1, 0) == 1 && (p.revents & POLLOUT)) { ssize_t w = write(2, m, strlen(m)); (void)w; }
}

// A send that times out hands its rights back in the header: the copied service right and, for a request, the unsent reply right.
static void drop_unsent(const mach_msg_header_t *h)
{
	if (MACH_PORT_VALID(h->msgh_remote_port)) mach_port_deallocate(mach_task_self(), h->msgh_remote_port);
	if (MACH_PORT_VALID(h->msgh_local_port)) mach_port_deallocate(mach_task_self(), h->msgh_local_port);
}

// PING the service; reply audit pid/pidversion out. 0 ok, else -1 (no reply or malformed).
static int ping(mach_port_t svc, int32_t *pid, uint32_t *pv)
{
	mach_port_t rp;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp)) return -1;
	dh_msg_ping q = { 0 };
	q.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	q.h.msgh_size = sizeof q; q.h.msgh_remote_port = svc; q.h.msgh_local_port = rp; q.h.msgh_id = DH_MSG_PING;
	union { mach_msg_header_t h; char b[sizeof(dh_msg_ping_reply) + 128]; } r;
	kern_return_t kr = mach_msg(&q.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof q, 0, 0, 3000, 0);
	if (kr == MACH_SEND_TIMED_OUT) drop_unsent(&q.h);
	if (!kr) kr = mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof r, rp, 3000, 0);
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	if (kr) { fprintf(stderr, "dh-run: PING failed kr=%x\n", kr); return -1; }
	if (r.h.msgh_id != DH_MSG_PING_REPLY || r.h.msgh_size != sizeof(dh_msg_ping_reply)) { mach_msg_destroy(&r.h); return -1; }
	const mach_msg_audit_trailer_t *t = (const void *)(r.b + r.h.msgh_size); // round4(24) == 24
	if (t->msgh_trailer_type != MACH_MSG_TRAILER_FORMAT_0 || t->msgh_trailer_size < sizeof *t) return -1;
	*pid = (int32_t)t->msgh_audit.val[5]; *pv = t->msgh_audit.val[7];
	return 0;
}

static int send_driver(mach_port_t svc, pid_t d)
{
	dh_msg_test_driver m = { 0 };
	m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	m.h.msgh_size = sizeof m; m.h.msgh_remote_port = svc; m.h.msgh_id = DH_MSG_TEST_DRIVER;
	m.body.driver_pid = (uint32_t)d;
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, 0, 3000, 0);
	if (kr == MACH_SEND_TIMED_OUT) drop_unsent(&m.h);
	return kr;
}

// Replaces environ by a copy without any DH_PROVIDER_* / GUEST_DH_PROVIDER_* entry (names of any length), plus the NULL-terminated
// "NAME=value" strings in extra. machsrv_spawn and posix_spawn both pass environ on. The old array is leaked (dh-run is short-lived).
static int rebuild_env(char *const extra[])
{
	size_t n = 0, k = 0;
	while (environ[n]) n++;
	for (size_t i = 0; extra && extra[i]; i++) n++;
	char **v = calloc(n + 1, sizeof *v);
	if (!v) return -1;
	for (char **e = environ; *e; e++)
		if (strncmp(*e, "DH_PROVIDER_", 12) && strncmp(*e, "GUEST_DH_PROVIDER_", 18)) v[k++] = *e;
	for (size_t i = 0; extra && extra[i]; i++) v[k++] = extra[i];
	environ = v;
	return 0;
}

// What the provider gets of dh-run's environment: a fixed PATH and these names, nothing else (no DYLD_*, no DH_*, nothing a guest or a caller
// controls). It has the Mac's bootstrap port now, so nothing may steer what it loads or which service name it uses.
static const char *const provider_env_names[] = { "HOME", "USER", "LOGNAME", "TMPDIR", "LANG", "LC_ALL", "LC_CTYPE", "__CF_USER_TEXT_ENCODING", 0 };
// home and tmp: the account's home and the user temporary folder (NULL: none), fetched by main before its first thread or fork and handed down, so
// that the code that starts the provider calls neither getpwuid nor confstr (a later host is a fork without exec).
static char **provider_env(const char *home, const char *tmp)
{
	size_t k = 0;
	char **v = calloc(sizeof provider_env_names / sizeof *provider_env_names + 1, sizeof *v);
	if (!v) return NULL;
	v[k++] = "PATH=/usr/bin:/bin:/usr/sbin:/sbin";
	for (const char *const *n = provider_env_names; *n; n++) {
		const char *val;
		if (!strcmp(*n, "HOME")) val = home; // not the caller's: it steers the preferences and plug-ins of Apple's frameworks
		else if (!strcmp(*n, "TMPDIR")) val = tmp;
		else val = getenv(*n); // the first entry of that name, when the caller passed several
		if (val && *val && asprintf(&v[k], "%s=%s", *n, val) >= 0) k++;
	}
	return v;
}
static void provider_env_free(char **v) { for (size_t i = 1; v && v[i]; i++) free(v[i]); free(v); }

// addchdir_np is deprecated from macOS 26 for addchdir, which older systems lack.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
// Own process group; suspended only when asked. The guest and the driver get machsrv as their bootstrap port. The provider (as_provider)
// keeps the Mac's own bootstrap port, which VideoToolbox, AppKit and CoreAudio need, and gets machsrv's port as a registered triple instead,
// for the spawn only: every child would inherit it. Returns 0, -1 (not spawned) or -2 (spawned, but the registered set could not be emptied).
static int spawn_grp(char *const argv[], pid_t *pid, int suspended, int as_provider, const char *home, const char *tmp)
{
	posix_spawnattr_t at;
	if (posix_spawnattr_init(&at)) return -1;
	int rc = 0;
	if (!as_provider) rc = posix_spawnattr_setspecialport_np(&at, S.service, TASK_BOOTSTRAP_PORT);
	if (!rc) rc = posix_spawnattr_setflags(&at, POSIX_SPAWN_SETPGROUP | (suspended ? POSIX_SPAWN_START_SUSPENDED : 0));
	char **penv = as_provider ? provider_env(home, tmp) : environ;
	posix_spawn_file_actions_t fa, *fap = NULL;
	if (!penv) rc = -1;
	if (!rc && as_provider) { // only 0, 1 and 2 are inherited, stdin is /dev/null, and the working directory is /: no descriptor or relative path of the caller reaches it
		fap = &fa;
		if (posix_spawn_file_actions_init(&fa)) rc = -1, fap = NULL;
		else {
			rc = posix_spawn_file_actions_addinherit_np(&fa, 1) || posix_spawn_file_actions_addinherit_np(&fa, 2)
			  || posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0) || posix_spawn_file_actions_addchdir_np(&fa, "/")
			  || posix_spawnattr_setflags(&at, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_CLOEXEC_DEFAULT);
		}
	}
	if (!rc && as_provider) rc = dh_regport_triple(S.service); // last, so that nothing but the spawn itself runs while the triple is registered
	if (!rc) rc = posix_spawn(pid, argv[0], fap, &at, argv, penv);
	if (fap) posix_spawn_file_actions_destroy(fap);
	if (as_provider) provider_env_free(penv);
	posix_spawnattr_destroy(&at);
	if (as_provider && dh_regport_clear()) return rc ? -1 : -2; // on every path, before anything else is started
	return rc ? -1 : 0;
}

// grp: p leads its own group, signal all of it. Waits up to 2 s for the leader and the group to vanish, then SIGKILL.
static void reap(pid_t p, int grp)
{
	if (p <= 0) return;
	pid_t t = grp ? -p : p;
	kill(t, SIGTERM); kill(t, SIGCONT); // a still-suspended child gets the TERM only once resumed
	for (int i = 0; i < 40; i++) { waitpid(p, NULL, WNOHANG); if (kill(t, 0) < 0 && errno == ESRCH) return; usleep(50000); }
	kill(t, SIGKILL); waitpid(p, NULL, 0);
}

// As in the provider: an empty handler, never SIG_IGN, so the guest and the provider start with the default SIGPIPE (a handler resets on exec).
// Without it a dead reader of our stderr would end us before the teardown.
static void on_sigpipe(int s) { (void)s; }

int main(int argc, char **argv)
{
	{ struct sigaction pa = { .sa_handler = on_sigpipe, .sa_flags = SA_RESTART }; sigemptyset(&pa.sa_mask); sigaction(SIGPIPE, &pa, 0); }
	int test = 0, i = 1, ndrv = 0;
	char tmpbuf[1024], homebuf[1024]; const char *home = NULL, *tmp = NULL; // once, before any thread or fork
	{ struct passwd *pw = getpwuid(getuid()); if (pw && pw->pw_dir && strlen(pw->pw_dir) < sizeof homebuf) { strcpy(homebuf, pw->pw_dir); home = homebuf; } }
	{ size_t l = confstr(_CS_DARWIN_USER_TEMP_DIR, tmpbuf, sizeof tmpbuf); if (l > 0 && l <= sizeof tmpbuf) tmp = tmpbuf; }
	for (int fd = 0; fd < 3; fd++) if (fcntl(fd, F_GETFD) == -1 && open("/dev/null", fd ? O_WRONLY : O_RDONLY) != fd) return 3; // a closed 0, 1 or 2 would fail the spawn, and a later open would become one
	char **drv = 0, *allow = 0, *prov = 0, *mem = 0, *conn = 0, *offscreen = 0, *noact = 0, *aname = 0;
	for (; i < argc; i++) {
		if (!strcmp(argv[i], "--test")) test = 1;
		else if (!strcmp(argv[i], "--allowlist") && i + 1 < argc && !allow) allow = argv[++i];
		else if (!strcmp(argv[i], "--offscreen")) offscreen = argv[i];
		else if (!strcmp(argv[i], "--no-activate")) noact = argv[i];
		else if (!strcmp(argv[i], "--app-name") && i + 1 < argc && !aname) aname = argv[++i]; // for the menu bar: from who starts the guest, never from the guest
		else if (!strcmp(argv[i], "--test-mem-cap") && i + 1 < argc) mem = argv[++i];
		else if (!strcmp(argv[i], "--test-conn-mem-cap") && i + 1 < argc) conn = argv[++i];
		else if (!strcmp(argv[i], "--provider") && i + 1 < argc && !prov) prov = argv[++i];
		else if (!strcmp(argv[i], "--driver") && !drv) {
			drv = argv + ++i;
			while (i < argc && strcmp(argv[i], "--")) { i++; ndrv++; }
			if (i == argc || !ndrv) return usage("--driver needs CMD and a closing --");
		} else if (!strcmp(argv[i], "--")) break;
		else return usage("unknown or incomplete option");
	}
	if (i >= argc || !prov || i + 1 >= argc) return usage("missing --provider PATH or -- LAUNCH_ARGV");
	char **guest = argv + i + 1;
	if ((drv || mem || conn) && !test) return usage("--driver and the caps need --test");
	const char *name = test ? "org.darlinghq.host.test" : "org.darlinghq.host";
	char pbuf[PATH_MAX]; // the provider is started in /, so its path must not be relative
	if (!prov || !realpath(prov, pbuf)) { fprintf(stderr, "dh-run: cannot resolve the provider path\n"); return 3; }
	prov = pbuf;
	char *pargv[13]; int pn = 0; // provider + --test + 2 caps (4 words) + --offscreen + --no-activate + --app-name (2) + --host-check + NULL
	pargv[pn++] = prov;
	if (test) pargv[pn++] = "--test";
	if (mem) { pargv[pn++] = "--test-mem-cap"; pargv[pn++] = mem; }
	if (conn) { pargv[pn++] = "--test-conn-mem-cap"; pargv[pn++] = conn; }
	if (offscreen) pargv[pn++] = offscreen;
	if (noact) pargv[pn++] = noact;
	if (aname) { pargv[pn++] = "--app-name"; pargv[pn++] = aname; }
	if (test) pargv[pn++] = "--host-check"; // the look-up leaves 3 ports of libxpc in the provider, so only the test run has it
	pargv[pn] = 0;

	if (dh_regport_clear()) { fprintf(stderr, "dh-run: cannot empty the registered ports\n"); return 3; } // what a shell registered must not reach a guest
	struct sigaction sa = { .sa_handler = on_sig }; // no SA_RESTART: a blocked wait or sleep returns and sees got_sig
	sigemptyset(&sa.sa_mask);
	if (rebuild_env(0)) { fprintf(stderr, "dh-run: out of memory\n"); return 3; } // no inherited DH_PROVIDER_* in any child
	sigaction(SIGTERM, &sa, 0); sigaction(SIGINT, &sa, 0); sigaction(SIGHUP, &sa, 0);
	if (machsrv_init(&S) || machsrv_declare(&S, name) == MACH_PORT_NULL) { fprintf(stderr, "dh-run: machsrv setup failed\n"); return 3; }
	if (allow && machsrv_allow_load(&S, allow)) { fprintf(stderr, "dh-run: cannot read the allowlist %s\n", allow); return 2; }
	pthread_t th;
	if (pthread_create(&th, 0, pump, 0)) return 3;
	pid_t ppid_, dpid = 0, gpid;
	int pdead = 0; // the provider leader was reaped; ppid_ stays for the group kill
	int rc = 3, status = 0, pexit = 0;
	mach_port_t svc = MACH_PORT_NULL;
	int32_t apid = 0; uint32_t pv = 0;
	int sr = spawn_grp(pargv, &ppid_, 0, 1, home, tmp);
	if (sr == -1) { fprintf(stderr, "dh-run: cannot start the provider %s\n", prov); stop_pump = 1; pthread_join(th, 0); return 3; }
	if (sr) { fprintf(stderr, "dh-run: cannot empty the registered ports\n"); goto out; } // no driver and no guest
	// S.table is read here without a lock: machsrv has none, the entry for name is created before the pump starts and never moved,
	// and only its kind changes (one aligned word, read through a volatile).
	for (int t = 0; t < 200 && !checked_in(name) && !got_sig; t++) { if (waitpid(ppid_, NULL, WNOHANG) == ppid_) { pdead = 1; break; } usleep(50000); }
	if (got_sig) goto out;
	if (pdead || !checked_in(name)) { fprintf(stderr, "dh-run: the provider never checked in\n"); rc = 4; goto out; }
	int32_t e = dh_bs_look_up(S.service, name, &svc);
	if (e) { fprintf(stderr, "dh-run: lookup of %s failed %d\n", name, e); rc = 4; goto out; }
	if (ping(svc, &apid, &pv)) { fprintf(stderr, "dh-run: no usable PING reply\n"); rc = 4; goto out; }
	if (apid != ppid_) { fprintf(stderr, "dh-run: PING reply came from pid %d, not the provider %d\n", apid, ppid_); rc = 5; goto out; }
	if (got_sig) goto out;
	fprintf(stderr, "dh-run: provider pid=%d pidversion=%u\n", apid, pv);
	char buf[16]; snprintf(buf, sizeof buf, "%u", pv);
	char e1[64], e2[64], e3[160];
	snprintf(e1, sizeof e1, "DH_PROVIDER_PIDVERSION=%s", buf);
	snprintf(e2, sizeof e2, "DH_PROVIDER_SERVICE=%s", name);
	snprintf(e3, sizeof e3, "DH_PROVIDER_MODE=test");
	char *own[] = { e1, test ? e2 : 0, test ? e3 : 0, 0 }; // NULL-terminated; the two test entries are both set or both 0
	if (rebuild_env(own)) { fprintf(stderr, "dh-run: out of memory\n"); goto out; }
	if (drv) {
		char **dv = calloc((size_t)ndrv + 1, sizeof *dv);
		if (!dv) { fprintf(stderr, "dh-run: out of memory\n"); goto out; }
		memcpy(dv, drv, (size_t)ndrv * sizeof *dv);
		if (spawn_grp(dv, &dpid, 1, 0, NULL, NULL)) { fprintf(stderr, "dh-run: cannot start the driver\n"); dpid = 0; goto out; }
		int32_t p2; uint32_t v2;
		if (send_driver(svc, dpid) || ping(svc, &p2, &v2)) { fprintf(stderr, "dh-run: naming the driver failed\n"); rc = 4; goto out; }
		fprintf(stderr, "dh-run: driver pid=%d named, resuming\n", dpid);
		kill(dpid, SIGCONT);
	}
	if (got_sig) goto out;
	stop_pump = 1; pthread_join(th, 0); stop_pump = 2; // the guest is served by machsrv_serve itself
	if (waitpid(ppid_, NULL, WNOHANG) == ppid_) { pexit = 1; rc = 6; goto out; }
	if (machsrv_spawn(&S, guest, &gpid)) { fprintf(stderr, "dh-run: cannot start the guest %s\n", guest[0]); goto out; }
	for (pid_t w = 0; w != gpid && !got_sig;) { // machsrv_serve, plus a check for a forwarded signal
		machsrv_step(&S, 100);
		if ((w = waitpid(gpid, &status, WNOHANG)) < 0 && errno != EINTR) { fprintf(stderr, "dh-run: wait failed\n"); goto out; }
		if (w != gpid && waitpid(ppid_, NULL, WNOHANG) == ppid_) { pexit = 1; rc = 6; reap(gpid, 0); goto out; } // the guest is ended first, the line comes last (say_last) // the guest's own exit wins
	}
	if (got_sig) { reap(gpid, 0); goto out; } // guest first, then provider and driver below
	rc = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
out:
	if (stop_pump != 2) { stop_pump = 1; pthread_join(th, 0); }
	reap(dpid, 1); reap(ppid_, 1); // ppid_ is kept after it is reaped: the group may still have members
	if (pexit) say_last("dh-run: provider exited\n");
	return got_sig ? 128 + got_sig : rc;
}
