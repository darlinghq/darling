// Copyright (C) 2026 Lubos Dolezel
//
// XPC services embedded in a framework (<framework>/Versions/A/XPCServices/*.xpc).
//
// WebKit.framework, for example, holds the XPC services of its web content and networking
// processes, and a process that has loaded WebKit connects to them with xpc_connection_create()
// and the services' bundle identifiers. A framework's services become reachable from a process
// once the process has loaded the framework, also with dlopen() at run time, and are private to
// that process, like the services bundled in an application (black-box observation on macOS
// 26.7.3, x86_64, with WebKit's services).
//
// The test builds, in a temporary directory, a framework with one embedded service, both as a
// standalone framework and as one embedded in an application (Contents/Frameworks). The
// framework's binary is a copy of the test framework that Darling installs with libxpc's tests;
// the service and the application are copies of this program (it picks its role from the name it
// was started under). It checks that
//  - a process reaches the service of a framework it loaded with dlopen(), and not before,
//  - the service runs in another process, shared by the process's connections,
//  - an application reaches the service of a framework in its Contents/Frameworks,
//  - a process that did not load the framework can't reach the service,
//  - a name no loaded bundle declares stays unknown.
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xpc/xpc.h>

extern char** environ;

#define SERVICE_ID "org.darlinghq.test.frameworkxpcservice"
#define MISSING_ID "org.darlinghq.test.frameworkxpcservice.missing"
#define FRAMEWORK_BINARY "/usr/libexec/test/xpc/XPCTestFramework.framework/Versions/A/XPCTestFramework"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const char* kAppInfo =
	"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
	"<plist version=\"1.0\"><dict>\n"
	"<key>CFBundleExecutable</key><string>fwfixtureapp</string>\n"
	"<key>CFBundleIdentifier</key><string>org.darlinghq.test.frameworkxpcapp</string>\n"
	"<key>CFBundleName</key><string>fwfixtureapp</string>\n"
	"<key>CFBundlePackageType</key><string>APPL</string>\n"
	"<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>\n"
	"</dict></plist>\n";

static const char* kFrameworkInfo =
	"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
	"<plist version=\"1.0\"><dict>\n"
	"<key>CFBundleExecutable</key><string>Fixture</string>\n"
	"<key>CFBundleIdentifier</key><string>org.darlinghq.test.frameworkxpcfixture</string>\n"
	"<key>CFBundleName</key><string>Fixture</string>\n"
	"<key>CFBundlePackageType</key><string>FMWK</string>\n"
	"<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>\n"
	"</dict></plist>\n";

static const char* kServiceInfo =
	"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
	"<plist version=\"1.0\"><dict>\n"
	"<key>CFBundleExecutable</key><string>fwfixturesvc</string>\n"
	"<key>CFBundleIdentifier</key><string>" SERVICE_ID "</string>\n"
	"<key>CFBundleName</key><string>fwfixturesvc</string>\n"
	"<key>CFBundlePackageType</key><string>XPC!</string>\n"
	"<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>\n"
	"<key>XPCService</key><dict><key>ServiceType</key><string>Application</string></dict>\n"
	"</dict></plist>\n";

// ---- helpers --------------------------------------------------------------

static const char* base_name(const char* path)
{
	const char* slash = strrchr(path, '/');
	return slash ? slash + 1 : path;
}

// Sends one request over a new connection to `name`. Returns true and fills
// *pid when the peer replied; false when it did not (*invalid tells whether
// the connection was reported invalid).
static bool ask_service(const char* name, const char* text, long long* pid, bool* invalid)
{
	xpc_connection_t c = xpc_connection_create(name, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0));
	xpc_connection_set_event_handler(c, ^(xpc_object_t event) { (void)event; });
	xpc_connection_resume(c);

	xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(msg, "text", text);
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(c, msg);

	bool ok = false;
	if (invalid) {
		*invalid = (reply == XPC_ERROR_CONNECTION_INVALID);
	}
	if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
		const char* echo = xpc_dictionary_get_string(reply, "echo");
		if (echo && strcmp(echo, text) == 0) {
			*pid = xpc_dictionary_get_int64(reply, "pid");
			ok = true;
		}
	}
	xpc_release(msg);
	xpc_release(reply);
	xpc_connection_cancel(c);
	xpc_release(c);
	return ok;
}

