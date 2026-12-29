/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Open Transport engine: provider registry, the thread that watches sockets,
// delivers notifications and runs tasks, and the blocking-call machinery.

#include "OTInternal.h"
#include <CarbonCore/MixedModeCallable.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/tcp.h>
#include <mach/mach_time.h>

#if !defined(__LP64__)

pthread_mutex_t gOTLock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t gOTCond = PTHREAD_COND_INITIALIZER;
int gOTInitCount;

static OTProv* gProviders;
static int gWakePipe[2] = { -1, -1 };
static pthread_once_t gEngineOnce = PTHREAD_ONCE_INIT;

typedef struct OTNotification {
	struct OTNotification* next;
	OTProv* prov;
	OTEventCode code;
	OTResult result;
	void* cookie;
} OTNotification;

static OTNotification* gNotifyHead;
static OTNotification* gNotifyTail;

typedef struct OTEngineJob {
	struct OTEngineJob* next;
	void (*fn)(void*);
	void* arg;
	uint64_t due;
} OTEngineJob;

static OTEngineJob* gJobs;

static uint64_t nowNanos(void)
{
	static mach_timebase_info_data_t tb;
	if (tb.denom == 0)
		mach_timebase_info(&tb);
	return mach_absolute_time() * tb.numer / tb.denom;
}

OSStatus OTErrnoToError(int err)
{
	switch (err)
	{
		case 0: return kOTNoError;
		case ENOMEM: return kOTOutOfMemoryErr;
		case EADDRINUSE: return kOTAddressBusyErr;
		case EADDRNOTAVAIL: return kOTBadAddressErr;
		case EACCES: case EPERM: return kEACCESErr;
		case EAFNOSUPPORT: case EPROTONOSUPPORT: return kEPROTONOSUPPORTErr;
		case ECONNREFUSED: return kECONNREFUSEDErr;
		case ECONNRESET: return kECONNRESETErr;
		case ECONNABORTED: return kECONNABORTEDErr;
		case ETIMEDOUT: return kETIMEDOUTErr;
		case ENETUNREACH: return kENETUNREACHErr;
		case ENETDOWN: return kENETDOWNErr;
		case EHOSTUNREACH: return kEHOSTUNREACHErr;
		case EHOSTDOWN: return kEHOSTDOWNErr;
		case ENOTCONN: return kENOTCONNErr;
		case EISCONN: return kEISCONNErr;
		case EPIPE: return kEPIPEErr;
		case EMSGSIZE: return kEMSGSIZEErr;
		case EINVAL: return kEINVALErr;
		case EBADF: return kEBADFErr;
		case ENOBUFS: return kENOBUFSErr;
		case EINTR: return kEINTRErr;
		case EAGAIN: return kEAGAINErr;
		case EINPROGRESS: return kEINPROGRESSErr;
		case EALREADY: return kEALREADYErr;
		case EDESTADDRREQ: return kEDESTADDRREQErr;
		case ENOPROTOOPT: return kENOPROTOOPTErr;
		case EOPNOTSUPP: return kEOPNOTSUPPErr;
		case ENETRESET: return kENETRESETErr;
		case EMFILE: case ENFILE: return kENOMEMErr;
		default: return kEIOErr;
	}
}

void OTSockaddrToInet(const struct sockaddr_in* sa, InetAddress* ia)
{
	memset(ia, 0, sizeof(*ia));
	ia->fAddressType = AF_INET;
	ia->fPort = ntohs(sa->sin_port);
	ia->fHost = ntohl(sa->sin_addr.s_addr);
}

void OTInetToSockaddr(const InetAddress* ia, struct sockaddr_in* sa)
{
	memset(sa, 0, sizeof(*sa));
	sa->sin_len = sizeof(*sa);
	sa->sin_family = AF_INET;
	sa->sin_port = htons(ia->fPort);
	sa->sin_addr.s_addr = htonl(ia->fHost);
}

OTProv* OTFindProvider(void* ref)
{
	for (OTProv* p = gProviders; p; p = p->next)
		if (p == ref && p->magic == OT_PROV_MAGIC && !p->closing)
			return p;
	return NULL;
}

int OTProviderValid(void* ref)
{
	pthread_mutex_lock(&gOTLock);
	int ok = OTFindProvider(ref) != NULL;
	pthread_mutex_unlock(&gOTLock);
	return ok;
}

OTProv* OTNewProvider(int kind)
{
	OTProv* p = calloc(1, sizeof(OTProv));
	if (!p)
		return NULL;
	p->magic = OT_PROV_MAGIC;
	p->kind = kind;
	p->fd = -1;
	p->nextSeq = 1;
	p->cancelled = 0;
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&p->nlock, &attr);
	pthread_mutexattr_destroy(&attr);
	return p;
}

