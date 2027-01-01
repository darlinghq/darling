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

// Open Transport endpoints, configurations and providers on BSD sockets.

#include "OTInternal.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/ioctl.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#if !defined(__LP64__)

#define LOCKED(p, ref) \
	pthread_mutex_lock(&gOTLock); \
	OTProv* p = OTFindProvider(ref); \
	if (!p) { pthread_mutex_unlock(&gOTLock); return kOTBadReferenceErr; }

#define EP(p, ref) \
	LOCKED(p, ref) \
	if (p->kind != OT_KIND_ENDPOINT) { pthread_mutex_unlock(&gOTLock); return kOTBadReferenceErr; }

#define RET(p, value) do { OTResult r__ = (value); pthread_mutex_unlock(&gOTLock); return r__; } while (0)

/* ---- Initialisation ---- */

static struct OpaqueOTClientContextPtr* clientContexts;
static struct OpaqueOTClientContextPtr defaultClient;
static unsigned defaultClientCount;

// Called with the engine lock held.
struct OpaqueOTClientContextPtr* OTFindClientContext(OTClientContextPtr clientContext)
{
	if (!clientContext)
		return gOTInitCount ? &defaultClient : NULL;
	for (struct OpaqueOTClientContextPtr* context = clientContexts; context; context = context->next) {
		if (context == clientContext)
			return context;
	}
	return NULL;
}

OSStatus InitOpenTransportInContext(OTInitializationFlags flags, OTClientContextPtr* outContext)
{
	(void) flags;
	struct OpaqueOTClientContextPtr* context = NULL;
	if (outContext) {
		*outContext = NULL;
		context = calloc(1, sizeof(*context));
		if (!context)
			return kOTOutOfMemoryErr;
	}
	pthread_mutex_lock(&gOTLock);
	if (gOTInitCount++ == 0)
		OTRecordInitTime();
	if (context) {
		context->next = clientContexts;
		clientContexts = context;
		*outContext = context;
	} else {
		++defaultClientCount;
	}
	pthread_mutex_unlock(&gOTLock);
	OTStartEngine();
	return kOTNoError;
}

void CloseOpenTransportInContext(OTClientContextPtr cookie)
{
	struct OpaqueOTClientContextPtr* context = NULL;
	pthread_mutex_lock(&gOTLock);
	if (cookie) {
		for (struct OpaqueOTClientContextPtr** link = &clientContexts; *link; link = &(*link)->next) {
			if (*link == cookie) {
				context = *link;
				*link = context->next;
				break;
			}
		}
	} else if (defaultClientCount && --defaultClientCount == 0) {
		defaultClient.notifier = NULL;
	}
	// Every close counts, also one that does not use the cookie of its initialisation.
	if (gOTInitCount > 0)
		gOTInitCount--;
	pthread_mutex_unlock(&gOTLock);
	free(context);
}

OSStatus OTRegisterAsClientInContext(OTClientName name, OTNotifyUPP proc, OTClientContextPtr clientContext)
{
	if (!name || !proc)
		return kOTBadReferenceErr;
	pthread_mutex_lock(&gOTLock);
	struct OpaqueOTClientContextPtr* context = OTFindClientContext(clientContext);
	OSStatus status = context ? kOTNoError : kOTBadReferenceErr;
	if (context) {
		// Darling has no transport hardware changes to notify registered clients about, so the name is not kept.
		context->notifier = proc;
	}
	pthread_mutex_unlock(&gOTLock);
	return status;
}

OSStatus OTUnregisterAsClientInContext(OTClientContextPtr clientContext)
{
	pthread_mutex_lock(&gOTLock);
	struct OpaqueOTClientContextPtr* context = OTFindClientContext(clientContext);
	OSStatus status = context && context->notifier ? kOTNoError : kOTBadReferenceErr;
	if (status == kOTNoError) {
		context->notifier = NULL;
	}
	pthread_mutex_unlock(&gOTLock);
	return status;
}

/* ---- Configurations ---- */

static int tokenIs(const char* tok, const char* name) { return strcmp(tok, name) == 0; }

OTConfigurationRef OTCreateConfiguration(const char* path)
{
	if (path == NULL || *path == 0)
		return kOTInvalidConfigurationPtr;
	struct OTConfiguration* cfg = calloc(1, sizeof(*cfg));
	if (!cfg)
		return kOTNoMemoryConfigurationPtr;
	cfg->magic = OT_CONFIG_MAGIC;
	cfg->kind = 0;
	int hasDNR = 0, hasAT = 0, bad = 0, any = 0;
	char* copy = strdup(path);
	char* save = NULL;
	for (char* tok = strtok_r(copy, ",", &save); tok; tok = strtok_r(NULL, ",", &save))
	{
		while (isspace((unsigned char) *tok))
			tok++;
		char* paren = strchr(tok, '(');
		if (paren)
			*paren = 0;
		size_t l = strlen(tok);
		while (l > 0 && isspace((unsigned char) tok[l - 1]))
			tok[--l] = 0;
		for (char* c = tok; *c; c++)
			*c = tolower((unsigned char) *c);
		if (!*tok)
			continue;
		any = 1;
		if (tokenIs(tok, "tcp"))
			cfg->proto = OT_PROTO_TCP;
		else if (tokenIs(tok, "udp"))
			cfg->proto = OT_PROTO_UDP;
		else if (tokenIs(tok, "ip") || tokenIs(tok, "tilisten") || tokenIs(tok, "rawip") || tokenIs(tok, "tcpip") || tokenIs(tok, "ipcp"))
		{
			if (tokenIs(tok, "rawip"))
				bad = 1;
		}
		else if (tokenIs(tok, "dnr"))
			hasDNR = 1;
		else if (tokenIs(tok, "ddp") || tokenIs(tok, "adsp") || tokenIs(tok, "atp") || tokenIs(tok, "nbp") || tokenIs(tok, "asp") || tokenIs(tok, "pap") || tokenIs(tok, "zip") || tokenIs(tok, "aarp"))
			hasAT = 1;
		else
			bad = 1;
	}
	free(copy);
	if (!any)
	{
		free(cfg);
		return kOTInvalidConfigurationPtr;
	}
	if (hasAT)
		cfg->kind = OT_KIND_ATALK;
	else if (cfg->proto)
		cfg->kind = OT_KIND_ENDPOINT;
	else if (hasDNR)
	{
		// the domain name resolver is a mapper; internet services are opened with kDefaultInternetServicesPath
		cfg->kind = OT_KIND_MAPPER;
		cfg->dnr = 1;
	}
	else
		cfg->kind = OT_KIND_MAPPER;
	if (bad)
		cfg->kind = -1; // opening fails with kOTBadConfigurationErr
	return cfg;
}

