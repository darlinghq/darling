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

// Open Transport Internet services: address strings, interface information
// and name resolution on the C library resolver.

#include "OTInternal.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <netdb.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/if_types.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/utsname.h>

#if !defined(__LP64__)

void OTInitInetAddress(InetAddress* addr, InetPort port, InetHost host)
{
	memset(addr, 0, sizeof(*addr));
	addr->fAddressType = AF_INET;
	addr->fPort = port;
	addr->fHost = host;
}

OTByteCount OTInitDNSAddress(DNSAddress* addr, char* str)
{
	addr->fAddressType = AF_DNS;
	size_t l = strlen(str);
	if (l > sizeof(InetDomainName) - 1)
		l = sizeof(InetDomainName) - 1;
	memcpy(addr->fName, str, l);
	addr->fName[l] = 0;
	return sizeof(OTAddressType) + l + 1;
}

// QUIRK: only a dotted quad is accepted: exactly four decimal fields of 0 to 255 (leading zeros are
// read as decimal), no spaces and no other text, and anything else, including a host name, gives
// kOTBadAddressErr. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1203-ot-utils.c. Test: tests/src/open_transport_utilities.c
OSStatus OTInetStringToHost(const char* str, InetHost* host)
{
	UInt32 value = 0;
	int fields = 0;
	const char* s = str;
	if (!s)
		return kOTBadAddressErr;
	for (;;)
	{
		if (*s < '0' || *s > '9')
			return kOTBadAddressErr;
		unsigned v = 0;
		int digits = 0;
		while (*s >= '0' && *s <= '9')
		{
			v = v * 10 + (*s - '0');
			if (v > 255 || ++digits > 3)
				return kOTBadAddressErr;
			s++;
		}
		value = (value << 8) | v;
		fields++;
		if (*s == '.')
		{
			s++;
			continue;
		}
		break;
	}
	if (*s != 0 || fields != 4)
		return kOTBadAddressErr;
	if (host)
		*host = value;
	return kOTNoError;
}

void OTInetHostToString(InetHost host, char* str)
{
	sprintf(str, "%u.%u.%u.%u", (unsigned) ((host >> 24) & 255), (unsigned) ((host >> 16) & 255), (unsigned) ((host >> 8) & 255), (unsigned) (host & 255));
}

/* ---- Interfaces ---- */

typedef struct IfEntry {
	char name[IFNAMSIZ];
	struct in_addr addr, mask, bcast;
	unsigned mtu;
	int isLoopback;
	UInt8 hw[6];
	int hasHw;
} IfEntry;

static int listInterfaces(IfEntry* out, int max)
{
	struct ifaddrs* all;
	if (getifaddrs(&all) < 0)
		return 0;
	int n = 0;
	for (struct ifaddrs* a = all; a && n < max; a = a->ifa_next)
	{
		if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET || !(a->ifa_flags & IFF_UP))
			continue;
		IfEntry* e = &out[n++];
		memset(e, 0, sizeof(*e));
		strlcpy(e->name, a->ifa_name, sizeof(e->name));
		e->addr = ((struct sockaddr_in*) a->ifa_addr)->sin_addr;
		if (a->ifa_netmask)
			e->mask = ((struct sockaddr_in*) a->ifa_netmask)->sin_addr;
		if ((a->ifa_flags & IFF_BROADCAST) && a->ifa_dstaddr)
			e->bcast = ((struct sockaddr_in*) a->ifa_dstaddr)->sin_addr;
		e->isLoopback = (a->ifa_flags & IFF_LOOPBACK) != 0;
		e->mtu = e->isLoopback ? 16384 : 1500;
		for (struct ifaddrs* l = all; l; l = l->ifa_next)
		{
			if (l->ifa_addr && l->ifa_addr->sa_family == AF_LINK && strcmp(l->ifa_name, e->name) == 0)
			{
				struct sockaddr_dl* dl = (struct sockaddr_dl*) l->ifa_addr;
				if (dl->sdl_alen == 6)
				{
					memcpy(e->hw, LLADDR(dl), 6);
					e->hasHw = 1;
				}
			}
		}
	}
	freeifaddrs(all);
	return n;
}

