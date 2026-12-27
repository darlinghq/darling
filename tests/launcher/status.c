#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "../../src/startup/launcher-status.h"

static void writeFile(const char* path, const char* content)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	size_t length = strlen(content);

	assert(fd >= 0);
	assert(write(fd, content, length) == (ssize_t) length);
	assert(close(fd) == 0);
}

// The smallest JSON check a test can make without a parser: the document must be balanced, must not
// carry a raw control character inside a string, and must end with a newline.
static void checkJsonShape(const char* document)
{
	size_t length = strlen(document);
	int depth = 0;
	bool inString = false;
	bool escaped = false;

	assert(length > 2);
	assert(document[length - 1] == '\n');

	for (size_t i = 0; i < length; ++i)
	{
		char c = document[i];

		if (escaped)
		{
			escaped = false;
			continue;
		}
		if (inString)
		{
			if (c == '\\')
				escaped = true;
			else if (c == '"')
				inString = false;
			else
				assert((unsigned char) c >= 0x20);
			continue;
		}

		switch (c)
		{
			case '"':
				inString = true;
				break;
			case '{':
			case '[':
				++depth;
				break;
			case '}':
			case ']':
				--depth;
				break;
			default:
				break;
		}
		assert(depth >= 0);
	}

	assert(!inString);
	assert(depth == 0);
}

static void testModeNames(void)
{
	assert(strcmp(launcherStatusModeName(LAUNCHER_MODE_ROOT), "root") == 0);
	assert(strcmp(launcherStatusModeName(LAUNCHER_MODE_ROOTLESS), "rootless") == 0);
	assert(strcmp(launcherStatusModeName(LAUNCHER_MODE_NONROOT), "nonroot") == 0);
	assert(strcmp(launcherStatusModeName(LAUNCHER_MODE_NONE), "none") == 0);
}

static void testEscape(void)
{
	char buffer[64];

	assert(strcmp(launcherStatusEscape("plain", buffer, sizeof(buffer)), "plain") == 0);
	assert(strcmp(launcherStatusEscape("a\"b\\c", buffer, sizeof(buffer)), "a\\\"b\\\\c") == 0);
	assert(strcmp(launcherStatusEscape("line\nbreak\ttab", buffer, sizeof(buffer)), "line break tab") == 0);
	assert(strcmp(launcherStatusEscape(NULL, buffer, sizeof(buffer)), "") == 0);
}

static void testReadLineAndPid(const char* root)
{
	char path[4096];
	char line[64];

	snprintf(path, sizeof(path), "%s/fsmode", root);
	writeFile(path, "fuse-overlayfs\n");
	assert(launcherStatusReadLine(path, line, sizeof(line)));
	assert(strcmp(line, "fuse-overlayfs") == 0);

	snprintf(path, sizeof(path), "%s/init.pid", root);
	writeFile(path, "12345\n");
	assert(launcherStatusReadPid(path) == 12345);

	writeFile(path, "  42  \n");
	assert(launcherStatusReadPid(path) == 42);

	writeFile(path, "not-a-pid\n");
	assert(launcherStatusReadPid(path) == -1);

	writeFile(path, "12x\n");
	assert(launcherStatusReadPid(path) == -1);

	writeFile(path, "-3\n");
	assert(launcherStatusReadPid(path) == -1);

	writeFile(path, "\n");
	assert(launcherStatusReadPid(path) == -1);
	assert(!launcherStatusReadLine(path, line, sizeof(line)));

	snprintf(path, sizeof(path), "%s/does-not-exist", root);
	assert(launcherStatusReadPid(path) == -1);
	assert(!launcherStatusReadLine(path, line, sizeof(line)));
	assert(launcherStatusReadPid(NULL) == -1);
}