OTConfigurationRef OTCloneConfiguration(OTConfigurationRef config)
{
	if (config == kDefaultInternetServicesPath || config == kDefaultAppleTalkServicesPath)
		return config;
	if (config == NULL || config == kOTInvalidConfigurationPtr || config->magic != OT_CONFIG_MAGIC)
		return kOTInvalidConfigurationPtr;
	struct OTConfiguration* c = malloc(sizeof(*c));
	if (!c)
		return kOTNoMemoryConfigurationPtr;
	*c = *config;
	return c;
}

void OTDestroyConfiguration(OTConfigurationRef config)
{
	if (config == NULL || config == kOTInvalidConfigurationPtr || config == kDefaultInternetServicesPath || config == kDefaultAppleTalkServicesPath)
		return;
	if (config->magic == OT_CONFIG_MAGIC)
	{
		config->magic = 0;
		free(config);
	}
}

/* ---- Opening providers ---- */

static void setupSocket(OTProv* p)
{
	fcntl(p->fd, F_SETFL, fcntl(p->fd, F_GETFL) | O_NONBLOCK);
	int one = 1;
	setsockopt(p->fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
}

// Takes ownership of the configuration. Returns the new, registered provider.
OSStatus OTOpenProvider(OTConfigurationRef cfg, OTOpenFlags oflag, int kindWanted, OTProv** out)
{
	*out = NULL;
	int kind, proto = 0, dnr = 0;
	pthread_mutex_lock(&gOTLock);
	int inited = gOTInitCount > 0;
	pthread_mutex_unlock(&gOTLock);
	if (!inited)
	{
		OTDestroyConfiguration(cfg);
		return kOTClientNotInittedErr;
	}
	if (cfg == kDefaultInternetServicesPath)
		kind = (kindWanted == OT_KIND_INET || kindWanted == OT_KIND_ATALK) ? kindWanted : 0;
	else if (cfg == NULL)
		return kOTOutOfMemoryErr;
	else if (cfg == kOTInvalidConfigurationPtr || cfg->magic != OT_CONFIG_MAGIC)
		return kOTBadConfigurationErr;
	else
	{
		kind = cfg->kind;
		proto = cfg->proto;
		dnr = cfg->dnr;
		OTDestroyConfiguration(cfg);
	}
	if (kind != kindWanted || kind <= 0)
		return kOTBadConfigurationErr;
	if (kind == OT_KIND_ATALK || (kind == OT_KIND_MAPPER && !dnr))
		return kOTBadConfigurationErr; // no AppleTalk stack, so no NBP mapper either
	OTProv* p = OTNewProvider(kind);
	if (!p)
		return kOTOutOfMemoryErr;
	p->proto = proto;
	// the open flags are reserved; a new provider is synchronous and does not block
	(void) oflag;
	p->async = 0;
	p->nonblock = 1;
	if (kind == OT_KIND_ENDPOINT)
	{
		p->fd = socket(AF_INET, proto == OT_PROTO_TCP ? SOCK_STREAM : SOCK_DGRAM, 0);
		if (p->fd < 0)
		{
			OSStatus e = OTErrnoToError(errno);
			free(p);
			return e;
		}
		setupSocket(p);
		p->state = T_UNBND;
	}
	pthread_mutex_lock(&gOTLock);
	OTRegisterProvider(p);
	pthread_mutex_unlock(&gOTLock);
	*out = p;
	return kOTNoError;
}

void OTFillEndpointInfo(OTProv* p, TEndpointInfo* info)
{
	memset(info, 0, sizeof(*info));
	info->addr = sizeof(InetAddress);
	info->options = T_INFINITE;
	info->connect = T_INVALID;
	info->discon = T_INVALID;
	info->flags = T_XPG4_1 | T_CAN_RESOLVE_ADDR;
	if (p->proto == OT_PROTO_TCP)
	{
		info->tsdu = 0;
		info->etsdu = 1;
		info->servtype = T_COTS_ORD;
	}
	else
	{
		info->tsdu = 65507;
		info->etsdu = T_INVALID;
		info->servtype = T_CLTS;
	}
}

EndpointRef OTOpenEndpointInContext(OTConfigurationRef config, OTOpenFlags oflag, TEndpointInfo* info, OSStatus* err, OTClientContextPtr clientContext)
{
	(void) clientContext;
	OTProv* p;
	OSStatus e = OTOpenProvider(config, oflag, OT_KIND_ENDPOINT, &p);
	if (err)
		*err = e;
	if (e != kOTNoError)
		return NULL;
	if (info)
		OTFillEndpointInfo(p, info);
	return p;
}

typedef struct OTAsyncOpen {
	OTConfigurationRef config;
	OTOpenFlags oflag;
	TEndpointInfo* info;
	OTNotifyUPP upp;
	void* ctx;
	int kind;
} OTAsyncOpen;

static void asyncOpenRun(void* arg)
{
	OTAsyncOpen* a = arg;
	OTProv* p = NULL;
	OSStatus e = OTOpenProvider(a->config, a->oflag, a->kind, &p);
	if (e == kOTNoError)
	{
		if (a->info && a->kind == OT_KIND_ENDPOINT)
			OTFillEndpointInfo(p, a->info);
		p->async = 1;
		pthread_mutex_lock(&gOTLock);
		p->notify = a->upp;
		p->nctx = a->ctx;
		OTPostEvent(p, T_OPENCOMPLETE, 0, p);
		pthread_mutex_unlock(&gOTLock);
		OTWakeEngine();
	}
	else
	{
		// there is no provider to carry the notification: call the notifier directly
		a->upp(a->ctx, T_OPENCOMPLETE, e, NULL);
	}
	free(a);
}

OSStatus OTAsyncOpenAny(OTConfigurationRef config, OTOpenFlags oflag, TEndpointInfo* info, OTNotifyUPP upp, void* contextPtr, int kind)
{
	if (!upp)
		return kOTBadReferenceErr;
	OTAsyncOpen* a = malloc(sizeof(*a));
	if (!a)
		return kOTOutOfMemoryErr;
	a->config = config;
	a->oflag = oflag;
	a->info = info;
	a->upp = upp;
	a->ctx = contextPtr;
	a->kind = kind;
	OTScheduleOnEngine(asyncOpenRun, a, 0);
	return kOTNoError;
}

OSStatus OTAsyncOpenEndpointInContext(OTConfigurationRef config, OTOpenFlags oflag, TEndpointInfo* info, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return OTAsyncOpenAny(config, oflag, info, upp, contextPtr, OT_KIND_ENDPOINT);
}

OSStatus OTAsyncOpenMapperInContext(OTConfigurationRef config, OTOpenFlags oflag, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return OTAsyncOpenAny(config, oflag, NULL, upp, contextPtr, OT_KIND_MAPPER);
}

MapperRef OTOpenMapperInContext(OTConfigurationRef config, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext)
{
	(void) clientContext;
	OTProv* p;
	OSStatus e = OTOpenProvider(config, oflag, OT_KIND_MAPPER, &p);
	if (err)
		*err = e;
	return e == kOTNoError ? p : NULL;
}

/* ---- Generic provider calls ---- */

OSStatus OTCloseProvider(ProviderRef ref)
{
	LOCKED(p, ref)
	OTCloseProviderLocked(p);
	pthread_mutex_unlock(&gOTLock);
	return kOTNoError;
}

OSStatus OTSetAsynchronous(ProviderRef ref) { LOCKED(p, ref) p->async = 1; RET(p, kOTNoError); }
OSStatus OTSetSynchronous(ProviderRef ref) { LOCKED(p, ref) p->async = 0; RET(p, kOTNoError); }
OSStatus OTSetBlocking(ProviderRef ref) { LOCKED(p, ref) p->nonblock = 0; RET(p, kOTNoError); }
OSStatus OTSetNonBlocking(ProviderRef ref) { LOCKED(p, ref) p->nonblock = 1; RET(p, kOTNoError); }

Boolean OTIsSynchronous(ProviderRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	Boolean r = p ? !p->async : false;
	pthread_mutex_unlock(&gOTLock);
	return r;
}

Boolean OTIsBlocking(ProviderRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	Boolean r = p ? !p->nonblock : false;
	pthread_mutex_unlock(&gOTLock);
	return r;
}

OSStatus OTUseSyncIdleEvents(ProviderRef ref, Boolean useEvents)
{
	LOCKED(p, ref)
	p->idleEvents = useEvents;
	RET(p, kOTNoError);
}

OSStatus OTAckSends(ProviderRef ref) { LOCKED(p, ref) p->ackSends = 1; RET(p, kOTNoError); }
OSStatus OTDontAckSends(ProviderRef ref) { LOCKED(p, ref) p->ackSends = 0; RET(p, kOTNoError); }

Boolean OTIsAckingSends(ProviderRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	Boolean r = p ? p->ackSends : false;
	pthread_mutex_unlock(&gOTLock);
	return r;
}

OSStatus OTCancelSynchronousCalls(ProviderRef ref, OSStatus err)
{
	LOCKED(p, ref)
	p->cancelled = err ? err : kOTCanceledErr;
	pthread_cond_broadcast(&gOTCond);
	RET(p, kOTNoError);
}

SInt32 OTIoctl(ProviderRef ref, UInt32 cmd, void* data)
{
	(void) cmd;
	(void) data;
	LOCKED(p, ref)
	RET(p, kOTNotSupportedErr);
}

OSStatus OTInstallNotifier(ProviderRef ref, OTNotifyUPP proc, void* contextPtr)
{
	LOCKED(p, ref)
	p->notify = proc;
	p->nctx = contextPtr;
	OTWakeEngine();
	RET(p, kOTNoError);
}

void OTRemoveNotifier(ProviderRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (p)
	{
		p->notify = NULL;
		OTPurgeNotifications(p);
		// a notifier running on another thread has to finish first
		p->busy++;
		while (p->ndepth > 0 && !pthread_equal(p->nthread, pthread_self()))
			pthread_cond_wait(&gOTCond, &gOTLock);
		p->busy--;
	}
	pthread_mutex_unlock(&gOTLock);
}

Boolean OTEnterNotifier(ProviderRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (!p)
	{
		pthread_mutex_unlock(&gOTLock);
		return false;
	}
	if (p->ndepth > 0 && pthread_equal(p->nthread, pthread_self()))
	{
		pthread_mutex_unlock(&gOTLock);
		return false;
	}
	pthread_mutex_unlock(&gOTLock);
	pthread_mutex_lock(&p->nlock);
	p->nthread = pthread_self();
	p->ndepth++;
	return true;
}

void OTLeaveNotifier(ProviderRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (!p || p->ndepth == 0 || !pthread_equal(p->nthread, pthread_self()))
	{
		pthread_mutex_unlock(&gOTLock);
		return;
	}
	p->ndepth--;
	pthread_mutex_unlock(&gOTLock);
	pthread_mutex_unlock(&p->nlock);
}

/* ---- Endpoint helpers ---- */

static OSStatus putInetAddr(TNetbuf* nb, const struct sockaddr_in* sa)
{
	if (!nb)
		return kOTNoError;
	if (!nb->buf || nb->maxlen < sizeof(InetAddress))
		return kOTBufferOverflowErr;
	OTSockaddrToInet(sa, (InetAddress*) nb->buf);
	nb->len = sizeof(InetAddress);
	return kOTNoError;
}

// Re-creates the socket after a connection ended; the local address is kept.
static void recycleSocket(OTProv* p, int keepBound)
{
	close(p->fd);
	p->fd = socket(AF_INET, p->proto == OT_PROTO_TCP ? SOCK_STREAM : SOCK_DGRAM, 0);
	if (p->fd >= 0)
	{
		setupSocket(p);
		if (keepBound && p->bound)
		{
			int one = 1;
			setsockopt(p->fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
			if (bind(p->fd, (struct sockaddr*) &p->local, sizeof(p->local)) < 0)
				p->bound = 0;
		}
	}
	p->connecting = p->connectDone = 0;
	p->eofSeen = p->ordrelPending = p->discPending = 0;
	p->flowBlocked = 0;
	p->restLen = p->restAt = 0;
	p->armedData = 1;
	p->listening = 0;
	memset(&p->peer, 0, sizeof(p->peer));
	OTWakeEngine();
}

static void freePending(OTProv* p)
{
	while (p->pend)
	{
		OTPending* q = p->pend;
		p->pend = q->next;
		if (q->fd >= 0)
			close(q->fd);
		free(q);
	}
}

static int countPending(OTProv* p, int listenedOnly)
{
	int n = 0;
	for (OTPending* q = p->pend; q; q = q->next)
		if (!listenedOnly || q->listened)
			n++;
	return n;
}

static int isBlocking(OTProv* p) { return !p->nonblock && !p->async; }

/* ---- Endpoint information and state ---- */

OSStatus OTGetEndpointInfo(EndpointRef ref, TEndpointInfo* info)
{
	EP(p, ref)
	if (info)
		OTFillEndpointInfo(p, info);
	if (p->async)
		OTPostEvent(p, T_GETINFOCOMPLETE, kOTNoError, info);
	RET(p, kOTNoError);
}

OTResult OTGetEndpointState(EndpointRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	OTResult r = (p && p->kind == OT_KIND_ENDPOINT) ? p->state : kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	return r;
}

OTResult OTLook(EndpointRef ref)
{
	EP(p, ref)
	OTResult ev = 0;
	if (p->discPending)
		ev = T_DISCONNECT;
	else if (countPending(p, 0) - countPending(p, 1) > 0)
		ev = T_LISTEN;
	else if (p->state == T_OUTCON && p->connectDone)
		ev = T_CONNECT;
	else if (p->proto == OT_PROTO_TCP && (p->state == T_DATAXFER || p->state == T_OUTREL) && p->fd >= 0)
	{
		int n = 0;
		ioctl(p->fd, FIONREAD, &n);
		if (n > 0)
			ev = T_DATA;
		else if (p->ordrelPending)
			ev = T_ORDREL;
		else
		{
			char c;
			ssize_t r = recv(p->fd, &c, 1, MSG_PEEK | MSG_DONTWAIT);
			if (r == 0)
			{
				p->eofSeen = p->ordrelPending = 1;
				ev = T_ORDREL;
			}
		}
	}
	else if (p->proto == OT_PROTO_UDP && p->state == T_IDLE && p->fd >= 0)
	{
		int n = 0;
		ioctl(p->fd, FIONREAD, &n);
		if (n > 0 || p->restAt < p->restLen)
			ev = T_DATA;
	}
	RET(p, ev);
}

OTResult OTCountDataBytes(EndpointRef ref, OTByteCount* countPtr)
{
	EP(p, ref)
	int n = 0;
	if (p->restAt < p->restLen)
		n = (int) (p->restLen - p->restAt);
	else if (p->fd >= 0)
		ioctl(p->fd, FIONREAD, &n);
	if (countPtr)
		*countPtr = n;
	RET(p, n > 0 ? kOTNoError : kOTNoDataErr);
}

/* ---- Bind and unbind ---- */

OSStatus OTBind(EndpointRef ref, TBind* reqAddr, TBind* retAddr)
{
	EP(p, ref)
	if (p->state != T_UNBND)
		RET(p, kOTOutStateErr);
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_len = sizeof(sa);
	sa.sin_family = AF_INET;
	OTQLen qlen = 0;
	if (reqAddr)
	{
		qlen = reqAddr->qlen;
		if (reqAddr->addr.len > 0)
		{
			if (!reqAddr->addr.buf || reqAddr->addr.len < sizeof(InetAddress) - 8 || ((InetAddress*) reqAddr->addr.buf)->fAddressType != AF_INET)
				RET(p, kOTBadAddressErr);
			OTInetToSockaddr((InetAddress*) reqAddr->addr.buf, &sa);
		}
	}
	if (qlen > 0 && p->proto != OT_PROTO_TCP)
		qlen = 0;
	OSStatus e = kOTNoError;
	if (bind(p->fd, (struct sockaddr*) &sa, sizeof(sa)) < 0)
		e = OTErrnoToError(errno);
	else if (qlen > 0 && listen(p->fd, qlen > SOMAXCONN ? SOMAXCONN : (int) qlen) < 0)
		e = OTErrnoToError(errno);
	if (e == kOTNoError)
	{
		socklen_t sl = sizeof(p->local);
		getsockname(p->fd, (struct sockaddr*) &p->local, &sl);
		if (retAddr)
		{
			e = putInetAddr(&retAddr->addr, &p->local);
			retAddr->qlen = qlen;
		}
		if (e != kOTNoError)
		{
			recycleSocket(p, 0);
		}
		else
		{
			p->bound = 1;
			p->listening = qlen > 0;
			p->qlen = qlen;
			p->state = T_IDLE;
			p->armedData = 1;
		}
	}
	else
	{
		// a failed bind leaves the socket unusable on some systems
		recycleSocket(p, 0);
	}
	OTWakeEngine();
	if (p->async)
	{
		OTPostEvent(p, T_BINDCOMPLETE, e, retAddr);
		RET(p, kOTNoError);
	}
	RET(p, e);
}

OSStatus OTUnbind(EndpointRef ref)
{
	EP(p, ref)
	if (p->state != T_IDLE)
		RET(p, kOTOutStateErr);
	// pending connection requests or datagrams must be read first
	if (countPending(p, 0) > 0)
		RET(p, kOTLookErr);
	if (p->proto == OT_PROTO_UDP)
	{
		int waiting = 0;
		ioctl(p->fd, FIONREAD, &waiting);
		if (waiting > 0 || p->restAt < p->restLen)
			RET(p, kOTLookErr);
	}
	freePending(p);
	p->bound = 0;
	p->qlen = 0;
	recycleSocket(p, 0);
	p->state = T_UNBND;
	if (p->async)
	{
		OTPostEvent(p, T_UNBINDCOMPLETE, 0, NULL);
		RET(p, kOTNoError);
	}
	RET(p, kOTNoError);
}

OSStatus OTGetProtAddress(EndpointRef ref, TBind* boundAddr, TBind* peerAddr)
{
	EP(p, ref)
	OSStatus e = kOTNoError;
	if (boundAddr)
	{
		boundAddr->qlen = p->qlen;
		if (p->bound)
		{
			struct sockaddr_in sa;
			socklen_t sl = sizeof(sa);
			if (getsockname(p->fd, (struct sockaddr*) &sa, &sl) == 0)
				e = putInetAddr(&boundAddr->addr, &sa);
		}
		else
			boundAddr->addr.len = 0;
	}
	if (peerAddr && e == kOTNoError)
	{
		peerAddr->qlen = 0;
		if (p->state == T_DATAXFER || p->state == T_OUTREL || p->state == T_INREL)
		{
			struct sockaddr_in sa;
			socklen_t sl = sizeof(sa);
			if (getpeername(p->fd, (struct sockaddr*) &sa, &sl) == 0)
				e = putInetAddr(&peerAddr->addr, &sa);
			else
				peerAddr->addr.len = 0;
		}
		else
			peerAddr->addr.len = 0;
	}
	if (p->async)
	{
		OTPostEvent(p, T_GETPROTADDRCOMPLETE, e, peerAddr ? (void*) peerAddr : (void*) boundAddr);
		RET(p, kOTNoError);
	}
	RET(p, e);
}

OSStatus OTResolveAddress(EndpointRef ref, TBind* reqAddr, TBind* retAddr, OTTimeout timeout)
{
	(void) timeout;
	EP(p, ref)
	OSStatus e = kOTBadAddressErr;
	if (reqAddr && reqAddr->addr.buf && retAddr)
	{
		struct sockaddr_in sa;
		pthread_mutex_unlock(&gOTLock);
		e = OTAddressToSockaddr(&reqAddr->addr, &sa);
		pthread_mutex_lock(&gOTLock);
		if (e == kOTNoError)
			e = putInetAddr(&retAddr->addr, &sa);
	}
	if (p->async)
	{
		OTPostEvent(p, T_RESOLVEADDRCOMPLETE, e, retAddr);
		RET(p, kOTNoError);
	}
	RET(p, e);
}

/* ---- Connections ---- */

// Reads an InetAddress or DNSAddress into a socket address, resolving names.
OSStatus OTAddressToSockaddr(const TNetbuf* nb, struct sockaddr_in* sa)
{
	if (!nb || !nb->buf || nb->len < 4)
		return kOTBadAddressErr;
	OTAddressType type = *(OTAddressType*) nb->buf;
	if (type == AF_INET)
	{
		if (nb->len < 8)
			return kOTBadAddressErr;
		OTInetToSockaddr((InetAddress*) nb->buf, sa);
		return kOTNoError;
	}
	if (type == AF_DNS)
	{
		char name[256 + 8];
		size_t l = nb->len - sizeof(OTAddressType);
		if (l > 255)
			l = 255;
		memcpy(name, nb->buf + sizeof(OTAddressType), l);
		name[l] = 0;
		unsigned port = 0;
		char* colon = strrchr(name, ':');
		if (colon)
		{
			port = (unsigned) strtoul(colon + 1, NULL, 10);
			*colon = 0;
		}
		struct in_addr addr[1];
		int count = 0;
		if (OTResolveName(name, addr, 1, &count, NULL, 0) != kOTNoError || count < 1)
			return kOTBadNameErr;
		memset(sa, 0, sizeof(*sa));
		sa->sin_len = sizeof(*sa);
		sa->sin_family = AF_INET;
		sa->sin_port = htons(port);
		sa->sin_addr = addr[0];
		return kOTNoError;
	}
	return kOTBadAddressErr;
}

static int connectReady(OTProv* p) { return p->connectDone || p->discPending; }

static OSStatus finishConnect(OTProv* p, TCall* call)
{
	struct sockaddr_in sa;
	socklen_t sl = sizeof(sa);
	if (getpeername(p->fd, (struct sockaddr*) &sa, &sl) < 0)
		sa = p->peer;
	OSStatus e = kOTNoError;
	if (call)
	{
		call->opt.len = 0;
		call->udata.len = 0;
		call->sequence = 0;
		if (call->addr.buf)
			e = putInetAddr(&call->addr, &sa);
	}
	p->peer = sa;
	p->connectDone = 0;
	p->state = T_DATAXFER;
	p->armedData = 1;
	OTWakeEngine();
	return e;
}

OSStatus OTConnect(EndpointRef ref, TCall* sndCall, TCall* rcvCall)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_TCP)
		RET(p, kOTNotSupportedErr);
	if (p->state != T_IDLE)
		RET(p, kOTOutStateErr);
	if (!sndCall)
		RET(p, kOTBadAddressErr);
	struct sockaddr_in sa;
	pthread_mutex_unlock(&gOTLock);
	OSStatus e = OTAddressToSockaddr(&sndCall->addr, &sa);
	pthread_mutex_lock(&gOTLock);
	p = OTFindProvider(ref);
	if (!p)
		RET(p, kOTBadReferenceErr);
	if (e != kOTNoError)
		RET(p, e);
	if (p->state != T_IDLE)
		RET(p, kOTOutStateErr);
	p->peer = sa;
	p->state = T_OUTCON;
	p->discPending = 0;
	p->connectDone = 0;
	p->connectCookie = sndCall;
	int rc = connect(p->fd, (struct sockaddr*) &sa, sizeof(sa));
	if (rc == 0)
	{
		p->connectDone = 1;
		OTPostEvent(p, T_CONNECT, 0, p->connectCookie);
	}
	else if (errno == EINPROGRESS)
		p->connecting = 1;
	else
		OTSetDisconnect(p, errno);
	OTWakeEngine();
	if (isBlocking(p))
	{
		OTResult w = OTWaitFor(p, connectReady);
		if (w != 0)
			RET(p, w);
		if (p->discPending)
			RET(p, kOTLookErr);
		RET(p, finishConnect(p, rcvCall));
	}
	RET(p, kOTNoDataErr);
}