// The address that a datagram to another network would be sent from, so the one of the interface of the default route; 0 with no
// such route. Connecting a datagram socket only chooses the route and sends nothing (192.0.2.1 is documentation space, RFC 5737).
static in_addr_t routedAddress(void)
{
	struct sockaddr_in to, from;
	socklen_t length = sizeof(from);
	in_addr_t address = 0;
	int fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd < 0)
		return 0;
	memset(&to, 0, sizeof(to));
	to.sin_len = sizeof(to);
	to.sin_family = AF_INET;
	to.sin_port = htons(9);
	to.sin_addr.s_addr = htonl(0xC0000201);
	if (connect(fd, (struct sockaddr*) &to, sizeof(to)) == 0 && getsockname(fd, (struct sockaddr*) &from, &length) == 0)
		address = from.sin_addr.s_addr;
	close(fd);
	return address;
}

// The primary interface comes first: the one of the default route, else the first that is not the loopback, which is last.
static int orderedInterfaces(IfEntry* out, int max)
{
	IfEntry all[32];
	int n = listInterfaces(all, 32), k = 0;
	in_addr_t routed = routedAddress();
	for (int pass = 0; pass < 3; pass++)
		for (int i = 0; i < n && k < max; i++)
		{
			int rank = all[i].isLoopback ? 2 : all[i].addr.s_addr == routed ? 0 : 1;
			if (rank == pass)
				out[k++] = all[i];
		}
	return k;
}

static UInt8 gHwBuffer[8][6];

OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo* info, SInt32 val)
{
	IfEntry list[32];
	int n = orderedInterfaces(list, 32);
	int index = val == kDefaultInetInterface ? 0 : val;
	if (!info)
		return kOTBadAddressErr;
	if (index < 0 || index >= n)
		return kOTNoAddressErr;
	IfEntry* e = &list[index];
	memset(info, 0, sizeof(*info));
	info->fAddress = ntohl(e->addr.s_addr);
	info->fNetmask = ntohl(e->mask.s_addr);
	info->fBroadcastAddr = ntohl(e->bcast.s_addr);
	info->fVersion = kInetInterfaceInfoVersion;
	info->fIfMTU = e->mtu;
	if (e->hasHw)
	{
		info->fHWAddrLen = 6;
		if (index < 8)
		{
			memcpy(gHwBuffer[index], e->hw, 6);
			info->fHWAddr = gHwBuffer[index];
		}
	}
	// the domain is the part of the host name after the first dot
	char host[256];
	if (gethostname(host, sizeof(host)) == 0)
	{
		char* dot = strchr(host, '.');
		if (dot)
			strlcpy(info->fDomainName, dot + 1, sizeof(info->fDomainName));
	}
	return kOTNoError;
}

OSStatus OTInetGetSecondaryAddresses(InetHost* addr, UInt32* count, SInt32 val)
{
	IfEntry list[32];
	int n = orderedInterfaces(list, 32);
	int index = val == kDefaultInetInterface ? 0 : val;
	if (index < 0 || index >= n)
	{
		if (count)
			*count = 0;
		return kOTNoAddressErr;
	}
	UInt32 found = 0;
	for (int i = 0; i < n; i++)
	{
		if (i != index && strcmp(list[i].name, list[index].name) == 0)
		{
			if (addr && count && found < *count)
				addr[found] = ntohl(list[i].addr.s_addr);
			found++;
		}
	}
	if (count)
		*count = found;
	return kOTNoError;
}

/* ---- Name resolution ---- */