static void testReadBool(const char* root)
{
	char path[4096];

	snprintf(path, sizeof(path), "%s/on", root);
	writeFile(path, "1\n");
	assert(launcherStatusReadBool(path, false));

	snprintf(path, sizeof(path), "%s/off", root);
	writeFile(path, "0\n");
	assert(!launcherStatusReadBool(path, true));

	// A kernel that does not publish the control allows what the control would allow.
	snprintf(path, sizeof(path), "%s/absent", root);
	assert(launcherStatusReadBool(path, true));
	assert(!launcherStatusReadBool(path, false));
}

static void testInPath(const char* root)
{
	char path[4096];
	char pathValue[4096];

	snprintf(path, sizeof(path), "%s/bin", root);
	assert(mkdir(path, 0755) == 0);
	snprintf(path, sizeof(path), "%s/bin/darling", root);
	writeFile(path, "#!/bin/sh\n");
	assert(chmod(path, 0755) == 0);

	snprintf(pathValue, sizeof(pathValue), "%s/bin:/usr/bin", root);
	assert(launcherStatusInPath("darling", pathValue));
	assert(!launcherStatusInPath("definitely-not-here", pathValue));

	snprintf(pathValue, sizeof(pathValue), "/usr/bin:%s/bin", root);
	assert(launcherStatusInPath("darling", pathValue));

	assert(!launcherStatusInPath("darling", NULL));
	assert(!launcherStatusInPath(NULL, pathValue));
}

static void testBubblewrap(const char* root)
{
	// The bubblewrap the sandbox would use: a regular file owned by root that group and others cannot
	// write. One the user owns is not one, however executable it is - this is the same rule
	// darlingserver applies before it enters the sandbox, and the two have to agree.
	char dir[4300];
	char path[4300];
	char pathValue[4300];
	char found[4300];

	snprintf(dir, sizeof(dir), "%s/bwrap-own", root);
	assert(mkdir(dir, 0755) == 0);
	snprintf(path, sizeof(path), "%s/bwrap-own/bwrap", root);
	writeFile(path, "#!/bin/sh\n");
	assert(chmod(path, 0755) == 0);

	snprintf(pathValue, sizeof(pathValue), "%s/bwrap-own", root);
	assert(!launcherStatusFindBubblewrap(pathValue, found, sizeof(found)));
	assert(found[0] == '\0');

	// An empty component names the working directory and a relative one is the user's, so neither is
	// a place to look for a program the container would run.
	assert(!launcherStatusFindBubblewrap(":", found, sizeof(found)));
	assert(!launcherStatusFindBubblewrap("relative/bin", found, sizeof(found)));
	assert(!launcherStatusFindBubblewrap(NULL, found, sizeof(found)));

	// The host's own bubblewrap, when it has one and it is the kind this accepts. A build that runs
	// the tests as root owns the file it finds, which is not one of them, so that case is skipped.
	if (access("/usr/bin/bwrap", X_OK) == 0 && getuid() != 0)
	{
		assert(launcherStatusFindBubblewrap("/usr/bin", found, sizeof(found)));
		assert(strcmp(found, "/usr/bin/bwrap") == 0);

		// A file of the user's that comes first on the list is still not one, so what is found is the
		// host's, never the user's own bubblewrap.
		snprintf(pathValue, sizeof(pathValue), "%s/bwrap-own:/usr/bin", root);
		assert(launcherStatusFindBubblewrap(pathValue, found, sizeof(found)));
		assert(strcmp(found, "/usr/bin/bwrap") == 0);
	}
}

