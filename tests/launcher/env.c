// Host-side test of the environment the setuid launcher passes to darlingserver
// (src/startup/launcher-env.c).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "launcher-env.h"

static int g_failures = 0;

#define CHECK(cond) do { \
		if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
	} while (0)

static size_t countOf(char** env)
{
	size_t n = 0;

	while (env[n] != NULL)
		n++;
	return n;
}

static int indexOf(char** env, const char* entry)
{
	for (size_t i = 0; env[i] != NULL; i++)
	{
		if (strcmp(env[i], entry) == 0)
			return (int) i;
	}
	return -1;
}

static bool hasName(char** env, const char* name)
{
	for (size_t i = 0; env[i] != NULL; i++)
	{
		if (launcherEnvEntryIs(env[i], name))
			return true;
	}
	return false;
}

static char* g_userEnv[] = {
	"HOME=/home/user",
	"PATH=/home/user/bin:/usr/bin",
	"XDG_CONFIG_HOME=/home/user/.config",
	"DARLING_NOOVERLAYFS=1",
	"DSERVER_INIT=/sbin/launchd",
	"DSERVER_LOG_LEVEL=debug",
	"DSERVER_LOG_STDERR=1",
	"DTAPE_LOG_SAFE_STUBS=1",
	"WSLENV=",
	"WSL_INTEROP=/run/WSL/1_interop",
	"DISPLAY=:99",
	"WAYLAND_DISPLAY=wayland-0",
	"XAUTHORITY=/home/user/.Xauthority",
	"XDG_RUNTIME_DIR=/run/user/1000",
	"DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus",
	"DBUS_SESSION_BUS_PID=1234",
	"PULSE_SERVER=unix:/run/user/1000/pulse/native",
	"PULSE_RUNTIME_PATH=/tmp/pulse-abc",
	"PULSE_COOKIE=/home/user/.config/pulse/cookie",
	"KRB5_CONFIG=/home/user/krb5.conf",
	"VK_DRIVER_FILES=/opt/vk/a_icd.json",
	"VK_ICD_FILENAMES=/opt/vk/b_icd.json",
	"VK_ADD_DRIVER_FILES=/opt/vk/c_icd.json",
	"DYLD_SHARED_CACHE_SPLIT_DIR=/System/Library/dyld",
	"DYLD_INSERT_LIBRARIES=/home/user/evil.dylib",
	"VK_LAYER_PATH=/home/user/layers",
	"PULSE_SINK=evil",
	"DISPLAYS=:1",
	"DSERVER_WAIT4DEBUGGER=1",
	"SHELL=/bin/bash",
	"IFS= ",
	"ENV=/home/user/.evil",
	"BASH_ENV=/home/user/.evil",
	"LD_AUDIT=/home/user/audit.so",
	"GCONV_PATH=/home/user/gconv",
	"HOMEDIR=/x",
	"HOME",
	"=HOME",
	"XDG_CONFIG_HOMEX=/x",
	"LD_LIBRARY_PATH=/home/user/lib",
	"LD_PRELOAD=/home/user/preload.so",
	"",
	"LD_LIBRARY_PATHS=/kept",
	NULL
};

static void test_entry_names(void)
{
	CHECK(launcherEnvEntryIs("HOME=/x", "HOME"));
	CHECK(launcherEnvEntryIs("HOME=", "HOME"));
	CHECK(!launcherEnvEntryIs("HOMEDIR=/x", "HOME"));
	CHECK(!launcherEnvEntryIs("HOM=/x", "HOME"));
	CHECK(!launcherEnvEntryIs("HOME", "HOME"));
	CHECK(!launcherEnvEntryIs("=HOME", "HOME"));
	CHECK(!launcherEnvEntryIs("", "HOME"));
}

