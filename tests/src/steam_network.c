/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Network pieces a desktop client commonly combines: proxy discovery via
 * CFNetwork/SystemConfiguration, getaddrinfo, a non-blocking connect driven
 * by kqueue, a plain HTTP GET over BSD sockets, a loopback listener, and
 * identification of the process owning a loopback peer via lsof(8) and via
 * libproc.
 *
 * Each step prints PASS/FAIL; the exit status is the number of failures.
 * Set STEAM_NETWORK_SKIP_INTERNET=1 to skip the steps that need Internet.
 *
 * Build (no frameworks are linked; they are loaded with dlopen/dlsym so the
 * test can be cross-compiled against header-only SDKs):
 *   clang -target x86_64-apple-macos10.15 -isysroot <sdk> -B <dir with ld> \
 *     -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 steam_network.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/event.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <dlfcn.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/route.h>
#include <sys/sysctl.h>
#include <libproc.h>
#include <sys/proc_info.h>

static int failures;
#define CHECK(name, cond) do { int ok_ = !!(cond); \
	printf("%s: %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) failures++; } while (0)

static int wait_kq(int kq, int fd, int filt, int ms)
{
	struct kevent ch, out;
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
	EV_SET(&ch, fd, filt, EV_ADD | EV_ONESHOT, 0, 0, NULL);
	return kevent(kq, &ch, 1, &out, 1, &ts) == 1 && out.ident == (uintptr_t) fd && !(out.flags & EV_ERROR);
}

/* Non-blocking connect completed through kqueue, as event-loop clients do. */
static int nb_connect(const struct sockaddr *sa, socklen_t len, int ms)
{
	int fd = socket(sa->sa_family, SOCK_STREAM, 0), one = 1, err = 0;
	if (fd < 0) return -1;
	setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
	fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
	if (connect(fd, sa, len) < 0 && errno != EINPROGRESS) { close(fd); return -1; }
	int kq = kqueue();
	int ready = wait_kq(kq, fd, EVFILT_WRITE, ms);
	close(kq);
	socklen_t el = sizeof err;
	if (!ready || getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el) < 0 || err) { close(fd); return -1; }
	return fd;
}

/* CoreFoundation, CFNetwork and SystemConfiguration are resolved with dlsym
 * so the test needs no framework stubs to link. */
static void *sym(const char *fw, const char *name)
{
	char path[256];
	snprintf(path, sizeof path, "/System/Library/Frameworks/%s.framework/%s", fw, fw);
	void *h = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
	return h ? dlsym(h, name) : NULL;
}

/* Interface and route discovery. */
static void test_interfaces(void)
{
	struct ifaddrs *ifa = NULL;
	int rc = getifaddrs(&ifa), v4 = 0;
	CHECK("getifaddrs", rc == 0 && ifa);
	for (struct ifaddrs *i = ifa; i; i = i->ifa_next)
		if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP)) v4++;
	CHECK("getifaddrs lists an up IPv4 interface", v4 > 0);
	if (ifa) freeifaddrs(ifa);

	int mib[6] = { CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_DUMP, 0 };
	size_t len = 0;
	CHECK("sysctl NET_RT_DUMP size estimate", sysctl(mib, 6, NULL, &len, NULL, 0) == 0);
}

static void test_proxies(void)
{
	typedef void *(*fn0)(void);
	typedef void *(*fn1)(void *);
	typedef void *(*fn2)(void *, void *);
	typedef void *(*fn3)(void *, void *, void *);
	typedef long (*cnt)(void *);
	fn1 scp = sym("SystemConfiguration", "SCDynamicStoreCopyProxies");
	fn0 sys = sym("CFNetwork", "CFNetworkCopySystemProxySettings");
	fn2 forurl = sym("CFNetwork", "CFNetworkCopyProxiesForURL");
	fn3 mkurl = sym("CoreFoundation", "CFURLCreateWithString");
	fn3 mkstr = sym("CoreFoundation", "CFStringCreateWithCString");
	fn1 rel = sym("CoreFoundation", "CFRelease");
	cnt count = sym("CoreFoundation", "CFArrayGetCount");
	CHECK("proxy APIs resolve", scp && sys && forurl && mkurl && mkstr && rel && count);
	if (!(scp && sys && forurl && mkurl && mkstr && rel && count)) return;

	void *p = scp(NULL);
	CHECK("SCDynamicStoreCopyProxies returns a dictionary", p != NULL);
	if (p) rel(p);
	void *str = mkstr(NULL, "http://steamconnecttest.com/204", (void *) 0x08000100 /* UTF-8 */);
	void *url = mkurl(NULL, str, NULL);
	void *s = sys();
	CHECK("CFNetworkCopySystemProxySettings returns a dictionary", s != NULL);
	void *a = s ? forurl(url, s) : NULL;
	CHECK("CFNetworkCopyProxiesForURL returns a non-empty array", a && count(a) > 0);
	if (a) rel(a);
	if (s) rel(s);
	if (url) rel(url);
	if (str) rel(str);
}