static void testSockets(const char* root)
{
	char dir[4300];
	char file[4300];
	char socketPath[4300];
	char out[4300];
	struct sockaddr_un address;
	int fd;

	snprintf(dir, sizeof(dir), "%s/sockets", root);
	assert(mkdir(dir, 0755) == 0);
	snprintf(file, sizeof(file), "%s/sockets/file", root);
	writeFile(file, "x\n");

	snprintf(socketPath, sizeof(socketPath), "%s/sockets/sock", root);
	fd = socket(AF_UNIX, SOCK_STREAM, 0);
	assert(fd >= 0);
	memset(&address, 0, sizeof(address));
	address.sun_family = AF_UNIX;
	assert(snprintf(address.sun_path, sizeof(address.sun_path), "%s", socketPath) < (int) sizeof(address.sun_path));
	assert(bind(fd, (struct sockaddr*) &address, sizeof(address)) == 0);

	assert(launcherStatusPathIsSocket(socketPath));
	assert(!launcherStatusPathIsSocket(file));
	assert(!launcherStatusPathIsSocket(dir));
	assert(!launcherStatusPathIsSocket(NULL));
	assert(!launcherStatusPathIsSocket(""));

	close(fd);

	// A DBus address only names something to look at when it is a unix address with a path; an
	// abstract socket lives in the kernel's namespace and a tcp address has no socket at all.
	assert(launcherStatusDbusSocket("unix:path=/run/user/1000/bus", out, sizeof(out)));
	assert(strcmp(out, "/run/user/1000/bus") == 0);
	assert(launcherStatusDbusSocket("unix:path=/tmp/x,guid=1234", out, sizeof(out)));
	assert(strcmp(out, "/tmp/x") == 0);
	assert(launcherStatusDbusSocket("unix:guid=1234,path=/tmp/y", out, sizeof(out)));
	assert(strcmp(out, "/tmp/y") == 0);
	assert(!launcherStatusDbusSocket("unix:abstract=/tmp/z", out, sizeof(out)));
	assert(!launcherStatusDbusSocket("tcp:host=localhost,port=1234", out, sizeof(out)));
	assert(!launcherStatusDbusSocket(NULL, out, sizeof(out)));
}

static void testDisplayBackend(void)
{
	// The rule the guest's own code applies (WaylandBackendSelected() in cocotron), without its
	// DisplayBackend preference step, which only the guest can read.
	const char* backend;
	const char* source;

	launcherStatusDisplayBackend(NULL, ":0", "wayland-0", &backend, &source);
	assert(strcmp(backend, "wayland") == 0);
	assert(strcmp(source, "WAYLAND_DISPLAY") == 0);

	launcherStatusDisplayBackend(NULL, ":0", NULL, &backend, &source);
	assert(strcmp(backend, "x11") == 0);
	assert(strcmp(source, "DISPLAY") == 0);

	launcherStatusDisplayBackend("x11", ":0", "wayland-0", &backend, &source);
	assert(strcmp(backend, "x11") == 0);
	assert(strcmp(source, "DARLING_APPKIT_BACKEND") == 0);

	launcherStatusDisplayBackend("WAYLAND", ":0", NULL, &backend, &source);
	assert(strcmp(backend, "wayland") == 0);
	assert(strcmp(source, "DARLING_APPKIT_BACKEND") == 0);

	// An unrecognised value is a configuration error the guest reports and ignores.
	launcherStatusDisplayBackend("cocoa", ":0", NULL, &backend, &source);
	assert(strcmp(backend, "x11") == 0);
	assert(strcmp(source, "DISPLAY") == 0);

	launcherStatusDisplayBackend(NULL, NULL, NULL, &backend, &source);
	assert(backend == NULL);
	assert(source == NULL);

	// An empty variable is not a display.
	launcherStatusDisplayBackend(NULL, "", "", &backend, &source);
	assert(backend == NULL);
	assert(source == NULL);
}