OSStatus OTRcvConnect(EndpointRef ref, TCall* call)
{
	EP(p, ref)
	if (p->state != T_OUTCON)
		RET(p, kOTOutStateErr);
	if (!connectReady(p) && isBlocking(p))
	{
		OTResult w = OTWaitFor(p, connectReady);
		if (w != 0)
			RET(p, w);
	}
	if (p->discPending)
		RET(p, kOTLookErr);
	if (!p->connectDone)
		RET(p, kOTNoDataErr);
	RET(p, finishConnect(p, call));
}

static OTPending* firstUnlistened(OTProv* p)
{
	for (OTPending* q = p->pend; q; q = q->next)
		if (!q->listened)
			return q;
	return NULL;
}

static int listenReady(OTProv* p) { return firstUnlistened(p) != NULL; }

OSStatus OTListen(EndpointRef ref, TCall* call)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_TCP || !p->listening)
		RET(p, p->state == T_IDLE || p->state == T_INCON ? kOTBadQLenErr : kOTOutStateErr);
	if (p->state != T_IDLE && p->state != T_INCON)
		RET(p, kOTOutStateErr);
	if (!listenReady(p) && isBlocking(p))
	{
		OTResult w = OTWaitFor(p, listenReady);
		if (w != 0)
			RET(p, w);
	}
	OTPending* q = firstUnlistened(p);
	if (!q)
		RET(p, kOTNoDataErr);
	if (call)
	{
		if (call->addr.buf)
		{
			OSStatus e = putInetAddr(&call->addr, &q->peer);
			if (e != kOTNoError)
				RET(p, e);
		}
		call->opt.len = 0;
		call->udata.len = 0;
		call->sequence = q->seq;
	}
	q->listened = 1;
	p->state = T_INCON;
	RET(p, kOTNoError);
}

