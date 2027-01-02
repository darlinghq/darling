/*
This file is part of Darling.

Copyright (C) 2016-2023 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <stdio.h>
#include <limits.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <alloca.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <sched.h>
#include <sys/poll.h>
#include <sys/syscall.h>
#include <linux/capability.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <getopt.h>
#include <termios.h>
#include <time.h>
#include <pty.h>
#include <grp.h>
#include <pwd.h>
#include <sys/wait.h>
#include <sysexits.h>
#include <sys/auxv.h>
#include "../shellspawn/shellspawn.h"
#include "darling.h"
#include "darling-config.h"
#include "launcher-env.h"
#include "launcher-hostlink.h"
#include "launcher-ids.h"
#include "launcher-locale.h"
#include "launcher-marker.h"
#include "launcher-mode.h"
#include "launcher-openargs.h"
#include "launcher-path.h"
#include "launcher-prefix.h"
#include "launcher-pulse.h"
#include "launcher-server.h"
#include "launcher-splitcache.h"
#include "launcher-status.h"
#include "launcher-timezone.h"
#include "launcher-tmp.h"
#include "launcher-workdir.h"
#include "muvm-trampoline.h"
#include "prefix-state.h"
#include "profile-prefix.h"

// Between Linux 4.9 and 4.11, a strange bug has been introduced
// which prevents connecting to Unix sockets if the socket was
// created in a different mount namespace or under overlayfs
// (dunno which one is really responsible for this).
#define USE_LINUX_4_11_HACK 1

char *prefix;
uid_t g_originalUid, g_originalGid;
bool g_fixPermissions = false;
// launcherPrefixWasUsed(), asked before this launcher first starts a server on the prefix
static bool g_prefixWasUsed = false;
char g_workingDirectory[4096];
static struct launcher_ids g_invokingIds;
// What a new session's launchd gets as DYLD_SHARED_CACHE_SPLIT_DIR, or NULL.
static const char* g_splitCacheDir;
static enum launcher_mode g_mode = LAUNCHER_MODE_ROOT;
static void refuseContainerOfAnotherMode(pid_t pid);
static int removeWorkdirCommand(void);
// `darling prefix <command>`: what a launcher or a user does with a prefix outside a container.
// Defined after the helpers it uses; main() dispatches to it once the prefix is resolved.
static int prefixCommand(int argc, char** argv);
// Writes the prefix's marker, once, as the user (see launcher-marker.h). Used by the prefix commands
// and by a normal start that has just made a prefix.
static void prefixAdoptMarker(const char* path);

// Where the installation is: compiled in for the root mode, and for the unprivileged
// modes wherever this executable lives (see launcherInstallPrefix()).
static char g_serverPath[4096];
static char g_mldrPath[4096];
static char g_libexecPath[4096];
// the invoking user's name, once looked up
static char g_loginName[256];

#if defined(__ANDROID__)
	// Android hosts have neither setuid installs nor user namespaces to count on.
	#define LAUNCHER_DEFAULT_NONROOT true
#else
	#define LAUNCHER_DEFAULT_NONROOT false
#endif

// Only the root mode has ids to switch. Without root, the launcher already has only the
// invoking user's ids, and the container's processes are the user's.
static bool privilegedMode(void)
{
	return g_mode == LAUNCHER_MODE_ROOT;
}

static void joinRootlessNamespaces(pid_t pid);
static bool lookUpLoginName(void);
static bool resolveProgramArgument(int argc, char** argv);

// Everything the launcher does inside the user's prefix (which the user names
// and controls) runs with the user's effective ids, so that it can only do what
// the user could do without Darling. See launcher-ids.h for the states.
static void useInvokingIds(void)
{
	if (!privilegedMode())
		return;
	if (!launcherUseInvokingIds(&g_invokingIds))
	{
		fprintf(stderr, "Cannot switch to your user and group ids: %s\n", strerror(errno));
		exit(1);
	}
}

// For the rest of its life the launcher only talks to processes of the user.
static void dropPrivileges(void)
{
	if (!privilegedMode())
		return;
	if (!launcherDropPrivileges(&g_invokingIds))
	{
		fprintf(stderr, "Cannot drop root privileges: %s\n", strerror(errno));
		exit(1);
	}
}

static void restoreRootIds(void)
{
	if (!privilegedMode())
		return;
	if (!launcherRestoreRootIds())
	{
		fprintf(stderr, "Cannot switch back to root ids: %s\n", strerror(errno));
		exit(1);
	}
}

// A handle that becomes readable when the process has exited, or -1 when the
// kernel has none (it then falls back to polling the pid).
static int openProcessHandle(pid_t pid)
{
#ifdef SYS_pidfd_open
	return (int) syscall(SYS_pidfd_open, pid, 0);
#else
	(void) pid;
	errno = ENOSYS;
	return -1;
#endif
}

// Whether the process exits within the time. Without a handle a zombie counts as running.
static bool processExitsWithin(int handle, pid_t pid, int milliseconds)
{
	if (handle >= 0)
	{
		struct pollfd pfd = { .fd = handle, .events = POLLIN };
		int ready;

		while ((ready = poll(&pfd, 1, milliseconds)) < 0 && errno == EINTR)
			;
		return ready > 0;
	}

	for (int waited = 0; kill(pid, 0) == 0 || errno != ESRCH; waited += 10)
	{
		if (waited >= milliseconds)
			return false;
		usleep(10000);
	}
	return true;
}

// Waits up to ten seconds for the process to exit, then gives up quietly: it
// has been sent SIGKILL, and only a process stuck in the kernel can outlast that.
static void waitForProcessExit(int handle, pid_t pid)
{
	processExitsWithin(handle, pid, 10000);
	if (handle >= 0)
		close(handle);
}

// How long launchd gets to end its jobs before everything is killed. The installer
// (tools/shutdown-user.sh) gives the whole shutdown 15 seconds.
#define SHUTDOWN_GRACE_MS 5000

// The most processes of a dead server stopped in one round; each holds a descriptor meanwhile.
#define MAX_ORPHANS 256

// Stops what is left of a non-root container that has no server. Returns the number of processes
// stopped, or -1 after saying why some may still be running. pidInit is the server that was just
// stopped, 0 without one: any other server found then runs a new container, which is left alone.
static int stopOrphans(pid_t pidInit)
{
	int handles[MAX_ORPHANS];
	pid_t server = 0;
	int count = launcherStopAllOrphans("/proc", prefix, g_originalUid, g_mldrPath, openProcessHandle,
		handles, MAX_ORPHANS, &server);

	if (count < 0)
	{
		if (errno == ETIMEDOUT)
			fprintf(stderr, "Some processes of %s did not exit within 10 seconds of being killed; run 'darling shutdown' again.\n",
				prefix);
		else if (errno == EAGAIN)
			fprintf(stderr, "New processes of %s keep appearing, so some are still running; run 'darling shutdown' again.\n",
				prefix);
		else
			fprintf(stderr, "Cannot stop the processes of %s, some may still be running: %s\n", prefix, strerror(errno));
	}
	else if (server != 0)
	{
		if (pidInit != 0 && server != pidInit)
		{
			fprintf(stderr, "darlingserver %d is running for %s and was left alone.\n", (int) server, prefix);
			return 0;
		}
		if (server == pidInit)
			fprintf(stderr, "darlingserver %d of %s has not exited; run 'darling shutdown' again.\n", (int) server, prefix);
		else
			fprintf(stderr, "darlingserver %d is running for %s; its processes were not stopped.\n", (int) server, prefix);
		count = -1;
	}
	else if (count > 0 && pidInit != 0)
		fprintf(stderr, "Stopped %d processes of %s that were still running after the shutdown\n", count, prefix);
	else if (count > 0)
		fprintf(stderr, "Stopped %d processes left by a dead darlingserver\n", count);
	return count;
}

// The number of such leftovers, without touching them, as launcherFindOrphans() returns it.
static int countOrphans(pid_t* server)
{
	return launcherFindOrphans("/proc", prefix, g_originalUid, g_mldrPath, NULL, NULL, 0, server);
}

// The read end of the startup pipe: darlingserver writes to it that the prefix is set up, and later, if launchd
// exits, launchd's wait status.
static int g_startupPipe = -1;

// Prints how launchd ended, if darlingserver stopped because it did.
static bool reportLaunchdExit(void)
{
	int status;

	if (read(g_startupPipe, &status, sizeof(status)) != sizeof(status))
		return false;
	if (WIFSIGNALED(status))
		fprintf(stderr, "launchd was killed by signal %d (%s) before shellspawn started in the container\n", WTERMSIG(status), strsignal(WTERMSIG(status)));
	else
		fprintf(stderr, "launchd exited with status %d before shellspawn started in the container\n", WEXITSTATUS(status));
	return true;
}

// darlingserver has printed why it stopped, if it knew; this names the point the container got to.
static void reportServerExit(const char* when, int status)
{
	if (WIFSIGNALED(status))
		fprintf(stderr, "darlingserver was killed by signal %d %s\n", WTERMSIG(status), when);
	else
		fprintf(stderr, "darlingserver exited with status %d %s\n", WEXITSTATUS(status), when);
}

// Whether the process has any effective or permitted capability. A failure to tell counts as having one.
static bool hasCapabilities(void)
{
	struct __user_cap_header_struct header = { _LINUX_CAPABILITY_VERSION_3, 0 };
	struct __user_cap_data_struct data[2] = { 0 };

	if (syscall(SYS_capget, &header, data) != 0)
		return true;
	return (data[0].effective | data[1].effective | data[0].permitted | data[1].permitted) != 0;
}

#if DARLING_EMU
// A Mach-O run by the emulator backend whose page size is smaller than the host's
// re-execs under muvm before any prefix work.
static void relaunchUnderMuvm(char** argv)
{
	const char* which;
	const char* arch;
	uint32_t bprefs[4];
	enum darling_target_slice slice;
	size_t pageSize, index;
	char* path;

	if (argv[1] == NULL || argv[1][0] == '-')
		return;
	if (strcmp(argv[1], "shell") == 0 || strcmp(argv[1], "shutdown") == 0 || strcmp(argv[1], "remove-workdir") == 0)
		return;

	index = strcmp(argv[1], "exec") == 0 ? 2 : 1;
	if (argv[index] == NULL)
		return;

	// The path and the file behind it are the user's, so they are resolved and read
	// with the user's own ids; as root they would reveal files the user cannot reach.
	useInvokingIds();
	// A path that does not resolve is left for the code below to report.
	path = realpath(argv[index], NULL);
	darling_read_mldr_bprefs(bprefs);
	slice = path != NULL ? darling_target_slice_arch(path, bprefs) : DARLING_TARGET_SLICE_NONE;
	restoreRootIds();
	if (path == NULL)
		return;

	pageSize = (size_t) sysconf(_SC_PAGESIZE);

	if (!darling_muvm_needed((long) pageSize, slice))
	{
		free(path);
		return;
	}

	arch = darling_target_slice_name(slice);

	// muvm routes its guest's console to a terminal only, so a redirected run
	// would lose the program's output entirely rather than part of it.
	if (!darling_muvm_stdio_ok(STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO))
	{
		which = !isatty(STDIN_FILENO) ? "standard input"
			: !isatty(STDOUT_FILENO) ? "standard output" : "standard error";
		fprintf(stderr,
			"A program for %s needs muvm on this host, and muvm shows a program's output only on a terminal: %s is not one.\n",
			arch, which);
		exit(1);
	}

	// execve keeps the saved set-uid, so the drop has to be final before anything
	// named on PATH is run; this is how the rest of the launcher drops it too.
	dropPrivileges();

	// The probe reads files named on PATH, so it runs only with the user's own
	// privileges.
	darling_reexec_under_muvm(argv, index, path,
		darling_muvm_wayland_wanted(getenv("WAYLAND_DISPLAY"), getenv("PATH"), darling_muvm_wayland_capable));

	fprintf(stderr,
		"Cannot run muvm: %s\nA program for %s cannot be loaded on this host's %zu-byte pages; install muvm and put it on PATH.\n",
		strerror(errno), arch, pageSize);
	exit(1);
}
#endif

// `darling status [--json]`: what this launcher is, where it is installed, which mode it would run
// in and where it would get stuck. Defined after the small helpers it uses; main() dispatches to it
// before anything else looks at the prefix, ids or a container.
static int statusCommand(int argc, char** argv);

int main(int argc, char ** argv)
{
	pid_t pidInit;

	if (argc <= 1)
	{
		showHelp(argv[0]);
		return 1;
	}

	// These are private markers of the optional binfmt handler. A caller must not be able to inject
	// either one into the guest; the launcher sets the guest marker itself below.
	unsetenv("__darling_binfmt_launch");
	unsetenv("__darling_binfmt_guest");

	// `status` answers before the mode is chosen and before anything touches the prefix, the ids or a
	// container: it has to work exactly when the launcher would otherwise refuse to run, so that a
	// caller can ask why.
	if (strcmp(argv[1], "status") == 0)
		return statusCommand(argc, argv);

	// Whether the launcher has root's power decides the mode; the environment only chooses
	// between the unprivileged modes (see launcherSelectMode()).
	enum launcher_privilege privilege = launcherClassifyPrivilege(geteuid() == 0, getauxval(AT_SECURE) != 0, hasCapabilities());
	if (privilege == LAUNCHER_PRIVILEGED_NOT_ROOT)
	{
		fprintf(stderr, "darling was started with privileges, but not as root (installed set-group-ID or with file capabilities,\n"
			"or run with capabilities). Install it setuid root, or run it as an ordinary user without privileges.\n");
		return 1;
	}
	g_mode = launcherSelectMode(privilege == LAUNCHER_PRIVILEGED, getenv("DARLING_NONROOT"), getenv("DARLING_ROOTLESS"), LAUNCHER_DEFAULT_NONROOT);
	if (g_mode == LAUNCHER_MODE_NONE)
	{
		missingSetuidRoot();
		return 1;
	}

	{
		char exePath[4096], installPrefix[4096];
		ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);

		exePath[len > 0 ? len : 0] = '\0';
		if (!launcherInstallPrefix(g_mode, INSTALL_PREFIX, len > 0 ? exePath : NULL, installPrefix, sizeof(installPrefix))
			|| snprintf(g_serverPath, sizeof(g_serverPath), "%s/bin/darlingserver", installPrefix) >= (int) sizeof(g_serverPath)
			|| snprintf(g_libexecPath, sizeof(g_libexecPath), "%s/libexec/darling", installPrefix) >= (int) sizeof(g_libexecPath)
			|| snprintf(g_mldrPath, sizeof(g_mldrPath), "%s/usr/libexec/darling/mldr", g_libexecPath) >= (int) sizeof(g_mldrPath))
		{
			fprintf(stderr, "The installation path is too long.\n");
			return 1;
		}
	}

	if (!launcherSaveInvokingIds(&g_invokingIds))
	{
		fprintf(stderr, "Cannot read your user and group ids: %s\n", strerror(errno));
		return 1;
	}
	g_originalUid = g_invokingIds.uid;
	g_originalGid = g_invokingIds.gid;

	// darlingserver must start with real root ids, and creating namespaces needs
	// them as well. From here on the launcher is fully root, so every step that
	// acts on a path or file the user controls switches to the user's ids first.
	if (privilegedMode() && !launcherBecomeRoot())
	{
		fprintf(stderr, "Cannot switch to root ids: %s\n", strerror(errno));
		return 1;
	}

#if DARLING_EMU
	relaunchUnderMuvm(argv);
#endif
	unsetenv("DARLING_NONROOT");
	unsetenv("DARLING_ROOTLESS");

	enum darling_prefix_error prefixError;
	prefix = darlingSelectPrefix(getenv("DPREFIX"), getenv("DARLING_PROFILE"),
		getenv("HOME"), &prefixError);
	if (!prefix)
	{
		fprintf(stderr, "%s.\n", darlingPrefixError(prefixError));
		return 1;
	}
	enum launcher_prefix_check prefixCheck = launcherCheckPrefix(prefix);
	if (prefixCheck != LAUNCHER_PREFIX_OK)
	{
		fprintf(stderr, "%s: %s\n", launcherPrefixCheckMessage(prefixCheck), prefix);
		if (prefixCheck == LAUNCHER_PREFIX_TOO_LONG)
			fprintf(stderr, "Use a prefix path of at most %zu bytes.\n", launcherMaxPrefixLength());
		return 1;
	}
	unsetenv("DPREFIX");
	unsetenv("DARLING_PROFILE");
	getcwd(g_workingDirectory, sizeof(g_workingDirectory));

	// Before anything looks at the prefix: it is usually gone already
	if (strcmp(argv[1], "remove-workdir") == 0)
		return removeWorkdirCommand();

	// The prefix commands work on the prefix itself and never start a container; they answer with
	// their own exit status (detect: 0 for a Darling prefix, 1 for anything else).
	if (strcmp(argv[1], "prefix") == 0)
		return prefixCommand(argc, argv);

	// Held until the container runs: the launcher that creates a prefix is also the one that has
	// darlingserver set it up.
	int prefixLock = lockPrefix();

	if (!checkPrefixDir())
	{
		setupPrefix();
		g_fixPermissions = true;
		// A prefix a normal start made carries the marker too, so that `darling prefix detect` and a
		// launcher can tell what made it without running `prefix update` first.
		prefixAdoptMarker(prefix);
	}
	checkPrefixOwner();
	ensureSystemAccounts();
	ensureSystemDirLinks();
	ensureZoneinfoLink();
	ensureLocaltimeLink();
	ensureGlobalPreferences();
	ensureSharedTmpModes();

	// The host's Kerberos configuration is only visible in the guest when the launcher points the guest's
	// /private/etc/krb5.conf at it. Do this before the server starts, so daemons and applications see the
	// same file. A host without one keeps the guest's own file, if any. (The host sockets of CUPS and the
	// Kerberos credential cache are linked by launchd jobs at boot: the container empties /var/run when it
	// starts, so a link made here would not survive.)
	if (getInitProcess() == 0)
	{
		bool krb5ConfigLinked;

		useInvokingIds();
		krb5ConfigLinked = launcherLinkHostKrb5Config(prefix, getenv("KRB5_CONFIG"));
		restoreRootIds();

		// $KRB5_CONFIG from the host names a host path, which is not the path
		// guest programs should open. Name the mapped guest file instead.
		if (krb5ConfigLinked)
			setenv("KRB5_CONFIG", "/etc/krb5.conf", 1);
	}

	// The container's programs have the guest's HOME, so the PulseAudio client library cannot find the
	// host user's server by itself on a host without XDG_RUNTIME_DIR. Name the host's locations for it.
	{
		struct launcher_pulse_env pulse;

		useInvokingIds();
		launcherFindPulse(getenv("HOME"), getenv("XDG_RUNTIME_DIR"), getenv("PULSE_SERVER"),
			getenv("PULSE_RUNTIME_PATH"), getenv("PULSE_COOKIE"), &pulse);
		restoreRootIds();
		if (pulse.runtimePath[0] != '\0')
			putenv(strdup(pulse.runtimePath));
		if (pulse.cookie[0] != '\0')
			putenv(strdup(pulse.cookie));
	}

#ifdef DARLING_ANDROID_HOST
	// Android: the guest's /private/tmp is the host's temporary directory (TMPDIR, or the one named at
	// build time), linked as the user. Without a usable one the prefix keeps its own directory.
	{
		const char* tmpDir;

		useInvokingIds();
		tmpDir = launcherChooseTmpDir(getenv("TMPDIR"), DARLING_ANDROID_TMPDIR, g_originalUid);
		if (tmpDir != NULL)
			launcherLinkPrefixTmp(prefix, tmpDir);
		restoreRootIds();
	}
#endif

	int c;
	while (1)
	{
		static struct option long_options[] =
		{
			{"help", 	no_argument, 0, 0},
			{"version", no_argument, 0, 0},
			{0, 		0, 			 0, 0}
		};
		int option_index = 0;

		c = getopt_long(argc, argv, "+", long_options, &option_index);

		if (c == -1)
		{
			break;
		}

		switch (c)
		{
			case 0:
			if (strcmp(long_options[option_index].name, "help") == 0)
			{
				showHelp(argv[0]);
				exit(EXIT_SUCCESS);
			}
			else if (strcmp(long_options[option_index].name, "version") == 0)
			{
				// `--version --json` prints the document `darling status --json` prints, so that a caller
				// needs one parser and one call for both.
				for (int i = 2; i < argc; ++i)
				{
					if (strcmp(argv[i], "--json") == 0)
						return statusCommand(argc, argv);
				}

				showVersion(argv[0]);
				exit(EXIT_SUCCESS);
			}
			break;
			case '?':
			break;
			default:
			abort();
		}
	}

	pidInit = getInitProcess();

	if (strcmp(argv[1], "shutdown") == 0)
	{
		if (pidInit == 0)
		{
			// No darlingserver, but launchd may have outlived it (a server
			// that crashed, or one from before launchd was tied to it).
			// launchd is the first process of its pid namespace: ending it
			// ends every process of the container.
			pid_t orphan = 0;
			int scan;

			dropPrivileges();
			scan = launcherFindOrphanedInit("/proc", prefix, g_originalUid,
				g_mldrPath, &orphan);
			if (scan > 0)
			{
				int orphanFd = openProcessHandle(orphan);

				if (kill(orphan, SIGKILL) != 0 && errno != ESRCH)
				{
					fprintf(stderr, "Failed to shutdown Darling container: %s\n", strerror(errno));
					return 1;
				}
				waitForProcessExit(orphanFd, orphan);
				fprintf(stderr, "Stopped a Darling container whose darlingserver had exited\n");
				return 0;
			}
			if (scan < 0)
			{
				fprintf(stderr, "Cannot inspect running processes: %s\n", strerror(errno));
				return 1;
			}
			if (g_mode == LAUNCHER_MODE_NONROOT)
			{
				int stoppedCount = stopOrphans(0);
				if (stoppedCount != 0)
					return stoppedCount < 0 ? 1 : 0;
			}

			// The container the socket above finds runs for this prefix, but not in this
			// process's PID namespace, so nothing here can end it: a container is ended through
			// the processes of its pid namespace, or through launchd, and neither is visible.
			// Saying so is better than claiming that there is no container.
			if (g_mode == LAUNCHER_MODE_NONROOT && launcherPrefixSocketAnswers(prefix, SHELLSPAWN_SOCKPATH, 0))
			{
				fprintf(stderr, "A Darling container of %s is running outside this process's PID namespace (a Flatpak\n"
					"application sandbox or a container), and this cannot stop it. Stop the run that started it,\n"
					"or let the sandbox that owns it exit.\n", prefix);
				return 1;
			}

			fprintf(stderr, "Darling container is not running\n");
			return 1;
		}

		// The server and launchd run as the user once they are up. Killing them
		// with the user's ids means that, should the pid be reused after the
		// check, the signal reaches nothing the user could not signal anyway.
		dropPrivileges();

		char path_buf[128];
		pid_t launchd_pid;
		if (launcherFindFirstChild("/proc", pidInit, &launchd_pid) != 1) {
			fprintf(stderr, "Failed to shutdown Darling container\n");
			return 1;
		}

		// Handles on both processes, taken before the signals so that a pid
		// reused in between cannot be mistaken for them.
		int launchdFd = openProcessHandle(launchd_pid);
		int serverFd = openProcessHandle(pidInit);

		// Without a PID namespace ending launchd does not end the container's other processes. They are
		// below launchd in the process tree (launchd adopts the orphans), so take them from there while
		// the tree is still whole.
		pid_t* descendants = NULL;
		int* descendantFds = NULL;
		int descendantCount = 0;
		bool snapshotComplete = true;
		if (g_mode == LAUNCHER_MODE_NONROOT)
		{
			const size_t maxDescendants = 4096;

			descendants = malloc(maxDescendants * sizeof(pid_t));
			if (descendants != NULL)
				descendantCount = launcherCollectDescendants("/proc", pidInit, descendants, maxDescendants);
			snapshotComplete = descendants != NULL && descendantCount >= 0 &&
				(size_t)descendantCount < maxDescendants;
			if (descendantCount < 0)
				descendantCount = 0;
			if (descendantCount > 0)
			{
				descendantFds = malloc(descendantCount * sizeof(int));
				if (descendantFds == NULL)
					snapshotComplete = false;
				else
				{
					for (int i = 0; i < descendantCount; i++)
					{
						// Pin process directories before signaling. A later
						// PID reuse must not prolong the wait for this snapshot.
						snprintf(path_buf, sizeof(path_buf), "/proc/%d", descendants[i]);
						descendantFds[i] = open(path_buf, O_PATH | O_DIRECTORY | O_CLOEXEC);
						if (descendantFds[i] >= 0)
							continue;
						if (errno == ENOENT || errno == ESRCH)
							descendants[i] = 0; // gone already
						else
							snapshotComplete = false;
					}
				}
			}
		}

		// Stopping halfway would leave a server without launchd, which nothing can use or replace.
		signal(SIGINT, SIG_IGN);
		signal(SIGTERM, SIG_IGN);
		signal(SIGHUP, SIG_IGN);

		// On SIGTERM launchd sends SIGTERM to its jobs, so that they can save their work, and exits
		// when they are gone. A pid whose process has exited meanwhile is not signaled again.
		kill(launchd_pid, SIGTERM);
		if (!processExitsWithin(launchdFd, launchd_pid, SHUTDOWN_GRACE_MS))
		{
			// The server first: it logs a launchd that was killed as having died on its own.
			kill(pidInit, SIGKILL);
			kill(launchd_pid, SIGKILL);
		}
		for (int i = 0; i < descendantCount; i++)
		{
			bool hasHandle = descendantFds != NULL && descendantFds[i] >= 0;

			if (descendants[i] > 0 && descendants[i] != launchd_pid && (!hasHandle || faccessat(descendantFds[i], "stat", F_OK, 0) == 0))
				kill(descendants[i], SIGKILL);
		}
		free(descendants);
		bool stopped = processExitsWithin(serverFd, pidInit, 0) || kill(pidInit, SIGKILL) == 0 || errno == ESRCH;
		if (!stopped)
		{
			fprintf(stderr, "Failed to shutdown Darling container: %s\n", strerror(errno));
			if (launchdFd >= 0)
				close(launchdFd);
			if (serverFd >= 0)
				close(serverFd);
		}
		else
		{
			// The kill is asynchronous. A container started right after
			// shutdown must not find a dying server through the pid file.
			waitForProcessExit(launchdFd, launchd_pid);
			waitForProcessExit(serverFd, pidInit);

			// NonRoot has no PID namespace teardown to wait for the
			// other processes signaled above.
			if (descendantFds != NULL)
			{
				stopped = launcherWaitForDescendants(descendantFds, descendantCount, 10000);
				if (!stopped)
					fprintf(stderr, "Cannot confirm Darling descendant exit: %s\n", strerror(errno));
			}
		}
		if (descendantFds != NULL)
		{
			for (int i = 0; i < descendantCount; i++)
				if (descendantFds[i] >= 0)
					close(descendantFds[i]);
			free(descendantFds);
		}
		if (!snapshotComplete)
			fprintf(stderr, "Incomplete Darling descendant list during shutdown\n");
		// A process forked after the snapshot above was taken is still running.
		if (stopped && g_mode == LAUNCHER_MODE_NONROOT && stopOrphans(pidInit) < 0)
			stopped = false;
		return stopped && snapshotComplete ? 0 : 1;
	}

	// Two launchers that find no container must not both start one, and none may talk to a container
	// that another is still starting: each looks again while holding the prefix's start lock.
	int startLock = lockContainerStart();
	pidInit = getInitProcess();

	// If prefix's init is not running, start it up
	if (pidInit == 0)
	{
		pid_t liveServer = 0;
		int scan = launcherFindPrefixServer("/proc", prefix, g_originalUid,
			g_serverPath, &liveServer);
		if (scan < 0)
		{
			fprintf(stderr, "Cannot inspect existing Darling servers; refusing to reinitialize %s.\n", prefix);
			return 1;
		}
		if (scan > 0)
		{
			fprintf(stderr,
				"darlingserver %d is still running for %s but its .init.pid is missing or invalid; refusing to start a second server.\n"
				"If another Darling is starting this prefix, retry shortly; otherwise stop darlingserver %d before retrying.\n",
				(int)liveServer, prefix, (int)liveServer);
			return 1;
		}

		// A container left behind by a darlingserver that exited owns the
		// prefix's sockets; starting another one would take them over.
		pid_t orphanedInit = 0;
		useInvokingIds();
		scan = launcherFindOrphanedInit("/proc", prefix, g_originalUid,
			g_mldrPath, &orphanedInit);
		restoreRootIds();
		if (scan > 0)
		{
			fprintf(stderr,
				"launchd %d is still running for %s but its darlingserver has exited.\n"
				"Run 'darling shutdown' to stop it before starting the container again.\n",
				(int)orphanedInit, prefix);
			return 1;
		}
		if (g_mode == LAUNCHER_MODE_NONROOT)
		{
			pid_t server = 0;
			int count = countOrphans(&server);

			if (count < 0)
				fprintf(stderr, "Cannot inspect running processes: %s\n", strerror(errno));
			else if (server != 0)
				fprintf(stderr, "darlingserver %d is running for %s; not starting a second one.\n", (int) server, prefix);
			else if (count > 0)
				fprintf(stderr,
					"Processes of %s are still running but their darlingserver has exited.\n"
					"Run 'darling shutdown' to stop them before starting the container again.\n", prefix);
			if (count != 0 || server != 0)
				return 1;
		}

		char socketPath[4096];
		
		snprintf(socketPath, sizeof(socketPath), "%s"  SHELLSPAWN_SOCKPATH, prefix);

		useInvokingIds();
		g_prefixWasUsed = launcherPrefixWasUsed(prefix);
		restoreRootIds();

		// A container can be running for this prefix without being in this process's PID namespace:
		// every Flatpak application sandbox gets a fresh one for each `flatpak run`, so the
		// darlingserver the run before started is not in /proc here and the pid file it wrote names
		// nothing, while the socket it made is in the prefix, which both sandboxes share. The
		// non-root mode has no namespace to join, so a container that answers there is this
		// prefix's container: it is used as it is, instead of starting a second one, which would
		// take the prefix's sockets and its shared memory from the first. The root and rootless
		// modes reach their container only by joining its namespaces, which needs the pid, so they
		// keep starting one.
		if (g_mode == LAUNCHER_MODE_NONROOT && launcherPrefixSocketAnswers(prefix, SHELLSPAWN_SOCKPATH, 0))
		{
			fprintf(stderr, "A Darling container of %s is running outside this process's PID namespace; using it\n", prefix);
		}
		else
		{
			// A stale socket in the user's prefix; remove it as the user, so that a
			// prefix path changed under us cannot make root remove anything else.
			useInvokingIds();
			unlink(socketPath);
			restoreRootIds();
		
			// A prefix that holds a split shared cache lets launchd's daemons map it too: the variable
			// must be in the environment launchd is started with, not only in a shell's.
			useInvokingIds();
			g_splitCacheDir = launcherSplitCacheDir(prefix, getenv(LAUNCHER_SPLIT_CACHE_VAR));
			int rebasedError = g_splitCacheDir != NULL ? launcherSplitRebasedEnsure(prefix) : 0;
			restoreRootIds();
			if (rebasedError != 0)
				fprintf(stderr, "Cannot create the pre-rebased split cache directory in %s: %s\n", prefix, strerror(rebasedError));

			setupWorkdir();
			pidInit = spawnInitProcess();
			putInitPid(pidInit);
		
			// Look for shellspawn's socket with the user's ids (access() checks the real uid, 0); nothing
			// in the container can run without the server, so its exit ends the wait.
			int serverStatus;
			useInvokingIds();
			enum launcher_socket_wait waited = launcherWaitForServerSocket(socketPath, pidInit, 60 * 1000, &serverStatus);
			int waitError = errno;
			restoreRootIds();

			bool launchdExited = waited == LAUNCHER_SOCKET_SERVER_EXITED && reportLaunchdExit();
			close(g_startupPipe);

			if (launchdExited)
			{
				fprintf(stderr, "%s/private/var/log/dserver.log may say more.\n", prefix);
				return 1;
			}
			if (waited == LAUNCHER_SOCKET_SERVER_EXITED)
			{
				reportServerExit("before shellspawn started in the container", serverStatus);
				fprintf(stderr, "A launchd of this container may still be running; run 'darling shutdown' before trying again.\n");
				return 1;
			}
			if (waited == LAUNCHER_SOCKET_WAIT_FAILED)
			{
				fprintf(stderr, "Cannot wait for darlingserver: %s\n", strerror(waitError));
				return 1;
			}
			if (waited != LAUNCHER_SOCKET_READY)
			{
				fprintf(stderr, "Timed out waiting for shellspawn in container\n");
				fprintf(stderr, "%s/private/var/log/dserver.log may say why.\n", prefix);
				return 1;
			}
		}
	}

	unlockContainerStart(startLock);
	unlockContainerStart(prefixLock);

	// A container belongs to the mode that started it. Talking to the shellspawn of one started in
	// another mode would give a shell with the wrong ids and mounts, so refuse and ask to stop it.
	// A container that only the socket above found has no pid here to examine: the non-root mode is
	// the only one that uses it, and it has no ids or mounts of its own that could be wrong.
	if (!privilegedMode() && pidInit != 0)
		refuseContainerOfAnotherMode(pidInit);

#if USE_LINUX_4_11_HACK
	// The root mode joins the container's mount namespace as root. The rootless mode joins the user
	// namespace it made and the mount namespace in it, as the user who owns them: the overlay is mounted
	// in there, and a socket in the host's view of the prefix cannot be connected to. The non-root mode has
	// no namespaces; the shellspawn socket is reached through the prefix directory.
	if (privilegedMode())
		joinServerMountNamespace(pidInit);
	else if (g_mode == LAUNCHER_MODE_ROOTLESS)
	{
		// The namespaces to join were made by the user's own darlingserver. Look up the user's name and
		// the program's path first, through this process's own files and name services, so that nothing
		// after the join resolves a name or a path in the container's mount tree. (The root mode keeps
		// resolving the program's path in the container's view of the files.)
		if (!lookUpLoginName() || !resolveProgramArgument(argc, argv))
			return 1;
		joinRootlessNamespaces(pidInit);
	}
#endif

	// Joining the mount namespace was the last step that needs root. Drop it
	// for good: the rest only talks to shellspawn and resolves the program path
	// given on the command line, both as the user. Switching only the effective
	// ids, as before, left root in the saved uid, so any memory corruption in
	// the code below could regain it. Nothing may run as root inside the joined
	// namespace, whose files are not the host's: not even the C library loading
	// a name service module.
	dropPrivileges();

	if (!resolveProgramArgument(argc, argv))
		return 1;

	if (strcmp(argv[1], "open") == 0)
	{
		// The guest's open(1) (argv[1] is "open"), on the files resolveProgramArgument() named in the guest
		spawnBinary("/usr/bin/open", (const char**) &argv[1]);
	}
	else if (strcmp(argv[1], "shell") == 0)
	{
		// Spawn the shell
		if (argc > 2)
			spawnShell((const char**) &argv[2]);
		else
			spawnShell(NULL);
	}
	else
	{
		int argvIndex = strcmp(argv[1], "exec") == 0 ? 2 : 1;

		if (argvIndex == 2)
			spawnBinary(argv[argvIndex], (const char**) &argv[argvIndex]);
		else
			spawnShell((const char**) &argv[argvIndex]);
	}

	return 0;
}

// `darling remove-workdir`: removes the prefix's overlay work directory ("<prefix>.workdir"), which
// holds directories only root can remove once the overlay has used it (see launcher-workdir.h). Refused
// while a container of the prefix runs. The prefix itself is not needed and not looked at.
static int removeWorkdirCommand(void)
{
	int parentFd = -1, workFd = -1, error, scan;
	char name[4096];
	struct stat st;
	pid_t live = 0;

	useInvokingIds();
	error = launcherOpenWorkdir(prefix, g_originalUid, &parentFd, &workFd, name, sizeof(name), &st);
	restoreRootIds();
	if (error == ENOENT)
		return 0;
	if (error != 0)
	{
		fprintf(stderr, "Cannot remove the work directory of %s: %s\n", prefix,
			error == EPERM ? "it is not a directory of yours (or of root's that only root can write to)" : strerror(error));
		return 1;
	}

	// A container of the prefix uses the work directory, also when its prefix was spelt differently
	// (a trailing slash, a link): the servers are matched by the work directory itself as well.
	scan = launcherFindPrefixServer("/proc", prefix, g_originalUid, g_serverPath, &live);
	if (scan == 0)
		scan = launcherFindWorkdirServer("/proc", &st, g_originalUid, g_serverPath, &live);
	if (scan == 0)
	{
		useInvokingIds();
		scan = launcherFindOrphanedInit("/proc", prefix, g_originalUid, g_mldrPath, &live);
		restoreRootIds();
	}
	if (scan == 0 && g_mode == LAUNCHER_MODE_NONROOT)
	{
		pid_t server = 0;
		int count = countOrphans(&server);

		if (count > 0 || server != 0)
		{
			fprintf(stderr, "Processes of %s are still running: stop them with 'darling shutdown' first.\n", prefix);
			close(workFd);
			close(parentFd);
			return 1;
		}
		scan = count;
	}
	if (scan != 0)
	{
		if (scan > 0)
			fprintf(stderr, "A Darling container (process %d) is running for %s: stop it with 'darling shutdown' first.\n", (int) live, prefix);
		else
			fprintf(stderr, "Cannot inspect running processes: %s\n", strerror(errno));
		close(workFd);
		close(parentFd);
		return 1;
	}

	// Root removes what root made, then the rest is the user's
	if (privilegedMode())
		error = launcherEmptyWorkdir(workFd, &st, g_originalUid);
	close(workFd);
	dropPrivileges();
	if (error == 0)
		error = launcherRemoveTree(parentFd, name);
	close(parentFd);
	if (error != 0)
	{
		fprintf(stderr, "Cannot remove the work directory %s.workdir: %s\n", prefix, strerror(error));
		return 1;
	}
	return 0;
}

// Exits unless the running container (the darlingserver pid) was started in the launcher's own
// unprivileged mode, as launcherServerRunsInMode() judges from its namespaces.
static void refuseContainerOfAnotherMode(pid_t pid)
{
	struct stat userNs, mntNs;
	char procPath[64];
	int procfd, matches;

	const struct stat* userNsPtr = &userNs;
	const struct stat* mntNsPtr = &mntNs;
	if (stat("/proc/self/ns/user", &userNs) != 0)
	{
		if (errno == ENOENT || errno == EACCES || errno == EPERM)
			userNsPtr = NULL;
		else
		{
			fprintf(stderr, "Cannot examine this process's namespaces: %s\n", strerror(errno));
			exit(1);
		}
	}
	if (stat("/proc/self/ns/mnt", &mntNs) != 0)
	{
		if (errno == ENOENT || errno == EACCES || errno == EPERM)
			mntNsPtr = NULL;
		else
		{
			fprintf(stderr, "Cannot examine this process's namespaces: %s\n", strerror(errno));
			exit(1);
		}
	}

	snprintf(procPath, sizeof(procPath), "/proc/%d", (int) pid);
	procfd = open(procPath, O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (procfd < 0)
	{
		fprintf(stderr, "The Darling container (process %d) exited. Try again.\n", (int) pid);
		exit(1);
	}
	matches = launcherServerRunsInMode(procfd, g_mode, userNsPtr, mntNsPtr);
	close(procfd);

	if (matches < 0)
	{
		if (errno == ENOENT || errno == ESRCH)
			fprintf(stderr, "The Darling container (process %d) exited. Try again.\n", (int) pid);
		else
			fprintf(stderr, "Cannot examine the Darling container (process %d): %s\n", (int) pid, strerror(errno));
		exit(1);
	}
	if (matches == 0)
	{
		fprintf(stderr, "The Darling container of %s (process %d) was started in another mode (as root, rootless or non-root)\n"
			"than this command runs in. Run 'darling shutdown' as the user who started it, then try again.\n", prefix, (int) pid);
		exit(1);
	}
}

// For "darling exec <program>" and "darling <program>", replaces the program argument with the guest
// path of the file it names on the host, and for "darling open <file>..." every file argument. Prints why
// and returns false if one names no file. Nothing to do for "darling shell", or when it was done already.
static bool resolveProgramArgument(int argc, char** argv)
{
	static bool resolved = false;

	if (resolved || strcmp(argv[1], "shell") == 0)
		return true;

	if (strcmp(argv[1], "open") == 0)
	{
		struct launcher_open_operands operands;

		if (!launcherOpenOperands(argc, argv, 2, &operands))
		{
			fprintf(stderr, "Invalid options for darling open.\n");
			return false;
		}

		// open(1) can also be asked to launch an application without naming a file.
		for (size_t i = 0; i < operands.count; i++)
		{
			int index = operands.indexes[i];
			char* guestPath = launcherGuestPath(argv[index], g_workingDirectory);

			if (guestPath == NULL)
			{
				// as the guest's open(1) words it
				fprintf(stderr, "The file %s does not exist.\n", argv[index]);
				free(operands.indexes);
				return false;
			}
			argv[index] = guestPath;
		}
		free(operands.indexes);
		resolved = true;
		return true;
	}

	bool doExec = strcmp(argv[1], "exec") == 0;
	int argvIndex = doExec ? 2 : 1;

	if (doExec && argc <= 2)
	{
		printf("'exec' subcommand requires a binary to execute.\n");
		return false;
	}

	char *fullPath = launcherGuestPath(argv[argvIndex], g_workingDirectory);

	if (fullPath == NULL)
	{
		printf("'%s' is not a supported command or a file.\n", argv[argvIndex]);
		return false;
	}

	argv[argvIndex] = fullPath;
	resolved = true;
	return true;
}

// Rootless mode: the container's mount namespace is owned by the user namespace the launcher's server
// child made, so it can only be joined from inside that user namespace. The user is that namespace's
// owner, which gives the launcher the right to join it, and nothing else: the checks below insist on a
// direct child of the launcher's own namespace that was made by this user, and the namespaces are
// opened through a pinned /proc/<pid> descriptor (see launcherOpenRootlessNamespaces()).
static void joinRootlessNamespaces(pid_t pid)
{
	struct stat exe, userNs, mntNs;
	char procPath[64];
	int procfd, userfd = -1, mntfd = -1;
	enum launcher_server_check check;

	if (stat(g_serverPath, &exe) != 0
		|| stat("/proc/self/ns/user", &userNs) != 0
		|| stat("/proc/self/ns/mnt", &mntNs) != 0)
	{
		fprintf(stderr, "Cannot examine darlingserver or this process's namespaces: %s\n", strerror(errno));
		exit(1);
	}

	snprintf(procPath, sizeof(procPath), "/proc/%d", (int) pid);
	procfd = open(procPath, O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (procfd < 0)
		check = LAUNCHER_SERVER_GONE;
	else
	{
		check = launcherOpenRootlessNamespaces(procfd, &exe, &userNs, &mntNs, &userfd, &mntfd);
		int error = errno;
		close(procfd);
		errno = error;
	}

	switch (check)
	{
		case LAUNCHER_SERVER_OK:
			break;
		case LAUNCHER_SERVER_GONE:
			fprintf(stderr, "The Darling container (process %d) exited. Try again.\n", (int) pid);
			exit(1);
		case LAUNCHER_SERVER_WRONG_EXE:
			fprintf(stderr, "Process %d, named in %s/.init.pid, is not running %s.\n"
				"If Darling was updated while the container was running, run 'darling shutdown' and try again.\n",
				(int) pid, prefix, g_serverPath);
			exit(1);
		case LAUNCHER_SERVER_FOREIGN_USERNS:
		case LAUNCHER_SERVER_SAME_MNTNS:
			fprintf(stderr, "Process %d, named in %s/.init.pid, is not a rootless Darling container of this user; refusing to join it.\n"
				"Run 'darling shutdown' and try again.\n", (int) pid, prefix);
			exit(1);
		case LAUNCHER_SERVER_ERROR:
		default:
			fprintf(stderr, "Cannot examine the Darling container (process %d): %s\n", (int) pid, strerror(errno));
			exit(1);
	}

	if (setns(userfd, CLONE_NEWUSER) != 0 || setns(mntfd, CLONE_NEWNS) != 0)
	{
		fprintf(stderr, "Cannot join the container's namespaces: %s\n", strerror(errno));
		exit(1);
	}
	close(userfd);
	close(mntfd);

	// Joining a user namespace grants every capability in it. The rest of the launcher only talks to
	// shellspawn and resolves paths, none of which needs them: give them all up.
	{
		struct __user_cap_header_struct header = { _LINUX_CAPABILITY_VERSION_3, 0 };
		struct __user_cap_data_struct data[2];

		memset(data, 0, sizeof(data));
		if (syscall(SYS_capset, &header, data) != 0)
		{
			fprintf(stderr, "Cannot drop the capabilities of the container's user namespace: %s\n", strerror(errno));
			exit(1);
		}
	}
}

// Joins the mount namespace of the container's darlingserver. This runs as
// root and the pid may come from the pid file in the user's prefix, so the
// process is checked first, through a pinned /proc/<pid> descriptor: it must
// run the installed darlingserver binary, and its mount namespace must be a
// different one owned by our own user namespace. A user can create mount
// namespaces only inside user namespaces of their own, so a namespace owned
// by ours was created by root, as darlingserver does. setns() then uses the
// namespace descriptor that was checked, not a path looked up again.
void joinServerMountNamespace(pid_t pid)
{
	struct stat exe, userNs, mntNs;
	char procPath[64];
	int procfd, nsfd;
	enum launcher_server_check check;

	if (stat(g_serverPath, &exe) != 0
		|| stat("/proc/self/ns/user", &userNs) != 0
		|| stat("/proc/self/ns/mnt", &mntNs) != 0)
	{
		fprintf(stderr, "Cannot examine darlingserver or this process's namespaces: %s\n", strerror(errno));
		exit(1);
	}

	snprintf(procPath, sizeof(procPath), "/proc/%d", (int) pid);
	procfd = open(procPath, O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (procfd < 0)
		check = LAUNCHER_SERVER_GONE;
	else
	{
		check = launcherOpenServerMountNs(procfd, &exe, &userNs, &mntNs, &nsfd);
		int error = errno;
		close(procfd);
		errno = error;
	}

	switch (check)
	{
		case LAUNCHER_SERVER_OK:
			break;
		case LAUNCHER_SERVER_GONE:
			fprintf(stderr, "The Darling container (process %d) exited. Try again.\n", (int) pid);
			exit(1);
		case LAUNCHER_SERVER_WRONG_EXE:
			fprintf(stderr, "Process %d, named in %s/.init.pid, is not running %s.\n"
				"If Darling was updated while the container was running, run 'darling shutdown' and try again.\n",
				(int) pid, prefix, g_serverPath);
			exit(1);
		case LAUNCHER_SERVER_FOREIGN_USERNS:
		case LAUNCHER_SERVER_SAME_MNTNS:
			fprintf(stderr, "Process %d, named in %s/.init.pid, does not have a Darling container's mount namespace; refusing to join it.\n"
				"Run 'darling shutdown' and try again.\n", (int) pid, prefix);
			exit(1);
		case LAUNCHER_SERVER_ERROR:
		default:
			fprintf(stderr, "Cannot examine the Darling container (process %d): %s\n", (int) pid, strerror(errno));
			exit(1);
	}

	if (setns(nsfd, CLONE_NEWNS) != 0)
	{
		fprintf(stderr, "Cannot join the container's mount namespace: %s\n", strerror(errno));
		exit(1);
	}
	close(nsfd);
}

static void pushShellspawnCommandData(int sockfd, shellspawn_cmd_type_t type, const void* data, size_t data_length)
{
	struct shellspawn_cmd* cmd;
	size_t length;

	if (data_length > USHRT_MAX)
	{
		fprintf(stderr, "shellspawn: command payload too large (%zu bytes, maximum %u)\n", data_length, (unsigned)USHRT_MAX);
		exit(EXIT_FAILURE);
	}

	length = sizeof(*cmd) + data_length;

	cmd = (struct shellspawn_cmd*) malloc(length);
	cmd->cmd = type;
	cmd->data_length = data_length;

	if (data != NULL)
		memcpy(cmd->data, data, data_length);

	if (write(sockfd, cmd, length) != length)
	{
		fprintf(stderr, "Error sending command to shellspawn: %s\n", strerror(errno));
		exit(EXIT_FAILURE);
	}

	free(cmd);
}

static void pushShellspawnCommand(int sockfd, shellspawn_cmd_type_t type, const char* value)
{
	if (!value)
		pushShellspawnCommandData(sockfd, type, NULL, 0);
	else
		pushShellspawnCommandData(sockfd, type, value, strlen(value) + 1);
}

static void pushShellspawnCommandFDs(int sockfd, shellspawn_cmd_type_t type, const int fds[3])
{
	struct shellspawn_cmd cmd;
	char cmsgbuf[CMSG_SPACE(sizeof(int) * 3)];
	struct msghdr msg;
	struct iovec iov;
	struct cmsghdr *cmptr;

	cmd.cmd = type;
	cmd.data_length = 0;

	iov.iov_base = &cmd;

	memset(&msg, 0, sizeof(msg));
	msg.msg_control = cmsgbuf;
	msg.msg_controllen = sizeof(cmsgbuf);

	iov.iov_base = &cmd;
	iov.iov_len = sizeof(cmd);
	msg.msg_iov = &iov;
	msg.msg_iovlen = 1;

	cmptr = CMSG_FIRSTHDR(&msg);
	cmptr->cmsg_len = CMSG_LEN(sizeof(int) * 3);
	cmptr->cmsg_level = SOL_SOCKET;
	cmptr->cmsg_type = SCM_RIGHTS;
	memcpy(CMSG_DATA(cmptr), fds, sizeof(fds[0])*3);

	if (sendmsg(sockfd, &msg, 0) < 0)
	{
		fprintf(stderr, "Error sending command to shellspawn: %s\n", strerror(errno));
		exit(EXIT_FAILURE);
	}
}

static void restoreTermios(void);
static int _shSockfd = -1;
static struct termios orig_termios;
static int pty_master;
static volatile sig_atomic_t sigint_count = 0;
static volatile sig_atomic_t termios_saved = 0;

static void signalHandler(int signo)
{
	int forwarded = signo;
	bool terminate = false;
	// The interrupted code may be about to look at it.
	int savedErrno = errno;

	// Forward window size changes
	if (signo == SIGWINCH && pty_master != -1)
	{
		struct winsize win;

		ioctl(0, TIOCGWINSZ, &win);
		ioctl(pty_master, TIOCSWINSZ, &win);
		errno = savedErrno;
		return;
	}

	// These end the launcher. A second SIGINT does too, so that a guest
	// that ignores the first one cannot leave the host terminal stuck.
	if (signo == SIGTERM || signo == SIGHUP || signo == SIGQUIT)
		terminate = true;
	else if (signo == SIGINT && ++sigint_count > 1)
		terminate = true;

	// Foreground process loopkup in shellspawn doesn't work
	// if we're not running in TTY mode, so shellspawn falls back
	// to forwarding signals to the Bash subprocess.
	// 
	// Hence we translate SIGINT to SIGTERM for user convenience,
	// because Bash will not terminate on SIGINT.
	if (pty_master == -1 && signo == SIGINT)
		forwarded = SIGTERM;

	// The guest gets the signal even when the launcher goes away. shellspawn closes the socket once the
	// guest has ended; that is no error here, as shellLoop() may still be passing on the last output.
	char command[sizeof(struct shellspawn_cmd) + sizeof(forwarded)];
	struct shellspawn_cmd header = { .cmd = SHELLSPAWN_SIGNAL, .data_length = sizeof(forwarded) };

	memcpy(command, &header, sizeof(header));
	memcpy(command + sizeof(header), &forwarded, sizeof(forwarded));
	send(_shSockfd, command, sizeof(command), MSG_NOSIGNAL);

	if (terminate)
	{
		// Only async-signal-safe calls from here on.
		restoreTermios();
		_exit(128 + signo);
	}
	errno = savedErrno;
}

// A signal can cut a write short, and stdout may be non-blocking: it can share its file description
// with any other program's. Output is given up only on a real error.
static void writeAll(int fd, const char* buf, size_t length)
{
	while (length > 0)
	{
		ssize_t written = write(fd, buf, length);

		if (written > 0)
		{
			buf += written;
			length -= written;
		}
		else if (written < 0 && errno == EAGAIN)
		{
			struct pollfd pfd = { .fd = fd, .events = POLLOUT };

			poll(&pfd, 1, -1);
		}
		else if (written == 0 || errno != EINTR)
			return;
	}
}

// Far more than a pty holds, so a process left running that keeps writing cannot keep the launcher.
#define PTY_DRAIN_LIMIT (1024 * 1024)

// The exit status can arrive while output is still queued in the pty: copy it until the pty is empty
// or closed. A process left running may hold the slave open, so do not wait for an end of file.
static void drainOutput(int master)
{
	char buf[4096];
	size_t total = 0;

	while (total < PTY_DRAIN_LIMIT)
	{
		ssize_t rd = read(master, buf, sizeof(buf));

		if (rd > 0)
		{
			writeAll(STDOUT_FILENO, buf, rd);
			total += rd;
		}
		else if (rd == 0 || errno != EINTR)
			break;
	}
}

static void shellLoop(int sockfd, int master)
{
	struct sigaction sa;
	struct pollfd pfds[3];
	const int fdcount = (master != -1) ? 3 : 1; // do we do pty proxying?
	// Input read from stdin that the pty has not taken yet.
	char input[4096];
	size_t inputStart = 0, inputEnd = 0;

	// Vars for signal handler
	_shSockfd = sockfd;
	pty_master = master;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = signalHandler;
	sigfillset(&sa.sa_mask);

	for (int i = 1; i < 32; i++)
		sigaction(i, &sa, NULL);

	pfds[2].fd = master;
	pfds[2].events = POLLIN;
	pfds[2].revents = 0;
	pfds[1].fd = STDIN_FILENO;
	pfds[1].events = POLLIN;
	pfds[1].revents = 0;
	pfds[0].fd = sockfd;
	pfds[0].events = POLLIN;
	pfds[0].revents = 0;

	if (master != -1)
		fcntl(master, F_SETFL, O_NONBLOCK);
	//fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
	fcntl(sockfd, F_SETFL, O_NONBLOCK);

	while (1)
	{
		char buf[4096];

		// Read no more input until the guest has taken what there is. Waiting for that in write()
		// instead could deadlock with a guest that is itself waiting for its output to be read.
		pfds[1].fd = inputStart < inputEnd ? -1 : STDIN_FILENO;
		pfds[2].events = inputStart < inputEnd ? POLLIN | POLLOUT : POLLIN;

		if (poll(pfds, fdcount, -1) < 0)
		{
			if (errno != EINTR)
			{
				perror("poll");
				break;
			}
		}

		if (pfds[2].revents & POLLIN)
		{
			int rd;
			do
			{
				rd = read(master, buf, sizeof(buf));
				if (rd > 0)
					writeAll(STDOUT_FILENO, buf, rd);
			}
			while (rd == sizeof(buf));
		}

		if (pfds[1].revents & POLLIN)
		{
			int rd = 0;

			if (ioctl(STDIN_FILENO, FIONREAD, &rd) < 0) {
				perror("ioctl");
				exit(1);
			}
			if (rd > sizeof(input)) {
				rd = sizeof(input);
			}
			rd = read(STDIN_FILENO, input, rd);
			if (rd > 0) {
				inputStart = 0;
				inputEnd = rd;
			}
			else if (rd == 0 || (errno != EAGAIN && errno != EINTR)) {
				perror("read");
				exit(1);
			}
		}

		if (inputStart < inputEnd)
		{
			ssize_t written = write(master, input + inputStart, inputEnd - inputStart);

			if (written > 0)
				inputStart += written;
			else if (written < 0 && errno != EAGAIN && errno != EINTR)
				inputStart = inputEnd;
		}

		if (pfds[0].revents & (POLLHUP | POLLIN))
		{
			int exitStatus;
			
			if (read(sockfd, &exitStatus, sizeof(int)) != sizeof(int))
				exitStatus = 1;
			if (master != -1)
				drainOutput(master);
			exit(exitStatus);
		}
	}
}

static void restoreTermios(void)
{
	// Never apply the zeroed orig_termios to a terminal we did not change.
	if (termios_saved)
		tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
}

// Glibc openpty() fails for me on Debian, because grantpty() fails to chown() the pty node with error code EPERM.
// This is a more lenient version of openpty() that just works.
static int openpty_darling(int* amaster, int* aslave, char* name_unused, const struct termios* tos, const struct winsize* wsz)
{
	const char* slave_name;

	*amaster = posix_openpt(O_RDWR);
	if (*amaster == -1)
		return -1;

	grantpt(*amaster);
	if (unlockpt(*amaster) < 0)
		return -1;

	slave_name = ptsname(*amaster);
	*aslave = open(slave_name, O_RDWR | O_NOCTTY);
	if (*aslave == -1)
		return -1;

	if (tos != NULL)
		tcsetattr(*amaster, TCSANOW, tos);
	if (wsz != NULL)
		ioctl(*amaster, TIOCSWINSZ, wsz);

	return 0;
}

static void setupPtys(int fds[3], int* master)
{
	struct winsize win;
	struct termios termios;
	bool tty = true;

	if (tcgetattr(STDIN_FILENO, &termios) < 0)
		tty = false;

	if (openpty_darling(master, &fds[0], NULL, &termios, NULL) < 0)
	{
		perror("openpty");
		exit(1);
	}
	fds[2] = fds[1] = fds[0];

	if (tty)
	{
		orig_termios = termios;
		termios_saved = 1;

		ioctl(0, TIOCGWINSZ, &win);

		termios.c_lflag &= ~(ICANON | ISIG | IEXTEN | ECHO);
		termios.c_iflag &= ~(BRKINT | ICRNL | IGNBRK | IGNCR | INLCR |
				INPCK | ISTRIP | IXON | PARMRK);
		termios.c_oflag &= ~OPOST;
		termios.c_cc[VMIN] = 1;
		termios.c_cc[VTIME] = 0;

		if (tcsetattr(STDIN_FILENO, TCSANOW, &termios) < 0)
		{
			perror("tcsetattr");
			exit(1);
		}
		ioctl(*master, TIOCSWINSZ, &win);

		atexit(restoreTermios);
	}
}

// Replace each quote character (') with the sequence '\''
// (copying the result to dest, if non-null)
// and return the length of the result.
static size_t escapeQuotes(char *dest, const char *src)
{
	size_t len = 0;

	for (; *src != 0; src++)
	{
		if (*src == '\'')
		{
			if (dest)
				memcpy(&dest[len], "'\\''", 4);
			len += 4;
		}
		else
		{
			if (dest)
				dest[len] = *src;
			len++;
		}
	}
	if (dest)
		dest[len] = 0;

	return len;
}

int connectToShellspawn(void)
{
	struct sockaddr_un addr;
	int sockfd, prefixfd;

	// Connect to the shellspawn daemon in the container. sun_path holds only
	// 108 bytes, so the socket is named through a descriptor of the prefix
	// directory, which keeps the path short for a prefix of any length. This
	// runs after the permanent drop, so the prefix is opened as the user.
	prefixfd = open(prefix, O_PATH | O_DIRECTORY | O_CLOEXEC);
	if (prefixfd == -1)
	{
		fprintf(stderr, "Cannot open the prefix %s: %s\n", prefix, strerror(errno));
		exit(1);
	}

	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	if (!launcherDirSocketPath(addr.sun_path, sizeof(addr.sun_path), prefixfd, SHELLSPAWN_SOCKPATH))
	{
		fprintf(stderr, "Cannot build the shellspawn socket path\n");
		exit(1);
	}

	// The launcher waits only for the socket file to appear, and shellspawn
	// creates it before it listens.
	sockfd = launcherConnectUnixSocket(&addr, 10000);
	if (sockfd == -1)
	{
		fprintf(stderr, "Error connecting to shellspawn in the container (%s" SHELLSPAWN_SOCKPATH "): %s\n", prefix, strerror(errno));
		exit(1);
	}
	close(prefixfd);

	return sockfd;
}

// Finds the invoking user's own account name, whatever ids this process has now, into g_loginName.
// Prints why and returns false if there is none.
static bool lookUpLoginName(void)
{
	struct passwd* pw = getpwuid(g_originalUid);
	char loginBuffer[sizeof(g_loginName)] = "";
	const char* userEnv = getenv("USER");
	const char* lognameEnv = getenv("LOGNAME");
	const char* login;

	if (pw != NULL)
	{
		strncpy(loginBuffer, pw->pw_name, sizeof(loginBuffer) - 1);
		pw = NULL;
	}
	{
		struct passwd* byUser = (userEnv && userEnv[0]) ? getpwnam(userEnv) : NULL;
		bool userIsUid = byUser != NULL && byUser->pw_uid == g_originalUid;
		struct passwd* byLogname = (lognameEnv && lognameEnv[0]) ? getpwnam(lognameEnv) : NULL;
		bool lognameIsUid = byLogname != NULL && byLogname->pw_uid == g_originalUid;

		login = launcherPickLoginName(loginBuffer, userEnv, userIsUid, lognameEnv, lognameIsUid, getlogin());
	}
	if (!login)
	{
		fprintf(stderr, "Cannot determine your user name\n");
		return false;
	}
	snprintf(g_loginName, sizeof(g_loginName), "%s", login);
	return true;
}

void setupShellspawnEnv(int sockfd)
{
	static const char* skip_vars[] = {
		"PATH",
		"TMPDIR",
		"HOME",
		"DARLING_PREFIX",
		"__darling_binfmt_guest",
		"__darling_binfmt_launch",
	};

	char buffer2[4096];
	const bool cleanEnv = launcherSettingEnabled(getenv("DARLING_CLEAN_ENV"));

	// shellspawn's own environment is that of whoever started the container
	if (cleanEnv)
		pushShellspawnCommand(sockfd, SHELLSPAWN_CLEARENV, NULL);

	// Push environment variables
	pushShellspawnCommand(sockfd, SHELLSPAWN_SETENV, 
		"PATH=/usr/bin:"
		"/bin:"
		"/usr/sbin:"
		"/sbin:"
		"/usr/local/bin");
	pushShellspawnCommand(sockfd, SHELLSPAWN_SETENV, "TMPDIR=/private/tmp");

	if (g_loginName[0] == '\0' && !lookUpLoginName())
		exit(1);
	const char* login = g_loginName;

	snprintf(buffer2, sizeof(buffer2), "HOME=/Users/%s", login);
	pushShellspawnCommand(sockfd, SHELLSPAWN_SETENV, buffer2);

	// the prefix's path on the host, for darpath
	snprintf(buffer2, sizeof(buffer2), "DARLING_PREFIX=%s", prefix);
	pushShellspawnCommand(sockfd, SHELLSPAWN_SETENV, buffer2);

	// With the optional host binfmt handler registered, a guest execve() of a Mach-O also goes through
	// darling-binfmt. This marker tells it to call mldr directly instead of starting another container.
	pushShellspawnCommand(sockfd, SHELLSPAWN_SETENV, "__darling_binfmt_guest=1");

	for (char** var_ptr = environ; *var_ptr != NULL; ++var_ptr) {
		const char* var = *var_ptr;
		const char* equal = strchr(var, '=');
		size_t name_len = (equal != NULL) ? (size_t)(equal - var) : strlen(var);
		bool skip_it = false;

		for (size_t i = 0; i < sizeof(skip_vars) / sizeof(*skip_vars); ++i) {
			if (strlen(skip_vars[i]) == name_len && strncmp(var, skip_vars[i], name_len) == 0) {
				skip_it = true;
				break;
			}
		}

		if (skip_it || !launcherGuestMayGet(var) || (cleanEnv && !launcherCleanEnvKeeps(var))) {
			continue;
		}

		pushShellspawnCommand(sockfd, SHELLSPAWN_SETENV, var);
	}
}

void setupWorkingDir(int sockfd)
{
	char buffer2[4096];
	snprintf(buffer2, sizeof(buffer2), SYSTEM_ROOT "%s", g_workingDirectory);
	pushShellspawnCommand(sockfd, SHELLSPAWN_CHDIR, buffer2);
}

void setupIDs(int sockfd)
{
	// The user's own ids, in every mode. Rootless used to send 0 (the user is 0 in darlingserver's user namespace),
	// so the container's programs all ran as root (launchd's domain user/0). In rootless mode launchd still runs as 0
	// of the launcher's user namespace: the user's ids are the guest's only, and libsystem_kernel applies them to files.
	int ids[2] = { g_originalUid, g_originalGid };

	pushShellspawnCommandData(sockfd, SHELLSPAWN_SETUIDGID, ids, sizeof(ids));
}

void setupFDs(int fds[3], int* master)
{
	*master = -1;

	if (isatty(STDIN_FILENO))
		setupPtys(fds, master);
	else
		fds[0] = dup(STDIN_FILENO); // dup() because we close() after spawning
	
	if (*master == -1 || !isatty(STDOUT_FILENO))
		fds[1] = STDOUT_FILENO;
	if (*master == -1 || !isatty(STDERR_FILENO))
		fds[2] = STDERR_FILENO;
}

void spawnGo(int sockfd, int fds[3], int master)
{
	pushShellspawnCommandFDs(sockfd, SHELLSPAWN_GO, fds);
	close(fds[0]);

	shellLoop(sockfd, master);
	
	if (master != -1)
		close(master);
	close(sockfd);
}

void spawnShell(const char** argv)
{
	size_t total_len = 0;
	int count;
	int sockfd;
	char* buffer;
	int fds[3], master;

	if (argv != NULL)
	{
		for (count = 0; argv[count] != NULL; count++)
			total_len += escapeQuotes(NULL, argv[count]);

		buffer = malloc(total_len + count*3);

		char *to = buffer;
		for (int i = 0; argv[i] != NULL; i++)
		{
			if (to != buffer)
				to = stpcpy(to, " ");
			to = stpcpy(to, "'");
			to += escapeQuotes(to, argv[i]);
			to = stpcpy(to, "'");
		}
	}
	else
		buffer = NULL;

	sockfd = connectToShellspawn();

	setupShellspawnEnv(sockfd);

	// Push shell arguments
	if (buffer != NULL)
	{
		pushShellspawnCommand(sockfd, SHELLSPAWN_ADDARG, "-c");
		pushShellspawnCommand(sockfd, SHELLSPAWN_ADDARG, buffer);

		free(buffer);
	}

	setupWorkingDir(sockfd);
	setupIDs(sockfd);
	setupFDs(fds, &master);
	spawnGo(sockfd, fds, master);
}

void spawnBinary(const char* binary, const char** argv)
{
	int fds[3], master;
	int sockfd;

	sockfd = connectToShellspawn();
	setupShellspawnEnv(sockfd);

	pushShellspawnCommand(sockfd, SHELLSPAWN_SETEXEC, binary);

	for (; *argv != NULL; ++argv)
		pushShellspawnCommand(sockfd, SHELLSPAWN_ADDARG, *argv);

	setupWorkingDir(sockfd);
	setupIDs(sockfd);
	setupFDs(fds, &master);
	spawnGo(sockfd, fds, master);
}

void showHelp(const char* argv0)
{
	fprintf(stderr, "This is Darling, translation layer for macOS software.\n\n");
	fprintf(stderr, "Copyright (C) 2012-2023 Lubos Dolezel\n\n");

	fprintf(stderr, "Usage:\n");
	fprintf(stderr, "\t%s <program-path> [arguments...]\n", argv0);
	fprintf(stderr, "\t%s shell [arguments...]\n", argv0);
	fprintf(stderr, "\t%s exec <program-path> [arguments...]\n", argv0);
	fprintf(stderr, "\t%s open [-a application] <file>...\n", argv0);
	fprintf(stderr, "\t%s prefix <create|update|delete|detect> [--prefix DIRECTORY] [--json]\n", argv0);
	fprintf(stderr, "\t%s status [--json]\n", argv0);
	fprintf(stderr, "\t%s shutdown\n", argv0);
	fprintf(stderr, "\t%s remove-workdir\n", argv0);
	fprintf(stderr, "\n");
	fprintf(stderr, "'open' opens files of the host in Darling, as open(1) does there.\n");
	fprintf(stderr, "'status' reports what this launcher is, which mode it would run in and where it would get stuck; it reads only, needs no prefix and works in every mode. '--json' prints it as one JSON object, and '--version --json' prints the same document.\n");
	fprintf(stderr, "'remove-workdir' removes the prefix's overlay work directory (<prefix>.workdir), also after the prefix was deleted.\n\n");
	fprintf(stderr, "Environment variables:\n"
		"DPREFIX - specifies the location of Darling prefix as an absolute path, defaults to ~/.darling\n"
		"DARLING_PROFILE - selects an isolated named prefix at ~/.darling.<name>\n"
		"DARLING_CLEAN_ENV=1 - passes a command only the terminal, locale, user, display, sound, GPU and DARLING_\n"
		"  variables; add others with 'darling shell env NAME=value <command>'.\n"
		"  Applications opened through launchd ('open') are not covered.\n");
}

void showVersion(const char* argv0) {
	fprintf(stderr, "%s " GIT_BRANCH " @ " GIT_COMMIT_HASH "\n", argv0);
	fprintf(stderr, "Copyright (C) 2012-2023 Lubos Dolezel\n");
}

void missingSetuidRoot(void)
{
	char path[4096];
	int len;

	len = readlink("/proc/self/exe", path, sizeof(path)-1);
	if (len < 0)
		strcpy(path, "darling");
	else
		path[len] = '\0';

	fprintf(stderr, "Sorry, the `%s' binary is not setuid root, which is mandatory.\n", path);
	fprintf(stderr, "Darling needs this in order to create mount and PID namespaces and to perform mounts.\n");
	fprintf(stderr, "Without it, set DARLING_ROOTLESS=1 to run in a user namespace of your own, or DARLING_NONROOT=1 to run without namespaces.\n");
	{
		struct launcher_flatpak_info flatpak;

		// In a sandbox one of the two is not an option, and which one is worth saying here rather
		// than leaving to the reader: flatpak's seccomp filter refuses unshare() and mount().
		if (launcherStatusFlatpakInfo("/.flatpak-info", &flatpak))
			fprintf(stderr, "This is a Flatpak application sandbox, where only DARLING_NONROOT=1 can work: the sandbox\n"
				"refuses the namespaces and the mounts the root and rootless modes need.\n");
	}
}

// Rootless mode, in the child that becomes darlingserver: a user namespace in which the user is the
// only id (0, so that the child has the capabilities for mounts and a PID namespace there), and mount
// and UTS namespaces owned by it. The SysV IPC namespace stays shared, as in the root mode.
static bool writeProcFile(const char* path, const char* text)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	size_t length = strlen(text);
	bool ok = fd >= 0 && write(fd, text, length) == (ssize_t) length;

	if (fd >= 0)
		close(fd);
	return ok;
}

static bool enterRootlessNamespaces(void)
{
	char map[64];

	if (unshare(CLONE_NEWUSER | CLONE_NEWNS | CLONE_NEWUTS) != 0)
	{
		fprintf(stderr, "Cannot create the user namespace for rootless mode: %s\n"
			"If this host does not allow user namespaces, set DARLING_NONROOT=1 to run without namespaces.\n", strerror(errno));
		return false;
	}

	// An unprivileged process may map only its own ids, and only after giving up setgroups().
	snprintf(map, sizeof(map), "0 %u 1\n", (unsigned) g_originalUid);
	if (!writeProcFile("/proc/self/setgroups", "deny\n")
		|| !(snprintf(map, sizeof(map), "0 %u 1\n", (unsigned) g_originalGid), writeProcFile("/proc/self/gid_map", map))
		|| !(snprintf(map, sizeof(map), "0 %u 1\n", (unsigned) g_originalUid), writeProcFile("/proc/self/uid_map", map)))
	{
		int error = errno;

		fprintf(stderr, "Cannot map your user into the rootless user namespace: %s\n", strerror(error));
		// Some hosts let an unprivileged process create a user namespace without any capability in it
		// (Ubuntu does so through AppArmor, see kernel.apparmor_restrict_unprivileged_userns).
		if (error == EPERM || error == EACCES)
			fprintf(stderr, "This host lets you create user namespaces but not use them, as Ubuntu's AppArmor restriction of\n"
				"unprivileged user namespaces does. Allow them for the darling launcher in an AppArmor profile,\n"
				"or set DARLING_NONROOT=1 to run without namespaces.\n");
		return false;
	}
	return true;
}

pid_t spawnInitProcess(void)
{
	pid_t pid;
	int pipefd[2];
	char buffer[1];

	if (pipe(pipefd) == -1)
	{
		fprintf(stderr, "Cannot create a pipe for synchronization: %s\n", strerror(errno));
		exit(1);
	}

	// The SysV IPC namespace stays shared with the host: native X11 clients in
	// the container (Mesa among them) pass SysV shared memory segment IDs to the
	// X server through MIT-SHM, which the server can only attach in its own
	// namespace.
	// Only root can do this here; the unprivileged modes give the child its own namespaces below.
	if (privilegedMode() && unshare(CLONE_NEWUTS) != 0)
	{
		fprintf(stderr, "Cannot unshare the UTS namespace to create darling-init: %s\n", strerror(errno));
		exit(1);
	}

	pid = fork();

	if (pid < 0)
	{
		fprintf(stderr, "Cannot fork() to create darling-init: %s\n", strerror(errno));
		exit(1);
	}

	if (pid == 0)
	{
		// The child

		char uid_str[21];
		char gid_str[21];
		char pipefd_str[21];

		snprintf(uid_str, sizeof(uid_str), "%d", g_originalUid);
		snprintf(gid_str, sizeof(gid_str), "%d", g_originalGid);
		snprintf(pipefd_str, sizeof(pipefd_str), "%d", pipefd[1]);

		close(pipefd[0]);

		if (g_mode == LAUNCHER_MODE_ROOTLESS && !enterRootlessNamespaces())
			exit(1);

		// An unprivileged launcher may run from anywhere; darlingserver is told where the system image is.
		// (A privileged launcher never passes this: darlingserver ignores it for root.)
		if (!privilegedMode() && strcmp(g_libexecPath, INSTALL_PREFIX "/libexec/darling") != 0)
			setenv("DARLING_LIBEXEC_PATH", g_libexecPath, 1);

		// This exec runs darlingserver as full root. When another user started
		// us setuid, the kernel marked our own exec secure (AT_SECURE) and the C
		// library ignored the dangerous loader variables, but darlingserver's
		// exec is not marked secure. So it gets only the variables it needs, and
		// a fixed PATH, so that the helpers it runs as root, such as
		// fuse-overlayfs, never come from the user's directories.
		char* const serverArgv[] = { "darlingserver", prefix, uid_str, gid_str, pipefd_str, g_fixPermissions ? "1" : "0", NULL };
		if (g_splitCacheDir != NULL)
			setenv(LAUNCHER_SPLIT_CACHE_VAR, g_splitCacheDir, 1);
		char** serverEnv = launcherServerEnvironment(environ, getauxval(AT_SECURE) != 0);
		if (!serverEnv)
		{
			fprintf(stderr, "Cannot set up the environment for darlingserver\n");
			exit(1);
		}

		execve(g_serverPath, serverArgv, serverEnv);

		fprintf(stderr, "Failed to start darlingserver\n");
		exit(1);
	}

	// Wait for the child to drop UID/GIDs and unshare stuff
	close(pipefd[1]);
	ssize_t got = read(pipefd[0], buffer, 1);

	if (got != 1)
	{
		close(pipefd[0]);

		// The server exits with EX_UNAVAILABLE if it cannot assemble the prefix in the selected filesystem mode
		int status;
		if (waitpid(pid, &status, 0) != pid)
		{
			fprintf(stderr, "Cannot wait for darlingserver: %s\n", strerror(errno));
			exit(1);
		}
		if (WIFEXITED(status) && WEXITSTATUS(status) == EX_UNAVAILABLE && chooseFsMode())
			return spawnInitProcess();
		reportServerExit("while setting up the prefix", status);
		exit(1);
	}

	/*
	snprintf(idmap, sizeof(idmap), "/proc/%d/uid_map", pid);

	file = fopen(idmap, "w");
	if (file != NULL)
	{
		fprintf(file, "0 %d 1\n", g_originalUid); // all users map to our user on the outside
		fclose(file);
	}
	else
	{
		fprintf(stderr, "Cannot set uid_map for the init process: %s\n", strerror(errno));
	}

	snprintf(idmap, sizeof(idmap), "/proc/%d/gid_map", pid);

	file = fopen(idmap, "w");
	if (file != NULL)
	{
		fprintf(file, "0 %d 1\n", g_originalGid); // all groups map to our group on the outside
		fclose(file);
	}
	else
	{
		fprintf(stderr, "Cannot set gid_map for the init process: %s\n", strerror(errno));
	}
	*/

	// kept for launchd's status; the server has written it by the time the launcher sees the server gone
	fcntl(pipefd[0], F_SETFD, FD_CLOEXEC);
	fcntl(pipefd[0], F_SETFL, O_NONBLOCK);
	g_startupPipe = pipefd[0];

	// Here's where we resume the child
	// if we enable user namespaces

	return pid;
}

