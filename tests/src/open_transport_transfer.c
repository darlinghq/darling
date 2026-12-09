// Copyright (C) 2026 Lubos Dolezel
//
// Open Transport data transfer under flow control, and providers closed while they are in use: a blocking OTSnd of
// several megabytes, nonblocking sends that report kOTFlowErr until T_GODATA, an endpoint closed from its own
// notifier, and an endpoint closed while another thread is blocked in OTRcv.
// Documented Open Transport contract (Open Transport Reference); macOS 10.14.4 only has stubs of these calls, so
// the test prints SKIP when it does not find the whole API.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <dlfcn.h>
#include <pthread.h>
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP open_transport_transfer (32-bit only)\n");
	return 0;
}
#else
static OTClientContextPtr g_ctx;

static int listenSocket(int* portOut)
{
	int fd = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind(fd, (struct sockaddr*) &sa, sizeof(sa));
	listen(fd, 5);
	socklen_t l = sizeof(sa);
	getsockname(fd, (struct sockaddr*) &sa, &l);
	*portOut = ntohs(sa.sin_port);
	return fd;
}

enum { BLOCKING = 1, ASYNC = 2 };

static EndpointRef connected(int port, int mode)
{
	OSStatus err;
	EndpointRef ep = OTOpenEndpointInContext(OTCreateConfiguration("tcp"), 0, NULL, &err, g_ctx);
	if (ep && (mode & BLOCKING))
		OTSetBlocking(ep);
	if (ep && (mode & ASYNC))
		OTSetAsynchronous(ep);
	CHECK(ep && OTBind(ep, NULL, NULL) == kOTNoError);
	InetAddress dst;
	OTInitInetAddress(&dst, (InetPort) port, 0x7f000001);
	TCall snd;
	memset(&snd, 0, sizeof(snd));
	snd.addr.len = sizeof(dst);
	snd.addr.buf = (UInt8*) &dst;
	OSStatus e = OTConnect(ep, &snd, NULL);
	if (e == kOTNoDataErr)
	{
		for (int i = 0; i < 300 && OTLook(ep) != T_CONNECT; i++)
			usleep(10000);
		e = OTRcvConnect(ep, NULL);
	}
	CHECK(e == kOTNoError);
	return ep;
}

// expect is moved by the main thread while the sink runs, so the sink looks at it again whenever the connection is quiet
typedef struct { int fd; volatile size_t expect; size_t got; unsigned sum; int delayMs; } Sink;
static void* sinkThread(void* a)
{
	Sink* s = a;
	int c = accept(s->fd, NULL, NULL);
	if (s->delayMs)
		usleep(s->delayMs * 1000);
	char buf[65536];
	struct pollfd pfd = { c, POLLIN, 0 };
	while (s->got < s->expect)
	{
		// A plain blocking read would sleep forever when the data stops exactly where the main thread is about to
		// lower expect to: a fast reader that has already consumed everything never looks at expect again.
		int ready = poll(&pfd, 1, 50);
		if (ready == 0)
			continue;
		if (ready < 0)
			break;
		ssize_t n = read(c, buf, sizeof(buf));
		if (n <= 0)
			break;
		for (ssize_t i = 0; i < n; i++)
			s->sum += (unsigned char) buf[i];
		s->got += n;
	}
	close(c);
	return NULL;
}

static volatile int g_godata, g_disc, g_ordrel;
static void notifier(void* ctx, OTEventCode code, OTResult result, void* cookie)
{
	(void) result;
	(void) cookie;
	if (code == T_GODATA)
		g_godata++;
	else if (code == T_ORDREL)
	{
		g_ordrel++;
		// closing from inside the notifier is allowed
		OTCloseProvider(ctx);
	}
}

static void* closer(void* arg)
{
	usleep(200000);
	OTCloseProvider(arg);
	return NULL;
}