static OTPending* findPending(OTProv* p, OTSequence seq)
{
	for (OTPending* q = p->pend; q; q = q->next)
		if (q->listened && q->seq == seq)
			return q;
	return NULL;
}

static void removePending(OTProv* p, OTPending* q)
{
	for (OTPending** l = &p->pend; *l; l = &(*l)->next)
	{
		if (*l == q)
		{
			*l = q->next;
			break;
		}
	}
}

OSStatus OTAccept(EndpointRef listener, EndpointRef worker, TCall* call)
{
	EP(l, listener)
	OTProv* w = OTFindProvider(worker);
	if (!w || w->kind != OT_KIND_ENDPOINT)
		RET(l, kOTBadReferenceErr);
	if (l->state != T_INCON)
		RET(l, kOTOutStateErr);
	if (w->proto != l->proto)
		RET(l, kOTProviderMismatchErr);
	OTPending* q = call ? findPending(l, call->sequence) : NULL;
	if (!q)
		RET(l, kOTBadSequenceErr);
	if (w == l)
	{
		if (countPending(l, 0) > 1)
			RET(l, kOTIndOutErr);
	}
	else if ((w->state != T_IDLE && w->state != T_UNBND) || w->listening)
		RET(l, kOTOutStateErr);
	removePending(l, q);
	close(w->fd);
	w->fd = q->fd;
	w->peer = q->peer;
	socklen_t sl = sizeof(w->local);
	getsockname(w->fd, (struct sockaddr*) &w->local, &sl);
	free(q);
	w->listening = 0;
	w->connecting = w->connectDone = 0;
	w->eofSeen = w->ordrelPending = w->discPending = 0;
	w->flowBlocked = 0;
	w->bound = 1;
	w->state = T_DATAXFER;
	w->armedData = 1;
	if (w == l)
		l->qlen = 0;
	else
		l->state = countPending(l, 1) > 0 ? T_INCON : T_IDLE;
	if (l->async)
		OTPostEvent(l, T_ACCEPTCOMPLETE, 0, l);
	OTPostEvent(w, T_PASSCON, 0, w);
	OTWakeEngine();
	RET(l, kOTNoError);
}