#define FSMODE_FILE "/.darling-fsmode"

static bool commandInPath(const char* name)
{
	const char* path = getenv("PATH");
	char* copy;
	char* dir;
	char* saveptr;
	bool found = false;

	if (!path)
		return false;

	copy = strdup(path);
	if (!copy)
		return false;

	// The directories come from the user's PATH; look into them as the user.
	useInvokingIds();
	for (dir = strtok_r(copy, ":", &saveptr); dir != NULL && !found; dir = strtok_r(NULL, ":", &saveptr))
	{
		char candidate[4096];
		snprintf(candidate, sizeof(candidate), "%s/%s", dir, name);
		found = faccessat(AT_FDCWD, candidate, X_OK, AT_EACCESS) == 0;
	}
	restoreRootIds();
	free(copy);

	return found;
}

// ----------------------------------------------------------------------------------------------
// `darling status`
//
// Everything below reads: the launcher's own files, the prefix, the image, /proc and the two
// controls a host publishes. Nothing is created, mounted or changed, and no id is switched: stat()
// and access() answer as the invoking user already, which is the question a caller asks ("what can
// this user do"), and they stay correct whether the launcher is installed setuid or not.

static const char* statusPrefixStateName(enum darling_prefix_state state)
{
	switch (state)
	{
		case DARLING_PREFIX_STATE_EMPTY:
			return "empty";
		case DARLING_PREFIX_STATE_INITIALIZED:
			return "initialized";
		case DARLING_PREFIX_STATE_UNINITIALIZED:
			return "uninitialized";
		default:
			return "inspection-error";
	}
}