static int copy_file(const char* from, const char* to)
{
	int in = open(from, O_RDONLY);
	int out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	char buf[65536];
	ssize_t n = -1;
	if (in >= 0 && out >= 0) {
		while ((n = read(in, buf, sizeof(buf))) > 0) {
			if (write(out, buf, n) != n) {
				n = -1;
				break;
			}
		}
	}
	if (in >= 0) {
		close(in);
	}
	if (out >= 0) {
		close(out);
	}
	return n < 0 ? -1 : 0;
}

static int write_file(const char* path, const char* content)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd < 0) {
		return -1;
	}
	ssize_t n = write(fd, content, strlen(content));
	close(fd);
	return n == (ssize_t)strlen(content) ? 0 : -1;
}

static int make_dirs(const char* base, const char* const* dirs)
{
	char path[1024];
	for (int i = 0; dirs[i]; i++) {
		snprintf(path, sizeof(path), "%s/%s", base, dirs[i]);
		if (mkdir(path, 0755) != 0) {
			return -1;
		}
	}
	return 0;
}

static int remove_entry(const char* path, const struct stat* sb, int flag, struct FTW* ftw)
{
	(void)sb; (void)flag; (void)ftw;
	return remove(path);
}

static int run_and_wait(const char* path, const char* arg1, const char* arg2, int* status)
{
	char* argv[] = { (char*)path, (char*)arg1, (char*)arg2, NULL };
	pid_t pid;
	if (posix_spawn(&pid, path, NULL, NULL, argv, environ) != 0) {
		return -1;
	}
	if (waitpid(pid, status, 0) != pid) {
		return -1;
	}
	return 0;
}

// Builds Fixture.framework (versioned, with the service) in `parent`.
static int build_framework(const char* parent, const char* self, char* binary, size_t binary_size)
{
	char fw[1024], path[1024];
	snprintf(fw, sizeof(fw), "%s/Fixture.framework", parent);
	const char* dirs[] = { "", "Versions", "Versions/A", "Versions/A/Resources", "Versions/A/XPCServices",
		"Versions/A/XPCServices/" SERVICE_ID ".xpc", "Versions/A/XPCServices/" SERVICE_ID ".xpc/Contents",
		"Versions/A/XPCServices/" SERVICE_ID ".xpc/Contents/MacOS", NULL };
	if (make_dirs(fw, dirs) != 0) {
		return -1;
	}
	snprintf(path, sizeof(path), "%s/Versions/A/Fixture", fw);
	if (copy_file(FRAMEWORK_BINARY, path) != 0) {
		return -1;
	}
	snprintf(path, sizeof(path), "%s/Versions/A/Resources/Info.plist", fw);
	if (write_file(path, kFrameworkInfo) != 0) {
		return -1;
	}
	snprintf(path, sizeof(path), "%s/Versions/A/XPCServices/" SERVICE_ID ".xpc/Contents/Info.plist", fw);
	if (write_file(path, kServiceInfo) != 0) {
		return -1;
	}
	snprintf(path, sizeof(path), "%s/Versions/A/XPCServices/" SERVICE_ID ".xpc/Contents/MacOS/fwfixturesvc", fw);
	if (copy_file(self, path) != 0) {
		return -1;
	}
	snprintf(path, sizeof(path), "%s/Versions/Current", fw);
	if (symlink("A", path) != 0) {
		return -1;
	}
	const char* links[][2] = {
		{ "Versions/Current/Fixture", "Fixture" },
		{ "Versions/Current/Resources", "Resources" },
		{ "Versions/Current/XPCServices", "XPCServices" },
	};
	for (size_t i = 0; i < sizeof(links) / sizeof(links[0]); i++) {
		snprintf(path, sizeof(path), "%s/%s", fw, links[i][1]);
		if (symlink(links[i][0], path) != 0) {
			return -1;
		}
	}
	snprintf(binary, binary_size, "%s/Fixture", fw);
	return 0;
}

// Loads the framework at `binary` and checks its service from this process.
// `who` names the process in the messages.
static void check_loaded_framework(const char* binary, const char* who)
{
	long long pid1 = 0, pid2 = 0, pid_missing = 0;
	bool invalid = false;

	// not loaded yet: unknown
	CHECK(!ask_service(SERVICE_ID, "early", &pid1, &invalid));
	CHECK(invalid);

	void* handle = dlopen(binary, RTLD_NOW);
	if (!handle) {
		printf("FAIL: %s: dlopen: %s\n", who, dlerror());
		g_failures++;
		return;
	}

	CHECK(ask_service(SERVICE_ID, "hello", &pid1, NULL));
	CHECK(pid1 > 0 && pid1 != getpid());
	printf("INFO %s: service pid %lld\n", who, pid1);

	// a second connection is served by the same instance
	CHECK(ask_service(SERVICE_ID, "again", &pid2, NULL));
	CHECK(pid2 == pid1);

	// a name no bundle declares
	CHECK(!ask_service(MISSING_ID, "x", &pid_missing, &invalid));
	CHECK(invalid);
}