OSStatus OTSndDisconnect(EndpointRef ref, TCall* call)
{
	EP(p, ref)
	switch (p->state)
	{
		case T_INCON:
		{
			OTPending* q = call ? findPending(p, call->sequence) : NULL;
			if (!q)
				RET(p, kOTBadSequenceErr);
			removePending(p, q);
			close(q->fd);
			free(q);
			p->state = countPending(p, 1) > 0 ? T_INCON : T_IDLE;
			break;
		}
		case T_OUTCON:
		case T_DATAXFER:
		case T_OUTREL:
		case T_INREL:
		{
			struct linger lg = { 1, 0 };
			setsockopt(p->fd, SOL_SOCKET, SO_LINGER, &lg, sizeof(lg));
			recycleSocket(p, 1);
			p->state = T_IDLE;
			break;
		}
		default:
			RET(p, kOTOutStateErr);
	}
	OTWakeEngine();
	if (p->async)
		OTPostEvent(p, T_DISCONNECTCOMPLETE, 0, call);
	RET(p, kOTNoError);
}

OSStatus OTSndOrderlyDisconnect(EndpointRef ref)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_TCP)
		RET(p, kOTNotSupportedErr);
	if (p->discPending)
		RET(p, kOTLookErr);
	if (p->state == T_DATAXFER)
	{
		shutdown(p->fd, SHUT_WR);
		p->state = T_OUTREL;
	}
	else if (p->state == T_INREL)
	{
		shutdown(p->fd, SHUT_WR);
		recycleSocket(p, 1);
		p->state = T_IDLE;
	}
	else
		RET(p, kOTOutStateErr);
	OTWakeEngine();
	RET(p, kOTNoError);
}