OSStatus OTResolveName(const char* name, struct in_addr* out, int max, int* count, char* canon, size_t canonLen)
{
	struct addrinfo hints, *res = NULL;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = canon ? AI_CANONNAME : 0;
	if (getaddrinfo(name, NULL, &hints, &res) != 0 || !res)
		return kOTBadNameErr;
	int n = 0;
	for (struct addrinfo* a = res; a && n < max; a = a->ai_next)
		out[n++] = ((struct sockaddr_in*) a->ai_addr)->sin_addr;
	if (canon && canonLen)
		strlcpy(canon, res->ai_canonname ? res->ai_canonname : name, canonLen);
	freeaddrinfo(res);
	*count = n;
	return kOTNoError;
}

static OSStatus stringToAddress(const char* name, InetHostInfo* hinfo)
{
	struct in_addr addrs[kMaxHostAddrs];
	int n = 0;
	char canon[256];
	OSStatus e = OTResolveName(name, addrs, kMaxHostAddrs, &n, canon, sizeof(canon));
	if (e != kOTNoError)
		return e;
	memset(hinfo, 0, sizeof(*hinfo));
	strlcpy(hinfo->name, canon, sizeof(hinfo->name));
	for (int i = 0; i < n; i++)
		hinfo->addrs[i] = ntohl(addrs[i].s_addr);
	return kOTNoError;
}

static OSStatus addressToName(InetHost host, char* name)
{
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_len = sizeof(sa);
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(host);
	char buf[NI_MAXHOST];
	if (getnameinfo((struct sockaddr*) &sa, sizeof(sa), buf, sizeof(buf), NULL, 0, NI_NAMEREQD) != 0)
		return kOTBadNameErr;
	strlcpy(name, buf, sizeof(InetDomainName));
	return kOTNoError;
}

typedef struct DNRRequest {
	OTProv* prov;
	int op;
	char name[256];
	InetHost host;
	InetHostInfo* hinfo;
	char* outName;
	OTEventCode code;
} DNRRequest;

static OTProv* lockInet(InetSvcRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (!p || p->kind != OT_KIND_INET)
	{
		pthread_mutex_unlock(&gOTLock);
		return NULL;
	}
	return p;
}

static void* dnrThread(void* arg)
{
	DNRRequest* r = arg;
	OSStatus e = r->op == 0 ? stringToAddress(r->name, r->hinfo) : addressToName(r->host, r->outName);
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(r->prov);
	if (p)
		OTPostEvent(p, r->code, e, r->op == 0 ? (void*) r->hinfo : (void*) r->outName);
	pthread_mutex_unlock(&gOTLock);
	free(r);
	return NULL;
}

static OSStatus startDNR(OTProv* p, DNRRequest* r)
{
	pthread_t th;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	int rc = pthread_create(&th, &attr, dnrThread, r);
	pthread_attr_destroy(&attr);
	if (rc != 0)
	{
		free(r);
		return kOTOutOfMemoryErr;
	}
	(void) p;
	return kOTNoError;
}

OSStatus OTInetStringToAddress(InetSvcRef ref, char* name, InetHostInfo* hinfo)
{
	OTProv* p = lockInet(ref);
	if (!p)
		return kOTBadReferenceErr;
	if (!name || !hinfo)
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadAddressErr;
	}
	int async = p->async;
	pthread_mutex_unlock(&gOTLock);
	if (!async)
		return stringToAddress(name, hinfo);
	DNRRequest* r = calloc(1, sizeof(*r));
	if (!r)
		return kOTOutOfMemoryErr;
	r->prov = p;
	r->op = 0;
	strlcpy(r->name, name, sizeof(r->name));
	r->hinfo = hinfo;
	r->code = T_DNRSTRINGTOADDRCOMPLETE;
	return startDNR(p, r);
}

OSStatus OTInetAddressToName(InetSvcRef ref, InetHost addr, InetDomainName name)
{
	OTProv* p = lockInet(ref);
	if (!p)
		return kOTBadReferenceErr;
	if (!name)
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadAddressErr;
	}
	int async = p->async;
	pthread_mutex_unlock(&gOTLock);
	if (!async)
		return addressToName(addr, name);
	DNRRequest* r = calloc(1, sizeof(*r));
	if (!r)
		return kOTOutOfMemoryErr;
	r->prov = p;
	r->op = 1;
	r->host = addr;
	r->outName = name;
	r->code = T_DNRADDRTONAMECOMPLETE;
	return startDNR(p, r);
}