static void testBinftm(const char* root)
{
	char path[4096];

	snprintf(path, sizeof(path), "%s/binfmt", root);
	assert(mkdir(path, 0755) == 0);

	snprintf(path, sizeof(path), "%s/binfmt/status", root);
	writeFile(path, "enabled\n");
	snprintf(path, sizeof(path), "%s/binfmt/register", root);
	writeFile(path, "");
	assert(!launcherStatusBinftmMachoRegistered(path[0] == '\0' ? NULL : (snprintf(path, sizeof(path), "%s/binfmt", root), path)));

	snprintf(path, sizeof(path), "%s/binfmt/Mach-O-64-bit", root);
	writeFile(path, "enabled\ninterpreter /opt/darling/libexec/darling/bin/mldr\nflags: P\nmagic cf fa ed fe\n");
	snprintf(path, sizeof(path), "%s/binfmt", root);
	assert(launcherStatusBinftmMachoRegistered(path));

	snprintf(path, sizeof(path), "%s/binfmt/Mach-O-64-bit", root);
	assert(unlink(path) == 0);
	snprintf(path, sizeof(path), "%s/binfmt/other", root);
	writeFile(path, "enabled\nmagic 7f 45 4c 46\n");
	assert(!launcherStatusBinftmMachoRegistered(path[0] == '\0' ? NULL : (snprintf(path, sizeof(path), "%s/binfmt", root), path)));
	assert(!launcherStatusBinftmMachoRegistered("/definitely/not/a/directory"));
	assert(!launcherStatusBinftmMachoRegistered(NULL));
}

// A fat Mach-O header, as the installed libraries carry one: the magic, the count, then 20 bytes per
// architecture (cputype, cpusubtype, offset, size, alignment), all in the file's byte order.
static void writeFatFile(const char* path, bool littleEndian, const unsigned* cpuTypes, size_t count)
{
	unsigned char buffer[8 + 20 * 8];
	size_t used = 0;

	assert(count <= 8);
	buffer[used++] = littleEndian ? 0xbe : 0xca;
	buffer[used++] = littleEndian ? 0xba : 0xfe;
	buffer[used++] = littleEndian ? 0xfe : 0xba;
	buffer[used++] = littleEndian ? 0xca : 0xbe;

	for (size_t shift = 0; shift < 4; ++shift)
		buffer[used++] = littleEndian ? (unsigned char) ((count >> (8 * shift)) & 0xff)
		                              : (unsigned char) ((count >> (8 * (3 - shift))) & 0xff);

	for (size_t i = 0; i < count; ++i)
	{
		unsigned value = cpuTypes[i];

		for (size_t shift = 0; shift < 4; ++shift)
			buffer[used++] = littleEndian ? (unsigned char) ((value >> (8 * shift)) & 0xff)
			                              : (unsigned char) ((value >> (8 * (3 - shift))) & 0xff);
		for (size_t j = 0; j < 16; ++j)
			buffer[used++] = (unsigned char) j;
	}

	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	assert(fd >= 0);
	assert(write(fd, buffer, used) == (ssize_t) used);
	assert(close(fd) == 0);
}

static void testFatSlices(const char* root)
{
	char path[4096];
	char slices[256];
	const unsigned bigEndianArchs[] = {7, 0x01000007, 18, 0x0100000c};
	const unsigned littleEndianArchs[] = {0x01000007, 0x0100000c};

	snprintf(path, sizeof(path), "%s/libsystem_kernel.dylib", root);
	writeFatFile(path, false, bigEndianArchs, 4);
	assert(launcherStatusFatSlices(path, slices, sizeof(slices)));
	assert(strcmp(slices, "i386,x86_64,ppc,arm64") == 0);

	writeFatFile(path, true, littleEndianArchs, 2);
	assert(launcherStatusFatSlices(path, slices, sizeof(slices)));
	assert(strcmp(slices, "x86_64,arm64") == 0);

	// A thin Mach-O is one architecture, not a slice list.
	{
		const unsigned char thin[] = {0xcf, 0xfa, 0xed, 0xfe, 0x07, 0x00, 0x00, 0x01};
		int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		assert(fd >= 0);
		assert(write(fd, thin, sizeof(thin)) == (ssize_t) sizeof(thin));
		assert(close(fd) == 0);
		assert(!launcherStatusFatSlices(path, slices, sizeof(slices)));
		assert(slices[0] == '\0');
	}

	// A short file, a directory and a missing file are not fat Mach-Os either.
	snprintf(path, sizeof(path), "%s/short", root);
	writeFile(path, "\xca\xfe");
	assert(!launcherStatusFatSlices(path, slices, sizeof(slices)));
	snprintf(path, sizeof(path), "%s", root);
	assert(!launcherStatusFatSlices(path, slices, sizeof(slices)));
	snprintf(path, sizeof(path), "%s/missing", root);
	assert(!launcherStatusFatSlices(path, slices, sizeof(slices)));
	assert(!launcherStatusFatSlices(NULL, slices, sizeof(slices)));
}