OSStatus OTRcvDisconnect(EndpointRef ref, TDiscon* discon)
{
	EP(p, ref)
	if (!p->discPending)
		RET(p, kOTNoDisconnectErr);
	if (discon)
	{
		discon->reason = p->discReason; // a positive error code: kXXXErr is -3199 minus it
		discon->udata.len = 0;
		discon->sequence = 0;
	}
	recycleSocket(p, 1);
	p->state = T_IDLE;
	OTWakeEngine();
	RET(p, kOTNoError);
}

OSStatus OTRcvOrderlyDisconnect(EndpointRef ref)
{
	EP(p, ref)
	if (!p->ordrelPending)
		RET(p, kOTNoReleaseErr);
	p->ordrelPending = 0;
	if (p->state == T_DATAXFER)
		p->state = T_INREL;
	else if (p->state == T_OUTREL)
	{
		recycleSocket(p, 1);
		p->state = T_IDLE;
	}
	else
		RET(p, kOTOutStateErr);
	OTWakeEngine();
	RET(p, kOTNoError);
}

/* ---- Data transfer ---- */

static int sendReady(OTProv* p) { return !p->flowBlocked || p->discPending; }

OTResult OTSnd(EndpointRef ref, void* buf, OTByteCount nbytes, OTFlags flags)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_TCP)
		RET(p, kOTNotSupportedErr);
	if (p->state != T_DATAXFER && p->state != T_INREL)
		RET(p, kOTOutStateErr);
	if (p->discPending)
		RET(p, kOTLookErr);
	if (nbytes == 0)
		RET(p, 0);
	if (!buf)
		RET(p, kOTBadDataErr);
	OTByteCount sent = 0;
	while (sent < nbytes)
	{
		ssize_t n = send(p->fd, (char*) buf + sent, nbytes - sent, (flags & T_EXPEDITED) ? MSG_OOB : 0);
		if (n > 0)
		{
			sent += n;
			continue;
		}
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS))
		{
			p->flowBlocked = 1;
			OTWakeEngine();
			if (p->nonblock || p->async)
				break;
			OTResult w = OTWaitFor(p, sendReady);
			if (w != 0)
				RET(p, sent ? (OTResult) sent : w);
			if (p->discPending)
				break;
			continue;
		}
		if (n < 0 && errno == EINTR)
			continue;
		OTSetDisconnect(p, n < 0 ? errno : ECONNRESET);
		break;
	}
	if (sent == 0)
		RET(p, p->discPending ? kOTLookErr : kOTFlowErr);
	RET(p, (OTResult) sent);
}