// Splits a comma-separated list in place into pointers, for the JSON writer's array fields.
static size_t statusSplitList(char* text, const char** items, size_t max)
{
	size_t count = 0;
	char* saveptr = NULL;

	if (text == NULL || text[0] == '\0')
		return 0;

	for (char* item = strtok_r(text, ",", &saveptr); item != NULL && count < max; item = strtok_r(NULL, ",", &saveptr))
		items[count++] = item;

	return count;
}

// The mode of the container that runs now, where the server's id map and owner say so: a single-id
// map is the rootless launcher's user namespace, and the initial map owned by root is the root mode.
// A server that runs as the user in the initial namespace is the same process in the root mode (the
// setuid launcher hands the server over to the user) and in the non-root mode, so nothing known tells
// them apart and the answer is NULL (unknown) instead of a guess.
static const char* statusContainerMode(long pid, uid_t invokingUser)
{
	char path[64];
	char map[128];
	char expected[64];
	struct stat st;

	snprintf(path, sizeof(path), "/proc/%ld", pid);
	if (stat(path, &st) != 0)
		return NULL;

	snprintf(path, sizeof(path), "/proc/%ld/uid_map", pid);
	snprintf(expected, sizeof(expected), "0 %u 1", (unsigned) invokingUser);
	if (launcherStatusReadLine(path, map, sizeof(map)) && strcmp(map, expected) == 0)
		return "rootless";

	return st.st_uid == 0 ? "root" : NULL;
}