void OTRegisterProvider(OTProv* p)
{
	p->next = gProviders;
	gProviders = p;
}

void OTUnregisterProvider(OTProv* p)
{
	for (OTProv** l = &gProviders; *l; l = &(*l)->next)
	{
		if (*l == p)
		{
			*l = p->next;
			break;
		}
	}
}

void OTWakeEngine(void)
{
	if (gWakePipe[1] >= 0)
	{
		char c = 1;
		(void) !write(gWakePipe[1], &c, 1);
	}
}

// gOTLock held
void OTPostEvent(OTProv* p, OTEventCode code, OTResult result, void* cookie)
{
	if (!p->notify || p->closing)
		return;
	OTNotification* n = malloc(sizeof(OTNotification));
	if (!n)
		return;
	n->next = NULL;
	n->prov = p;
	n->code = code;
	n->result = result;
	n->cookie = cookie;
	p->busy++;
	if (gNotifyTail)
		gNotifyTail->next = n;
	else
		gNotifyHead = n;
	gNotifyTail = n;
	OTWakeEngine();
}

OSStatus OTAsyncResultLater(OTProv* p, OTEventCode code, OTResult result, void* cookie)
{
	OTPostEvent(p, code, result, cookie);
	return kOTNoError;
}

void OTScheduleOnEngine(void (*fn)(void*), void* arg, uint64_t delayNanos)
{
	OTStartEngine();
	OTEngineJob* j = malloc(sizeof(OTEngineJob));
	if (!j)
		return;
	j->fn = fn;
	j->arg = arg;
	j->due = nowNanos() + delayNanos;
	pthread_mutex_lock(&gOTLock);
	OTEngineJob** l = &gJobs;
	while (*l && (*l)->due <= j->due)
		l = &(*l)->next;
	j->next = *l;
	*l = j;
	pthread_mutex_unlock(&gOTLock);
	OTWakeEngine();
}

static void freeProvider(OTProv* p)
{
	OTPending* q = p->pend;
	while (q)
	{
		OTPending* n = q->next;
		if (q->fd >= 0)
			close(q->fd);
		free(q);
		q = n;
	}
	pthread_mutex_destroy(&p->nlock);
	free(p->rest);
	p->magic = 0;
	free(p);
}

// Calls the notifier of p with gOTLock released.
void OTCallNotifier(OTProv* p, OTEventCode code, OTResult result, void* cookie)
{
	OTNotifyUPP proc = p->notify;
	void* ctx = p->nctx;
	if (!proc)
		return;
	pthread_mutex_unlock(&gOTLock);
	pthread_mutex_lock(&p->nlock);
	p->nthread = pthread_self();
	p->ndepth++;
	// the notifier of a program that runs PEF code may be a routine descriptor, which is not a function (MixedModeCallable.h)
	if (p->notify)
		_MixedModeCallableProc(p->notify)(p->nctx, code, result, cookie);
	else
		(void) ctx;
	p->ndepth--;
	pthread_mutex_unlock(&p->nlock);
	pthread_mutex_lock(&gOTLock);
}

// Drops the notifications queued for p; gOTLock held.
void OTPurgeNotifications(OTProv* p)
{
	OTNotification** l = &gNotifyHead;
	OTNotification* prev = NULL;
	while (*l)
	{
		OTNotification* n = *l;
		if (n->prov == p)
		{
			*l = n->next;
			if (gNotifyTail == n)
				gNotifyTail = prev;
			free(n);
			p->busy--;
		}
		else
		{
			prev = n;
			l = &n->next;
		}
	}
}

// Closes the provider: no notification runs after this returns, unless the caller is in the notifier.
OSStatus OTCloseProviderLocked(OTProv* p)
{
	p->closing = 1;
	p->notify = NULL;
	OTUnregisterProvider(p);
	if (p->fd >= 0)
	{
		close(p->fd);
		p->fd = -1;
	}
	OTPurgeNotifications(p);
	pthread_cond_broadcast(&gOTCond);
	if (p->ndepth > 0 && pthread_equal(p->nthread, pthread_self()))
	{
		// closed from inside its own notifier: the running notification holds a reference and the
		// dispatcher frees the provider when the notifier returns
		return kOTNoError;
	}
	p->waiter = 1;
	while (p->busy > 0)
	{
		OTWakeEngine();
		pthread_cond_wait(&gOTCond, &gOTLock);
	}
	freeProvider(p);
	return kOTNoError;
}

