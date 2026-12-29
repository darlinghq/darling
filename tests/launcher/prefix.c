// Host-side test of the setuid launcher's prefix path checks
// (src/startup/launcher-prefix.c).
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include "../../src/shellspawn/shellspawn.h"
#include "launcher-prefix.h"

static int g_failures = 0;

#define CHECK(cond) do { \
		if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
	} while (0)

#define SUN_PATH_SIZE sizeof(((struct sockaddr_un*) NULL)->sun_path)

// An absolute path of exactly len bytes.
static const char* pathOfLength(size_t len)
{
	static char buf[1024];

	memset(buf, 'a', len);
	buf[0] = '/';
	buf[len] = '\0';
	return buf;
}

static void test_max_length(void)
{
	// Not tied to sun_path: sockets are reached through a descriptor.
	CHECK(launcherMaxPrefixLength() == 255);
	CHECK(launcherMaxPrefixLength() > SUN_PATH_SIZE);
}

static void test_check(void)
{
	size_t max = launcherMaxPrefixLength();

	CHECK(launcherCheckPrefix("/home/user/.darling") == LAUNCHER_PREFIX_OK);
	CHECK(launcherCheckPrefix("/") == LAUNCHER_PREFIX_OK);
	CHECK(launcherCheckPrefix("/home/user/.darling/") == LAUNCHER_PREFIX_OK);
	CHECK(launcherCheckPrefix("") == LAUNCHER_PREFIX_EMPTY);
	CHECK(launcherCheckPrefix("prefix") == LAUNCHER_PREFIX_RELATIVE);
	CHECK(launcherCheckPrefix("./prefix") == LAUNCHER_PREFIX_RELATIVE);
	CHECK(launcherCheckPrefix("~/prefix") == LAUNCHER_PREFIX_RELATIVE);
	CHECK(launcherCheckPrefix(pathOfLength(max)) == LAUNCHER_PREFIX_OK);
	CHECK(launcherCheckPrefix(pathOfLength(max + 1)) == LAUNCHER_PREFIX_TOO_LONG);
	// Longer than sun_path can hold together with the socket names.
	CHECK(launcherCheckPrefix(pathOfLength(SUN_PATH_SIZE)) == LAUNCHER_PREFIX_OK);

	CHECK(launcherPrefixCheckMessage(LAUNCHER_PREFIX_OK) == NULL);
	CHECK(launcherPrefixCheckMessage(LAUNCHER_PREFIX_RELATIVE) != NULL);
	CHECK(launcherPrefixCheckMessage(LAUNCHER_PREFIX_TOO_LONG) != NULL);
}

static void test_mode(void)
{
	CHECK(launcherPrefixModeAcceptable(S_IFDIR | 0700, false));
	CHECK(launcherPrefixModeAcceptable(S_IFDIR | 0755, false));
	CHECK(launcherPrefixModeAcceptable(S_IFDIR | 0750, false));
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | 0777, false));
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | 0757, false));
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | 0702, false));
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | S_ISVTX | 0777, false));

	// Group write: only with the user's private group.
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | 0775, false));
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | 0770, false));
	CHECK(launcherPrefixModeAcceptable(S_IFDIR | 0775, true));
	CHECK(launcherPrefixModeAcceptable(S_IFDIR | 0770, true));
	CHECK(!launcherPrefixModeAcceptable(S_IFDIR | 0777, true));
}

static void test_private_group(void)
{
	char* none[] = { NULL };
	char* self[] = { "alice", NULL };
	char* others[] = { "alice", "bob", NULL };

	CHECK(launcherGroupIsUserPrivate(1000, "alice", none, 1000, "alice"));
	CHECK(launcherGroupIsUserPrivate(1000, "alice", self, 1000, "alice"));
	CHECK(launcherGroupIsUserPrivate(1000, "alice", NULL, 1000, "alice"));
	CHECK(!launcherGroupIsUserPrivate(1000, "alice", others, 1000, "alice"));
	// A shared primary group, as with a "users" group.
	CHECK(!launcherGroupIsUserPrivate(100, "users", none, 100, "alice"));
	// Not the user's primary group.
	CHECK(!launcherGroupIsUserPrivate(1001, "alice", none, 1000, "alice"));
}

