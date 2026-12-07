// Copyright (C) 2026 Lubos Dolezel
//
// DNS-SD round trip between two processes: one registers a service with DNSServiceRegister, the
// other finds it with DNSServiceBrowse, resolves it with DNSServiceResolve, looks up the host
// with DNSServiceGetAddrInfo and reads its records with DNSServiceQueryRecord; when the first
// process goes away the browse reports the removal.
//
// The contract is dns_sd.h. By default the test only needs the daemon: registering, browsing and
// resolving work between processes of the machine, with or without a network behind the daemon.
// With the argument "avahi" the host's Avahi must be running, and the address and record lookups of
// the registered host and service are expected to answer too.
//
// Usage: dnssd_roundtrip [avahi]

#include <dns_sd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#define PORT 4242
static const char* TYPE = "_dnssdtest._tcp";
static char name[64];
static int network;

static long now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, 0);
	return tv.tv_sec * 1000L + tv.tv_usec / 1000;
}

#define FAIL(...) do { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); exit(1); } while (0)

// runs the ref until *flag is set or the time is up
static int wait_for(DNSServiceRef ref, volatile int* flag, int ms)
{
	long end = now_ms() + ms;
	while (!*flag)
	{
		long left = end - now_ms();
		if (left <= 0)
			return 0;
		int fd = DNSServiceRefSockFD(ref);
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(fd, &fds);
		struct timeval tv = { left / 1000, (left % 1000) * 1000 };
		if (select(fd + 1, &fds, 0, 0, &tv) > 0)
		{
			DNSServiceErrorType e = DNSServiceProcessResult(ref);
			if (e)
				FAIL("DNSServiceProcessResult -> %d", e);
		}
	}
	return 1;
}

static volatile int registered;
static void reg_cb(DNSServiceRef s, DNSServiceFlags f, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c)
{
	if (e)
		FAIL("register callback error %d", e);
	if (!(f & kDNSServiceFlagsAdd))
		FAIL("register callback without Add flag (0x%x)", f);
	if (strcmp(n, name) || strcmp(t, "_dnssdtest._tcp.") || strcmp(d, "local."))
		FAIL("register callback names '%s' '%s' '%s'", n, t, d);
	registered = 1;
}

static void child(int to_parent, int from_parent)
{
	DNSServiceRef ref;
	// a TXT record of one string, k=v
	DNSServiceErrorType e = DNSServiceRegister(&ref, 0, 0, name, TYPE, NULL, NULL, htons(PORT), 4, "\x03" "k=v", reg_cb, NULL);
	if (e)
		FAIL("DNSServiceRegister -> %d", e);
	if (!wait_for(ref, &registered, 10000))
		FAIL("no registration callback");
	write(to_parent, "r", 1);
	char b;
	read(from_parent, &b, 1); // until the parent is done
	DNSServiceRefDeallocate(ref);
	exit(0);
}

static volatile int found, removed, resolved, addr_seen, rec_seen;
static uint32_t found_if;
static char host[256];

static void browse_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t ifx, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c)
{
	if (e)
		FAIL("browse callback error %d", e);
	if (strcmp(n, name))
		return; // somebody else's service
	if (strcmp(t, "_dnssdtest._tcp.") || strcmp(d, "local."))
		FAIL("browse callback type '%s' domain '%s'", t, d);
	if (f & kDNSServiceFlagsAdd)
	{
		found = 1;
		found_if = ifx;
	}
	else
		removed = 1;
}

static void resolve_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t ifx, DNSServiceErrorType e, const char* full, const char* target,
                       uint16_t port, uint16_t txtlen, const unsigned char* txt, void* c)
{
	char want[256];
	if (e)
		FAIL("resolve callback error %d", e);
	snprintf(want, sizeof want, "%s._dnssdtest._tcp.local.", name);
	if (strcmp(full, want))
		FAIL("resolve fullname '%s', wanted '%s'", full, want);
	if (ntohs(port) != PORT)
		FAIL("resolve port %u", ntohs(port));
	if (txtlen != 4 || memcmp(txt, "\x03" "k=v", 4))
		FAIL("resolve txt length %u", txtlen);
	size_t hl = strlen(target);
	if (hl < 7 || strcmp(target + hl - 7, ".local."))
		FAIL("resolve target '%s' is not a .local. name", target);
	snprintf(host, sizeof host, "%s", target);
	resolved = 1;
}