static void dispatchNotifications(void)
{
	while (gNotifyHead)
	{
		OTNotification* n = gNotifyHead;
		gNotifyHead = n->next;
		if (!gNotifyHead)
			gNotifyTail = NULL;
		OTProv* p = n->prov;
		OTEventCode code = n->code;
		OTResult result = n->result;
		void* cookie = n->cookie;
		free(n);
		if (!p->closing)
			OTCallNotifier(p, code, result, cookie);
		// the reference of the queue entry
		p->busy--;
		if (p->closing && p->busy == 0 && !p->waiter)
			freeProvider(p);
		pthread_cond_broadcast(&gOTCond);
	}
}

static void runJobs(void)
{
	for (;;)
	{
		OTEngineJob* j = gJobs;
		if (!j || j->due > nowNanos())
			return;
		gJobs = j->next;
		void (*fn)(void*) = j->fn;
		void* arg = j->arg;
		free(j);
		pthread_mutex_unlock(&gOTLock);
		fn(arg);
		pthread_mutex_lock(&gOTLock);
	}
}

static int bytesAvailable(int fd)
{
	int n = 0;
	if (ioctl(fd, FIONREAD, &n) < 0)
		return 0;
	return n;
}

// Marks a connection as failed; gOTLock held.
void OTSetDisconnect(OTProv* p, int err)
{
	if (p->discPending)
		return;
	p->discPending = 1;
	p->discReason = err;
	// the cookie is the connect request that was rejected, or NULL for a connection that was torn down
	OTPostEvent(p, T_DISCONNECT, 0, p->state == T_OUTCON ? p->connectCookie : NULL);
}

static void handleEndpoint(OTProv* p, short revents)
{
	if (p->proto == OT_PROTO_TCP)
	{
		if (p->listening)
		{
			if (revents & POLLIN)
			{
				for (;;)
				{
					int pending = 0;
					for (OTPending* q = p->pend; q; q = q->next)
						pending++;
					if (pending >= (int) p->qlen)
						break;
					struct sockaddr_in sa;
					socklen_t sl = sizeof(sa);
					int fd = accept(p->fd, (struct sockaddr*) &sa, &sl);
					if (fd < 0)
						break;
					fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
					int one = 1;
					setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
					OTPending* q = calloc(1, sizeof(OTPending));
					if (!q)
					{
						close(fd);
						break;
					}
					q->fd = fd;
					q->peer = sa;
					q->seq = p->nextSeq++;
					OTPending** l = &p->pend;
					while (*l)
						l = &(*l)->next;
					*l = q;
					OTPostEvent(p, T_LISTEN, 0, NULL);
				}
			}
		}
		else if (p->connecting)
		{
			if (revents & (POLLOUT | POLLERR | POLLHUP))
			{
				int err = 0;
				socklen_t el = sizeof(err);
				getsockopt(p->fd, SOL_SOCKET, SO_ERROR, &err, &el);
				if (err == 0 && !(revents & POLLERR))
				{
					p->connectDone = 1;
					p->connecting = 0;
					OTPostEvent(p, T_CONNECT, 0, p->connectCookie);
				}
				else
				{
					p->connecting = 0;
					OTSetDisconnect(p, err ? err : ECONNREFUSED);
				}
			}
		}
		else if (p->state == T_DATAXFER || p->state == T_OUTREL)
		{
			if (p->flowBlocked && (revents & POLLOUT))
			{
				p->flowBlocked = 0;
				OTPostEvent(p, T_GODATA, 0, NULL);
			}
			if (p->armedData && (revents & (POLLIN | POLLHUP | POLLERR)) && !p->eofSeen && !p->discPending)
			{
				char c;
				ssize_t n = recv(p->fd, &c, 1, MSG_PEEK | MSG_DONTWAIT);
				if (n > 0)
				{
					p->armedData = 0;
					OTPostEvent(p, T_DATA, 0, NULL);
				}
				else if (n == 0)
				{
					p->eofSeen = 1;
					p->ordrelPending = 1;
					OTPostEvent(p, T_ORDREL, 0, NULL);
				}
				else if (errno != EAGAIN && errno != EINTR)
				{
					OTSetDisconnect(p, errno);
				}
			}
		}
	}
	else if (p->proto == OT_PROTO_UDP && p->state == T_IDLE && p->bound)
	{
		if (p->armedData && (revents & POLLIN))
		{
			p->armedData = 0;
			OTPostEvent(p, T_DATA, 0, NULL);
		}
	}
	pthread_cond_broadcast(&gOTCond);
}