static void test_socket_path(void)
{
	struct
	{
		struct sockaddr_un addr;
		char canary[64];
	} s;
	size_t max = SUN_PATH_SIZE - 1 - strlen(SHELLSPAWN_SOCKPATH);

	memset(&s, 0x5a, sizeof(s));
	CHECK(launcherSocketPath(s.addr.sun_path, sizeof(s.addr.sun_path), "/home/user/.darling", SHELLSPAWN_SOCKPATH));
	CHECK(strcmp(s.addr.sun_path, "/home/user/.darling" SHELLSPAWN_SOCKPATH) == 0);

	memset(&s, 0x5a, sizeof(s));
	CHECK(launcherSocketPath(s.addr.sun_path, sizeof(s.addr.sun_path), pathOfLength(max), SHELLSPAWN_SOCKPATH));
	CHECK(strlen(s.addr.sun_path) == sizeof(s.addr.sun_path) - 1);

	// One byte too many, and far too many: refused, nothing written past sun_path.
	size_t lengths[] = { max + 1, 255, 900 };
	for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++)
	{
		memset(&s, 0x5a, sizeof(s));
		CHECK(!launcherSocketPath(s.addr.sun_path, sizeof(s.addr.sun_path), pathOfLength(lengths[i]), SHELLSPAWN_SOCKPATH));
		CHECK(s.addr.sun_path[0] == '\0');
		for (size_t j = 0; j < sizeof(s.canary); j++)
			CHECK(s.canary[j] == 0x5a);
	}

	CHECK(!launcherSocketPath(s.addr.sun_path, 0, "/x", "/y"));
}

// A socket inside a directory whose path is far too long for sun_path can be
// bound and connected to through a descriptor of the directory.
static void test_dir_socket_path(void)
{
	char base[] = "/tmp/launcher-prefix-XXXXXX";
	char dir[1024];
	char real[1100];
	struct sockaddr_un addr;
	int dirfd, server, client;
	struct stat st;

	CHECK(mkdtemp(base) != NULL);
	snprintf(dir, sizeof(dir), "%s", base);
	// Grow the path to over 250 bytes, one level at a time.
	while (strlen(dir) < 250)
	{
		strcat(dir, "/abcdefghijklmnopqrstuvwxyz0123456789");
		CHECK(mkdir(dir, 0700) == 0);
	}
	snprintf(real, sizeof(real), "%s/test.sock", dir);

	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	CHECK(!launcherSocketPath(addr.sun_path, sizeof(addr.sun_path), dir, "/test.sock"));

	dirfd = open(dir, O_PATH | O_DIRECTORY | O_CLOEXEC);
	CHECK(dirfd >= 0);
	CHECK(launcherDirSocketPath(addr.sun_path, sizeof(addr.sun_path), dirfd, "/test.sock"));
	CHECK(strlen(addr.sun_path) < 40);

	server = socket(AF_UNIX, SOCK_STREAM, 0);
	client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(server >= 0 && client >= 0);
	CHECK(bind(server, (struct sockaddr*) &addr, sizeof(addr)) == 0);
	CHECK(listen(server, 1) == 0);
	// The socket is where the long path says.
	CHECK(lstat(real, &st) == 0 && S_ISSOCK(st.st_mode));
	CHECK(connect(client, (struct sockaddr*) &addr, sizeof(addr)) == 0);

	close(client);
	close(server);
	close(dirfd);
	unlink(real);
	// Remove the directories, innermost first.
	while (strlen(dir) > strlen(base))
	{
		rmdir(dir);
		*strrchr(dir, '/') = '\0';
	}
	rmdir(base);

	CHECK(!launcherDirSocketPath(addr.sun_path, sizeof(addr.sun_path), -1, "/test.sock"));
	CHECK(addr.sun_path[0] == '\0');
}