static void test_restricted(void)
{
	char** env = launcherServerEnvironment(g_userEnv, true);

	CHECK(env != NULL);
	if (!env)
		return;

	// Exactly the allowlisted variables and the fixed PATH, in their order.
	CHECK(indexOf(env, LAUNCHER_SERVER_PATH) == 0);
	CHECK(indexOf(env, "HOME=/home/user") == 1);
	CHECK(indexOf(env, "XDG_CONFIG_HOME=/home/user/.config") == 2);
	CHECK(indexOf(env, "DARLING_NOOVERLAYFS=1") == 3);
	CHECK(indexOf(env, "DSERVER_INIT=/sbin/launchd") == 4);
	CHECK(indexOf(env, "DSERVER_LOG_LEVEL=debug") == 5);
	CHECK(indexOf(env, "DSERVER_LOG_STDERR=1") == 6);
	CHECK(indexOf(env, "DTAPE_LOG_SAFE_STUBS=1") == 7);
	CHECK(indexOf(env, "WSLENV=") == 8);
	CHECK(indexOf(env, "WSL_INTEROP=/run/WSL/1_interop") == 9);
	CHECK(indexOf(env, "DISPLAY=:99") == 10);
	CHECK(indexOf(env, "WAYLAND_DISPLAY=wayland-0") == 11);
	CHECK(indexOf(env, "XAUTHORITY=/home/user/.Xauthority") == 12);
	CHECK(indexOf(env, "XDG_RUNTIME_DIR=/run/user/1000") == 13);
	CHECK(indexOf(env, "DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus") == 14);
	CHECK(!hasName(env, "DBUS_SESSION_BUS_PID"));
	CHECK(indexOf(env, "PULSE_SERVER=unix:/run/user/1000/pulse/native") == 15);
	CHECK(indexOf(env, "PULSE_RUNTIME_PATH=/tmp/pulse-abc") == 16);
	CHECK(indexOf(env, "PULSE_COOKIE=/home/user/.config/pulse/cookie") == 17);
	CHECK(indexOf(env, "KRB5_CONFIG=/home/user/krb5.conf") == 18);
	CHECK(indexOf(env, "VK_DRIVER_FILES=/opt/vk/a_icd.json") == 19);
	CHECK(indexOf(env, "VK_ICD_FILENAMES=/opt/vk/b_icd.json") == 20);
	CHECK(indexOf(env, "VK_ADD_DRIVER_FILES=/opt/vk/c_icd.json") == 21);
	CHECK(indexOf(env, "DYLD_SHARED_CACHE_SPLIT_DIR=/System/Library/dyld") == 22);
	CHECK(!hasName(env, "DYLD_INSERT_LIBRARIES"));
	CHECK(!hasName(env, "VK_LAYER_PATH"));
	CHECK(!hasName(env, "PULSE_SINK"));
	CHECK(countOf(env) == 23);
	CHECK(!hasName(env, "DISPLAYS"));

	// In particular, none of these.
	CHECK(indexOf(env, "PATH=/home/user/bin:/usr/bin") < 0);
	CHECK(!hasName(env, "DSERVER_WAIT4DEBUGGER"));
	CHECK(!hasName(env, "SHELL"));
	CHECK(!hasName(env, "IFS"));
	CHECK(!hasName(env, "ENV"));
	CHECK(!hasName(env, "BASH_ENV"));
	CHECK(!hasName(env, "LD_AUDIT"));
	CHECK(!hasName(env, "GCONV_PATH"));
	CHECK(!hasName(env, "HOMEDIR"));
	CHECK(!hasName(env, "XDG_CONFIG_HOMEX"));
	CHECK(indexOf(env, "HOME") < 0);
	CHECK(indexOf(env, "=HOME") < 0);
	CHECK(!hasName(env, "LD_LIBRARY_PATH"));
	CHECK(!hasName(env, "LD_PRELOAD"));

	free(env);
}

static void test_restricted_empty(void)
{
	char* empty[] = { NULL };
	char** env = launcherServerEnvironment(empty, true);

	CHECK(env != NULL);
	if (!env)
		return;
	CHECK(countOf(env) == 1);
	CHECK(strcmp(env[0], LAUNCHER_SERVER_PATH) == 0);
	free(env);
}

static void test_guest(void)
{
	CHECK(launcherGuestMayGet("HOME=/home/user"));
	CHECK(launcherGuestMayGet("EMPTY="));
	CHECK(launcherGuestMayGet("DYLD_LIBRARY_PATH=/usr/local/lib"));
	CHECK(launcherGuestMayGet("LD_LIBRARY_PATHS=/x"));
	CHECK(launcherGuestMayGet("MY_LD_PRELOAD=/x"));
	CHECK(launcherGuestMayGet("KRB5_CONFIG=/etc/krb5.conf"));

	CHECK(!launcherGuestMayGet("LD_LIBRARY_PATH=/home/user/lib"));
	CHECK(!launcherGuestMayGet("LD_LIBRARY_PATH="));
	CHECK(!launcherGuestMayGet("LD_PRELOAD=/home/user/preload.so"));
	CHECK(!launcherGuestMayGet(""));
	CHECK(!launcherGuestMayGet("NOEQUALS"));
	CHECK(!launcherGuestMayGet("=value"));
	CHECK(!launcherGuestMayGet("="));
}