static int recvReady(OTProv* p)
{
	if (p->discPending || p->closing)
		return 1;
	char c;
	ssize_t n = recv(p->fd, &c, 1, MSG_PEEK | MSG_DONTWAIT);
	return n > 0 || n == 0 || (errno != EAGAIN && errno != EINTR);
}

OTResult OTRcv(EndpointRef ref, void* buf, OTByteCount nbytes, OTFlags* flags)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_TCP)
		RET(p, kOTNotSupportedErr);
	if (p->state != T_DATAXFER && p->state != T_OUTREL)
		RET(p, kOTOutStateErr);
	if (flags)
		*flags = 0;
	for (;;)
	{
		if (p->discPending)
			RET(p, kOTLookErr);
		if (p->ordrelPending && p->eofSeen)
			RET(p, kOTLookErr);
		if (nbytes == 0)
			RET(p, 0);
		ssize_t n = recv(p->fd, buf, nbytes, 0);
		if (n > 0)
			RET(p, (OTResult) n);
		if (n == 0)
		{
			p->eofSeen = p->ordrelPending = 1;
			OTPostEvent(p, T_ORDREL, 0, NULL);
			RET(p, kOTLookErr);
		}
		if (errno == EINTR)
			continue;
		if (errno != EAGAIN && errno != EWOULDBLOCK)
		{
			OTSetDisconnect(p, errno);
			RET(p, kOTLookErr);
		}
		p->armedData = 1;
		OTWakeEngine();
		if (p->nonblock || p->async)
			RET(p, kOTNoDataErr);
		OTResult w = OTWaitFor(p, recvReady);
		if (w != 0)
			RET(p, w);
	}
}