// A prefix whose socket answers has a container, even for a process that cannot see the container's
// processes: every Flatpak application sandbox gets a PID namespace of its own for each `flatpak
// run`, so the darlingserver the run before started is not in /proc of the next one, while its
// socket is still in the prefix, which both sandboxes share.
static void test_container_answers(void)
{
	char dir[] = "/tmp/launcher-answers-XXXXXX";
	struct sockaddr_un addr;
	int server, client;

	CHECK(mkdtemp(dir) != NULL);

	// Nothing there, and a prefix that is not there.
	CHECK(!launcherPrefixSocketAnswers(dir, SHELLSPAWN_SOCKPATH, 0));
	CHECK(!launcherPrefixSocketAnswers("/definitely/not/a/prefix", SHELLSPAWN_SOCKPATH, 0));

	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s" SHELLSPAWN_SOCKPATH, dir);

	// The socket lives where shellspawn puts it, below the prefix's var/run.
	{
		char run[1100];

		snprintf(run, sizeof(run), "%s/var", dir);
		CHECK(mkdir(run, 0700) == 0);
		snprintf(run, sizeof(run), "%s/var/run", dir);
		CHECK(mkdir(run, 0700) == 0);
	}

	server = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(server >= 0);
	CHECK(bind(server, (struct sockaddr*) &addr, sizeof(addr)) == 0);

	// A socket file a server left behind when it exited: bound, but nothing listens.
	CHECK(!launcherPrefixSocketAnswers(dir, SHELLSPAWN_SOCKPATH, 0));

	CHECK(listen(server, 1) == 0);
	CHECK(launcherPrefixSocketAnswers(dir, SHELLSPAWN_SOCKPATH, 0));
	CHECK(launcherPrefixSocketAnswers(dir, SHELLSPAWN_SOCKPATH, 2000));

	// What the server sees is a client that came and went: not a command, no GO.
	client = accept(server, NULL, NULL);
	CHECK(client >= 0);
	if (client >= 0)
		close(client);

	// A directory where the socket should be is not one, and neither is a prefix without one.
	CHECK(close(server) == 0);
	CHECK(unlink(addr.sun_path) == 0);
	CHECK(mkdir(addr.sun_path, 0700) == 0);
	CHECK(!launcherPrefixSocketAnswers(dir, SHELLSPAWN_SOCKPATH, 0));
	CHECK(rmdir(addr.sun_path) == 0);

	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/var/run", dir);
	CHECK(rmdir(addr.sun_path) == 0);
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/var", dir);
	CHECK(rmdir(addr.sun_path) == 0);
	CHECK(rmdir(dir) == 0);
}

static long elapsedMs(const struct timespec* start)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (now.tv_sec - start->tv_sec) * 1000 + (now.tv_nsec - start->tv_nsec) / 1000000;
}

// A server that has bound its socket file but not yet called listen() refuses
// connections; shellspawn is in that state for a moment after the launcher
// sees the file.
static void test_connect_before_listen(void)
{
	char dir[] = "/tmp/launcher-connect-XXXXXX";
	struct sockaddr_un addr;
	struct timespec start;
	int server, client, status;
	pid_t child;

	CHECK(mkdtemp(dir) != NULL);
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/s.sock", dir);

	// Nothing there: fails at once, without waiting.
	clock_gettime(CLOCK_MONOTONIC, &start);
	errno = 0;
	CHECK(launcherConnectUnixSocket(&addr, 2000) == -1);
	CHECK(errno == ENOENT);
	CHECK(elapsedMs(&start) < 500);

	server = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(server >= 0);
	CHECK(bind(server, (struct sockaddr*) &addr, sizeof(addr)) == 0);

	// Bound and never listening: refused once the wait is over.
	clock_gettime(CLOCK_MONOTONIC, &start);
	errno = 0;
	CHECK(launcherConnectUnixSocket(&addr, 100) == -1);
	CHECK(errno == ECONNREFUSED);
	CHECK(elapsedMs(&start) >= 100);

	// Bound now, listening a little later: connects.
	child = fork();
	CHECK(child >= 0);
	if (child == 0)
	{
		usleep(200 * 1000);
		_exit(listen(server, 1) == 0 ? 0 : 1);
	}
	client = launcherConnectUnixSocket(&addr, 5000);
	CHECK(client >= 0);
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);

	if (client >= 0)
		close(client);
	close(server);
	unlink(addr.sun_path);
	rmdir(dir);
}