// Whether the image carries this guest architecture (the names come from launcherStatusFatSlices()).
static bool statusHasSlice(const struct launcher_status_facts* facts, const char* slice)
{
	for (size_t i = 0; i < facts->sliceCount; ++i)
	{
		if (facts->slices[i] != NULL && strcmp(facts->slices[i], slice) == 0)
			return true;
	}
	return false;
}

static void statusWriteHuman(FILE* out, const struct launcher_status_facts* facts)
{
	fprintf(out, "darling %s%s%s installed in %s\n",
		facts->branch != NULL ? facts->branch : "unknown branch",
		facts->commit != NULL ? " @ " : "",
		facts->commit != NULL ? facts->commit : "",
		facts->installPrefix != NULL ? facts->installPrefix : "an unknown directory");

	fprintf(out, "mode: %s (%s), started %s%s\n",
		launcherStatusModeName(facts->mode),
		facts->modeReason != NULL ? facts->modeReason : "unknown reason",
		facts->privilege != NULL ? facts->privilege : "unknown",
		facts->setuidInstall ? ", installed setuid" : "");

	if (facts->prefix == NULL)
		fprintf(out, "prefix: none (%s)\n", facts->prefixError != NULL ? facts->prefixError : "it cannot be determined");
	else
		fprintf(out, "prefix: %s - %s, %s, %s; filesystem mode: %s (%s)\n",
			facts->prefix,
			facts->prefixState != NULL ? facts->prefixState : "unknown state",
			facts->prefixOwnedByUser ? "owned by you" : "not owned by you",
			facts->prefixWritable ? "writable" : "not writable",
			facts->fsMode != NULL ? facts->fsMode : "unknown",
			facts->fsModeSource != NULL ? facts->fsModeSource : "unknown source");

	if (facts->imagePath != NULL)
	{
		char slices[160] = {0};
		char emulators[160] = {0};

		// The names, not "some": which guest architectures the image carries, and which emulators
		// are installed beside it, is what a caller wants to know before running a program — a
		// slice without an emulator for it and without being the host's own is a program that will
		// not run here. "some" remains the answer when the names do not fit, which is not a lie.
		// Both strings hold the listed names or "none" (see launcherStatusJoinList()).
		if (!launcherStatusJoinList(slices, sizeof(slices), facts->slices, facts->sliceCount))
			memcpy(slices, "some", sizeof("some"));
		if (!launcherStatusJoinList(emulators, sizeof(emulators), facts->emulators, facts->emulatorCount))
			memcpy(emulators, "some", sizeof("some"));

		fprintf(out, "image: %s - %s%s; slices: %s; emulators: %s\n",
			facts->imagePath,
			facts->imageExists ? "present" : "missing",
			facts->imageOwnedByUser ? ", owned by you" : ", not owned by you",
			slices,
			emulators);
	}

	if (facts->containerRunning)
		fprintf(out, "container: running (pid %ld, %s)\n", facts->containerPid, facts->containerMode != NULL ? facts->containerMode : "mode unknown");
	else
		fprintf(out, "container: not running\n");

	fprintf(out, "host: user namespaces %s%s, binfmt_misc %s, muvm %s, fuse-overlayfs %s\n",
		facts->usernsAllowed ? "allowed" : "not allowed",
		facts->apparmorRestrictsUserns ? " (AppArmor restricts them)" : "",
		facts->binfmtMachoRegistered ? "registered" : "not registered",
		facts->muvmAvailable ? "present" : "absent",
		facts->fuseOverlayfsAvailable ? "usable" : "unusable");

	if (facts->sandboxType != NULL)
	{
		fprintf(out, "sandbox: %s %s%s", facts->sandboxType,
			facts->sandboxRuntimeRef ? "runtime " : "",
			facts->sandboxAppId != NULL ? facts->sandboxAppId : "unidentified");
		if (facts->sandboxVersion != NULL)
			fprintf(out, " (flatpak %s)", facts->sandboxVersion);
		fprintf(out, "%s\n", facts->sandboxMultiarch ? ", which allows the i386 architecture" : "");
	}

	for (size_t i = 0; i < facts->warningCount; ++i)
		fprintf(out, "warning: %s\n", facts->warnings[i]);
}

