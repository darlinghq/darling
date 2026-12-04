// Copyright (C) 2026 Lubos Dolezel
//
// Open Transport endpoints on TCP and UDP: the XTI state machine, blocking and nonblocking calls, listening and
// accepting, orderly and abortive disconnects, asynchronous completion events and options.
// Expected behaviour is the documented Open Transport contract (Open Transport Reference, XTI). macOS 10.14.4 only has
// stubs of these calls (OTCreateConfiguration returns NULL there), so the test prints SKIP when it does not find
// the whole API. The error-free setup calls were checked against the stubs: vd-upstream/mac-probes/rl1203-ot-client.c.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <dlfcn.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP open_transport_endpoints (32-bit only)\n");
	return 0;
}
#else

static OTClientContextPtr g_ctx;

/* ---- helpers ---- */

static int listenSocket(int type, int* portOut)
{
	int fd = socket(AF_INET, type, 0);
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind(fd, (struct sockaddr*) &sa, sizeof(sa));
	if (type == SOCK_STREAM)
		listen(fd, 5);
	socklen_t l = sizeof(sa);
	getsockname(fd, (struct sockaddr*) &sa, &l);
	*portOut = ntohs(sa.sin_port);
	return fd;
}

static int closedPort(void)
{
	int p;
	int fd = listenSocket(SOCK_STREAM, &p);
	close(fd);
	return p;
}

static void setAddr(InetAddress* a, int port)
{
	OTInitInetAddress(a, (InetPort) port, 0x7f000001);
}

// a new endpoint is synchronous and does not block; BLOCKING makes it block
enum { BLOCKING = 1 };
static TCall* g_lastSnd;

static EndpointRef openEp(const char* path, int mode, TEndpointInfo* info)
{
	OSStatus err = 99;
	EndpointRef ep = OTOpenEndpointInContext(OTCreateConfiguration(path), 0, info, &err, g_ctx);
	CHECK(err == kOTNoError);
	if (ep && (mode & BLOCKING))
		CHECK(OTSetBlocking(ep) == kOTNoError);
	return ep;
}

static OSStatus connectTo(EndpointRef ep, int port)
{
	InetAddress dst;
	setAddr(&dst, port);
	TCall snd, rcv;
	InetAddress back;
	memset(&snd, 0, sizeof(snd));
	memset(&rcv, 0, sizeof(rcv));
	snd.addr.len = sizeof(dst);
	snd.addr.buf = (UInt8*) &dst;
	rcv.addr.maxlen = sizeof(back);
	rcv.addr.buf = (UInt8*) &back;
	g_lastSnd = &snd;
	OSStatus e = OTConnect(ep, &snd, &rcv);
	if (e == kOTNoError)
		CHECK(rcv.addr.len == sizeof(InetAddress) && back.fPort == port && back.fHost == 0x7f000001);
	return e;
}

static int bindAny(EndpointRef ep, int qlen, InetAddress* got)
{
	TBind req, ret;
	memset(&req, 0, sizeof(req));
	memset(&ret, 0, sizeof(ret));
	req.qlen = qlen;
	ret.addr.maxlen = sizeof(*got);
	ret.addr.buf = (UInt8*) got;
	OSStatus e = OTBind(ep, &req, &ret);
	CHECK(e == kOTNoError);
	CHECK(ret.addr.len == sizeof(InetAddress) && got->fAddressType == AF_INET && got->fPort != 0);
	return got->fPort;
}

typedef struct { int fd; const char* send; int delayMs; int shutdownAfter; int readBack; } ServerArg;
static char g_serverGot[64];
static void* serverThread(void* a)
{
	ServerArg* s = a;
	int c = accept(s->fd, NULL, NULL);
	if (c < 0)
		return NULL;
	if (s->delayMs)
		usleep(s->delayMs * 1000);
	if (s->readBack)
	{
		ssize_t n = read(c, g_serverGot, sizeof(g_serverGot) - 1);
		g_serverGot[n > 0 ? n : 0] = 0;
	}
	if (s->send)
		write(c, s->send, strlen(s->send));
	if (s->shutdownAfter)
	{
		usleep(100000);
		shutdown(c, SHUT_WR);
		usleep(300000);
	}
	close(c);
	return NULL;
}