// fork() for children that are signalled later: a failed one must not leave -1 behind, which kill()
// takes as every process of the user. The child does not outlive the test.
static pid_t checkedFork(void)
{
	pid_t pid = fork();

	if (pid < 0)
	{
		perror("fork");
		exit(1);
	}
	if (pid == 0)
		prctl(PR_SET_PDEATHSIG, SIGKILL);
	return pid;
}

// The launcher waits for shellspawn's socket file while darlingserver, its
// child, runs. A server that exits first (a prefix it could not assemble, a
// crash) means the socket never comes: the wait has to end then, not after the
// whole timeout.
static void test_wait_for_server_socket(void)
{
	char dir[] = "/tmp/launcher-wait-XXXXXX";
	char path[64];
	struct timespec start;
	int status = 0;
	pid_t child;

	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof(path), "%s/s.sock", dir);

	// The server exits without creating the socket.
	child = fork();
	CHECK(child >= 0);
	if (child == 0)
	{
		usleep(100 * 1000);
		_exit(3);
	}
	clock_gettime(CLOCK_MONOTONIC, &start);
	CHECK(launcherWaitForServerSocket(path, child, 20000, &status) == LAUNCHER_SOCKET_SERVER_EXITED);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 3);
	CHECK(elapsedMs(&start) < 5000);

	// The server is killed by a signal.
	child = checkedFork();
	if (child == 0)
	{
		pause();
		_exit(0);
	}
	CHECK(kill(child, SIGKILL) == 0);
	CHECK(launcherWaitForServerSocket(path, child, 20000, &status) == LAUNCHER_SOCKET_SERVER_EXITED);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);

	// The socket file appears while the server keeps running.
	child = checkedFork();
	if (child == 0)
	{
		usleep(200 * 1000);
		int fd = open(path, O_CREAT | O_WRONLY, 0600);
		if (fd >= 0)
			close(fd);
		pause();
		_exit(0);
	}
	CHECK(launcherWaitForServerSocket(path, child, 20000, &status) == LAUNCHER_SOCKET_READY);
	kill(child, SIGKILL);
	waitpid(child, &status, 0);
	unlink(path);

	// Neither: the wait ends after its time.
	child = checkedFork();
	if (child == 0)
	{
		pause();
		_exit(0);
	}
	clock_gettime(CLOCK_MONOTONIC, &start);
	CHECK(launcherWaitForServerSocket(path, child, 300, &status) == LAUNCHER_SOCKET_TIMED_OUT);
	CHECK(elapsedMs(&start) >= 300);
	kill(child, SIGKILL);
	waitpid(child, &status, 0);

	// A server that is not the caller's child cannot be waited for: an error at once, not a timeout.
	clock_gettime(CLOCK_MONOTONIC, &start);
	errno = 0;
	CHECK(launcherWaitForServerSocket(path, getppid(), 20000, &status) == LAUNCHER_SOCKET_WAIT_FAILED);
	CHECK(errno == ECHILD);
	CHECK(elapsedMs(&start) < 5000);

	rmdir(dir);
}

int main(void)
{
	test_max_length();
	test_check();
	test_mode();
	test_private_group();
	test_socket_path();
	test_dir_socket_path();
	test_connect_before_listen();
	test_container_answers();
	test_wait_for_server_socket();

	if (g_failures)
	{
		printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	printf("launcher prefix: all checks passed\n");
	return 0;
}