static void testEmulators(const char* root)
{
	char path[4096];
	char emulators[256];

	snprintf(path, sizeof(path), "%s/lib", root);
	assert(mkdir(path, 0755) == 0);

	snprintf(path, sizeof(path), "%s/lib/libdarling-ppc.so", root);
	writeFile(path, "");
	snprintf(path, sizeof(path), "%s/lib/libdarling-m68k.so", root);
	writeFile(path, "");
	snprintf(path, sizeof(path), "%s/lib/libdarling-fexcore.so.bak", root);
	writeFile(path, "");
	snprintf(path, sizeof(path), "%s/lib/libother.so", root);
	writeFile(path, "");

	snprintf(path, sizeof(path), "%s/lib", root);
	assert(launcherStatusEmulatorBackends(path, emulators, sizeof(emulators)));
	assert(strstr(emulators, "ppc") != NULL);
	assert(strstr(emulators, "m68k") != NULL);
	assert(strstr(emulators, "fexcore") == NULL);
	assert(strstr(emulators, "other") == NULL);

	assert(!launcherStatusEmulatorBackends("/definitely/not/a/directory", emulators, sizeof(emulators)));
	assert(emulators[0] == '\0');
}

// The list the human output prints for the image's slices and emulators. "none" is not an empty
// line, and a list that does not fit is refused rather than cut off.
static void testJoinList(void)
{
	static const char* const one[] = {"ppc"};
	static const char* const four[] = {"i386", "x86_64", "ppc", "arm64"};
	const char* joined = "i386,x86_64,ppc,arm64";
	char buffer[64];

	assert(launcherStatusJoinList(buffer, sizeof(buffer), NULL, 0));
	assert(strcmp(buffer, "none") == 0);

	assert(launcherStatusJoinList(buffer, sizeof(buffer), one, 1));
	assert(strcmp(buffer, "ppc") == 0);

	assert(launcherStatusJoinList(buffer, sizeof(buffer), four, 4));
	assert(strcmp(buffer, joined) == 0);

	// Exactly the room it needs, and one byte too few.
	assert(launcherStatusJoinList(buffer, strlen(joined) + 1, four, 4));
	assert(strcmp(buffer, joined) == 0);
	assert(!launcherStatusJoinList(buffer, strlen(joined), four, 4));
	assert(buffer[0] == '\0');

	// No room at all, and "none" that does not fit either.
	assert(!launcherStatusJoinList(buffer, 0, four, 4));
	assert(!launcherStatusJoinList(buffer, strlen("none"), NULL, 0));
	assert(buffer[0] == '\0');
}

