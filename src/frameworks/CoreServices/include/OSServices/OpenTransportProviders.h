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

// Open Transport: the Internet (TCP/IP and DNS) providers and the AppleTalk
// service entry points. See OpenTransport.h.

#ifndef _OSSERVICES_OPENTRANSPORTPROVIDERS_H
#define _OSSERVICES_OPENTRANSPORTPROVIDERS_H

#include <OSServices/OpenTransport.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__LP64__)

#pragma pack(push, 2)

/* ---- Configuration path names ---- */

#define kTCPName "tcp"
#define kUDPName "udp"
#define kRawIPName "rawip"
#define kDNRName "dnr"

/* ---- Internet types ---- */

typedef UInt16 InetPort;
typedef UInt32 InetHost;
typedef char InetDomainName[256];
#ifndef AF_INET
#define AF_INET 2
#endif
#ifndef AF_DNS
#define AF_DNS 42
#endif

typedef void* InetSvcRef;
typedef void* ATSvcRef;

enum {
	kOTAnyInetAddress = 0,
	kMaxHostAddrs = 10,
	kMaxSysStringLen = 32,
	kMaxHostNameLen = 255,
	kDefaultInetInterface = -1,
	kInetInterfaceInfoVersion = 3
};

/* Internet option levels */
enum {
	INET_IP = 0x00,
	INET_TCP = 0x06,
	INET_UDP = 0x11
};

/* The option names below replace BSD macros of the same names that <netinet/in.h>
   and <netinet/tcp.h> define with other values: use one family or the other. */
#undef IP_OPTIONS
#undef IP_TOS
#undef IP_TTL
#undef IP_REUSEADDR
#undef IP_REUSEPORT
#undef IP_BROADCAST_IFNAME
#undef IP_BROADCAST_IF
#undef IP_RCVIFADDR
#undef IP_DONTROUTE
#undef IP_BROADCAST
#undef IP_HDRINCL
#undef IP_RCVOPTS
#undef IP_RCVDSTADDR
#undef IP_MULTICAST_IF
#undef IP_MULTICAST_TTL
#undef IP_MULTICAST_LOOP
#undef IP_ADD_MEMBERSHIP
#undef IP_DROP_MEMBERSHIP
#undef TCP_NODELAY
#undef TCP_MAXSEG
#undef TCP_KEEPALIVE
enum {
	kIP_OPTIONS = 0x01,
	kIP_TOS = 0x02,
	kIP_TTL = 0x03,
	kIP_REUSEADDR = 0x04,
	kIP_DONTROUTE = 0x10,
	kIP_BROADCAST = 0x20,
	kIP_REUSEPORT = 0x0200,
	kIP_HDRINCL = 0x1002,
	kIP_RCVOPTS = 0x1005,
	kIP_RCVDSTADDR = 0x1007,
	kIP_MULTICAST_IF = 0x1010,
	kIP_MULTICAST_TTL = 0x1011,
	kIP_MULTICAST_LOOP = 0x1012,
	kIP_ADD_MEMBERSHIP = 0x1013,
	kIP_DROP_MEMBERSHIP = 0x1014,
	kIP_BROADCAST_IFNAME = 0x1015,
	kIP_RCVIFADDR = 0x1016
};

#define IP_OPTIONS 0x01
#define IP_TOS 0x02
#define IP_TTL 0x03
#define IP_REUSEADDR 0x04
#define IP_DONTROUTE 0x10
#define IP_BROADCAST 0x20
#define IP_HDRINCL 0x1002
#define IP_RCVOPTS 0x1005
#define IP_RCVDSTADDR 0x1007
#define IP_MULTICAST_IF 0x1010
#define IP_MULTICAST_TTL 0x1011
#define IP_MULTICAST_LOOP 0x1012
#define IP_ADD_MEMBERSHIP 0x1013
#define IP_DROP_MEMBERSHIP 0x1014
#define IP_BROADCAST_IFNAME 0x1015
#define IP_BROADCAST_IF 0x1015
#define IP_REUSEPORT 0x0200
#define IP_RCVIFADDR 0x1016
#define TCP_NODELAY 0x01
#define TCP_MAXSEG 0x02
#define TCP_NOTIFY_THRESHOLD 0x10
#define TCP_ABORT_THRESHOLD 0x11
#define TCP_CONN_NOTIFY_THRESHOLD 0x12
#define TCP_CONN_ABORT_THRESHOLD 0x13
#define TCP_OOBINLINE 0x14
#define TCP_URGENT_PTR_TYPE 0x15
#define TCP_KEEPALIVE OPT_KEEPALIVE
#define UDP_CHECKSUM OPT_CHECKSUM
#define UDP_RX_ICMP 0x2
#define SET_TOS(prec, tos) (((0x7 & (prec)) << 5) | (0x1c & (tos)))

enum {
	T_ROUTINE = 0,
	T_PRIORITY = 1,
	T_IMMEDIATE = 2,
	T_FLASH = 3,
	T_OVERRIDEFLASH = 4,
	T_CRITIC_ECP = 5,
	T_INETCONTROL = 6,
	T_NETCONTROL = 7
};