static void addr_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t ifx, DNSServiceErrorType e, const char* h, const struct sockaddr* a,
                    uint32_t ttl, void* c)
{
	if (e)
		FAIL("getaddrinfo callback error %d", e);
	if (!(f & kDNSServiceFlagsAdd) || !a || (a->sa_family != AF_INET && a->sa_family != AF_INET6))
		FAIL("getaddrinfo callback flags 0x%x family %d", f, a ? a->sa_family : -1);
	if (strcasecmp(h, host))
		FAIL("getaddrinfo hostname '%s' vs '%s'", h, host);
	addr_seen = 1;
}

static void query_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t ifx, DNSServiceErrorType e, const char* n, uint16_t type, uint16_t cls,
                     uint16_t len, const void* rd, uint32_t ttl, void* c)
{
	if (e)
		FAIL("query callback error %d", e);
	if (!(f & kDNSServiceFlagsAdd) || cls != kDNSServiceClass_IN)
		FAIL("query callback flags 0x%x class %u", f, cls);
	if (type == kDNSServiceType_TXT && !(len == 4 && memcmp(rd, "\x03" "k=v", 4) == 0))
		FAIL("TXT record rdata length %u", len);
	if (type == kDNSServiceType_SRV)
	{
		const unsigned char* r = rd;
		if (len < 8 || ((r[4] << 8) | r[5]) != PORT)
			FAIL("SRV record port");
	}
	rec_seen = 1;
}

int main(int argc, char** argv)
{
	int to_parent[2], from_parent[2];
	setvbuf(stdout, NULL, _IOLBF, 0);
	network = argc > 1 && strcmp(argv[1], "avahi") == 0;
	snprintf(name, sizeof name, "dnssd-test-%d", (int) getpid());
	pipe(to_parent);
	pipe(from_parent);

	pid_t pid = fork();
	if (pid == 0)
		child(to_parent[1], from_parent[0]);

	char b;
	if (read(to_parent[0], &b, 1) != 1)
		FAIL("the registering process failed");

	DNSServiceRef br, rs, ad, q;
	DNSServiceErrorType e = DNSServiceBrowse(&br, 0, 0, TYPE, NULL, browse_cb, NULL);
	if (e)
		FAIL("DNSServiceBrowse -> %d", e);
	if (!wait_for(br, &found, 15000))
		FAIL("the service was not found");
	printf("browse: found on interface %u\n", found_if);

	e = DNSServiceResolve(&rs, 0, found_if, name, TYPE, "local.", resolve_cb, NULL);
	if (e)
		FAIL("DNSServiceResolve -> %d", e);
	if (!wait_for(rs, &resolved, 15000))
		FAIL("the service was not resolved");
	printf("resolve: host %s\n", host);

	if (network)
	{
		e = DNSServiceGetAddrInfo(&ad, 0, 0, 0, host, addr_cb, NULL);
		if (e)
			FAIL("DNSServiceGetAddrInfo -> %d", e);
		if (!wait_for(ad, &addr_seen, 15000))
			FAIL("no address for %s", host);
		DNSServiceRefDeallocate(ad);
		printf("getaddrinfo: ok\n");

		char full[256];
		snprintf(full, sizeof full, "%s._dnssdtest._tcp.local.", name);
		static const uint16_t types[] = { kDNSServiceType_TXT, kDNSServiceType_SRV };
		for (int i = 0; i < 2; i++)
		{
			rec_seen = 0;
			e = DNSServiceQueryRecord(&q, 0, 0, full, types[i], kDNSServiceClass_IN, query_cb, NULL);
			if (e)
				FAIL("DNSServiceQueryRecord -> %d", e);
			if (!wait_for(q, &rec_seen, 15000))
				FAIL("no record of type %u", types[i]);
			DNSServiceRefDeallocate(q);
		}
		printf("queryrecord: ok\n");
	}
	else
	{
		// no host of that name exists, so nothing answers for it
		DNSServiceRef ref;
		addr_seen = 0;
		e = DNSServiceGetAddrInfo(&ref, 0, 0, 0, "dnssd-test-nobody.local", addr_cb, NULL);
		if (e)
			FAIL("DNSServiceGetAddrInfo -> %d", e);
		if (wait_for(ref, &addr_seen, 2500))
			FAIL("an address for a host that does not exist");
		DNSServiceRefDeallocate(ref);
		printf("getaddrinfo: silent, as expected\n");
	}

	// the registering process goes away: the service disappears
	write(from_parent[1], "x", 1);
	int status;
	waitpid(pid, &status, 0);
	if (!wait_for(br, &removed, 15000))
		FAIL("no removal after the service went away");
	printf("browse: removed\n");
	DNSServiceRefDeallocate(br);
	DNSServiceRefDeallocate(rs);
	printf("PASS\n");
	return 0;
}