// ---- roles ----------------------------------------------------------------

static void service_connection(xpc_connection_t peer)
{
	xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {
		if (xpc_get_type(event) != XPC_TYPE_DICTIONARY) {
			return;
		}
		xpc_object_t reply = xpc_dictionary_create_reply(event);
		const char* text = xpc_dictionary_get_string(event, "text");
		xpc_dictionary_set_string(reply, "echo", text ? text : "");
		xpc_dictionary_set_int64(reply, "pid", getpid());
		xpc_connection_send_message(xpc_dictionary_get_remote_connection(event), reply);
		xpc_release(reply);
	});
	xpc_connection_resume(peer);
}

static int role_service(void)
{
	xpc_main(service_connection);
	return 1;
}

// Another process that loaded nothing: the service is out of reach.
static int role_outsider(void)
{
	long long pid = 0;
	bool invalid = false;
	bool ok = ask_service(SERVICE_ID, "probe", &pid, &invalid);
	printf("%s outsider: ok=%d invalid=%d\n", (!ok && invalid) ? "PASS" : "FAIL", ok, invalid);
	return (!ok && invalid) ? 0 : 1;
}

// The application loads the framework in its Contents/Frameworks.
static int role_app(const char* binary)
{
	check_loaded_framework(binary, "application");
	printf("%s application\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}

// ---- driver ---------------------------------------------------------------

static int role_driver(const char* self)
{
	char dir[] = "/private/tmp/xpcframework.XXXXXX";
	char standalone[1024], app[1024], appexe[1024], appfw[1024], outsider[1024], path[1024];

	if (access(FRAMEWORK_BINARY, R_OK) != 0) {
		printf("FAIL: %s is not installed (libxpc's tests)\n", FRAMEWORK_BINARY);
		return 1;
	}
	if (!mkdtemp(dir)) {
		printf("FAIL: mkdtemp: %s\n", strerror(errno));
		return 1;
	}

	snprintf(app, sizeof(app), "%s/Fixture.app", dir);
	snprintf(appexe, sizeof(appexe), "%s/Contents/MacOS/fwfixtureapp", app);
	snprintf(outsider, sizeof(outsider), "%s/outsider", dir);
	const char* dirs[] = { "Fixture.app", "Fixture.app/Contents", "Fixture.app/Contents/MacOS",
		"Fixture.app/Contents/Frameworks", NULL };
	CHECK(make_dirs(dir, dirs) == 0);
	snprintf(path, sizeof(path), "%s/Contents/Info.plist", app);
	CHECK(write_file(path, kAppInfo) == 0);
	CHECK(copy_file(self, appexe) == 0);
	CHECK(copy_file(self, outsider) == 0);
	snprintf(path, sizeof(path), "%s/Contents/Frameworks", app);
	CHECK(build_framework(path, self, appfw, sizeof(appfw)) == 0);
	CHECK(build_framework(dir, self, standalone, sizeof(standalone)) == 0);

	if (g_failures) {
		printf("FAIL: could not build the fixtures\n");
		nftw(dir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
		return 1;
	}

	// 1. the application, with the framework in its bundle
	int status = -1;
	CHECK(run_and_wait(appexe, "--app", appfw, &status) == 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

	// 2. this process (no bundle), with the standalone framework
	check_loaded_framework(standalone, "process");

	// 3. a process that loaded no framework
	status = -1;
	CHECK(run_and_wait(outsider, "--outsider", NULL, &status) == 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

	nftw(dir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);

	printf("%s xpc_framework_services\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}

int main(int argc, char** argv)
{
	const char* name = base_name(argv[0]);

	if (strcmp(name, "fwfixturesvc") == 0) {
		return role_service();
	}
	if (argc >= 3 && strcmp(argv[1], "--app") == 0) {
		return role_app(argv[2]);
	}
	if (argc >= 2 && strcmp(argv[1], "--outsider") == 0) {
		return role_outsider();
	}

	char self[1024];
	uint32_t size = sizeof(self);
	if (_NSGetExecutablePath(self, &size) != 0) {
		printf("FAIL: executable path\n");
		return 1;
	}
	return role_driver(self);
}