/* ---- notifier recording ---- */

typedef struct { OTEventCode code; OTResult result; void* cookie; int onMainThread; int enteredInside; } Event;
static Event g_events[64];
static int g_eventCount;
static pthread_mutex_t g_evLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_mainThread;
static int g_idleEvents;
static EndpointRef g_notifyEp;

static void notifier(void* ctx, OTEventCode code, OTResult result, void* cookie)
{
	pthread_mutex_lock(&g_evLock);
	if (code == kOTSyncIdleEvent)
		g_idleEvents++;
	else if (g_eventCount < 64)
	{
		Event* e = &g_events[g_eventCount++];
		e->code = code;
		e->result = result;
		e->cookie = cookie;
		e->onMainThread = pthread_equal(pthread_self(), g_mainThread);
		e->enteredInside = g_notifyEp ? OTEnterNotifier(g_notifyEp) : -1;
		(void) ctx;
	}
	pthread_mutex_unlock(&g_evLock);
}

static void* cancelThread(void* arg)
{
	usleep(200000);
	OTCancelSynchronousCalls(arg, kOTCanceledErr);
	return NULL;
}

static int findEvent(OTEventCode code, int from)
{
	int r = -1;
	pthread_mutex_lock(&g_evLock);
	for (int i = from; i < g_eventCount; i++)
		if (g_events[i].code == code)
		{
			r = i;
			break;
		}
	pthread_mutex_unlock(&g_evLock);
	return r;
}

static int waitEvent(OTEventCode code, int from)
{
	for (int i = 0; i < 300; i++)
	{
		int r = findEvent(code, from);
		if (r >= 0)
			return r;
		usleep(10000);
	}
	return -1;
}