// flatpak's own description of a sandbox, as it writes it to /.flatpak-info: the application and
// the runtime it uses, flatpak's instance id and version, the context the application was granted
// and, in extra-args, the arguments this run was given. Only the parts the launcher reports are
// looked at; a real file has more.
static void testFlatpakInfo(const char* root)
{
	char path[4096];
	struct launcher_flatpak_info info;
	const char* appFile =
		"[Application]\n"
		"name=org.example.App\n"
		"runtime=runtime/org.freedesktop.Platform/x86_64/25.08\n"
		"\n"
		"[Instance]\n"
		"instance-id=2359961324\n"
		"branch=master\n"
		"arch=x86_64\n"
		"flatpak-version=1.16.6\n"
		"extra-args=--usb-list=;--usb-list=;\n"
		"\n"
		"[Context]\n"
		"shared=ipc;\n"
		"features=multiarch;\n";

	// A run of a runtime ref: no [Application], the grants are in the run's own arguments.
	const char* runtimeFile =
		"[Runtime]\n"
		"name=org.example.Runtime\n"
		"runtime=runtime/org.example.Runtime/x86_64/25.08\n"
		"\n"
		"[Instance]\n"
		"instance-id=2653320167\n"
		"flatpak-version=1.16.6\n"
		"extra-args=--allow=multiarch;--filesystem=/tmp;--usb-list=;\n";

	// Nothing flatpak writes for a sandbox: a file that happens to be there.
	const char* otherFile =
		"# a comment\n"
		"[Something]\n"
		"name=not-a-sandbox\n"
		"a line without a separator\n";

	snprintf(path, sizeof(path), "%s/flatpak-info", root);
	writeFile(path, appFile);
	assert(launcherStatusFlatpakInfo(path, &info));
	assert(strcmp(info.appId, "org.example.App") == 0);
	assert(strcmp(info.instanceId, "2359961324") == 0);
	assert(strcmp(info.version, "1.16.6") == 0);
	assert(!info.runtimeRef);
	assert(info.multiarch);

	writeFile(path, runtimeFile);
	assert(launcherStatusFlatpakInfo(path, &info));
	assert(strcmp(info.appId, "org.example.Runtime") == 0);
	assert(strcmp(info.instanceId, "2653320167") == 0);
	assert(info.runtimeRef);
	// The i386 architecture is granted by the run's own argument here, not by a context.
	assert(info.multiarch);

	// The same two files without the grant: 32-bit programs are then killed by the sandbox.
	{
		char* withoutMultiarch = strdup(appFile);
		char* found;

		assert(withoutMultiarch != NULL);
		found = strstr(withoutMultiarch, "features=multiarch;");
		assert(found != NULL);
		memcpy(found, "features=devel;    ", strlen("features=devel;    "));
		writeFile(path, withoutMultiarch);
		assert(launcherStatusFlatpakInfo(path, &info));
		assert(strcmp(info.appId, "org.example.App") == 0);
		assert(!info.multiarch);
		free(withoutMultiarch);
	}

	// A list compares whole entries: "multiarch-extra" is not "multiarch", and a missing entry at
	// the end of a list is found as well.
	writeFile(path, "[Application]\nname=org.example.App\n\n[Context]\nfeatures=devel;multiarch-extra\n");
	assert(launcherStatusFlatpakInfo(path, &info));
	assert(!info.multiarch);
	writeFile(path, "[Application]\nname=org.example.App\n\n[Context]\nfeatures=devel;multiarch\n");
	assert(launcherStatusFlatpakInfo(path, &info));
	assert(info.multiarch);

	// A comment, a line without a separator and an unknown section are not facts, and the keys of a
	// section are not the keys of another: nothing is read from them.
	writeFile(path, otherFile);
	assert(!launcherStatusFlatpakInfo(path, &info));
	assert(info.appId[0] == '\0');
	assert(info.instanceId[0] == '\0');
	assert(!info.multiarch);

	// An empty file is not a sandbox, and neither is a missing one or a directory.
	writeFile(path, "");
	assert(!launcherStatusFlatpakInfo(path, &info));
	snprintf(path, sizeof(path), "%s/absent-flatpak-info", root);
	assert(!launcherStatusFlatpakInfo(path, &info));
	assert(!launcherStatusFlatpakInfo(root, &info));
	assert(!launcherStatusFlatpakInfo(path, NULL));

	// An application name longer than the field is cut off rather than written past it, and a
	// trailing blank before the '=' is not part of the key.
	{
		char longName[512];
		size_t i;

		for (i = 0; i < sizeof(longName) - 1; ++i)
			longName[i] = 'a' + (char) (i % 26);
		longName[sizeof(longName) - 1] = '\0';

		snprintf(path, sizeof(path), "%s/flatpak-info", root);
		{
			FILE* stream = fopen(path, "w");
			assert(stream != NULL);
			fprintf(stream, "[Application]\nname=%s\n\n[Instance]\ninstance-id = 42\r\n", longName);
			assert(fclose(stream) == 0);
		}
		assert(launcherStatusFlatpakInfo(path, &info));
		assert(strlen(info.appId) == sizeof(info.appId) - 1);
		assert(strncmp(info.appId, longName, sizeof(info.appId) - 1) == 0);
		// the value with a trailing carriage return and a key padded with a blank
		assert(strcmp(info.instanceId, "42") == 0);
	}
}