static void test_http(void)
{
	struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM }, *res = NULL;
	int rc = getaddrinfo("steamconnecttest.com", "80", &hints, &res);
	CHECK("getaddrinfo(steamconnecttest.com)", rc == 0 && res);
	if (rc || !res) return;
	int fd = nb_connect(res->ai_addr, res->ai_addrlen, 10000);
	CHECK("non-blocking connect to port 80 via kqueue", fd >= 0);
	freeaddrinfo(res);
	if (fd < 0) return;
	const char *req = "GET /204 HTTP/1.1\r\nHost: steamconnecttest.com\r\nConnection: close\r\n\r\n";
	CHECK("send request", send(fd, req, strlen(req), 0) == (ssize_t) strlen(req));
	char buf[1024]; size_t n = 0; int kq = kqueue();
	while (n < sizeof buf - 1 && wait_kq(kq, fd, EVFILT_READ, 10000)) {
		ssize_t r = recv(fd, buf + n, sizeof buf - 1 - n, 0);
		if (r <= 0) break;
		n += r;
		if (memmem(buf, n, "\r\n", 2)) break;
	}
	close(kq); close(fd);
	buf[n] = 0;
	CHECK("response status is 204", n > 12 && strncmp(buf + 9, "204", 3) == 0);
}

static void test_loopback(void)
{
	int one = 1;
	int ls = socket(AF_INET, SOCK_STREAM, 0);
	setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	struct sockaddr_in a = { .sin_len = sizeof a, .sin_family = AF_INET };
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	CHECK("bind 127.0.0.1:0", bind(ls, (struct sockaddr *) &a, sizeof a) == 0);
	socklen_t l = sizeof a;
	getsockname(ls, (struct sockaddr *) &a, &l);
	CHECK("listen", listen(ls, 16) == 0);
	fcntl(ls, F_SETFL, fcntl(ls, F_GETFL) | O_NONBLOCK);

	int cl = nb_connect((struct sockaddr *) &a, sizeof a, 5000);
	CHECK("non-blocking loopback connect via kqueue", cl >= 0);
	int kq = kqueue();
	CHECK("listener readable via kqueue", wait_kq(kq, ls, EVFILT_READ, 5000));
	close(kq);
	struct sockaddr_in peer; socklen_t pl = sizeof peer;
	int ac = accept(ls, (struct sockaddr *) &peer, &pl);
	CHECK("accept", ac >= 0);
	if (ac < 0 || cl < 0) return;
	CHECK("accepted peer is 127.0.0.1", peer.sin_addr.s_addr == htonl(INADDR_LOOPBACK));

	/* Identify the process owning the peer's port, as a server that wants to
	 * know who connected to it would. */
	char cmd[128];
	snprintf(cmd, sizeof cmd, "/usr/sbin/lsof -F up -i TCP@127.0.0.1:%u 2>/dev/null", ntohs(peer.sin_port));
	FILE *f = popen(cmd, "r");
	int mine = 0;
	char line[128];
	while (f && fgets(line, sizeof line, f))
		if (line[0] == 'p' && atoi(line + 1) == getpid()) mine = 1;
	int st = f ? pclose(f) : -1;
	CHECK("lsof -F up -i TCP@127.0.0.1:port exits 0", st == 0);
	CHECK("lsof reports this process as owner", mine);

	/* The libproc view lsof is built on: sockets of this process by fd. */
	int found = 0;
	int sz = proc_pidinfo(getpid(), PROC_PIDLISTFDS, 0, NULL, 0);
	struct proc_fdinfo *fds = sz > 0 ? malloc(sz) : NULL;
	if (fds) {
		sz = proc_pidinfo(getpid(), PROC_PIDLISTFDS, 0, fds, sz);
		for (int i = 0; i < sz / (int) sizeof *fds; i++) {
			struct socket_fdinfo si;
			if (fds[i].proc_fdtype != PROX_FDTYPE_SOCKET) continue;
			if (proc_pidfdinfo(getpid(), fds[i].proc_fd, PROC_PIDFDSOCKETINFO, &si, sizeof si) != sizeof si) continue;
			if (si.psi.soi_kind == SOCKINFO_TCP &&
			    ntohs(si.psi.soi_proto.pri_tcp.tcpsi_ini.insi_lport) == ntohs(peer.sin_port))
				found = 1;
		}
		free(fds);
	}
	CHECK("proc_pidfdinfo(PROC_PIDFDSOCKETINFO) shows the connected socket's local port", found);
	close(ac); close(cl); close(ls);
}

int main(void)
{
	signal(SIGPIPE, SIG_IGN);
	test_loopback();
	if (!getenv("STEAM_NETWORK_SKIP_INTERNET")) {
		test_interfaces();
		test_proxies();
		test_http();
	}
	printf("%d failure(s)\n", failures);
	return failures;
}