OSStatus OTInetSysInfo(InetSvcRef ref, char* name, InetSysInfo* sysinfo)
{
	OTProv* p = lockInet(ref);
	if (!p)
		return kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	(void) name;
	if (!sysinfo)
		return kOTBadAddressErr;
	struct utsname u;
	memset(sysinfo, 0, sizeof(*sysinfo));
	if (uname(&u) == 0)
	{
		strlcpy(sysinfo->cpuType, u.machine, sizeof(sysinfo->cpuType));
		strlcpy(sysinfo->osType, u.sysname, sizeof(sysinfo->osType));
	}
	return kOTNoError;
}

// Mail exchanger and generic DNS queries need a resolver interface of their own.
OSStatus OTInetMailExchange(InetSvcRef ref, char* name, UInt16* num, InetMailExchange* mx)
{
	(void) name;
	(void) mx;
	OTProv* p = lockInet(ref);
	if (!p)
		return kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	if (num)
		*num = 0;
	return kOTNotSupportedErr;
}

OSStatus OTInetQuery(InetSvcRef ref, char* name, UInt16 qClass, UInt16 qType, char* buf, OTByteCount buflen, void** argv, OTByteCount argvlen, OTFlags flags)
{
	(void) name; (void) qClass; (void) qType; (void) buf; (void) buflen; (void) argv; (void) argvlen; (void) flags;
	OTProv* p = lockInet(ref);
	if (!p)
		return kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	return kOTNotSupportedErr;
}

InetSvcRef OTOpenInternetServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext)
{
	(void) clientContext;
	OTProv* p;
	OSStatus e = OTOpenProvider(cfig, oflag, OT_KIND_INET, &p);
	if (err)
		*err = e;
	return e == kOTNoError ? p : NULL;
}

OSStatus OTAsyncOpenInternetServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return OTAsyncOpenAny(cfig, oflag, NULL, upp, contextPtr, OT_KIND_INET);
}

/* ---- AppleTalk: no stack, nothing can be opened ---- */

ATSvcRef OTOpenAppleTalkServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext)
{
	(void) clientContext;
	OTProv* p;
	OSStatus e = OTOpenProvider(cfig, oflag, OT_KIND_ATALK, &p);
	if (err)
		*err = e;
	return e == kOTNoError ? p : NULL;
}

OSStatus OTAsyncOpenAppleTalkServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyUPP proc, void* contextPtr, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return OTAsyncOpenAny(cfig, oflag, NULL, proc, contextPtr, OT_KIND_ATALK);
}

OSStatus OTATalkGetInfo(ATSvcRef ref, TNetbuf* info) { (void) info; return OTProviderValid(ref) ? kOTNotSupportedErr : kOTBadReferenceErr; }
OSStatus OTATalkGetMyZone(ATSvcRef ref, TNetbuf* zone) { (void) zone; return OTProviderValid(ref) ? kOTNotSupportedErr : kOTBadReferenceErr; }
OSStatus OTATalkGetLocalZones(ATSvcRef ref, TNetbuf* zones) { (void) zones; return OTProviderValid(ref) ? kOTNotSupportedErr : kOTBadReferenceErr; }
OSStatus OTATalkGetZoneList(ATSvcRef ref, TNetbuf* zones) { (void) zones; return OTProviderValid(ref) ? kOTNotSupportedErr : kOTBadReferenceErr; }

void OTInitDDPAddress(DDPAddress* addr, UInt16 net, UInt8 node, UInt8 socket, UInt8 type)
{
	memset(addr, 0, sizeof(*addr));
	addr->fAddressType = AF_ATALK_DDP;
	addr->fNetwork = net;
	addr->fNodeID = node;
	addr->fSocket = socket;
	addr->fDDPType = type;
}