static char* renderJson(const struct launcher_status_facts* facts)
{
	char* buffer = NULL;
	size_t size = 0;
	FILE* stream = open_memstream(&buffer, &size);

	assert(stream != NULL);
	assert(launcherStatusWriteJson(stream, facts));
	assert(fclose(stream) == 0);
	return buffer;
}

static void testJson(void)
{
	static const char* const slices[] = {"i386", "x86_64", "ppc", "arm64"};
	static const char* const emulators[] = {"ppc", "m68k"};
	static const char* const warnings[] = {"the image is owned by root"};
	struct launcher_status_facts facts;
	char* document;

	memset(&facts, 0, sizeof(facts));
	facts.branch = "master";
	facts.commit = "abc1234";
	facts.installPrefix = "/opt/darling";
	facts.libexecPath = "/opt/darling/libexec/darling";
	facts.setuidInstall = true;
	facts.mode = LAUNCHER_MODE_ROOTLESS;
	facts.modeReason = "DARLING_ROOTLESS";
	facts.privilege = "unprivileged";
	facts.usernsAllowed = true;
	facts.apparmorRestrictsUserns = false;
	facts.binfmtMachoRegistered = false;
	facts.muvmAvailable = true;
	facts.fuseOverlayfsAvailable = true;
	facts.prefix = "/home/user/.darling";
	facts.prefixState = "initialized";
	facts.prefixOwnedByUser = true;
	facts.prefixWritable = true;
	facts.fsMode = "overlayfs";
	facts.fsModeSource = "recorded";
	facts.recordedFsMode = "overlayfs";
	facts.imagePath = "/opt/darling/libexec/darling";
	facts.imageExists = true;
	facts.imageOwnedByUser = false;
	facts.imageWritable = false;
	facts.slices = slices;
	facts.sliceCount = 4;
	facts.emulators = emulators;
	facts.emulatorCount = 2;
	facts.containerRunning = true;
	facts.containerPid = 4242;
	facts.containerMode = "rootless";
	facts.shellspawnSocket = "/home/user/.darling/var/run/shellspawn.sock";
	facts.shellspawnSocketExists = true;
	facts.warnings = warnings;
	facts.warningCount = 1;

	document = renderJson(&facts);
	checkJsonShape(document);
	assert(strstr(document, "\"schema\": 1") != NULL);
	assert(strstr(document, "\"selected\": \"rootless\"") != NULL);
	assert(strstr(document, "\"reason\": \"DARLING_ROOTLESS\"") != NULL);
	assert(strstr(document, "\"slices\": [\"i386\", \"x86_64\", \"ppc\", \"arm64\"]") != NULL);
	assert(strstr(document, "\"emulators\": [\"ppc\", \"m68k\"]") != NULL);
	assert(strstr(document, "\"pid\": 4242") != NULL);
	assert(strstr(document, "\"warnings\": [\"the image is owned by root\"]") != NULL);
	free(document);

	// Nothing known at all still has to be a document a caller can read: every field present, every
	// unknown value null, no container pid.
	memset(&facts, 0, sizeof(facts));
	facts.mode = LAUNCHER_MODE_NONE;
	facts.containerPid = -1;

	document = renderJson(&facts);
	checkJsonShape(document);
	assert(strstr(document, "\"branch\": null") != NULL);
	assert(strstr(document, "\"selected\": \"none\"") != NULL);
	assert(strstr(document, "\"pid\": null") != NULL);
	assert(strstr(document, "\"warnings\": []") != NULL);
	assert(strstr(document, "\"slices\": []") != NULL);
	free(document);

	// A value that would break the document is escaped, not printed raw.
	memset(&facts, 0, sizeof(facts));
	facts.mode = LAUNCHER_MODE_NONROOT;
	facts.prefix = "/home/user/\"odd\"\nprefix";
	facts.containerPid = -1;

	document = renderJson(&facts);
	checkJsonShape(document);
	// The quotes and the newline inside the path are escaped, not printed raw.
	assert(strstr(document, "/home/user/\\\"odd\\\"\\nprefix") != NULL);
	free(document);

	assert(!launcherStatusWriteJson(NULL, &facts));
}

