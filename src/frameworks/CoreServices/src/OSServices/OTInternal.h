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

#ifndef _OSSERVICES_OTINTERNAL_H
#define _OSSERVICES_OTINTERNAL_H

#include <OSServices/OpenTransportProtocol.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <netinet/in.h>

#if !defined(__LP64__)

#pragma GCC visibility push(hidden)

enum { OT_KIND_ENDPOINT = 1, OT_KIND_MAPPER, OT_KIND_INET, OT_KIND_ATALK };
enum { OT_PROTO_TCP = 1, OT_PROTO_UDP };

#define OT_PROV_MAGIC 0x4f545052u
#define OT_CONFIG_MAGIC 0x4f544346u

#define kOTOptionHeaderSizeConst 16

struct OTConfiguration {
	uint32_t magic;
	int kind;
	int proto;
	int dnr;
};

struct OpaqueOTClientContextPtr {
	struct OpaqueOTClientContextPtr* next;
	OTNotifyUPP notifier;
};

typedef struct OTPending {
	struct OTPending* next;
	int fd;
	OTSequence seq;
	int listened;
	struct sockaddr_in peer;
} OTPending;

typedef struct OTProv {
	uint32_t magic;
	struct OTProv* next;
	int kind;
	int proto;
	int fd;
	int state;
	int async;
	int nonblock;
	int idleEvents;
	int ackSends;
	OTNotifyUPP notify;
	void* nctx;
	pthread_mutex_t nlock;
	pthread_t nthread;
	int ndepth;
	int busy;
	int closing;
	OSStatus cancelled;
	int bound;
	int listening;
	OTQLen qlen;
	struct sockaddr_in local;
	struct sockaddr_in peer;
	void* connectCookie;
	int connecting;
	int connectDone;
	int armedData;
	int eofSeen;
	int ordrelPending;
	int discPending;
	OTReason discReason;
	int flowBlocked;
	OTPending* pend;
	OTSequence nextSeq;
	int waiter;
	// the part of a datagram that did not fit the reader's buffer, for its next calls (T_MORE)
	char* rest;
	size_t restLen;
	size_t restAt;
} OTProv;

extern pthread_mutex_t gOTLock;
extern pthread_cond_t gOTCond;
extern int gOTInitCount;

OTProv* OTFindProvider(void* ref);
__attribute__((visibility("hidden"))) void OTFillEndpointInfo(OTProv* p, TEndpointInfo* info);
__attribute__((visibility("hidden"))) struct OpaqueOTClientContextPtr* OTFindClientContext(OTClientContextPtr clientContext);
int OTProviderValid(void* ref);
void OTWakeEngine(void);
void OTPostEvent(OTProv* p, OTEventCode code, OTResult result, void* cookie);
void OTRegisterProvider(OTProv* p);
OTProv* OTNewProvider(int kind);
void OTUnregisterProvider(OTProv* p);
void OTPurgeNotifications(OTProv* p);
OSStatus OTAddressToSockaddr(const TNetbuf* nb, struct sockaddr_in* sa);
OSStatus OTAsyncOpenAny(OTConfigurationRef config, OTOpenFlags oflag, TEndpointInfo* info, OTNotifyUPP upp, void* contextPtr, int kind);
OSStatus OTCloseProviderLocked(OTProv* p);
void OTCallNotifier(OTProv* p, OTEventCode code, OTResult result, void* cookie);
void OTSetDisconnect(OTProv* p, int err);
OSStatus OTErrnoToError(int err);
OTResult OTWaitFor(OTProv* p, int (*ready)(OTProv*));
void OTStartEngine(void);
void OTRecordInitTime(void);
void OTScheduleOnEngine(void (*fn)(void*), void* arg, uint64_t delayNanos);
void OTSockaddrToInet(const struct sockaddr_in* sa, InetAddress* ia);
void OTInetToSockaddr(const InetAddress* ia, struct sockaddr_in* sa);
OSStatus OTAsyncResultLater(OTProv* p, OTEventCode code, OTResult result, void* cookie);
OSStatus OTOpenProvider(OTConfigurationRef cfg, OTOpenFlags oflag, int kindWanted, OTProv** out);
OSStatus OTResolveName(const char* name, struct in_addr* out, int max, int* count, char* canon, size_t canonLen);

#pragma GCC visibility pop

#endif

#endif