OTByteCount OTInitNBPAddress(NBPAddress* addr, const char* str)
{
	memset(addr, 0, sizeof(*addr));
	addr->fAddressType = AF_ATALK_NBP;
	size_t l = strlen(str);
	if (l > sizeof(addr->fNBPNameBuffer))
		l = sizeof(addr->fNBPNameBuffer);
	memcpy(addr->fNBPNameBuffer, str, l);
	return sizeof(OTAddressType) + l;
}

/* ---- Mappers: the domain name resolver is the only one; there is no name registry ---- */

static OTProv* lockMapper(MapperRef ref)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (!p || p->kind != OT_KIND_MAPPER)
	{
		pthread_mutex_unlock(&gOTLock);
		return NULL;
	}
	return p;
}

// The TCP/IP mapper does not register names (Open Transport Reference, TCP/IP Services)
OSStatus OTRegisterName(MapperRef ref, TRegisterRequest* req, TRegisterReply* reply)
{
	(void) req; (void) reply;
	OTProv* p = lockMapper(ref);
	if (!p)
		return kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	return kOTNotSupportedErr;
}

OSStatus OTDeleteName(MapperRef ref, TNetbuf* name)
{
	(void) name;
	OTProv* p = lockMapper(ref);
	if (!p)
		return kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	return kOTNotSupportedErr;
}

OSStatus OTDeleteNameByID(MapperRef ref, OTNameID nameID)
{
	(void) nameID;
	OTProv* p = lockMapper(ref);
	if (!p)
		return kOTBadReferenceErr;
	pthread_mutex_unlock(&gOTLock);
	return kOTNotSupportedErr;
}

// Resolves "host" or "host:port" to one InetAddress, returned as a TLookupBuffer entry followed by the name.
OSStatus OTLookupName(MapperRef ref, TLookupRequest* req, TLookupReply* reply)
{
	OTProv* p = lockMapper(ref);
	if (!p)
		return kOTBadReferenceErr;
	int async = p->async;
	pthread_mutex_unlock(&gOTLock);
	if (!req || !reply || !req->name.buf || req->name.len == 0 || req->name.len > 300 || !reply->names.buf)
		return kOTBadNameErr;
	char name[304];
	memcpy(name, req->name.buf, req->name.len);
	name[req->name.len] = 0;
	unsigned port = 0;
	char* colon = strrchr(name, ':');
	if (colon)
	{
		port = (unsigned) strtoul(colon + 1, NULL, 10);
		*colon = 0;
	}
	struct in_addr addr[1];
	int count = 0;
	OSStatus e = OTResolveName(name, addr, 1, &count, NULL, 0);
	size_t nameLen = strlen(name);
	size_t need = 4 + sizeof(InetAddress) + nameLen;
	if (e == kOTNoError && reply->names.maxlen < need)
		e = kOTBufferOverflowErr;
	if (e == kOTNoError)
	{
		UInt8* b = reply->names.buf;
		InetAddress ia;
		OTInitInetAddress(&ia, (InetPort) port, ntohl(addr[0].s_addr));
		UInt16 alen = sizeof(ia), nlen = (UInt16) nameLen;
		memcpy(b, &alen, 2);
		memcpy(b + 2, &nlen, 2);
		memcpy(b + 4, &ia, sizeof(ia));
		memcpy(b + 4 + sizeof(ia), name, nameLen);
		reply->names.len = (UInt32) need;
		reply->rspcount = 1;
	}
	else
		reply->rspcount = 0;
	if (async)
	{
		pthread_mutex_lock(&gOTLock);
		OTProv* q = OTFindProvider(ref);
		if (q)
			OTPostEvent(q, T_LKUPNAMECOMPLETE, e, reply);
		pthread_mutex_unlock(&gOTLock);
		return kOTNoError;
	}
	return e;
}

#endif