static int statusCommand(int argc, char** argv)
{
	struct launcher_status_facts facts;
	char exePath[4096] = {0};
	char installPrefix[4096] = {0};
	char libexecPath[4096] = {0};
	char slices[256] = {0};
	char emulators[256] = {0};
	char recordedFsMode[64] = {0};
	char shellspawnPath[4200] = {0};
	char prefixPath[4096] = {0};
	char bwrapPathBuffer[4096] = {0};
	char pulseRuntimeBuffer[4200] = {0};
	char pulseCookieBuffer[4200] = {0};
	char pipewireSocketBuffer[4200] = {0};
	char dbusSocketBuffer[4200] = {0};
	char sandboxAppIdBuffer[160] = {0};
	char sandboxInstanceIdBuffer[64] = {0};
	char sandboxVersionBuffer[64] = {0};
	const char* sliceList[LAUNCHER_STATUS_MAX_ITEMS];
	const char* emulatorList[LAUNCHER_STATUS_MAX_ITEMS];
	const char* warnings[6];
	const char* imagePath = NULL;
	size_t warningCount = 0;
	struct stat st;
	bool json = false;
	enum launcher_privilege privilege;
	enum launcher_mode mode;
	enum darling_prefix_error prefixError;
	char* prefix = NULL;

	for (int i = 2; i < argc; ++i)
	{
		if (strcmp(argv[i], "--json") == 0)
			json = true;
		else
		{
			fprintf(stderr, "darling status: unknown option %s\n", argv[i]);
			fprintf(stderr, "Usage: %s status [--json]\n", argv[0]);
			return EX_USAGE;
		}
	}

	memset(&facts, 0, sizeof(facts));

	// What this launcher is and where it is installed. The install prefix comes from the launcher's own
	// path in the unprivileged modes (see launcherInstallPrefix()), exactly as when a container starts.
	{
		ssize_t length = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
		exePath[length > 0 ? length : 0] = '\0';
	}

	privilege = launcherClassifyPrivilege(geteuid() == 0, getauxval(AT_SECURE) != 0, hasCapabilities());
	mode = launcherSelectMode(privilege == LAUNCHER_PRIVILEGED, getenv("DARLING_NONROOT"), getenv("DARLING_ROOTLESS"), LAUNCHER_DEFAULT_NONROOT);

	if (launcherInstallPrefix(mode, INSTALL_PREFIX, exePath[0] == '/' ? exePath : NULL, installPrefix, sizeof(installPrefix)))
	{
		snprintf(libexecPath, sizeof(libexecPath), "%s/libexec/darling", installPrefix);
		facts.installPrefix = installPrefix;
		facts.libexecPath = libexecPath;
	}

	if (stat(exePath, &st) == 0)
		facts.setuidInstall = (st.st_mode & S_ISUID) != 0;

	facts.branch = GIT_BRANCH;
	facts.commit = GIT_COMMIT_HASH;
	facts.mode = mode;
	facts.privilege = privilege == LAUNCHER_PRIVILEGED ? "privileged"
		: privilege == LAUNCHER_PRIVILEGED_NOT_ROOT ? "privileged-not-root" : "unprivileged";

	if (privilege == LAUNCHER_PRIVILEGED)
		facts.modeReason = "setuid-install";
	else if (launcherSettingEnabled(getenv("DARLING_NONROOT")))
		facts.modeReason = "DARLING_NONROOT";
	else if (launcherSettingEnabled(getenv("DARLING_ROOTLESS")))
		facts.modeReason = "DARLING_ROOTLESS";
	else if (mode == LAUNCHER_MODE_NONROOT)
		facts.modeReason = "default-nonroot";
	else if (LAUNCHER_DEFAULT_NONROOT && exePath[0] == '/' && access(installPrefix, W_OK) == 0)
		facts.modeReason = "user-owned-install";
	else
		facts.modeReason = "none";

	// What this host allows. A control a kernel does not publish is answered with what its absence
	// means: unprivileged user namespaces are allowed unless the sysctl says otherwise, and AppArmor
	// restricts them only where its control exists and is on.
	facts.apparmorRestrictsUserns = launcherStatusReadBool("/proc/sys/kernel/apparmor_restrict_unprivileged_userns", false);
	facts.usernsAllowed = launcherStatusReadBool("/proc/sys/kernel/unprivileged_userns_clone", true) && !facts.apparmorRestrictsUserns;
	facts.binfmtMachoRegistered = launcherStatusBinftmMachoRegistered("/proc/sys/fs/binfmt_misc");
	facts.muvmAvailable = launcherStatusInPath("muvm", getenv("PATH"));
	facts.fuseOverlayfsAvailable = launcherStatusInPath("fuse-overlayfs", getenv("PATH")) && access("/dev/fuse", R_OK | W_OK) == 0;

	// The sandbox the launcher runs in. flatpak writes /.flatpak-info for every process it starts,
	// and it is the only thing that says so from inside one: what a sandbox really takes away (its
	// seccomp filter and bubblewrap's --disable-userns, which refuse unshare() and mount() whatever
	// the host allows) is not in a control file. What can be read is which sandbox this is and what
	// it was granted, and the warnings below say what that means for this mode and for the guest.
	{
		struct launcher_flatpak_info flatpak;

		if (launcherStatusFlatpakInfo("/.flatpak-info", &flatpak))
		{
			facts.sandboxType = "flatpak";
			facts.sandboxRuntimeRef = flatpak.runtimeRef;
			facts.sandboxMultiarch = flatpak.multiarch;

			if (flatpak.appId[0] != '\0')
			{
				snprintf(sandboxAppIdBuffer, sizeof(sandboxAppIdBuffer), "%s", flatpak.appId);
				facts.sandboxAppId = sandboxAppIdBuffer;
			}
			if (flatpak.instanceId[0] != '\0')
			{
				snprintf(sandboxInstanceIdBuffer, sizeof(sandboxInstanceIdBuffer), "%s", flatpak.instanceId);
				facts.sandboxInstanceId = sandboxInstanceIdBuffer;
			}
			if (flatpak.version[0] != '\0')
			{
				snprintf(sandboxVersionBuffer, sizeof(sandboxVersionBuffer), "%s", flatpak.version);
				facts.sandboxVersion = sandboxVersionBuffer;
			}
		}
	}

	// The bubblewrap the optional sandbox would look for, on the same fixed list darlingserver passes
	// to BwrapSandbox::findBubblewrap(): what is reported here has to be what the container would get.
	if (launcherStatusFindBubblewrap("/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
			bwrapPathBuffer, sizeof(bwrapPathBuffer)))
	{
		facts.bwrapAvailable = true;
		facts.bwrapPath = bwrapPathBuffer;
	}

	// The session the container would get: the environment the launcher passes on, plus the two things
	// it resolves itself (the PulseAudio server and cookie, see launcher-pulse.c), so that a launcher
	// can ask whether a GUI or an audio client has anything to talk to before starting one.
	facts.xdgRuntimeDir = getenv("XDG_RUNTIME_DIR");
	facts.displayX11 = getenv("DISPLAY") != NULL && getenv("DISPLAY")[0] != '\0';
	facts.displayWayland = getenv("WAYLAND_DISPLAY") != NULL && getenv("WAYLAND_DISPLAY")[0] != '\0';
	launcherStatusDisplayBackend(getenv("DARLING_APPKIT_BACKEND"), getenv("DISPLAY"),
		getenv("WAYLAND_DISPLAY"), &facts.displayBackend, &facts.displaySource);

	facts.pulseServer = getenv("PULSE_SERVER");
	{
		struct launcher_pulse_env pulse;

		memset(&pulse, 0, sizeof(pulse));
		launcherFindPulse(getenv("HOME"), getenv("XDG_RUNTIME_DIR"), getenv("PULSE_SERVER"),
			getenv("PULSE_RUNTIME_PATH"), getenv("PULSE_COOKIE"), &pulse);

		if (strncmp(pulse.runtimePath, "PULSE_RUNTIME_PATH=", 19) == 0
			&& snprintf(pulseRuntimeBuffer, sizeof(pulseRuntimeBuffer), "%s", pulse.runtimePath + 19) < (int) sizeof(pulseRuntimeBuffer))
			facts.pulseRuntimePath = pulseRuntimeBuffer;

		if (strncmp(pulse.cookie, "PULSE_COOKIE=", 13) == 0
			&& snprintf(pulseCookieBuffer, sizeof(pulseCookieBuffer), "%s", pulse.cookie + 13) < (int) sizeof(pulseCookieBuffer))
		{
			facts.pulseCookie = pulseCookieBuffer;
			facts.pulseCookieExists = access(pulseCookieBuffer, R_OK) == 0;
		}
	}

	// PipeWire is the guest's other audio and camera backend (AVFoundation's PipeWire backend and the
	// emulator's hostlib both reach the host's library), and the default remote is a socket in the
	// runtime directory.
	facts.pipewireRemote = getenv("PIPEWIRE_REMOTE");
	if (getenv("XDG_RUNTIME_DIR") != NULL && getenv("XDG_RUNTIME_DIR")[0] != '\0'
		&& snprintf(pipewireSocketBuffer, sizeof(pipewireSocketBuffer), "%s/pipewire-0", getenv("XDG_RUNTIME_DIR")) < (int) sizeof(pipewireSocketBuffer))
	{
		facts.pipewireSocket = pipewireSocketBuffer;
		facts.pipewireSocketExists = launcherStatusPathIsSocket(pipewireSocketBuffer);
	}

	facts.dbusAddress = getenv("DBUS_SESSION_BUS_ADDRESS");
	if (launcherStatusDbusSocket(facts.dbusAddress, dbusSocketBuffer, sizeof(dbusSocketBuffer)))
	{
		facts.dbusSocket = dbusSocketBuffer;
		facts.dbusSocketExists = launcherStatusPathIsSocket(dbusSocketBuffer);
	}

	// The prefix: the same selection, validation and classification the launcher itself uses.
	prefix = darlingSelectPrefix(getenv("DPREFIX"), getenv("DARLING_PROFILE"), getenv("HOME"), &prefixError);
	if (prefix == NULL)
	{
		facts.prefixError = darlingPrefixError(prefixError);
		facts.prefixState = "absent";
	}
	else
	{
		facts.prefix = snprintf(prefixPath, sizeof(prefixPath), "%s", prefix) < (int) sizeof(prefixPath) ? prefixPath : NULL;
		facts.prefixOwnedByUser = stat(prefix, &st) == 0 && st.st_uid == getuid();
		facts.prefixWritable = access(prefix, W_OK) == 0;
		launcherMarkerRead(prefix, &facts.marker);
		facts.prefixState = stat(prefix, &st) != 0 ? "absent" : statusPrefixStateName(darlingClassifyPrefix(prefix));

		snprintf(shellspawnPath, sizeof(shellspawnPath), "%s" SHELLSPAWN_SOCKPATH, prefix);
		facts.shellspawnSocket = shellspawnPath;
		facts.shellspawnSocketExists = access(shellspawnPath, F_OK) == 0;

		{
			char fsModePath[4200];
			char pidPath[4200];
			long pid;

			snprintf(fsModePath, sizeof(fsModePath), "%s" FSMODE_FILE, prefix);
			if (launcherStatusReadLine(fsModePath, recordedFsMode, sizeof(recordedFsMode)))
				facts.recordedFsMode = recordedFsMode;

			// darlingserver writes its pid here when it starts (see waitForServerSocket()).
			snprintf(pidPath, sizeof(pidPath), "%s/.init.pid", prefix);
			pid = launcherStatusReadPid(pidPath);
			if (pid > 0 && kill((pid_t) pid, 0) == 0)
			{
				facts.containerRunning = true;
				facts.containerPid = pid;
				facts.containerMode = statusContainerMode(pid, getuid());
			}
			else
			{
				facts.containerPid = -1;
			}
		}
	}

	if (!facts.containerRunning)
		facts.containerPid = -1;

	// The filesystem mode the prefix would be assembled in. The server decides again for itself (it
	// knows about WSL 1, a recorded mode and a failed mount); this is what the launcher asks for.
	if (mode == LAUNCHER_MODE_NONROOT)
	{
		facts.fsMode = "copy";
		facts.fsModeSource = "nonroot";
	}
	else if (getenv("DARLING_NOOVERLAYFS") != NULL)
	{
		facts.fsMode = launcherSettingEnabled(getenv("DARLING_NOOVERLAYFS")) ? "copy" : "overlayfs";
		facts.fsModeSource = "DARLING_NOOVERLAYFS";
	}
	else if (facts.recordedFsMode != NULL)
	{
		facts.fsMode = facts.recordedFsMode;
		facts.fsModeSource = "recorded";
	}
	else
	{
		facts.fsMode = "overlayfs";
		facts.fsModeSource = "default";
	}

	// The image and what it can run. The slices come from the core library every guest links.
	if (libexecPath[0] != '\0')
	{
		char corePath[4300];
		char emulatorDir[4300];

		snprintf(corePath, sizeof(corePath), "%s/usr/lib/system/libsystem_kernel.dylib", libexecPath);
		snprintf(emulatorDir, sizeof(emulatorDir), "%s/lib", libexecPath);

		imagePath = libexecPath;
		facts.imagePath = imagePath;
		facts.imageExists = stat(libexecPath, &st) == 0;
		facts.imageOwnedByUser = facts.imageExists && st.st_uid == getuid();
		facts.imageWritable = access(libexecPath, W_OK) == 0;

		launcherStatusFatSlices(corePath, slices, sizeof(slices));
		launcherStatusEmulatorBackends(emulatorDir, emulators, sizeof(emulators));
		facts.sliceCount = statusSplitList(slices, sliceList, LAUNCHER_STATUS_MAX_ITEMS);
		facts.slices = facts.sliceCount != 0 ? sliceList : NULL;
		facts.emulatorCount = statusSplitList(emulators, emulatorList, LAUNCHER_STATUS_MAX_ITEMS);
		facts.emulators = facts.emulatorCount != 0 ? emulatorList : NULL;
	}

	// The name the container gives this user: the same choice the launcher makes when it starts one
	// (launcherPickLoginName()), so that a launcher can build the guest's paths from it.
	if (lookUpLoginName())
		facts.guestUser = g_loginName;

	// The two situations in which a container will start and then fail in a confusing place.
	if (mode != LAUNCHER_MODE_ROOT && facts.imageExists && !facts.imageOwnedByUser && !facts.imageWritable)
		warnings[warningCount++] = "the system image is not yours to write, so a guest cannot modify a file that came with it; install Darling into a directory of your own, or run with DARLING_NONROOT=1";
	if (mode == LAUNCHER_MODE_ROOTLESS && facts.apparmorRestrictsUserns)
		warnings[warningCount++] = "this host lets you create a user namespace but not use it (AppArmor); allow it for the darling launcher in a profile, or run with DARLING_NONROOT=1";
	if (facts.prefix != NULL && !facts.prefixWritable)
		warnings[warningCount++] = "the prefix is not writable by you";
	if (facts.sandboxType != NULL && mode != LAUNCHER_MODE_NONROOT)
		warnings[warningCount++] = "this is a Flatpak application sandbox, which refuses the namespaces and the mounts the root and rootless modes need; run with DARLING_NONROOT=1";
	if (facts.sandboxType != NULL && !facts.sandboxMultiarch && statusHasSlice(&facts, "i386"))
		warnings[warningCount++] = "the image carries an i386 slice, and this sandbox does not allow the i386 architecture, which flatpak calls multiarch (--allow=multiarch): 32-bit programs are answered with SIGSYS there";

	facts.warnings = warningCount != 0 ? warnings : NULL;
	facts.warningCount = warningCount;

	if (json)
		launcherStatusWriteJson(stdout, &facts);
	else
		statusWriteHuman(stdout, &facts);

	// Standing still is not an error: `status` answered.
	return EXIT_SUCCESS;
}