enum {
	T_NOTOS = 0x0,
	T_LDELAY = (1 << 4),
	T_HITHRPT = (1 << 3),
	T_HIREL = (1 << 2)
};

typedef struct InetAddress {
	OTAddressType fAddressType;
	InetPort fPort;
	InetHost fHost;
	UInt8 fUnused[8];
} InetAddress;

typedef struct DNSAddress {
	OTAddressType fAddressType;
	InetDomainName fName;
} DNSAddress;

typedef struct InetInterfaceInfo {
	InetHost fAddress;
	InetHost fNetmask;
	InetHost fBroadcastAddr;
	InetHost fDefaultGatewayAddr;
	InetHost fDNSAddr;
	UInt16 fVersion;
	UInt16 fHWAddrLen;
	UInt8* fHWAddr;
	UInt32 fIfMTU;
	UInt8* fReservedPtrs[2];
	InetDomainName fDomainName;
	UInt32 fIPSecondaryCount;
	UInt8 fReserved[252];
} InetInterfaceInfo;

typedef struct InetHostInfo {
	InetDomainName name;
	InetHost addrs[kMaxHostAddrs];
} InetHostInfo;

typedef struct InetSysInfo {
	char cpuType[kMaxSysStringLen];
	char osType[kMaxSysStringLen];
} InetSysInfo;

typedef struct InetMailExchange {
	UInt16 preference;
	InetDomainName exchange;
} InetMailExchange;

typedef struct DNSQueryInfo {
	UInt16 qType;
	UInt16 qClass;
	UInt32 ttl;
	InetDomainName name;
	UInt16 responseType;
	UInt16 resourceLen;
	char resourceData[4];
} DNSQueryInfo;

typedef struct TIPAddMulticast {
	InetHost multicastGroupAddress;
	InetHost interfaceAddress;
} TIPAddMulticast;

/* DNR event codes */
enum {
	T_DNRSTRINGTOADDRCOMPLETE = 0x10000001,
	T_DNRADDRTONAMECOMPLETE = 0x10000002,
	T_DNRSYSINFOCOMPLETE = 0x10000003,
	T_DNRMAILEXCHANGECOMPLETE = 0x10000004,
	T_DNRQUERYCOMPLETE = 0x10000005
};

#pragma pack(pop)

/* ---- Internet address helpers ---- */

extern void OTInitInetAddress(InetAddress* addr, InetPort port, InetHost host);
extern size_t OTInitDNSAddress(DNSAddress* addr, char* str);
extern OSStatus OTInetStringToHost(const char* str, InetHost* host);
extern void OTInetHostToString(InetHost host, char* str);
extern OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo* info, SInt32 val);
extern OSStatus OTInetGetSecondaryAddresses(InetHost* addr, UInt32* count, SInt32 index);

/* ---- Internet services (the DNR) ---- */

extern InetSvcRef OTOpenInternetServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext);
extern OSStatus OTAsyncOpenInternetServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext);

#define OTOpenInternetServices(cfig, oflag, err) OTOpenInternetServicesInContext(cfig, oflag, err, NULL)
#define OTAsyncOpenInternetServices(cfig, oflag, upp, contextPtr) OTAsyncOpenInternetServicesInContext(cfig, oflag, upp, contextPtr, NULL)

extern OSStatus OTInetStringToAddress(InetSvcRef ref, char* name, InetHostInfo* hinfo);
extern OSStatus OTInetAddressToName(InetSvcRef ref, InetHost addr, InetDomainName name);
extern OSStatus OTInetSysInfo(InetSvcRef ref, char* name, InetSysInfo* sysinfo);
extern OSStatus OTInetMailExchange(InetSvcRef ref, char* name, UInt16* num, InetMailExchange* mx);
extern OSStatus OTInetQuery(InetSvcRef ref, char* name, UInt16 qClass, UInt16 qType, char* buf, size_t buflen, void** argv, size_t argvlen, OTFlags flags);

/* ---- AppleTalk services (not available: no AppleTalk port exists) ---- */

enum {
	T_GETMYZONECOMPLETE = 0x23010001,
	T_GETLOCALZONESCOMPLETE = 0x23010002,
	T_GETZONELISTCOMPLETE = 0x23010003,
	T_GETATALKINFOCOMPLETE = 0x23010004
};

extern ATSvcRef OTOpenAppleTalkServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext);
extern OSStatus OTAsyncOpenAppleTalkServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyUPP proc, void* contextPtr, OTClientContextPtr clientContext);

#define OTOpenAppleTalkServices(cfig, oflag, err) OTOpenAppleTalkServicesInContext(cfig, oflag, err, NULL)

extern OSStatus OTATalkGetInfo(ATSvcRef ref, TNetbuf* info);
extern OSStatus OTATalkGetMyZone(ATSvcRef ref, TNetbuf* zone);
extern OSStatus OTATalkGetLocalZones(ATSvcRef ref, TNetbuf* zones);
extern OSStatus OTATalkGetZoneList(ATSvcRef ref, TNetbuf* zones);

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
