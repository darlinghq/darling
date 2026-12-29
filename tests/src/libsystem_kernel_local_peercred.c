// Copyright (C) 2026 Lubos Dolezel
// LOCAL_PEERCRED and getpeereid(). The results are those of macOS 10.14.4: only connected local stream
// sockets have peer credentials; on an internet socket the same level and number is IP_OPTIONS.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/ucred.h>
#include <sys/un.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #x, errno); failures++; } } while (0)

static int peercred(int fd, struct xucred *cred, socklen_t *len) {
	memset(cred, 0xaa, sizeof(*cred));
	return getsockopt(fd, 0 /* SOL_LOCAL */, LOCAL_PEERCRED, cred, len);
}

static void connected(int fd) {
	struct xucred cred;
	socklen_t len = sizeof(cred);
	uid_t uid = 12345;
	gid_t gid = 12345;

	CHECK(peercred(fd, &cred, &len) == 0 && len == sizeof(cred));
	CHECK(cred.cr_version == XUCRED_VERSION && cred.cr_uid == geteuid());
	CHECK(cred.cr_ngroups >= 1 && cred.cr_groups[0] == getegid());
	CHECK(getpeereid(fd, &uid, &gid) == 0 && uid == geteuid() && gid == getegid());

	len = 8;
	CHECK(peercred(fd, &cred, &len) == 0 && len == 8 && cred.cr_uid == geteuid());
}

static void refused(int fd, int error) {
	struct xucred cred;
	socklen_t len = sizeof(cred);
	uid_t uid;
	gid_t gid;

	CHECK(peercred(fd, &cred, &len) == -1 && errno == error);
	CHECK(getpeereid(fd, &uid, &gid) == -1 && errno == error);
}

static void run(void) {
	int pair[2];
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
	connected(pair[0]);
	close(pair[1]);
	connected(pair[0]);
	close(pair[0]);

	CHECK(socketpair(AF_UNIX, SOCK_DGRAM, 0, pair) == 0);
	refused(pair[0], EINVAL);
	close(pair[0]);
	close(pair[1]);

	struct sockaddr_un address = {.sun_family = AF_UNIX};
	snprintf(address.sun_path, sizeof(address.sun_path), "/tmp/peercred-test.%d", (int)getpid());
	int listener = socket(AF_UNIX, SOCK_STREAM, 0);
	refused(listener, ENOTCONN);
	CHECK(bind(listener, (struct sockaddr *)&address, sizeof(address)) == 0 && listen(listener, 1) == 0);
	refused(listener, ENOTCONN);
	int client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
	connected(client);
	int accepted = accept(listener, NULL, NULL);
	connected(accepted);
	connected(client);
	close(accepted);
	close(client);
	close(listener);
	unlink(address.sun_path);

	// an internet socket: no IP options set, so nothing is returned, and getpeereid() fails
	int inet = socket(AF_INET, SOCK_STREAM, 0);
	struct xucred cred;
	socklen_t len = sizeof(cred);
	uid_t uid;
	gid_t gid;
	CHECK(peercred(inet, &cred, &len) == 0 && len == 0);
	CHECK(getpeereid(inet, &uid, &gid) == -1 && errno == EINVAL);
	close(inet);
}

int main(void) {
	run();
	// the same as another user, when the process may become one
	if (geteuid() == 0 && setegid(20) == 0 && seteuid(501) == 0)
		run();
	printf("%d failed\n", failures);
	return failures != 0;
}
