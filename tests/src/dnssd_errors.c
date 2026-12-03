// Copyright (C) 2026 Lubos Dolezel
//
// DNS-SD error handling and reference lifetime: return codes for bad parameters, the callback
// error of a name conflict, DNSServiceRefSockFD / DNSServiceProcessResult with select and kqueue,
// a DNSServiceRef released from inside its own callback, and a shared connection.
//
// The documented contract is dns_sd.h. Where the header is silent the expected value is what
// macOS 10.14.4 returned in black-box probes (the tests carrying "quirk" in their name).
//
// Usage: dnssd_errors

#include <dns_sd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/event.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static long now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, 0);
	return tv.tv_sec * 1000L + tv.tv_usec / 1000;
}

static void nop_browse(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c) {}
static void nop_resolve(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* a, const char* b, uint16_t p,
                        uint16_t l, const unsigned char* x, void* c) {}
static void nop_enum(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* d, void* c) {}
static void nop_addr(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* h, const struct sockaddr* a, uint32_t t, void* c) {}

static void test_bad_parameters(void)
{
	DNSServiceRef r = NULL;
	DNSServiceErrorType e;

	e = DNSServiceBrowse(NULL, 0, 0, "_a._tcp", NULL, nop_browse, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Browse with NULL sdRef -> %d", e);
	e = DNSServiceBrowse(&r, 0, 0, "_a._tcp", NULL, NULL, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Browse with NULL callback -> %d", e);
	static const char* bad_types[] = { "", "http", "_a._xyz", "_a", "a._tcp", "_._tcp", "_a._tcp,", "_a._tcp.x" };
	for (size_t i = 0; i < sizeof(bad_types) / sizeof(bad_types[0]); i++)
	{
		r = NULL;
		e = DNSServiceBrowse(&r, 0, 0, bad_types[i], NULL, nop_browse, NULL);
		CHECK(e == kDNSServiceErr_BadParam, "Browse regtype '%s' -> %d", bad_types[i], e);
		if (!e)
			DNSServiceRefDeallocate(r);
	}
	r = NULL;
	e = DNSServiceBrowse(&r, 0, 0, NULL, NULL, nop_browse, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Browse with NULL regtype -> %d", e);

	// interface indexes nobody has are accepted: the browse just finds nothing
	static const uint32_t ifs[] = { 9999, kDNSServiceInterfaceIndexLocalOnly, kDNSServiceInterfaceIndexP2P };
	for (size_t i = 0; i < 3; i++)
	{
		r = NULL;
		e = DNSServiceBrowse(&r, 0, ifs[i], "_a._tcp", NULL, nop_browse, NULL);
		CHECK(e == 0, "Browse on interface %u -> %d", ifs[i], e);
		if (!e)
			DNSServiceRefDeallocate(r);
	}
	// subtype and trailing dot forms are valid
	// macOS takes service names longer than the 15 characters of RFC 6763
	static const char* good_types[] = { "_a._tcp", "_a._udp.", "_a._tcp,_sub", "_a-b._tcp", "_a-service-name-of-over-fifteen._tcp" };
	for (size_t i = 0; i < 5; i++)
	{
		r = NULL;
		e = DNSServiceBrowse(&r, 0, 0, good_types[i], "local.", nop_browse, NULL);
		CHECK(e == 0, "Browse regtype '%s' -> %d", good_types[i], e);
		if (!e)
			DNSServiceRefDeallocate(r);
	}
}

// QUIRK pin: DNSServiceBrowse with flags the API does not define fails with BadParam
// (not BadFlags). Evidence: macOS 10.14.4, flags 0x0FFFFFFF -> -65540.
static void test_quirk_browse_unknown_flags_badparam(void)
{
	DNSServiceRef r = NULL;
	DNSServiceErrorType e = DNSServiceBrowse(&r, 0x0FFFFFFF, 0, "_a._tcp", NULL, nop_browse, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Browse with unknown flags -> %d", e);
	if (!e)
		DNSServiceRefDeallocate(r);
}

static void reg_nop(DNSServiceRef s, DNSServiceFlags f, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c) {}

static void test_register_parameters(void)
{
	DNSServiceRef r = NULL;
	DNSServiceErrorType e;
	char longname[300];

	e = DNSServiceRegister(&r, 0, 0, "n", NULL, NULL, NULL, htons(1), 0, NULL, reg_nop, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Register with NULL regtype -> %d", e);
	memset(longname, 'a', sizeof longname - 1);
	longname[sizeof longname - 1] = 0;
	r = NULL;
	e = DNSServiceRegister(&r, 0, 0, longname, "_a._tcp", NULL, NULL, htons(1), 0, NULL, reg_nop, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Register with a 299 byte name -> %d", e);
	// a TXT record is a sequence of length-prefixed strings; "abcde" claims 'a' (97) bytes
	r = NULL;
	e = DNSServiceRegister(&r, 0, 0, "n", "_a._tcp", NULL, NULL, htons(1), 5, "abcde", reg_nop, NULL);
	CHECK(e == kDNSServiceErr_Invalid, "Register with a malformed TXT record -> %d", e);
	if (!e)
		DNSServiceRefDeallocate(r);
	// without a callback a rename could not be reported
	r = NULL;
	e = DNSServiceRegister(&r, kDNSServiceFlagsNoAutoRename, 0, "n", "_a._tcp", NULL, NULL, htons(1), 0, NULL, NULL, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Register NoAutoRename without callback -> %d", e);
	if (!e)
		DNSServiceRefDeallocate(r);
	r = NULL;
	e = DNSServiceRegister(&r, 0, 0, "n", "_a._tcp", NULL, NULL, htons(1), 0, NULL, NULL, NULL);
	CHECK(e == 0, "Register without callback -> %d", e);
	if (!e)
		DNSServiceRefDeallocate(r);

	// Resolve, EnumerateDomains, GetAddrInfo
	r = NULL;
	e = DNSServiceResolve(&r, 0, 0, "n", "_a._tcp", NULL, nop_resolve, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "Resolve with NULL domain -> %d", e);
	r = NULL;
	e = DNSServiceEnumerateDomains(&r, 0, 0, nop_enum, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "EnumerateDomains without Browse or Registration flag -> %d", e);
	r = NULL;
	e = DNSServiceGetAddrInfo(&r, 0, 0, 77, "localhost", nop_addr, NULL);
	CHECK(e == kDNSServiceErr_BadParam, "GetAddrInfo with protocol 77 -> %d", e);
	CHECK(DNSServiceRefSockFD(NULL) == -1, "RefSockFD(NULL)");
	e = DNSServiceProcessResult(NULL);
	CHECK(e == kDNSServiceErr_BadParam, "ProcessResult(NULL) -> %d", e);
}

static DNSServiceErrorType reg_err[4];
static char reg_name[4][64];
static DNSServiceFlags reg_flags[4];

static void pump_all(DNSServiceRef* refs, int n, int ms, volatile int* until, int want)
{
	long end = now_ms() + ms;
	while (*until < want)
	{
		long left = end - now_ms();
		if (left <= 0)
			return;
		fd_set fds;
		int mx = -1;
		FD_ZERO(&fds);
		for (int i = 0; i < n; i++)
		{
			int fd = DNSServiceRefSockFD(refs[i]);
			FD_SET(fd, &fds);
			if (fd > mx)
				mx = fd;
		}
		struct timeval tv = { left / 1000, (left % 1000) * 1000 };
		if (select(mx + 1, &fds, 0, 0, &tv) > 0)
		{
			for (int i = 0; i < n; i++)
			{
				if (FD_ISSET(DNSServiceRefSockFD(refs[i]), &fds))
					DNSServiceProcessResult(refs[i]);
			}
		}
	}
}

static volatile int rc;
static void count_cb(DNSServiceRef s, DNSServiceFlags f, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c)
{
	int i = (int) (long) c;
	reg_err[i] = e;
	reg_flags[i] = f;
	snprintf(reg_name[i], sizeof reg_name[i], "%s", n);
	rc++;
}

// Same-name registrations: the second is renamed, with NoAutoRename it fails with NameConflict.
static void test_name_conflict(void)
{
	DNSServiceRef a = NULL, b = NULL, c = NULL;
	char name[64];
	snprintf(name, sizeof name, "dnssd-conflict-%d", (int) getpid());
	DNSServiceErrorType e;

	e = DNSServiceRegister(&a, 0, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(1), 0, NULL, count_cb, (void*) 0);
	CHECK(e == 0, "Register A -> %d", e);
	rc = 0;
	pump_all(&a, 1, 10000, &rc, 1);
	CHECK(rc == 1 && reg_err[0] == 0 && strcmp(reg_name[0], name) == 0, "A registered as '%s' err %d", reg_name[0], reg_err[0]);

	e = DNSServiceRegister(&b, 0, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(2), 0, NULL, count_cb, (void*) 1);
	CHECK(e == 0, "Register B -> %d", e);
	rc = 0;
	DNSServiceRef both[2] = { a, b };
	pump_all(both, 2, 10000, &rc, 1);
	char want[80];
	snprintf(want, sizeof want, "%s (2)", name);
	CHECK(rc >= 1 && reg_err[1] == 0 && strcmp(reg_name[1], want) == 0, "B registered as '%s' err %d, wanted '%s'", reg_name[1], reg_err[1], want);

	e = DNSServiceRegister(&c, kDNSServiceFlagsNoAutoRename, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(3), 0, NULL, count_cb, (void*) 2);
	CHECK(e == 0, "Register C -> %d", e);
	rc = 0;
	DNSServiceRef all[3] = { a, b, c };
	pump_all(all, 3, 10000, &rc, 1);
	CHECK(rc >= 1 && reg_err[2] == kDNSServiceErr_NameConflict, "C with NoAutoRename: err %d, wanted %d", reg_err[2], kDNSServiceErr_NameConflict);
	DNSServiceRefDeallocate(a);
	DNSServiceRefDeallocate(b);
	DNSServiceRefDeallocate(c);
}

static DNSServiceRef self_ref;
static volatile int self_called;

static void dealloc_cb(DNSServiceRef s, DNSServiceFlags f, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c)
{
	self_called++;
	DNSServiceRefDeallocate(self_ref);
}

static void test_dealloc_in_callback(void)
{
	DNSServiceErrorType e;
	char name[64];
	snprintf(name, sizeof name, "dnssd-dealloc-%d", (int) getpid());
	e = DNSServiceRegister(&self_ref, 0, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(1), 0, NULL, dealloc_cb, NULL);
	CHECK(e == 0, "Register -> %d", e);
	DNSServiceRef s = self_ref;
	long end = now_ms() + 10000;
	while (!self_called && now_ms() < end)
	{
		int fd = DNSServiceRefSockFD(s);
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(fd, &fds);
		struct timeval tv = { 1, 0 };
		if (select(fd + 1, &fds, 0, 0, &tv) > 0)
			DNSServiceProcessResult(s);
	}
	CHECK(self_called == 1, "the callback ran %d times", self_called);
}

// kqueue readiness of the connection descriptor
static void test_kqueue_readiness(void)
{
	DNSServiceRef ref;
	char name[64];
	snprintf(name, sizeof name, "dnssd-kq-%d", (int) getpid());
	rc = 0;
	DNSServiceErrorType e = DNSServiceRegister(&ref, 0, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(1), 0, NULL, count_cb, (void*) 3);
	CHECK(e == 0, "Register -> %d", e);
	int kq = kqueue();
	struct kevent ev;
	EV_SET(&ev, DNSServiceRefSockFD(ref), EVFILT_READ, EV_ADD, 0, 0, NULL);
	CHECK(kevent(kq, &ev, 1, NULL, 0, NULL) == 0, "kevent add");
	struct timespec ts = { 10, 0 };
	struct kevent out;
	int n = kevent(kq, NULL, 0, &out, 1, &ts);
	CHECK(n == 1 && out.filter == EVFILT_READ, "kqueue reported %d events", n);
	if (n == 1)
		CHECK(DNSServiceProcessResult(ref) == 0, "ProcessResult after kqueue");
	CHECK(rc == 1 && reg_err[3] == 0, "registration callback via kqueue: %d (err %d)", rc, reg_err[3]);
	close(kq);
	DNSServiceRefDeallocate(ref);
}

static volatile int shared_a, shared_b;
static void shared_cb_a(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c)
{
	if ((f & kDNSServiceFlagsAdd) && e == 0 && strstr(n, "dnssd-shared-"))
		shared_a++;
}
static void shared_cb_b(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* n, const char* t, const char* d, void* c)
{
	if ((f & kDNSServiceFlagsAdd) && e == 0 && strstr(n, "dnssd-shared-"))
		shared_b++;
}

// two browses over one connection (kDNSServiceFlagsShareConnection) get their own results
static void test_shared_connection(void)
{
	DNSServiceRef conn = NULL, a, b, reg = NULL;
	char name[64];
	snprintf(name, sizeof name, "dnssd-shared-%d", (int) getpid());
	DNSServiceErrorType e = DNSServiceCreateConnection(&conn);
	CHECK(e == 0, "CreateConnection -> %d", e);
	if (e)
		return;
	a = conn;
	b = conn;
	e = DNSServiceBrowse(&a, kDNSServiceFlagsShareConnection, 0, "_dnssdtest._tcp", NULL, shared_cb_a, NULL);
	CHECK(e == 0, "shared Browse 1 -> %d", e);
	e = DNSServiceBrowse(&b, kDNSServiceFlagsShareConnection, 0, "_dnssdtest._tcp", NULL, shared_cb_b, NULL);
	CHECK(e == 0, "shared Browse 2 -> %d", e);
	CHECK(DNSServiceRefSockFD(a) == -1, "RefSockFD of a shared subordinate");
	e = DNSServiceRegister(&reg, 0, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(1), 0, NULL, reg_nop, NULL);
	CHECK(e == 0, "Register -> %d", e);
	long end = now_ms() + 15000;
	while ((!shared_a || !shared_b) && now_ms() < end)
	{
		int fd = DNSServiceRefSockFD(conn);
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(fd, &fds);
		struct timeval tv = { 1, 0 };
		if (select(fd + 1, &fds, 0, 0, &tv) > 0)
			DNSServiceProcessResult(conn);
	}
	CHECK(shared_a >= 1 && shared_b >= 1, "results of the shared browses: %d %d", shared_a, shared_b);
	DNSServiceRefDeallocate(a);
	DNSServiceRefDeallocate(b);
	DNSServiceRefDeallocate(conn);
	if (reg)
		DNSServiceRefDeallocate(reg);
}

static volatile int rec_cb_count;
static DNSServiceErrorType rec_cb_err;
static void rec_cb(DNSServiceRef s, DNSRecordRef r, DNSServiceFlags f, DNSServiceErrorType e, void* c)
{
	rec_cb_err = e;
	rec_cb_count++;
}

// DNSServiceRegisterRecord on a shared connection, then UpdateRecord and RemoveRecord
static void test_register_record(void)
{
	DNSServiceRef conn = NULL;
	DNSRecordRef rec = NULL;
	DNSServiceErrorType e = DNSServiceCreateConnection(&conn);
	CHECK(e == 0, "CreateConnection -> %d", e);
	if (e)
		return;
	char name[96];
	snprintf(name, sizeof name, "dnssd-record-%d.local.", (int) getpid());
	e = DNSServiceRegisterRecord(conn, &rec, kDNSServiceFlagsUnique, 0, name, kDNSServiceType_TXT, kDNSServiceClass_IN, 4, "\x03" "a=b", 120, rec_cb, NULL);
	CHECK(e == 0, "RegisterRecord -> %d", e);
	rec_cb_count = 0;
	pump_all(&conn, 1, 10000, &rec_cb_count, 1);
	CHECK(rec_cb_count == 1 && rec_cb_err == 0, "RegisterRecord callback: count %d err %d", rec_cb_count, rec_cb_err);
	e = DNSServiceUpdateRecord(conn, rec, 0, 4, "\x03" "a=c", 120);
	CHECK(e == 0, "UpdateRecord -> %d", e);
	e = DNSServiceRemoveRecord(conn, rec, 0);
	CHECK(e == 0, "RemoveRecord -> %d", e);
	e = DNSServiceRemoveRecord(conn, rec, 0);
	DNSServiceRefDeallocate(conn);
	// a plain DNSServiceRegister ref is not a connection for RegisterRecord
	DNSServiceRef reg = NULL;
	e = DNSServiceRegister(&reg, 0, 0, "dnssd-nonconn", "_dnssdtest._tcp", NULL, NULL, htons(1), 0, NULL, reg_nop, NULL);
	if (!e)
	{
		DNSRecordRef r2 = NULL;
		e = DNSServiceRegisterRecord(reg, &r2, kDNSServiceFlagsUnique, 0, name, kDNSServiceType_TXT, kDNSServiceClass_IN, 4, "\x03" "a=b", 120, rec_cb, NULL);
		CHECK(e == kDNSServiceErr_BadReference, "RegisterRecord on a DNSServiceRegister ref -> %d", e);
		DNSServiceRefDeallocate(reg);
	}
}

static volatile int svc_updates;
static void upd_resolve_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* a, const char* b, uint16_t p,
                           uint16_t l, const unsigned char* x, void* c)
{
	if (l == 4 && memcmp(x, "\x03" "v=2", 4) == 0)
		svc_updates++;
}

// UpdateRecord with a NULL record updates the TXT record of the service: a resolve sees the change
static void test_update_txt(void)
{
	DNSServiceRef reg = NULL, rs = NULL;
	char name[64];
	snprintf(name, sizeof name, "dnssd-txt-%d", (int) getpid());
	DNSServiceErrorType e = DNSServiceRegister(&reg, 0, 0, name, "_dnssdtest._tcp", NULL, NULL, htons(1), 4, "\x03" "v=1", reg_nop, NULL);
	CHECK(e == 0, "Register -> %d", e);
	e = DNSServiceResolve(&rs, 0, 0, name, "_dnssdtest._tcp", "local.", upd_resolve_cb, NULL);
	CHECK(e == 0, "Resolve -> %d", e);
	usleep(1500000);
	e = DNSServiceUpdateRecord(reg, NULL, 0, 4, "\x03" "v=2", 120);
	CHECK(e == 0, "UpdateRecord(TXT) -> %d", e);
	DNSServiceRef both[2] = { reg, rs };
	pump_all(both, 2, 15000, &svc_updates, 1);
	CHECK(svc_updates >= 1, "the resolve did not see the new TXT record");
	DNSServiceRefDeallocate(rs);
	DNSServiceRefDeallocate(reg);
}

static volatile int enum_browse_local, enum_reg_local;
static void enum_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* d, void* c)
{
	if (e == 0 && (f & kDNSServiceFlagsAdd) && strcmp(d, "local.") == 0)
	{
		if (c)
			enum_reg_local++;
		else
			enum_browse_local++;
	}
}

// DNSServiceEnumerateDomains: "local." is always a browse and a registration domain
static void test_enumerate_domains(void)
{
	DNSServiceRef b = NULL, r = NULL;
	DNSServiceErrorType e = DNSServiceEnumerateDomains(&b, kDNSServiceFlagsBrowseDomains, 0, enum_cb, NULL);
	CHECK(e == 0, "EnumerateDomains browse -> %d", e);
	e = DNSServiceEnumerateDomains(&r, kDNSServiceFlagsRegistrationDomains, 0, enum_cb, (void*) 1);
	CHECK(e == 0, "EnumerateDomains registration -> %d", e);
	DNSServiceRef both[2] = { b, r };
	long end = now_ms() + 10000;
	while ((!enum_browse_local || !enum_reg_local) && now_ms() < end)
	{
		fd_set fds;
		FD_ZERO(&fds);
		int mx = 0;
		for (int i = 0; i < 2; i++)
		{
			int fd = DNSServiceRefSockFD(both[i]);
			FD_SET(fd, &fds);
			if (fd > mx)
				mx = fd;
		}
		struct timeval tv = { 1, 0 };
		if (select(mx + 1, &fds, 0, 0, &tv) > 0)
		{
			for (int i = 0; i < 2; i++)
			{
				if (FD_ISSET(DNSServiceRefSockFD(both[i]), &fds))
					DNSServiceProcessResult(both[i]);
			}
		}
	}
	CHECK(enum_browse_local >= 1, "no local. browse domain");
	CHECK(enum_reg_local >= 1, "no local. registration domain");
	DNSServiceRefDeallocate(b);
	DNSServiceRefDeallocate(r);
}

static volatile int addr4, addr6, addr_other, addr_loop_if;
static void ai_cb(DNSServiceRef s, DNSServiceFlags f, uint32_t i, DNSServiceErrorType e, const char* h, const struct sockaddr* a, uint32_t t, void* c)
{
	if (e || !(f & kDNSServiceFlagsAdd) || !a)
	{
		addr_other++;
		return;
	}
	if (a->sa_family == AF_INET)
	{
		addr4++;
		if (i == kDNSServiceInterfaceIndexLocalOnly)
			addr_loop_if++;
	}
	else if (a->sa_family == AF_INET6)
		addr6++;
	else
		addr_other++;
}

// names that are not multicast DNS names go to the system's resolver
static void test_getaddrinfo_unicast(void)
{
	DNSServiceRef r = NULL;
	DNSServiceErrorType e = DNSServiceGetAddrInfo(&r, 0, 0, kDNSServiceProtocol_IPv4, "localhost", ai_cb, NULL);
	CHECK(e == 0, "GetAddrInfo localhost -> %d", e);
	long end = now_ms() + 10000;
	while (!addr4 && now_ms() < end)
	{
		fd_set fds;
		int fd = DNSServiceRefSockFD(r);
		FD_ZERO(&fds);
		FD_SET(fd, &fds);
		struct timeval tv = { 1, 0 };
		if (select(fd + 1, &fds, 0, 0, &tv) > 0)
			DNSServiceProcessResult(r);
	}
	CHECK(addr4 >= 1, "no IPv4 address for localhost");
	CHECK(addr6 == 0, "IPv6 address delivered for an IPv4-only request");
	CHECK(addr_loop_if >= 1, "loopback address not on the local-only interface");
	DNSServiceRefDeallocate(r);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	test_bad_parameters();
	test_quirk_browse_unknown_flags_badparam();
	test_register_parameters();
	test_name_conflict();
	test_dealloc_in_callback();
	test_kqueue_readiness();
	test_shared_connection();
	test_register_record();
	test_update_txt();
	test_enumerate_domains();
	test_getaddrinfo_unicast();
	if (failures)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