OSStatus OTSndUData(EndpointRef ref, TUnitData* udata)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_UDP)
		RET(p, kOTNotSupportedErr);
	if (p->state != T_IDLE)
		RET(p, kOTOutStateErr);
	if (!udata)
		RET(p, kOTBadDataErr);
	struct sockaddr_in sa;
	pthread_mutex_unlock(&gOTLock);
	OSStatus e = OTAddressToSockaddr(&udata->addr, &sa);
	pthread_mutex_lock(&gOTLock);
	p = OTFindProvider(ref);
	if (!p)
		RET(p, kOTBadReferenceErr);
	if (e != kOTNoError)
		RET(p, e);
	if (udata->udata.len > 0 && !udata->udata.buf)
		RET(p, kOTBadDataErr);
	ssize_t n = sendto(p->fd, udata->udata.buf, udata->udata.len, 0, (struct sockaddr*) &sa, sizeof(sa));
	if (n < 0)
	{
		if (errno == EMSGSIZE)
			RET(p, kOTBadDataErr);
		if (errno == EAGAIN || errno == ENOBUFS)
			RET(p, kOTFlowErr);
		RET(p, OTErrnoToError(errno));
	}
	RET(p, kOTNoError);
}

// No datagram is longer than this.
#define DATAGRAM_MAX 65536

// Gives the reader the next part of a datagram that did not fit at once. Only the first part carries the address.
static void readRest(OTProv* p, TUnitData* udata, OTFlags* flags)
{
	size_t n = p->restLen - p->restAt;
	if (n > udata->udata.maxlen)
		n = udata->udata.maxlen;
	if (n > 0)
		memcpy(udata->udata.buf, p->rest + p->restAt, n);
	p->restAt += n;
	udata->udata.len = (OTByteCount) n;
	udata->addr.len = 0;
	udata->opt.len = 0;
	if (flags && p->restAt < p->restLen)
		*flags = T_MORE;
}

static int udpReady(OTProv* p)
{
	if (p->closing)
		return 1;
	char c;
	struct sockaddr_in sa;
	socklen_t sl = sizeof(sa);
	return recvfrom(p->fd, &c, 1, MSG_PEEK | MSG_DONTWAIT, (struct sockaddr*) &sa, &sl) >= 0 || (errno != EAGAIN && errno != EINTR);
}

OSStatus OTRcvUData(EndpointRef ref, TUnitData* udata, OTFlags* flags)
{
	EP(p, ref)
	if (p->proto != OT_PROTO_UDP)
		RET(p, kOTNotSupportedErr);
	if (p->state != T_IDLE)
		RET(p, kOTOutStateErr);
	if (!udata)
		RET(p, kOTBadDataErr);
	if (flags)
		*flags = 0;
	if (p->restAt < p->restLen)
	{
		readRest(p, udata, flags);
		RET(p, kOTNoError);
	}
	if (!p->rest)
		p->rest = malloc(DATAGRAM_MAX);
	for (;;)
	{
		struct sockaddr_in from;
		struct iovec into[2] = { { udata->udata.buf, udata->udata.maxlen }, { p->rest, p->rest ? DATAGRAM_MAX : 0 } };
		struct msghdr msg = { 0 };
		msg.msg_name = &from;
		msg.msg_namelen = sizeof(from);
		msg.msg_iov = into;
		msg.msg_iovlen = 2;
		ssize_t n = recvmsg(p->fd, &msg, 0);
		if (n >= 0)
		{
			OSStatus e = kOTNoError;
			if ((size_t) n > udata->udata.maxlen)
			{
				p->restAt = 0;
				p->restLen = (size_t) n - udata->udata.maxlen;
				n = udata->udata.maxlen;
				if (flags)
					*flags = T_MORE;
			}
			udata->udata.len = (OTByteCount) n;
			udata->opt.len = 0;
			if (udata->addr.buf)
				e = putInetAddr(&udata->addr, &from);
			RET(p, e);
		}
		if (errno == EINTR)
			continue;
		if (errno != EAGAIN && errno != EWOULDBLOCK)
			RET(p, OTErrnoToError(errno));
		p->armedData = 1;
		OTWakeEngine();
		if (p->nonblock || p->async)
			RET(p, kOTNoDataErr);
		OTResult w = OTWaitFor(p, udpReady);
		if (w != 0)
			RET(p, w);
	}
}

OSStatus OTRcvUDErr(EndpointRef ref, TUDErr* uderr)
{
	(void) uderr;
	EP(p, ref)
	RET(p, kOTNoUDErrErr);
}

#endif