// Records the filesystem mode in the prefix, where darlingserver looks for it
static bool recordFsMode(const char* mode)
{
	char* path = (char*) alloca(strlen(prefix) + sizeof(FSMODE_FILE));
	FILE* fp;

	strcpy(path, prefix);
	strcat(path, FSMODE_FILE);

	useInvokingIds();
	fp = fopen(path, "w");
	restoreRootIds();

	if (fp == NULL)
	{
		fprintf(stderr, "Cannot record the filesystem mode in %s: %s\n", path, strerror(errno));
		return false;
	}
	fprintf(fp, "%s\n", mode);
	fclose(fp);
	return true;
}

// The filesystem mode recorded in the prefix, read as the user (the file is theirs); false if none
static bool readFsMode(char* out, size_t size)
{
	char* path = (char*) alloca(strlen(prefix) + sizeof(FSMODE_FILE));
	struct stat st;
	FILE* fp = NULL;
	int fd;

	strcpy(path, prefix);
	strcat(path, FSMODE_FILE);

	useInvokingIds();
	fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	restoreRootIds();

	if (fd >= 0 && fstat(fd, &st) == 0 && S_ISREG(st.st_mode))
		fp = fdopen(fd, "r");
	if (fp == NULL)
	{
		if (fd >= 0)
			close(fd);
		return false;
	}
	bool ok = fgets(out, size, fp) != NULL;
	fclose(fp);
	if (ok)
		out[strcspn(out, "\r\n")] = '\0';
	return ok;
}

int chooseFsMode(void)
{
	static const char* const modes[] = { "overlayfs", "fuse-overlayfs", "copy" };
	char answer[16];
	int choice;

	fprintf(stderr, "\nDarling could not set up the prefix %s with the current filesystem mode.\n", prefix);
	fprintf(stderr, "The kernel's overlayfs cannot be used if the prefix is on a network or similar filesystem, such as NFS.\n");

	// for a prefix that has been used
	const char* const copyWarning = "Copy mode cannot be undone on this used prefix: its files and links that are older than the Darling\n"
		"image's, also system files that you or an installer changed, are replaced, and files you deleted\n"
		"show up as device files.\n";

	if (!isatty(STDIN_FILENO))
	{
		// Nobody to ask: go on to the next mode that can work here, unless the mode was chosen in the
		// environment, which the recorded one does not override (darlingserver reads it first).
		if (getenv("DARLING_NOOVERLAYFS") == NULL)
		{
			char recorded[32];
			bool fuseUsable = commandInPath("fuse-overlayfs") && access("/dev/fuse", R_OK | W_OK) == 0;
			const char* next = launcherNextFsMode(readFsMode(recorded, sizeof(recorded)) ? recorded : NULL, fuseUsable);

			// fuse-overlayfs keeps a used prefix as it is; copy mode does not, so the user has to ask for it
			if (g_prefixWasUsed && next != NULL && strcmp(next, "copy") == 0)
			{
				fprintf(stderr, "This prefix has been used, so it is not switched to copy mode by itself. Start it where it\n"
					"last worked, or use another DPREFIX here. If %s%s holds 'fuse-overlayfs' that the\n"
					"launcher wrote, removing the file returns to the kernel's overlayfs.\n", prefix, FSMODE_FILE);
				next = NULL;
			}

			if (next != NULL && recordFsMode(next))
			{
				fprintf(stderr, "Trying the '%s' mode instead (recorded in %s%s).\n\n", next, prefix, FSMODE_FILE);
				return 1;
			}
		}
		fprintf(stderr, "To select a different mode, write one of 'overlayfs', 'fuse-overlayfs' or 'copy' into %s%s\n", prefix, FSMODE_FILE);
		if (g_prefixWasUsed)
			fputs(copyWarning, stderr);
		exit(1);
	}

	fprintf(stderr, "\nChoose how the prefix should be set up (the choice is recorded in %s%s):\n", prefix, FSMODE_FILE);
	fprintf(stderr, "  1) overlayfs       kernel overlay filesystem; the prefix has to be on a local filesystem\n");
	fprintf(stderr, "  2) fuse-overlayfs  userspace overlay filesystem; works on more filesystems, but needs the fuse-overlayfs tool%s\n",
		commandInPath("fuse-overlayfs") ? "" : " (NOT FOUND in PATH)");
	fprintf(stderr, "  3) copy            copy the system into the prefix; works anywhere, but uses more disk space\n");
	if (g_prefixWasUsed)
		fputs(copyWarning, stderr);
	fprintf(stderr, "Choice [1-3]: ");

	if (fgets(answer, sizeof(answer), stdin) == NULL)
		exit(1);

	choice = atoi(answer);
	if (choice < 1 || choice > 3)
	{
		fprintf(stderr, "No valid choice made.\n");
		exit(1);
	}

	if (!recordFsMode(modes[choice - 1]))
		exit(1);
	return 1;
}

static int flockDescriptor(int fd)
{
	if (fd < 0)
		return -1;
	while (flock(fd, LOCK_EX) != 0)
	{
		if (errno != EINTR)
		{
			close(fd);
			return -1;
		}
	}
	return fd;
}