static void test_exported_bash_functions(void)
{
	// darlinghq/darling#1123: a host shell function shadowed the guest's which.
	CHECK(!launcherGuestMayGet("BASH_FUNC_which%%=() { /usr/bin/which --tty-only \"$@\"; }"));
	CHECK(!launcherGuestMayGet("BASH_FUNC_which()=() { :; }"));
	CHECK(launcherGuestMayGet("BASH_FUNCTIONS=1"));
	CHECK(launcherGuestMayGet("MY_BASH_FUNC_x=1"));
}

static void test_clean_environment(void)
{
	static const char* const kept[] = {
		"TERM=xterm", "COLORTERM=truecolor", "COLORFGBG=15;0", "LANG=cs_CZ.UTF-8", "LANGUAGE=cs", "TZ=UTC",
		"USER=u", "LOGNAME=u", "DISPLAY=:1", "WAYLAND_DISPLAY=wayland-0", "XAUTHORITY=/x", "XMODIFIERS=@im=none",
		"DBUS_SESSION_BUS_ADDRESS=unix:path=/b", "DBUS_SYSTEM_BUS_ADDRESS=unix:path=/s", "KRB5_CONFIG=/etc/krb5.conf",
		"GDK_SCALE=2", "DRI_PRIME=1", "LC_ALL=C", "DARLING_PPC_CORE=cached", "XTRACE_NO_COLOR=1",
		"XDG_RUNTIME_DIR=/run/user/1000", "XKB_DEFAULT_LAYOUT=cz", "XCURSOR_SIZE=24", "PULSE_SERVER=unix:/p",
		"PIPEWIRE_REMOTE=pipewire-0", "ALSA_CARD=1", "MESA_GL_VERSION_OVERRIDE=4.6", "LIBGL_ALWAYS_SOFTWARE=1",
		"__GL_SYNC_TO_VBLANK=0", "__NV_PRIME_RENDER_OFFLOAD=1", "__EGL_VENDOR_LIBRARY_DIRS=/e",
		"VK_DRIVER_FILES=/v", "STUB_VERBOSE=1",
	};
	static const char* const dropped[] = {
		"HOME=/home/user", "PATH=/usr/bin", "SHELL=/usr/bin/fish", "TMPDIR=/tmp/x", "TERMINFO=/usr/share/terminfo",
		"SSH_AUTH_SOCK=/run/agent", "BASH_ENV=/home/user/.evil", "DISPLAYS=:1", "LCX=1", "MY_LC_ALL=C",
		"DYLD_LIBRARY_PATH=/usr/local/lib",
	};

	for (size_t i = 0; i < sizeof(kept) / sizeof(kept[0]); i++)
	{
		if (!launcherCleanEnvKeeps(kept[i]))
		{
			printf("FAIL: a clean environment drops %s\n", kept[i]);
			g_failures++;
		}
	}
	for (size_t i = 0; i < sizeof(dropped) / sizeof(dropped[0]); i++)
	{
		if (launcherCleanEnvKeeps(dropped[i]))
		{
			printf("FAIL: a clean environment keeps %s\n", dropped[i]);
			g_failures++;
		}
	}
}

// Started by root itself: the environment is root's own and is kept, except
// for malformed entries and the host loader's variables.
static void test_unrestricted(void)
{
	char** env = launcherServerEnvironment(g_userEnv, false);
	size_t n = 0;

	CHECK(env != NULL);
	if (!env)
		return;
	for (size_t i = 0; g_userEnv[i] != NULL; i++)
	{
		if (launcherGuestMayGet(g_userEnv[i]))
		{
			CHECK(env[n] == g_userEnv[i]);
			n++;
		}
	}
	CHECK(countOf(env) == n);
	CHECK(n == sizeof(g_userEnv) / sizeof(g_userEnv[0]) - 1 - 5);
	CHECK(indexOf(env, "PATH=/home/user/bin:/usr/bin") >= 0);
	CHECK(indexOf(env, "LD_LIBRARY_PATHS=/kept") >= 0);
	CHECK(!hasName(env, "LD_LIBRARY_PATH"));
	CHECK(!hasName(env, "LD_PRELOAD"));
	CHECK(indexOf(env, "") < 0);
	CHECK(indexOf(env, "HOME") < 0);
	CHECK(indexOf(env, "=HOME") < 0);
	free(env);
}

int main(void)
{
	test_entry_names();
	test_restricted();
	test_restricted_empty();
	test_guest();
	test_unrestricted();
	test_exported_bash_functions();
	test_clean_environment();

	if (g_failures)
	{
		printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	printf("launcher environment: all checks passed\n");
	return 0;
}