static short interest(OTProv* p)
{
	if (p->kind != OT_KIND_ENDPOINT || p->fd < 0 || p->closing)
		return 0;
	if (p->proto == OT_PROTO_TCP)
	{
		if (p->listening)
			return POLLIN;
		if (p->connecting)
			return POLLOUT;
		if (p->state == T_DATAXFER || p->state == T_OUTREL)
		{
			short ev = 0;
			if (p->armedData && !p->eofSeen && !p->discPending)
				ev |= POLLIN;
			if (p->flowBlocked)
				ev |= POLLOUT;
			return ev;
		}
	}
	else if (p->proto == OT_PROTO_UDP && p->state == T_IDLE && p->bound && p->armedData)
		return POLLIN;
	return 0;
}

static void* engineMain(void* arg)
{
	(void) arg;
	pthread_mutex_lock(&gOTLock);
	for (;;)
	{
		runJobs();
		dispatchNotifications();
		if (gNotifyHead)
			continue;
		int count = 0;
		for (OTProv* p = gProviders; p; p = p->next)
			count++;
		struct pollfd* fds = malloc(sizeof(struct pollfd) * (count + 1));
		OTProv** owners = malloc(sizeof(OTProv*) * (count + 1));
		int n = 0;
		fds[n].fd = gWakePipe[0];
		fds[n].events = POLLIN;
		owners[n] = NULL;
		n++;
		for (OTProv* p = gProviders; p; p = p->next)
		{
			short ev = interest(p);
			if (ev)
			{
				fds[n].fd = p->fd;
				fds[n].events = ev;
				owners[n] = p;
				p->busy++;
				n++;
			}
		}
		int timeout = -1;
		if (gJobs)
		{
			uint64_t now = nowNanos();
			timeout = gJobs->due <= now ? 0 : (int) ((gJobs->due - now + 999999) / 1000000);
		}
		pthread_mutex_unlock(&gOTLock);
		int r = poll(fds, n, timeout);
		pthread_mutex_lock(&gOTLock);
		if (r > 0 && (fds[0].revents & POLLIN))
		{
			char buf[64];
			while (read(gWakePipe[0], buf, sizeof(buf)) > 0)
				;
		}
		for (int i = 1; i < n; i++)
		{
			OTProv* p = owners[i];
			if (r > 0 && fds[i].revents && !p->closing && p->fd == fds[i].fd)
				handleEndpoint(p, fds[i].revents);
			p->busy--;
			if (p->closing && p->busy == 0 && !p->waiter)
				freeProvider(p);
			else if (p->closing)
				pthread_cond_broadcast(&gOTCond);
		}
		free(fds);
		free(owners);
	}
	return NULL;
}

static void startEngine(void)
{
	if (pipe(gWakePipe) < 0)
		return;
	for (int i = 0; i < 2; i++)
		fcntl(gWakePipe[i], F_SETFL, fcntl(gWakePipe[i], F_GETFL) | O_NONBLOCK);
	pthread_t th;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	pthread_create(&th, &attr, engineMain, NULL);
	pthread_attr_destroy(&attr);
}

void OTStartEngine(void)
{
	pthread_once(&gEngineOnce, startEngine);
}

// Waits (gOTLock held) until ready(p) is true, the provider is closed, or the wait is cancelled.
// Returns 0 when ready, the cancel status when cancelled, or kOTBadReferenceErr when the provider went away.
OTResult OTWaitFor(OTProv* p, int (*ready)(OTProv*))
{
	p->busy++;
	OTResult res = 0;
	for (;;)
	{
		if (p->closing)
		{
			res = kOTBadReferenceErr;
			break;
		}
		if (ready(p))
			break;
		if (p->cancelled)
		{
			res = p->cancelled;
			p->cancelled = 0;
			break;
		}
		OTWakeEngine();
		struct timespec ts;
		clock_gettime(CLOCK_REALTIME, &ts);
		long slice = p->idleEvents ? 10000000L : 100000000L;
		ts.tv_nsec += slice;
		if (ts.tv_nsec >= 1000000000L)
		{
			ts.tv_sec++;
			ts.tv_nsec -= 1000000000L;
		}
		int rc = pthread_cond_timedwait(&gOTCond, &gOTLock, &ts);
		if (rc == ETIMEDOUT && p->idleEvents && p->notify && !p->closing)
			OTCallNotifier(p, kOTSyncIdleEvent, 0, NULL);
	}
	p->busy--;
	// a closer waits for busy to reach zero and frees the provider
	pthread_cond_broadcast(&gOTCond);
	return res;
}

#endif