// Takes the lock that serializes looking at, creating and updating the prefix, so that launchers
// started together on a new prefix don't see each other's half-made one. The lock is on the prefix
// directory itself, which is created here if need be: a lock file in it would make it non-empty,
// and so not a place for a new prefix. Returns the descriptor, or -1 if the directory cannot be
// locked (what is wrong with it is then reported by checkPrefixDir() or setupPrefix()).
int lockPrefix(void)
{
	int fd;

	useInvokingIds();
	mkdir(prefix, 0700);
	fd = open(prefix, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	restoreRootIds();
	return flockDescriptor(fd);
}

// Takes the lock that serializes starting the prefix's container, waiting for another launcher that
// holds it. Returns the descriptor, or -1 if there is no lock file to be had (the start then goes on
// without it, as before). The file stays in the prefix; the lock ends with the descriptor or the process.
int lockContainerStart(void)
{
	char path[4096];
	int fd;

	snprintf(path, sizeof(path), "%s/.start.lock", prefix);
	useInvokingIds();
	fd = open(path, O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
	restoreRootIds();
	return flockDescriptor(fd);
}

void unlockContainerStart(int fd)
{
	if (fd < 0)
		return;
	flock(fd, LOCK_UN);
	close(fd);
}

void putInitPid(pid_t pidInit)
{
	const char pidFile[] = "/.init.pid";
	char* pidPath;
	FILE *fp;

	pidPath = (char*) alloca(strlen(prefix) + sizeof(pidFile));
	strcpy(pidPath, prefix);
	strcat(pidPath, pidFile);

	useInvokingIds();
	fp = fopen(pidPath, "w");
	restoreRootIds();

	if (fp == NULL)
	{
		fprintf(stderr, "Cannot write out PID of the init process: %s\n", strerror(errno));
		return;
	}
	fprintf(fp, "%d", (int) pidInit);
	fclose(fp);
}

char* defaultPrefixPath(void)
{
	const char defaultPath[] = "/.darling";
	const char* home = getenv("HOME");
	char* buf;

	if (!home)
	{
		fprintf(stderr, "Cannot detect your home directory!\n");
		return NULL;
	}

	buf = (char*) malloc(strlen(home) + sizeof(defaultPath));
	strcpy(buf, home);
	strcat(buf, defaultPath);

	return buf;
}

void createDir(const char* path)
{
	struct stat st;

	if (stat(path, &st) == 0)
	{
		if (!S_ISDIR(st.st_mode))
		{
			fprintf(stderr, "%s already exists and is a file. Remove the file.\n", path);
			exit(1);
		}
	}
	else
	{
		if (errno == ENOENT)
		{
			if (mkdir(path, 0755) != 0)
			{
				fprintf(stderr, "Cannot create %s: %s\n", path, strerror(errno));
				exit(1);
			}
		}
		else
		{
			fprintf(stderr, "Cannot access %s: %s\n", path, strerror(errno));
			exit(1);
		}
	}
}

void setupWorkdir()
{
	char* workdir;
	const char suffix[] = ".workdir";
	size_t len;

	len = strlen(prefix);
	workdir = (char*) alloca(len + sizeof(suffix));
	strcpy(workdir, prefix);

	// Remove trailing /
	while (workdir[len-1] == '/')
		len--;
	workdir[len] = '\0';

	strcat(workdir, suffix);

	// The work directory goes next to the prefix, into a directory the user
	// names. Created as root, a prefix path changed under us could make root
	// create a directory anywhere. darlingserver uses it as root, which works
	// whoever owns it.
	useInvokingIds();
	createDir(workdir);
	restoreRootIds();
}

int checkPrefixDir()
{
	struct stat st;
	int result, error;

	// As the user: as root this would also tell the user about paths they
	// cannot see.
	useInvokingIds();
	result = stat(prefix, &st);
	error = errno;
	restoreRootIds();

	if (result == 0)
	{
		if (!S_ISDIR(st.st_mode))
		{
			fprintf(stderr, "%s is a file. Remove the file.\n", prefix);
			exit(1);
		}
		// Inspect the user-controlled tree with the invoking user's credentials.
		useInvokingIds();
		enum darling_prefix_state state = darlingClassifyPrefix(prefix);
		int classifyError = errno;
		restoreRootIds();
		if (state == DARLING_PREFIX_STATE_INSPECTION_ERROR)
		{
			fprintf(stderr, "Cannot inspect prefix %s: %s.\n", prefix, strerror(classifyError));
			exit(1);
		}
		if (state == DARLING_PREFIX_STATE_UNINITIALIZED)
		{
			fprintf(stderr,
				"Prefix %s is non-empty but is not an initialized Darling prefix; refusing to overwrite it.\n"
				"Use an absent/empty directory for a new prefix, or point DPREFIX at an initialized prefix.\n",
				prefix);
			exit(1);
		}
		return state == DARLING_PREFIX_STATE_INITIALIZED;
	}
	if (error == ENOENT)
		return 0; // not found
	fprintf(stderr, "Cannot access %s: %s\n", prefix, strerror(error));
	exit(1);
}

// the guest account record as macOS writes it for a local user:
// the full name in the GECOS field and zsh as the login shell (macOS 10.15+).
#define GUEST_LOGIN_SHELL "/bin/zsh"

// The account's full name: the first GECOS field of the Linux account, or the
// login name when it has none. ':' and newlines would break the record.
static void accountRealName(const struct passwd* pw, char* out, size_t len)
{
	const char* name = pw->pw_gecos ? pw->pw_gecos : "";
	size_t n = strcspn(name, ",");

	if (n == 0)
	{
		name = pw->pw_name;
		n = strlen(name);
	}
	if (n >= len)
		n = len - 1;
	for (size_t i = 0; i < n; i++)
		out[i] = (name[i] == ':' || name[i] == '\n') ? ' ' : name[i];
	out[n] = '\0';
}

// /etc/passwd (master == 0) or /etc/master.passwd (master != 0) for the guest.
static int formatPasswd(char* buf, size_t len, const struct passwd* pw, int uid, int gid, int master)
{
	char realName[256];

	accountRealName(pw, realName, sizeof(realName));
	if (master)
		return snprintf(buf, len,
			"root:*:0:0::0:0:System Administrator:/var/root:/bin/sh\n"
			"%s:*:%d:%d::0:0:%s:/Users/%s:" GUEST_LOGIN_SHELL "\n",
			pw->pw_name, uid, gid, realName, pw->pw_name);
	return snprintf(buf, len,
		"root:*:0:0:System Administrator:/var/root:/bin/sh\n"
		"%s:*:%d:%d:%s:/Users/%s:" GUEST_LOGIN_SHELL "\n",
		pw->pw_name, uid, gid, realName, pw->pw_name);
}

// The groups macOS 15 lists in /etc/group. `user` marks the ones Setup
// Assistant puts the first (administrator) account in; on macOS membership of
// everyone, localaccounts and staff comes from Directory Services, which
// Darling does not have, so the file lists the user there too.
static const struct
{
	const char* name;
	int gid;
	const char* members;
	bool user;
} macosGroups[] = {
	{ "nobody", -2, "", false },
	{ "nogroup", -1, "", false },
	{ "wheel", 0, "root", false },
	{ "daemon", 1, "root", false },
	{ "kmem", 2, "root", false },
	{ "sys", 3, "root", false },
	{ "tty", 4, "root", false },
	{ "operator", 5, "root", false },
	{ "mail", 6, "", false },
	{ "bin", 7, "", false },
	{ "procview", 8, "root", false },
	{ "procmod", 9, "root", false },
	{ "owner", 10, "", false },
	{ "everyone", 12, "", true },
	{ "group", 16, "", false },
	{ "staff", 20, "root", true },
	{ "_appstore", 33, "", true },
	{ "localaccounts", 61, "", true },
	{ "_appserverusr", 79, "", true },
	{ "admin", 80, "root", true },
	{ "_appserveradm", 81, "", true },
	{ "_lpadmin", 98, "", true },
	{ "_lpoperator", 100, "", true },
	{ "_developer", 204, "", true },
	{ "_analyticsusers", 250, "", true },
};

// /etc/group for the guest. A primary gid macOS has no group for gets one
// named after the user, so it still resolves.
static int formatGroup(char* buf, size_t len, const struct passwd* pw, int gid)
{
	size_t used = 0;
	bool primaryListed = false;

	for (size_t i = 0; i < sizeof(macosGroups) / sizeof(macosGroups[0]); i++)
	{
		const char* members = macosGroups[i].members;
		const char* user = macosGroups[i].user ? pw->pw_name : "";
		const char* comma = (*members && *user) ? "," : "";
		int n = snprintf(buf + used, used < len ? len - used : 0, "%s:*:%d:%s%s%s\n",
			macosGroups[i].name, macosGroups[i].gid, members, comma, user);

		if (n < 0)
			return n;
		used += n;
		primaryListed |= macosGroups[i].gid == gid;
	}

	if (!primaryListed)
	{
		int n = snprintf(buf + used, used < len ? len - used : 0, "%s:*:%d:%s\n",
			pw->pw_name, gid, pw->pw_name);
		if (n < 0)
			return n;
		used += n;
	}
	return (int) used;
}

// Create `path` with `content`; a file that exists is never touched.
static int createFile(const char* path, const char* content)
{
	size_t len = strlen(content);
	int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);

	if (fd < 0)
		return errno == EEXIST ? 0 : -1;
	if (write(fd, content, len) != (ssize_t) len)
	{
		close(fd);
		unlink(path);
		return -1;
	}
	return close(fd);
}

// Write the passwd, master.passwd and group of a new prefix. A file the prefix already has (also a link to
// the host's database in an older prefix) is never changed; ensureSystemAccounts adds what is missing.
void writeAccountFiles(void)
{
	static const struct { const char* path; int kind; } files[] = {
		{ "/private/etc/passwd", 0 },
		{ "/private/etc/master.passwd", 1 },
		{ "/private/etc/group", 2 },
	};
	struct passwd* pw = getpwuid(g_originalUid);
	char content[8192];
	char path[4096];

	if (!pw)
	{
		fprintf(stderr, "Failed to find Linux /etc/passwd entry for current user\n");
		return;
	}

	useInvokingIds();

	for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
	{
		int n = files[i].kind == 2
			? formatGroup(content, sizeof(content), pw, g_originalGid)
			: formatPasswd(content, sizeof(content), pw, g_originalUid, g_originalGid, files[i].kind);

		snprintf(path, sizeof(path), "%s%s", prefix, files[i].path);

		if (n < 0 || (size_t) n >= sizeof(content) || createFile(path, content) != 0)
			fprintf(stderr, "Failed to write %s within the prefix\n", files[i].path);
	}

	restoreRootIds();
}

void setupPrefix()
{
	char path[4096];
	size_t plen;
	
	const char* dirs[] = {
		"/Volumes",
		"/Applications",
		"/usr",
		"/usr/local",
		"/usr/local/share",
		"/private",
		"/private/var",
		"/private/var/log",
		"/private/var/db",
		"/private/etc",
		"/var",
		"/var/run",
		"/var/tmp",
		"/var/log"
	};

	fprintf(stderr, "Setting up a new Darling prefix at %s\n", prefix);

	// The prefix and everything in it is created by and for the user.
	useInvokingIds();

	// The new prefix is private to the user whatever the umask: it holds the
	// darlingserver socket and the container's files.
	createDir(prefix);
	if (chmod(prefix, 0700) != 0)
	{
		fprintf(stderr, "Cannot set the permissions of %s: %s\n", prefix, strerror(errno));
		exit(1);
	}
	strcpy(path, prefix);
	strcat(path, "/");
	plen = strlen(path);

	for (size_t i = 0; i < sizeof(dirs)/sizeof(dirs[0]); i++)
	{
		path[plen] = '\0';
		strcat(path, dirs[i]);
		createDir(path);
	}

	// the shared temporary directories are world-writable with the sticky bit, as on macOS
	strcpy(path + plen, "/var/tmp");
	if (chmod(path, 01777) != 0)
	{
		fprintf(stderr, "Cannot set the permissions of %s: %s\n", path, strerror(errno));
		exit(1);
	}

	// NonRoot copies the lower directories only after the launcher's
	// shared-temp mode repair. A read-only lower must not supply their modes.
	if (g_mode == LAUNCHER_MODE_NONROOT && !launcherCreateCopyTmpDirs(prefix))
	{
		fprintf(stderr, "Cannot create temporary directories in the new prefix %s\n", prefix);
		exit(1);
	}

	writeAccountFiles();

	restoreRootIds();
}

// macOS ships these service accounts in its local user database. Launchd jobs
// we install name them in their UserName key, and launchd refuses to start a
// job whose user it cannot look up.
static const struct
{
	const char* name;
	unsigned int id;
	const char* gecos;
} systemAccounts[] = {
	{ "_trustd", 282, "trustd" },
};

enum accountFile
{
	ACCOUNT_FILE_PASSWD,
	ACCOUNT_FILE_MASTER_PASSWD,
	ACCOUNT_FILE_GROUP,
};

static void addMissingAccounts(enum accountFile type, const char* name)
{
	char path[4096];
	struct stat st;
	FILE* file;
	char* line = NULL;
	size_t lineCapacity = 0;
	bool haveName[sizeof(systemAccounts) / sizeof(systemAccounts[0])] = { false };
	bool haveId[sizeof(systemAccounts) / sizeof(systemAccounts[0])] = { false };
	bool endsWithNewline = true;

	snprintf(path, sizeof(path), "%s/private/etc/%s", prefix, name);

	// Older prefixes may link these files to the host's own database, which
	// must not be modified.
	if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode))
		return;

	file = fopen(path, "r+");
	if (!file)
		return;

	while (getline(&line, &lineCapacity, file) != -1)
	{
		size_t len = strlen(line);
		char* fields[3] = { line, NULL, NULL };
		char* p = line;

		endsWithNewline = len > 0 && line[len - 1] == '\n';

		if (line[0] == '#')
			continue;

		for (int i = 1; i < 3 && p; i++)
		{
			p = strchr(p, ':');
			if (p)
			{
				*p++ = '\0';
				fields[i] = p;
			}
		}

		for (size_t i = 0; i < sizeof(systemAccounts) / sizeof(systemAccounts[0]); i++)
		{
			if (strcmp(fields[0], systemAccounts[i].name) == 0)
				haveName[i] = true;
			else if (fields[2] && strtoul(fields[2], NULL, 10) == systemAccounts[i].id)
				haveId[i] = true;
		}
	}
	free(line);

	fseek(file, 0, SEEK_END);
	if (!endsWithNewline)
		fputc('\n', file);

	for (size_t i = 0; i < sizeof(systemAccounts) / sizeof(systemAccounts[0]); i++)
	{
		if (haveName[i])
			continue;
		if (haveId[i])
		{
			fprintf(stderr, "Cannot add account %s to the prefix's /etc/%s: ID %u is already in use\n",
				systemAccounts[i].name, name, systemAccounts[i].id);
			continue;
		}

		switch (type)
		{
			case ACCOUNT_FILE_PASSWD:
				fprintf(file, "%s:*:%u:%u:%s:/var/empty:/usr/bin/false\n",
					systemAccounts[i].name, systemAccounts[i].id, systemAccounts[i].id, systemAccounts[i].gecos);
				break;
			case ACCOUNT_FILE_MASTER_PASSWD:
				fprintf(file, "%s:*:%u:%u::0:0:%s:/var/empty:/usr/bin/false\n",
					systemAccounts[i].name, systemAccounts[i].id, systemAccounts[i].id, systemAccounts[i].gecos);
				break;
			case ACCOUNT_FILE_GROUP:
				fprintf(file, "%s:*:%u:\n", systemAccounts[i].name, systemAccounts[i].id);
				break;
		}
	}

	fclose(file);
}

// macOS puts the administrator accounts in the group admin (gid 80), and the account created at
// setup is one. Authorization Services rules ask for that group, so a prefix gets the group with
// the prefix owner (and root) as members. A prefix that already has a group of that name or id
// keeps it as it is.
static void ensureAdminGroup(void)
{
	char path[4096];
	struct stat st;
	FILE* file;
	char* line = NULL;
	size_t lineCapacity = 0;
	bool found = false;
	bool endsWithNewline = true;
	struct passwd* owner = getpwuid(g_originalUid);

	if (!owner)
		return;

	snprintf(path, sizeof(path), "%s/private/etc/group", prefix);

	// Older prefixes may link this file to the host's own database, which must not be modified.
	if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode))
		return;

	file = fopen(path, "r+");
	if (!file)
		return;

	while (getline(&line, &lineCapacity, file) != -1)
	{
		size_t len = strlen(line);
		char* gid = strchr(line, ':');

		endsWithNewline = len > 0 && line[len - 1] == '\n';

		if (line[0] == '#')
			continue;
		if (strncmp(line, "admin:", 6) == 0)
			found = true;
		else if (gid && (gid = strchr(gid + 1, ':')) != NULL && strtoul(gid + 1, NULL, 10) == 80)
			found = true;
	}
	free(line);

	if (!found)
	{
		fseek(file, 0, SEEK_END);
		if (!endsWithNewline)
			fputc('\n', file);
		fprintf(file, "admin:*:80:root,%s\n", owner->pw_name);
	}

	fclose(file);
}

void ensureSystemAccounts()
{
	// The account files belong to the user who owns the prefix.
	useInvokingIds();

	addMissingAccounts(ACCOUNT_FILE_PASSWD, "passwd");
	addMissingAccounts(ACCOUNT_FILE_MASTER_PASSWD, "master.passwd");
	addMissingAccounts(ACCOUNT_FILE_GROUP, "group");
	ensureAdminGroup();

	restoreRootIds();
}

// macOS keeps the time zone files in /var/db/timezone/zoneinfo, where /var is a link to /private/var.
// A prefix has /var as a directory of its own, so the link the install layout puts under
// private/var/db is only visible as /private/var/db/timezone; add the same link at /var/db. A
// prefix that already has anything at that path keeps it.
void ensureZoneinfoLink()
{
	const char* dirs[] = { "/var/db", "/var/db/timezone" };
	char path[4096];
	struct stat st;

	snprintf(path, sizeof(path), "%s/var", prefix);
	if (lstat(path, &st) != 0 || !S_ISDIR(st.st_mode))
		return; // a prefix whose /var is a link to /private/var already sees the install layout's link

	useInvokingIds();

	for (size_t i = 0; i < sizeof(dirs)/sizeof(dirs[0]); i++)
	{
		snprintf(path, sizeof(path), "%s%s", prefix, dirs[i]);
		if (mkdir(path, 0755) != 0 && errno != EEXIST)
		{
			fprintf(stderr, "Cannot create %s: %s\n", path, strerror(errno));
			restoreRootIds();
			return;
		}
	}

	snprintf(path, sizeof(path), "%s/var/db/timezone/zoneinfo", prefix);
	if (lstat(path, &st) != 0 && errno == ENOENT && symlink("/usr/share/zoneinfo", path) != 0)
		fprintf(stderr, "Cannot create %s: %s\n", path, strerror(errno));

	restoreRootIds();
}

// On macOS /etc/localtime is a link to the zone's file in /var/db/timezone/zoneinfo, and programs take the
// name of the time zone from that link (Mac OS X 10.14.4 and macOS 26 were looked at). The install
// layout's link to the host's /etc/localtime gives the right time but no name: whoever does not follow
// it to the end uses GMT. So the prefix gets a link that names the host's zone, and follows the host at
// each start, until a time zone is set in the prefix: private/var/db/darling-localtime holds what was
// written here last, and any other link stays. A host whose file names no zone keeps the layout's link. A
// running container has the prefix mounted, so it is left for the next start.
void ensureLocaltimeLink()
{
	const char* dirs[] = { "/private", "/private/etc", "/private/var", "/private/var/db" };
	char path[4096], record[4096], zone[256];

	if (getInitProcess() != 0)
		return;

	const bool named = launcherTimeZoneName("/etc/localtime", "/usr/share/zoneinfo", zone, sizeof(zone));

	useInvokingIds();

	for (size_t i = 0; i < sizeof(dirs)/sizeof(dirs[0]); i++)
	{
		snprintf(path, sizeof(path), "%s%s", prefix, dirs[i]);
		if (mkdir(path, 0755) != 0 && errno != EEXIST)
		{
			fprintf(stderr, "Cannot create %s: %s\n", path, strerror(errno));
			restoreRootIds();
			return;
		}
	}

	snprintf(path, sizeof(path), "%s/private/etc/localtime", prefix);
	snprintf(record, sizeof(record), "%s/private/var/db/darling-localtime", prefix);
	if (launcherSetLocaltimeLink(path, record, named ? zone : NULL) != 0)
		fprintf(stderr, "Cannot link %s: %s\n", path, strerror(errno));

	restoreRootIds();
}

// The system-wide preferences of a prefix (/Library/Preferences/.GlobalPreferences.plist) set the
// current locale (AppleLocale) and the language list (AppleLanguages). A prefix that has neither gets
// them from the host's locale (LANGUAGE and the messages locale for the languages; LC_ALL, LC_TIME and
// LANG for the formats), so that dates, numbers and sorting follow the user's host; en_US and en-US
// when the host has none. Values the prefix already has are never changed. A running container
// has the prefix mounted, where a change made from outside is not seen reliably, so it is left for the
// next start.
void ensureGlobalPreferences()
{
	const char* dirs[] = { "/Library", "/Library/Preferences" };
	char path[4096];
	struct launcher_locale locale;

	if (getInitProcess() != 0)
		return;

	launcherDeriveLocale(getenv("LC_ALL"), getenv("LC_MESSAGES"), getenv("LC_TIME"), getenv("LANG"),
		getenv("LANGUAGE"), &locale);

	useInvokingIds();

	for (size_t i = 0; i < sizeof(dirs)/sizeof(dirs[0]); i++)
	{
		snprintf(path, sizeof(path), "%s%s", prefix, dirs[i]);
		if (mkdir(path, 0755) != 0 && errno != EEXIST)
		{
			fprintf(stderr, "Cannot create %s: %s\n", path, strerror(errno));
			restoreRootIds();
			return;
		}
	}

	snprintf(path, sizeof(path), "%s/Library/Preferences/.GlobalPreferences.plist", prefix);
	if (launcherSeedGlobalPreferences(path, &locale) == LAUNCHER_GLOBAL_PREFS_ERROR)
		fprintf(stderr, "Cannot write the default locale to %s: %s\n", path, strerror(errno));

	restoreRootIds();
}

// macOS has /tmp and /var as links to /private/tmp and /private/var, and the guest's install layout has the
// same links. A prefix made by an older launcher (and one that was just set up, which starts with
// directories) has directories of its own that hide them, so a file is at /tmp/x and not at /private/tmp/x.
// They are replaced by the links, their contents moved, when no container is running and everything can
// be moved; otherwise the prefix is left as it is.
void ensureSystemDirLinks()
{
	if (getInitProcess() != 0)
		return;

	useInvokingIds();
	launcherLinkPrefixSystemDirs(prefix);
	restoreRootIds();
}

// The shared temporary directories are 01777 on macOS (every user may create files there, only the
// owner may delete them). Directories the prefix made earlier with 0755 are repaired when no
// container is running, where a change made from outside is not seen reliably.
void ensureSharedTmpModes()
{
	if (getInitProcess() != 0)
		return;

	useInvokingIds();
	launcherEnsureSharedTmpModes(prefix, geteuid());
	restoreRootIds();
}

// Removes .init.pid if the process it names is gone. A process that runs but cannot be inspected (hidepid,
// for one, which can also report it as missing) may be the server: keep the file and give up.
static void forgetExitedInit(pid_t pid, const char* pidPath, const char* procFile)
{
	const int error = errno;

	// the open's own error does not tell: ask again whether the process exists
	if (kill(pid, 0) == -1 && errno == ESRCH)
	{
		unlink(pidPath);
		return;
	}
	fprintf(stderr, "Cannot read %s: %s\n"
		"Process %d, named in %s, cannot be checked. If it is not this prefix's darlingserver, remove that file. "
		"If it is, stop it with `kill %d`.\n",
		procFile, strerror(error), (int)pid, pidPath, (int)pid);
	exit(1);
}