int main(void)
{
	alarm(90);
	setbuf(stdout, NULL);
	signal(SIGPIPE, SIG_IGN);
	g_mainThread = pthread_self();
	if (dlsym(RTLD_DEFAULT, "OTLIFOStealList") == NULL)
	{
		printf("SKIP open_transport_endpoints (this system has only stubs of Open Transport)\n");
		return 0;
	}

	// before InitOpenTransport nothing can be opened
	OSStatus err = 0;
	CHECK(OTOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, &err, NULL) == NULL && err == kOTClientNotInittedErr);
	CHECK(InitOpenTransportInContext(kInitOTForApplicationMask, &g_ctx) == kOTNoError);

	// configurations
	CHECK(OTCreateConfiguration(NULL) == kOTInvalidConfigurationPtr);
	CHECK(OTCreateConfiguration("") == kOTInvalidConfigurationPtr);
	OTConfigurationRef cfg = OTCreateConfiguration("tcp");
	CHECK(cfg != NULL && cfg != kOTInvalidConfigurationPtr);
	OTConfigurationRef clone = OTCloneConfiguration(cfg);
	CHECK(clone != NULL && clone != cfg);
	OTDestroyConfiguration(cfg);
	EndpointRef ep = OTOpenEndpointInContext(clone, 0, NULL, &err, g_ctx);
	CHECK(ep != NULL && err == kOTNoError);
	CHECK(OTCloseProvider(ep) == kOTNoError);
	CHECK(OTCloseProvider(ep) == kOTBadReferenceErr);
	CHECK(OTOpenEndpointInContext(OTCreateConfiguration("bogus"), 0, NULL, &err, g_ctx) == NULL && err == kOTBadConfigurationErr);
	CHECK(OTOpenEndpointInContext(OTCreateConfiguration("ddp"), 0, NULL, &err, g_ctx) == NULL && err == kOTBadConfigurationErr);
	CHECK(OTLook((EndpointRef) 0x1234) == kOTBadReferenceErr && OTGetEndpointState((EndpointRef) 0x1234) < 0);

	// ---- TCP client, synchronous and blocking ----
	{
		TEndpointInfo info;
		memset(&info, 0xee, sizeof(info));
		ep = openEp("tcp", 0, &info);
		CHECK(OTIsSynchronous(ep) && OTIsNonBlocking(ep));
		CHECK(OTSetBlocking(ep) == kOTNoError && !OTIsNonBlocking(ep));
		CHECK(info.addr == sizeof(InetAddress) && info.servtype == T_COTS_ORD && info.connect == T_INVALID);
		CHECK(OTIsSynchronous(ep) && !OTIsNonBlocking(ep));
		CHECK(OTGetEndpointState(ep) == T_UNBND);
		CHECK(OTSnd(ep, "x", 1, 0) == kOTOutStateErr);
		CHECK(OTUnbind(ep) == kOTOutStateErr);
		InetAddress mine;
		bindAny(ep, 0, &mine);
		CHECK(OTGetEndpointState(ep) == T_IDLE);
		CHECK(OTBind(ep, NULL, NULL) == kOTOutStateErr);
		TBind bound, peer;
		InetAddress ba, pa;
		memset(&bound, 0, sizeof(bound));
		memset(&peer, 0, sizeof(peer));
		bound.addr.maxlen = sizeof(ba);
		bound.addr.buf = (UInt8*) &ba;
		peer.addr.maxlen = sizeof(pa);
		peer.addr.buf = (UInt8*) &pa;
		CHECK(OTGetProtAddress(ep, &bound, &peer) == kOTNoError && bound.addr.len == sizeof(ba) && ba.fPort == mine.fPort && peer.addr.len == 0);

		int port;
		ServerArg arg = { listenSocket(SOCK_STREAM, &port), "hello", 0, 1, 1 };
		pthread_t th;
		pthread_create(&th, NULL, serverThread, &arg);
		CHECK(connectTo(ep, port) == kOTNoError);
		CHECK(OTGetEndpointState(ep) == T_DATAXFER);
		CHECK(OTGetProtAddress(ep, &bound, &peer) == kOTNoError && peer.addr.len == sizeof(pa) && pa.fPort == port);
		CHECK(OTSnd(ep, "ping", 4, 0) == 4);
		char buf[32];
		OTFlags fl = 0xdead;
		OTResult n = OTRcv(ep, buf, sizeof(buf), &fl);
		CHECK(n == 5 && memcmp(buf, "hello", 5) == 0 && fl == 0);
		// the server then shuts down its sending side: an orderly disconnect request
		n = OTRcv(ep, buf, sizeof(buf), &fl);
		CHECK(n == kOTLookErr);
		CHECK(OTLook(ep) == T_ORDREL);
		CHECK(OTRcvOrderlyDisconnect(ep) == kOTNoError && OTGetEndpointState(ep) == T_INREL);
		CHECK(OTRcvOrderlyDisconnect(ep) == kOTNoReleaseErr);
		CHECK(OTRcv(ep, buf, sizeof(buf), &fl) == kOTOutStateErr);
		CHECK(OTSndOrderlyDisconnect(ep) == kOTNoError && OTGetEndpointState(ep) == T_IDLE);
		pthread_join(th, NULL);
		CHECK(strcmp(g_serverGot, "ping") == 0);
		close(arg.fd);
		// the endpoint is bound again to the same port and can reconnect
		CHECK(OTGetProtAddress(ep, &bound, NULL) == kOTNoError && ba.fPort == mine.fPort);
		CHECK(OTUnbind(ep) == kOTNoError && OTGetEndpointState(ep) == T_UNBND);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}

	// ---- refused connection, bind errors, abortive disconnect ----
	{
		ep = openEp("tcp", BLOCKING, NULL);
		InetAddress mine;
		bindAny(ep, 0, &mine);
		CHECK(connectTo(ep, closedPort()) == kOTLookErr);
		CHECK(OTLook(ep) == T_DISCONNECT);
		TDiscon dis;
		memset(&dis, 0, sizeof(dis));
		CHECK(OTRcvDisconnect(ep, &dis) == kOTNoError && dis.reason == ECONNREFUSED && kECONNREFUSEDErr == -3199 - dis.reason);
		CHECK(OTGetEndpointState(ep) == T_IDLE && OTLook(ep) == 0);
		CHECK(OTRcvDisconnect(ep, &dis) == kOTNoDisconnectErr);
		CHECK(OTSndDisconnect(ep, NULL) == kOTOutStateErr);

		int port;
		ServerArg arg = { listenSocket(SOCK_STREAM, &port), NULL, 0, 0, 0 };
		pthread_t th;
		pthread_create(&th, NULL, serverThread, &arg);
		CHECK(connectTo(ep, port) == kOTNoError);
		CHECK(OTSndDisconnect(ep, NULL) == kOTNoError && OTGetEndpointState(ep) == T_IDLE);
		pthread_join(th, NULL);
		close(arg.fd);
		CHECK(OTCloseProvider(ep) == kOTNoError);

		// an address that is in use
		int busy;
		int bfd = listenSocket(SOCK_STREAM, &busy);
		ep = openEp("tcp", BLOCKING, NULL);
		TBind req;
		InetAddress want;
		memset(&req, 0, sizeof(req));
		setAddr(&want, busy);
		req.addr.len = sizeof(want);
		req.addr.buf = (UInt8*) &want;
		CHECK(OTBind(ep, &req, NULL) == kOTAddressBusyErr && OTGetEndpointState(ep) == T_UNBND);
		want.fAddressType = 77;
		CHECK(OTBind(ep, &req, NULL) == kOTBadAddressErr);
		TBind tiny;
		InetAddress small;
		memset(&tiny, 0, sizeof(tiny));
		tiny.addr.maxlen = 4;
		tiny.addr.buf = (UInt8*) &small;
		CHECK(OTBind(ep, NULL, &tiny) == kOTBufferOverflowErr && OTGetEndpointState(ep) == T_UNBND);
		close(bfd);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}

	// ---- nonblocking client ----
	{
		ep = openEp("tcp", 0, NULL);
		CHECK(OTIsSynchronous(ep) && OTIsNonBlocking(ep));
		InetAddress mine;
		bindAny(ep, 0, &mine);
		int port;
		ServerArg arg = { listenSocket(SOCK_STREAM, &port), "late", 250, 0, 0 };
		pthread_t th;
		pthread_create(&th, NULL, serverThread, &arg);
		OSStatus e = connectTo(ep, port);
		CHECK(e == kOTNoDataErr && OTGetEndpointState(ep) == T_OUTCON);
		int look = 0;
		for (int i = 0; i < 300 && look == 0; i++)
		{
			look = OTLook(ep);
			if (!look)
				usleep(10000);
		}
		CHECK(look == T_CONNECT);
		CHECK(OTRcvConnect(ep, NULL) == kOTNoError && OTGetEndpointState(ep) == T_DATAXFER);
		char buf[16];
		OTFlags fl;
		CHECK(OTRcv(ep, buf, sizeof(buf), &fl) == kOTNoDataErr);
		OTResult n = kOTNoDataErr;
		for (int i = 0; i < 300 && n == kOTNoDataErr; i++)
		{
			n = OTRcv(ep, buf, sizeof(buf), &fl);
			if (n == kOTNoDataErr)
				usleep(10000);
		}
		CHECK(n == 4 && memcmp(buf, "late", 4) == 0);
		OTByteCount pending = 99;
		CHECK(OTCountDataBytes(ep, &pending) == kOTNoDataErr && pending == 0);
		CHECK(OTSetBlocking(ep) == kOTNoError && !OTIsNonBlocking(ep));
		pthread_join(th, NULL);
		// server closed: the peer's close is an orderly disconnect
		n = OTRcv(ep, buf, sizeof(buf), &fl);
		CHECK(n == kOTLookErr && OTLook(ep) == T_ORDREL);
		close(arg.fd);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}

	// ---- listening and accepting ----
	{
		EndpointRef lis = openEp("tcp", BLOCKING, NULL);
		InetAddress lisAddr;
		bindAny(lis, 5, &lisAddr);
		TBind got;
		memset(&got, 0, sizeof(got));
		InetAddress ga;
		got.addr.maxlen = sizeof(ga);
		got.addr.buf = (UInt8*) &ga;
		CHECK(OTGetProtAddress(lis, &got, NULL) == kOTNoError && got.qlen == 5);
		// OTListen without a pending connection in nonblocking mode
		CHECK(OTSetNonBlocking(lis) == kOTNoError && OTIsNonBlocking(lis));
		TCall call;
		InetAddress from;
		memset(&call, 0, sizeof(call));
		call.addr.maxlen = sizeof(from);
		call.addr.buf = (UInt8*) &from;
		CHECK(OTListen(lis, &call) == kOTNoDataErr);
		OTSetBlocking(lis);

		int c1 = socket(AF_INET, SOCK_STREAM, 0);
		struct sockaddr_in sa;
		memset(&sa, 0, sizeof(sa));
		sa.sin_family = AF_INET;
		sa.sin_port = htons(lisAddr.fPort);
		sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		CHECK(connect(c1, (struct sockaddr*) &sa, sizeof(sa)) == 0);
		CHECK(OTListen(lis, &call) == kOTNoError);
		CHECK(call.addr.len == sizeof(InetAddress) && from.fHost == 0x7f000001 && call.sequence != 0);
		CHECK(OTGetEndpointState(lis) == T_INCON);
		EndpointRef worker = openEp("tcp", BLOCKING, NULL);
		InetAddress wa;
		bindAny(worker, 0, &wa);
		CHECK(OTAccept(lis, worker, &call) == kOTNoError);
		CHECK(OTGetEndpointState(worker) == T_DATAXFER && OTGetEndpointState(lis) == T_IDLE);
		CHECK(OTSnd(worker, "welcome", 7, 0) == 7);
		char buf[16];
		CHECK(read(c1, buf, sizeof(buf)) == 7 && memcmp(buf, "welcome", 7) == 0);
		write(c1, "reply", 5);
		OTFlags fl;
		CHECK(OTRcv(worker, buf, sizeof(buf), &fl) == 5);
		close(c1);
		CHECK(OTRcv(worker, buf, sizeof(buf), &fl) == kOTLookErr && OTLook(worker) == T_ORDREL);
		CHECK(OTRcvOrderlyDisconnect(worker) == kOTNoError && OTSndOrderlyDisconnect(worker) == kOTNoError);
		CHECK(OTGetEndpointState(worker) == T_IDLE);

		// rejecting a connection with OTSndDisconnect and a bad sequence
		int c2 = socket(AF_INET, SOCK_STREAM, 0);
		CHECK(connect(c2, (struct sockaddr*) &sa, sizeof(sa)) == 0);
		CHECK(OTListen(lis, &call) == kOTNoError);
		TCall wrong = call;
		wrong.sequence = call.sequence + 100;
		CHECK(OTAccept(lis, worker, &wrong) == kOTBadSequenceErr);
		CHECK(OTSndDisconnect(lis, &call) == kOTNoError && OTGetEndpointState(lis) == T_IDLE);
		CHECK(read(c2, buf, sizeof(buf)) <= 0);
		close(c2);

		// accepting on the listening endpoint itself
		int c3 = socket(AF_INET, SOCK_STREAM, 0);
		CHECK(connect(c3, (struct sockaddr*) &sa, sizeof(sa)) == 0);
		CHECK(OTListen(lis, &call) == kOTNoError);
		CHECK(OTAccept(lis, lis, &call) == kOTNoError && OTGetEndpointState(lis) == T_DATAXFER);
		CHECK(OTSnd(lis, "self", 4, 0) == 4 && read(c3, buf, sizeof(buf)) == 4);
		close(c3);
		CHECK(OTCloseProvider(worker) == kOTNoError && OTCloseProvider(lis) == kOTNoError);
	}

	// ---- UDP ----
	{
		TEndpointInfo info;
		EndpointRef a = openEp("udp", BLOCKING, &info);
		CHECK(info.servtype == T_CLTS && info.tsdu > 1000);
		EndpointRef b = openEp("udp", 0, NULL);
		InetAddress aa, ba;
		bindAny(a, 0, &aa);
		bindAny(b, 0, &ba);
		char payload[] = "datagram";
		InetAddress dest;
		setAddr(&dest, ba.fPort);
		TUnitData out;
		memset(&out, 0, sizeof(out));
		out.addr.len = sizeof(dest);
		out.addr.buf = (UInt8*) &dest;
		out.udata.len = sizeof(payload);
		out.udata.buf = (UInt8*) payload;
		TUnitData in;
		InetAddress src;
		char rbuf[64];
		memset(&in, 0, sizeof(in));
		in.addr.maxlen = sizeof(src);
		in.addr.buf = (UInt8*) &src;
		in.udata.maxlen = sizeof(rbuf);
		in.udata.buf = (UInt8*) rbuf;
		OTFlags fl;
		CHECK(OTRcvUData(b, &in, &fl) == kOTNoDataErr);
		CHECK(OTSndUData(a, &out) == kOTNoError);
		OSStatus e = kOTNoDataErr;
		for (int i = 0; i < 300 && e == kOTNoDataErr; i++)
		{
			e = OTRcvUData(b, &in, &fl);
			if (e == kOTNoDataErr)
				usleep(10000);
		}
		CHECK(e == kOTNoError && in.udata.len == sizeof(payload) && strcmp(rbuf, "datagram") == 0);
		CHECK(in.addr.len == sizeof(InetAddress) && src.fPort == aa.fPort && src.fHost == 0x7f000001);
		CHECK(OTRcvUDErr(a, NULL) == kOTNoUDErrErr);
		CHECK(OTSndUData(a, NULL) == kOTBadDataErr);
		CHECK(OTSnd(a, "x", 1, 0) == kOTNotSupportedErr);
		CHECK(OTConnect(a, NULL, NULL) == kOTNotSupportedErr);
		CHECK(OTCloseProvider(a) == kOTNoError && OTCloseProvider(b) == kOTNoError);
		// TCP endpoints do not do unit data
		ep = openEp("tcp", BLOCKING, NULL);
		CHECK(OTSndUData(ep, &out) == kOTNotSupportedErr);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}

	// ---- asynchronous mode with a notifier ----
	{
		int base = g_eventCount;
		OSStatus st = OTAsyncOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, notifier, (void*) 0x55, g_ctx);
		CHECK(st == kOTNoError);
		int ev = waitEvent(T_OPENCOMPLETE, base);
		CHECK(ev >= 0 && g_events[ev].result == kOTNoError && g_events[ev].cookie != NULL);
		CHECK(ev >= 0 && !g_events[ev].onMainThread);
		ep = ev >= 0 ? g_events[ev].cookie : NULL;
		CHECK(OTIsSynchronous(ep) == false);
		g_notifyEp = ep;
		CHECK(OTEnterNotifier(ep) == true);
		OTLeaveNotifier(ep);

		TBind ret;
		InetAddress ra;
		memset(&ret, 0, sizeof(ret));
		ret.addr.maxlen = sizeof(ra);
		ret.addr.buf = (UInt8*) &ra;
		CHECK(OTBind(ep, NULL, &ret) == kOTNoError);
		int bev = waitEvent(T_BINDCOMPLETE, base);
		CHECK(bev > ev && g_events[bev].result == kOTNoError && g_events[bev].cookie == &ret);
		CHECK(OTGetEndpointState(ep) == T_IDLE);

		int port;
		ServerArg arg = { listenSocket(SOCK_STREAM, &port), "async", 100, 1, 1 };
		pthread_t th;
		pthread_create(&th, NULL, serverThread, &arg);
		CHECK(connectTo(ep, port) == kOTNoDataErr);
		int cev = waitEvent(T_CONNECT, base);
		CHECK(cev > bev && g_events[cev].result == kOTNoError && g_events[cev].cookie == g_lastSnd);
		CHECK(OTRcvConnect(ep, NULL) == kOTNoError && OTGetEndpointState(ep) == T_DATAXFER);
		OTSnd(ep, "ask", 3, 0);
		int dev = waitEvent(T_DATA, base);
		CHECK(dev > cev);
		char buf[32];
		OTFlags fl;
		OTResult n = OTRcv(ep, buf, sizeof(buf), &fl);
		CHECK(n == 5 && memcmp(buf, "async", 5) == 0);
		CHECK(OTRcv(ep, buf, sizeof(buf), &fl) == kOTNoDataErr);
		int oev = waitEvent(T_ORDREL, dev);
		CHECK(oev > dev);
		CHECK(OTRcvOrderlyDisconnect(ep) == kOTNoError);
		CHECK(OTSndOrderlyDisconnect(ep) == kOTNoError);
		pthread_join(th, NULL);
		close(arg.fd);
		CHECK(OTUnbind(ep) == kOTNoError);
		CHECK(waitEvent(T_UNBINDCOMPLETE, oev) > oev);
		// the notifier is entered and left safely, and nothing is delivered after OTRemoveNotifier
		CHECK(g_events[dev].enteredInside == 0);
		g_notifyEp = NULL;
		OTRemoveNotifier(ep);
		int count = g_eventCount;
		OTSetSynchronous(ep);
		OTBind(ep, NULL, NULL);
		usleep(100000);
		CHECK(g_eventCount == count);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}

	// ---- synchronous idle events and cancellation of a blocked call ----
	{
		ep = openEp("tcp", BLOCKING, NULL);
		InetAddress mine;
		bindAny(ep, 0, &mine);
		int port;
		ServerArg arg = { listenSocket(SOCK_STREAM, &port), "slow", 400, 0, 0 };
		pthread_t th;
		pthread_create(&th, NULL, serverThread, &arg);
		CHECK(connectTo(ep, port) == kOTNoError);
		CHECK(OTInstallNotifier(ep, notifier, NULL) == kOTNoError && OTUseSyncIdleEvents(ep, true) == kOTNoError);
		g_idleEvents = 0;
		char buf[16];
		OTFlags fl;
		OTResult n = OTRcv(ep, buf, sizeof(buf), &fl);
		CHECK(n == 4);
		CHECK(g_idleEvents > 0);
		OTUseSyncIdleEvents(ep, false);
		pthread_join(th, NULL);
		close(arg.fd);
		CHECK(OTSndDisconnect(ep, NULL) == kOTNoError);
		CHECK(OTCloseProvider(ep) == kOTNoError);

		ep = openEp("tcp", BLOCKING, NULL);
		bindAny(ep, 0, &mine);
		ServerArg arg2 = { listenSocket(SOCK_STREAM, &port), NULL, 1500, 0, 0 };
		pthread_create(&th, NULL, serverThread, &arg2);
		CHECK(connectTo(ep, port) == kOTNoError);
		// cancel the blocked OTRcv from another thread
		pthread_t ct;
		pthread_create(&ct, NULL, cancelThread, ep);
		OTFlags fl2;
		char buf2[16];
		OTResult n2 = OTRcv(ep, buf2, sizeof(buf2), &fl2);
		CHECK(n2 == kOTCanceledErr);
		pthread_join(ct, NULL);
		pthread_join(th, NULL);
		close(arg2.fd);
		CHECK(OTSndDisconnect(ep, NULL) == kOTNoError);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}
	CloseOpenTransportInContext(g_ctx);
	printf(g_failures ? "FAILED %d checks\n" : "PASS open_transport_endpoints\n", g_failures);
	return g_failures != 0;
}
#endif