int main(void)
{
	char rootTemplate[] = "/tmp/darling-status-XXXXXX";
	char* root = mkdtemp(rootTemplate);

	assert(root != NULL);

	testModeNames();
	testEscape();
	testReadLineAndPid(root);
	testReadBool(root);
	testInPath(root);
	testBubblewrap(root);
	testSockets(root);
	testDisplayBackend();
	testBinftm(root);
	testFatSlices(root);
	testEmulators(root);
	testJoinList();
	testFlatpakInfo(root);
	testJson();

	// The JSON document goes to standard output on request, so that the CMake test can validate it
	// with a parser the C test does not have. Nothing else is printed then: the document is the
	// whole output.
	if (getenv("DARLING_STATUS_TEST_DUMP_JSON") != NULL)
	{
		static const char* const slices[] = {"i386", "x86_64"};
		struct launcher_status_facts facts;

		memset(&facts, 0, sizeof(facts));
		facts.branch = "master";
		facts.commit = "abc1234";
		facts.installPrefix = "/opt/darling";
		facts.libexecPath = "/opt/darling/libexec/darling";
		facts.mode = LAUNCHER_MODE_NONROOT;
		facts.modeReason = "DARLING_NONROOT";
		facts.privilege = "unprivileged";
		facts.prefix = "/home/user/.darling";
		facts.prefixState = "initialized";
		facts.fsMode = "copy";
		facts.fsModeSource = "nonroot";
		facts.imagePath = "/opt/darling/libexec/darling";
		facts.sandboxType = "flatpak";
		facts.sandboxAppId = "org.example.App";
		facts.sandboxInstanceId = "2359961324";
		facts.sandboxVersion = "1.16.6";
		facts.sandboxRuntimeRef = false;
		facts.sandboxMultiarch = true;
		facts.slices = slices;
		facts.sliceCount = 2;
		facts.containerPid = -1;
		facts.guestUser = "user";
		facts.bwrapAvailable = true;
		facts.bwrapPath = "/usr/bin/bwrap";
		facts.xdgRuntimeDir = "/run/user/1000";
		facts.displayX11 = true;
		facts.displayBackend = "x11";
		facts.displaySource = "DISPLAY";
		facts.pulseRuntimePath = "/run/user/1000/pulse";
		facts.pulseCookie = "/home/user/.config/pulse/cookie";
		facts.pipewireSocket = "/run/user/1000/pipewire-0";
		facts.dbusAddress = "unix:path=/run/user/1000/bus";
		facts.dbusSocket = "/run/user/1000/bus";
		facts.marker.present = true;
		facts.marker.schema = 1;
		snprintf(facts.marker.createdBy, sizeof(facts.marker.createdBy), "master @ abc1234");
		facts.marker.created = 1797436533;

		assert(launcherStatusWriteJson(stdout, &facts));
		return 0;
	}

	puts("PASS: status facts render as one JSON document; the probes read what they say they read");
	return 0;
}