int main(void)
{
	alarm(90);
	setbuf(stdout, NULL);
	signal(SIGPIPE, SIG_IGN);
	if (dlsym(RTLD_DEFAULT, "OTLIFOStealList") == NULL)
	{
		printf("SKIP open_transport_transfer (this system has only stubs of Open Transport)\n");
		return 0;
	}
	CHECK(InitOpenTransportInContext(kInitOTForApplicationMask, &g_ctx) == kOTNoError);

	// blocking send of 8 MB to a reader that starts late
	{
		int port;
		Sink sink = { listenSocket(&port), 8 << 20, 0, 0, 300 };
		pthread_t th;
		pthread_create(&th, NULL, sinkThread, &sink);
		EndpointRef ep = connected(port, BLOCKING);
		size_t total = 8 << 20;
		unsigned char* data = malloc(total);
		unsigned want = 0;
		for (size_t i = 0; i < total; i++)
		{
			data[i] = (unsigned char) (i * 7 + 3);
			want += data[i];
		}
		size_t off = 0;
		while (off < total)
		{
			OTResult n = OTSnd(ep, data + off, total - off, 0);
			if (n <= 0)
			{
				CHECK(n > 0);
				break;
			}
			off += n;
		}
		CHECK(off == total);
		CHECK(OTSndOrderlyDisconnect(ep) == kOTNoError);
		pthread_join(th, NULL);
		CHECK(sink.got == total && sink.sum == want);
		close(sink.fd);
		CHECK(OTCloseProvider(ep) == kOTNoError);
		free(data);
	}

	// nonblocking sends: kOTFlowErr when the buffers are full, then T_GODATA once the reader drains
	{
		int port;
		Sink sink = { listenSocket(&port), 64 << 20, 0, 0, 800 };
		pthread_t th;
		pthread_create(&th, NULL, sinkThread, &sink);
		EndpointRef ep = connected(port, 0);
		CHECK(OTInstallNotifier(ep, notifier, ep) == kOTNoError);
		static char chunk[65536];
		memset(chunk, 0x42, sizeof(chunk));
		size_t sent = 0;
		OTResult n;
		int flow = 0;
		for (int i = 0; i < 2000; i++)
		{
			n = OTSnd(ep, chunk, sizeof(chunk), 0);
			if (n == kOTFlowErr)
			{
				flow = 1;
				break;
			}
			CHECK(n > 0);
			sent += n;
		}
		CHECK(flow);
		for (int i = 0; i < 300 && g_godata == 0; i++)
			usleep(10000);
		CHECK(g_godata >= 1);
		// the rest of the data is sent after T_GODATA
		n = OTSnd(ep, chunk, sizeof(chunk), 0);
		CHECK(n > 0 || n == kOTFlowErr);
		OTRemoveNotifier(ep);
		// the reader has drained all of it by now (it is much faster than this thread on a fast core), and
		// then it has to notice the new expect without any more data arriving
		usleep(300000);
		sink.expect = sent;
		pthread_join(th, NULL);
		close(sink.fd);
		CHECK(OTSndDisconnect(ep, NULL) == kOTNoError);
		CHECK(OTCloseProvider(ep) == kOTNoError);
	}

	// closing from the notifier on T_ORDREL
	{
		int port;
		int lfd = listenSocket(&port);
		EndpointRef ep = connected(port, ASYNC);
		CHECK(OTInstallNotifier(ep, notifier, ep) == kOTNoError);
		int c = accept(lfd, NULL, NULL);
		g_ordrel = 0;
		shutdown(c, SHUT_WR);
		for (int i = 0; i < 300 && g_ordrel == 0; i++)
			usleep(10000);
		CHECK(g_ordrel == 1);
		usleep(50000);
		CHECK(OTGetEndpointState(ep) < 0 && OTLook(ep) == kOTBadReferenceErr);
		close(c);
		close(lfd);
	}

	// closing the endpoint while another thread is blocked in OTRcv
	{
		int port;
		int lfd = listenSocket(&port);
		EndpointRef ep = connected(port, BLOCKING);
		int c = accept(lfd, NULL, NULL);
		pthread_t ct;
		pthread_create(&ct, NULL, closer, ep);
		char buf[8];
		OTFlags fl;
		OTResult n = OTRcv(ep, buf, sizeof(buf), &fl);
		CHECK(n == kOTBadReferenceErr);
		pthread_join(ct, NULL);
		CHECK(OTLook(ep) == kOTBadReferenceErr);
		close(c);
		close(lfd);
	}

	// many short connections, opened and closed in a loop
	for (int round = 0; round < 40; round++)
	{
		int port;
		int lfd = listenSocket(&port);
		EndpointRef ep = connected(port, round & 1 ? ASYNC : BLOCKING);
		int c = accept(lfd, NULL, NULL);
		CHECK(OTSnd(ep, "x", 1, 0) == 1);
		char b;
		CHECK(read(c, &b, 1) == 1 && b == 'x');
		if (round % 3 == 0)
			OTSndDisconnect(ep, NULL);
		CHECK(OTCloseProvider(ep) == kOTNoError);
		close(c);
		close(lfd);
	}
	CloseOpenTransportInContext(g_ctx);
	printf(g_failures ? "FAILED %d checks\n" : "PASS open_transport_transfer\n", g_failures);
	return g_failures != 0;
}
#endif