static pid_t findInitProcess(void)
{
	const char pidFile[] = "/.init.pid";
	char* pidPath;
	pid_t pid;
	int pid_i;
	FILE *fp;
	char procBuf[100];
	char *exeBuf, *statusBuf;
	int uidMatch = 0, gidMatch = 0;

	pidPath = (char*) alloca(strlen(prefix) + sizeof(pidFile));
	strcpy(pidPath, prefix);
	strcat(pidPath, pidFile);

	fp = fopen(pidPath, "r");
	if (fp == NULL)
		return 0;

	if (fscanf(fp, "%d", &pid_i) != 1)
	{
		fclose(fp);
		unlink(pidPath);
		return 0;
	}
	fclose(fp);
	pid = (pid_t) pid_i;

	// kill() takes 0 and negative numbers as process groups.
	if (pid <= 0)
	{
		unlink(pidPath);
		return 0;
	}

	// Does the process exist?
	if (kill(pid, 0) == -1)
	{
		unlink(pidPath);
		return 0;
	}

	// A server that has exited remains a zombie until its parent reaps it, and a
	// zombie passes the other checks here. Once the launcher that started it has
	// exited, that parent is init, which in a container started without one may
	// never reap it.
	snprintf(procBuf, sizeof(procBuf), "/proc/%d/stat", pid);
	fp = fopen(procBuf, "r");
	if (fp != NULL)
	{
		char record[1024];
		size_t length = fread(record, 1, sizeof(record) - 1, fp);

		fclose(fp);
		record[length] = '\0';
		if (launcherStatHasExited(record))
		{
			unlink(pidPath);
			return 0;
		}
	}

	// Is it actually an init process?
	snprintf(procBuf, sizeof(procBuf), "/proc/%d/comm", pid);
	fp = fopen(procBuf, "r");
	if (fp == NULL)
	{
		forgetExitedInit(pid, pidPath, procBuf);
		return 0;
	}

	if (fscanf(fp, "%ms", &exeBuf) != 1)
	{
		fclose(fp);
		unlink(pidPath);
		return 0;
	}
	fclose(fp);

	if (strcmp(exeBuf, "darlingserver") != 0)
	{
		unlink(pidPath);
		return 0;
	}
	free(exeBuf);

	// Does that darlingserver serve this prefix? A prefix copied while its
	// container was running carries the original's .init.pid, so the pid names a
	// live darlingserver of this user, but one started for another directory.
	// Joining it would run this prefix's commands in that container, while the
	// sockets here belong to nothing: take such a pid file for stale.
	snprintf(procBuf, sizeof(procBuf), "/proc/%d/cmdline", pid);
	fp = fopen(procBuf, "r");
	if (fp != NULL)
	{
		char cmdline[4096];
		size_t length = fread(cmdline, 1, sizeof(cmdline), fp);

		fclose(fp);

		if (!launcherServerCommandLineMatchesPrefix(cmdline, length, prefix))
		{
			// The same directory under another spelling is still this prefix's
			// container, as when a prefix is reached through a different path.
			// Any other directory means the pid file came from elsewhere.
			char serverPrefix[PATH_MAX];
			size_t prefixLength = 0;
			const char* argument = launcherServerCommandLinePrefix(cmdline, length, &prefixLength);
			struct stat serverStat, prefixStat;
			bool sameDirectory = false;

			if (argument != NULL && prefixLength < sizeof(serverPrefix))
			{
				memcpy(serverPrefix, argument, prefixLength);
				serverPrefix[prefixLength] = '\0';
				sameDirectory = stat(serverPrefix, &serverStat) == 0
					&& stat(prefix, &prefixStat) == 0
					&& serverStat.st_dev == prefixStat.st_dev
					&& serverStat.st_ino == prefixStat.st_ino;
			}

			if (!sameDirectory)
			{
				unlink(pidPath);
				return 0;
			}
		}
	}

	// Is it owned by the current user?
	if (g_originalUid != 0)
	{
		snprintf(procBuf, sizeof(procBuf), "/proc/%d/status", pid);
		fp = fopen(procBuf, "r");
		if (fp == NULL)
		{
			forgetExitedInit(pid, pidPath, procBuf);
			return 0;
		}

		while (1)
		{
			statusBuf = NULL;
			size_t len;
			if (getline(&statusBuf, &len, fp) == -1)
				break;
			int rid, eid, sid, fid;
			if (sscanf(statusBuf, "Uid: %d %d %d %d", &rid, &eid, &sid, &fid) == 4)
			{
				uidMatch = (rid == g_originalUid && eid == g_originalUid && (sid == g_originalUid || sid == 0));
			}
			if (sscanf(statusBuf, "Gid: %d %d %d %d", &rid, &eid, &sid, &fid) == 4)
			{
				gidMatch = (rid == g_originalGid && eid == g_originalGid && (sid == g_originalGid || sid == 0));
			}
			free(statusBuf);
		}
		fclose(fp);

		if (!uidMatch || !gidMatch)
		{
			unlink(pidPath);
			return 0;
		}
	}

	return pid;
}

pid_t getInitProcess()
{
	pid_t pid;

	// The pid file is in the user's prefix, and a stale one is removed; both
	// as the user. The /proc files read to confirm the pid are readable by the
	// user as well.
	useInvokingIds();
	pid = findInitProcess();
	restoreRootIds();

	return pid;
}

// ----------------------------------------------------------------------------------------------
// `darling prefix`
//
// What a launcher, a script or a user does with a prefix outside a running container: make one,
// bring an existing one up to date, remove one, or ask what a directory is. `create` is the prefix
// part of a normal start and then stops, `update` is Darling's `wineboot -u`, `delete` refuses to
// run while the prefix has a container and only ever removes a directory that is a Darling prefix,
// and `detect` answers for any directory, including a prefix an older launcher made (those carry no
// marker; see launcher-marker.h).

static void prefixUsage(FILE* out, const char* argv0)
{
	fprintf(out,
		"Usage: %s prefix <command> [--prefix DIRECTORY] [--json]\n"
		"\n"
		"  create   create and initialize a prefix (the prefix part of a normal start)\n"
		"  update   run the setup of an existing prefix again, and adopt the marker of an older one\n"
		"  delete   remove the prefix and its work directory (needs --force, and no running container)\n"
		"  detect   say what a directory is: a Darling prefix, an empty directory, or neither\n"
		"\n"
		"The directory may be given as --prefix DIRECTORY or on its own; without either, the prefix is\n"
		"the one DPREFIX or DARLING_PROFILE names.\n"
		"detect exits 0 for a Darling prefix and 1 for anything else, so it can be used in a test.\n",
		argv0);
}

// What a prefix command works from: what the directory is, and where its work directory is.
struct prefix_facts
{
	const char* path;
	bool exists;
	enum darling_prefix_state state;
	enum launcher_prefix_kind kind;
	struct launcher_marker marker;
	char workdir[4200];
	bool workdirExists;
};

static void prefixGather(const char* path, struct prefix_facts* facts)
{
	struct stat st;

	memset(facts, 0, sizeof(*facts));
	facts->path = path;
	snprintf(facts->workdir, sizeof(facts->workdir), "%s.workdir", path);

	// The directory is the user's, so it is inspected with the user's ids, exactly as the launcher
	// inspects the prefix it is about to run (see checkPrefixDir()).
	useInvokingIds();
	facts->exists = stat(path, &st) == 0 && S_ISDIR(st.st_mode);
	facts->state = facts->exists ? darlingClassifyPrefix(path) : DARLING_PREFIX_STATE_EMPTY;
	launcherMarkerRead(path, &facts->marker);
	facts->workdirExists = stat(facts->workdir, &st) == 0;
	restoreRootIds();

	// A path that is not there is a place for a prefix, which is what an empty directory is too.
	facts->kind = launcherPrefixKind(facts->exists ? facts->state : DARLING_PREFIX_STATE_EMPTY,
		facts->marker.present);
}

static const char* prefixStateName(enum darling_prefix_state state)
{
	switch (state)
	{
		case DARLING_PREFIX_STATE_EMPTY:
			return "empty";
		case DARLING_PREFIX_STATE_INITIALIZED:
			return "initialized";
		case DARLING_PREFIX_STATE_UNINITIALIZED:
			return "uninitialized";
		default:
			return "inspection-error";
	}
}

static void prefixJsonString(FILE* out, const char* value)
{
	fputc('"', out);
	for (const char* at = value; *at != '\0'; ++at)
	{
		if (*at == '"' || *at == '\\')
			fputc('\\', out);
		fputc(*at, out);
	}
	fputc('"', out);
}

static void prefixWriteJson(FILE* out, const struct prefix_facts* facts, const char* action)
{
	fprintf(out, "{\n  \"schema\": 1,\n  \"action\": \"%s\",\n  \"path\": ", action);
	prefixJsonString(out, facts->path);
	fprintf(out, ",\n  \"kind\": \"%s\",\n  \"state\": \"%s\",\n  \"exists\": %s,\n",
		launcherPrefixKindName(facts->kind), prefixStateName(facts->state),
		facts->exists ? "true" : "false");
	launcherMarkerWriteJson(out, &facts->marker, "  ");
	fprintf(out, ",\n  \"workdir\": {\"path\": ");
	prefixJsonString(out, facts->workdir);
	fprintf(out, ", \"exists\": %s}\n}\n", facts->workdirExists ? "true" : "false");
}

static void prefixDescribe(const struct prefix_facts* facts)
{
	switch (facts->kind)
	{
		case LAUNCHER_PREFIX_KIND_DARLING:
			printf("%s: a Darling prefix (%s)", facts->path, prefixStateName(facts->state));
			if (facts->marker.present && facts->marker.schema == LAUNCHER_MARKER_SCHEMA && facts->marker.createdBy[0] != '\0')
				printf(", made by %s", facts->marker.createdBy);
			else if (facts->marker.present)
				printf(", with a marker this launcher does not understand");
			else
				printf(", made before the marker existed");
			break;
		case LAUNCHER_PREFIX_KIND_EMPTY:
			printf("%s: empty, so a prefix can be created there", facts->path);
			break;
		default:
			printf("%s: not a Darling prefix", facts->path);
			break;
	}

	if (facts->workdirExists)
		printf("; work directory %s", facts->workdir);
	printf("\n");
}

// Writes the marker, once, as the user (the prefix is theirs).
static void prefixAdoptMarker(const char* path)
{
	useInvokingIds();
	if (!launcherMarkerWrite(path, GIT_BRANCH " @ " GIT_COMMIT_HASH, (long) time(NULL)))
		fprintf(stderr, "Cannot write %s%s: %s\n", path, LAUNCHER_MARKER_NAME, strerror(errno));
	restoreRootIds();
}

static int prefixDetect(const char* path, bool json)
{
	struct prefix_facts facts;

	prefixGather(path, &facts);

	if (json)
		prefixWriteJson(stdout, &facts, "detect");
	else
		prefixDescribe(&facts);

	return facts.kind == LAUNCHER_PREFIX_KIND_DARLING ? 0 : 1;
}

static int prefixCreate(const char* path, bool json)
{
	struct prefix_facts facts;

	prefixGather(path, &facts);
	if (facts.kind == LAUNCHER_PREFIX_KIND_NONE)
	{
		// The launcher's own refusal for a path that cannot hold a prefix, with its own wording
		// (a file, or a non-empty directory that is not a prefix).
		if (!checkPrefixDir())
			fprintf(stderr, "%s is not a Darling prefix; refusing to create one there.\n", path);
		return 1;
	}

	int prefixLock = lockPrefix();

	if (!checkPrefixDir())
	{
		setupPrefix();
		g_fixPermissions = true;
	}
	checkPrefixOwner();
	ensureSystemAccounts();
	ensureSystemDirLinks();
	ensureZoneinfoLink();
	ensureLocaltimeLink();
	ensureGlobalPreferences();
	ensureSharedTmpModes();
	prefixAdoptMarker(path);
	unlockContainerStart(prefixLock);

	prefixGather(path, &facts);
	if (json)
		prefixWriteJson(stdout, &facts, "create");
	else
		printf("%s: a Darling prefix, ready to use\n", path);

	return 0;
}

static int prefixUpdate(const char* path, bool json)
{
	struct prefix_facts facts;

	prefixGather(path, &facts);
	if (facts.kind != LAUNCHER_PREFIX_KIND_DARLING)
	{
		fprintf(stderr, "%s is not a Darling prefix; there is nothing to update.\n", path);
		return 1;
	}
	if (getInitProcess() != 0)
	{
		fprintf(stderr, "A Darling container is running for %s: stop it with 'darling shutdown' first.\n", path);
		return 1;
	}

	// Every step is idempotent: this is what a normal start does to an existing prefix, and the
	// launcher runs them all every time.
	checkPrefixOwner();
	ensureSystemAccounts();
	ensureSystemDirLinks();
	ensureZoneinfoLink();
	ensureLocaltimeLink();
	ensureGlobalPreferences();
	ensureSharedTmpModes();

	if (!facts.marker.present)
		prefixAdoptMarker(path);

	prefixGather(path, &facts);
	if (json)
		prefixWriteJson(stdout, &facts, "update");
	else
		printf("%s: a Darling prefix (%s), up to date\n", path, prefixStateName(facts.state));

	return 0;
}

static int prefixDelete(const char* path, bool force)
{
	struct prefix_facts facts;
	int error;

	prefixGather(path, &facts);
	if (!launcherPrefixDeletable(facts.kind, force))
	{
		if (facts.kind == LAUNCHER_PREFIX_KIND_DARLING)
			fprintf(stderr, "%s is a Darling prefix; removing it needs --force.\n", path);
		else
			fprintf(stderr, "%s is not a Darling prefix; refusing to remove it.\n", path);
		return 1;
	}
	if (getInitProcess() != 0)
	{
		fprintf(stderr, "A Darling container is running for %s: stop it with 'darling shutdown' first.\n", path);
		return 1;
	}
	if (g_mode == LAUNCHER_MODE_NONROOT)
	{
		pid_t server = 0;
		int count = countOrphans(&server);

		if (count < 0)
			fprintf(stderr, "Cannot inspect running processes: %s\n", strerror(errno));
		else if (count > 0 || server != 0)
			fprintf(stderr, "Processes of %s are still running: stop them with 'darling shutdown' first.\n", path);
		if (count != 0 || server != 0)
			return 1;
	}

	// The prefix is the user's own directory: it is removed as the user, and only entries that user
	// may unlink are (see launcherPrefixRemoveTree()).
	useInvokingIds();
	error = launcherPrefixRemoveTree(path, g_originalUid);
	restoreRootIds();
	if (error != 0)
	{
		fprintf(stderr, "Cannot remove %s: %s\n", path, strerror(error));
		return 1;
	}

	// The work directory next to it is what an overlay leaves behind, and the launcher already knows
	// how to remove that, including the parts only root may touch.
	return removeWorkdirCommand();
}

static int prefixCommand(int argc, char** argv)
{
	const char* verb = argc > 2 ? argv[2] : NULL;
	const char* target = NULL;
	bool json = false;
	bool force = false;

	if (verb == NULL || strcmp(verb, "-h") == 0 || strcmp(verb, "--help") == 0)
	{
		prefixUsage(verb == NULL ? stderr : stdout, argv[0]);
		return verb == NULL ? EX_USAGE : 0;
	}

	for (int i = 3; i < argc; ++i)
	{
		if (strcmp(argv[i], "--json") == 0)
		{
			json = true;
		}
		else if (strcmp(argv[i], "--force") == 0)
		{
			force = true;
		}
		else if (strcmp(argv[i], "--prefix") == 0)
		{
			if (i + 1 >= argc)
			{
				fprintf(stderr, "darling prefix: --prefix needs a directory\n");
				return EX_USAGE;
			}
			target = argv[++i];
		}
		else if (argv[i][0] != '-')
		{
			// The directory may also be given on its own, as `darling prefix detect /some/dir`.
			if (target != NULL)
			{
				fprintf(stderr, "darling prefix: the directory is given twice\n");
				return EX_USAGE;
			}
			target = argv[i];
		}
		else
		{
			fprintf(stderr, "darling prefix: unknown option %s\n", argv[i]);
			return EX_USAGE;
		}
	}

	if (target != NULL)
	{
		// The same validation the launcher applies to the prefix it is about to run.
		enum launcher_prefix_check check = launcherCheckPrefix(target);
		if (check != LAUNCHER_PREFIX_OK)
		{
			fprintf(stderr, "%s: %s\n", launcherPrefixCheckMessage(check), target);
			return EX_USAGE;
		}
		prefix = (char*) target;
	}

	if (strcmp(verb, "detect") == 0)
		return prefixDetect(prefix, json);
	if (strcmp(verb, "create") == 0)
		return prefixCreate(prefix, json);
	if (strcmp(verb, "update") == 0)
		return prefixUpdate(prefix, json);
	if (strcmp(verb, "delete") == 0)
		return prefixDelete(prefix, force);

	fprintf(stderr, "darling prefix: unknown command %s\n", verb);
	prefixUsage(stderr, argv[0]);
	return EX_USAGE;
}

// Whether the prefix's group holds nobody but the user (see launcher-prefix.h).
static bool prefixGroupIsUserPrivate(gid_t gid)
{
	struct passwd* pw;
	struct group* gr;
	bool result = false;

	// The account databases are the host's; look them up as the user.
	useInvokingIds();
	pw = getpwuid(g_originalUid);
	if (pw != NULL)
	{
		char* name = strdup(pw->pw_name);
		gr = getgrgid(gid);
		if (name != NULL && gr != NULL)
			result = launcherGroupIsUserPrivate(gr->gr_gid, gr->gr_name, gr->gr_mem, g_originalGid, name);
		free(name);
	}
	restoreRootIds();

	return result;
}

void checkPrefixOwner()
{
	struct stat st;
	int result, error;

	useInvokingIds();
	result = stat(prefix, &st);
	error = errno;
	restoreRootIds();

	if (result == 0)
	{
		if (g_originalUid != 0 && st.st_uid != g_originalUid)
		{
			fprintf(stderr, "You do not own the prefix directory.\n");
			exit(1);
		}
		if (!launcherPrefixModeAcceptable(st.st_mode, (st.st_mode & S_IWGRP) && prefixGroupIsUserPrivate(st.st_gid)))
		{
			fprintf(stderr, "The prefix directory %s is writable by other users. To use it, run: chmod go-w '%s'\n", prefix, prefix);
			exit(1);
		}
	}
	else if (error == EACCES)
	{
		fprintf(stderr, "You do not own the prefix directory.\n");
		exit(1);
	}
}
