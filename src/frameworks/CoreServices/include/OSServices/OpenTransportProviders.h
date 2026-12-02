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
#define kIPName "ip"
#define kDNRName "dnr"
#define kTLIListenName "tilisten"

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
	kMaxHostAddrs = 10,
	kMaxSysStringLen = 32,
	kMaxInetAddrs = 10,
	kDefaultInetInterface = -1
};

/* Internet option levels */
enum {
	INET_IP = 0x00,
	INET_TCP = 0x06,
	INET_UDP = 0x11
};

/* IP options */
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
	kIP_DROP_MEMBERSHIP = 0x1014
};

/* TCP options */
enum {
	kTCP_NODELAY = 0x01,
	kTCP_MAXSEG = 0x02,
	kTCP_KEEPALIVE = OPT_KEEPALIVE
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
	char resourceData[1];
} DNSQueryInfo;

typedef struct TIPAddMulticast {
	InetHost multicastGroupAddress;
	InetHost interfaceAddress;
} TIPAddMulticast;

/* DNR event codes */
enum {
	T_DNRSTRINGTOADDRCOMPLETE = kPRIVATEEVENT + 0x0020,
	T_DNRADDRTONAMECOMPLETE = kPRIVATEEVENT + 0x0021,
	T_DNRSYSINFOCOMPLETE = kPRIVATEEVENT + 0x0022,
	T_DNRMAILEXCHANGECOMPLETE = kPRIVATEEVENT + 0x0023,
	T_DNRQUERYCOMPLETE = kPRIVATEEVENT + 0x0024
};

#pragma pack(pop)

/* ---- Internet address helpers ---- */

extern OTByteCount OTInitInetAddress(InetAddress* addr, InetPort port, InetHost host);
extern OTByteCount OTInitDNSAddress(DNSAddress* addr, char* str);
extern OSStatus OTInetStringToHost(char* str, InetHost* host);
extern void OTInetHostToString(InetHost host, char* str);
extern OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo* info, SInt32 val);
extern OSStatus OTInetGetSecondaryAddresses(InetHost* addr, UInt32* count, SInt32 val);

/* ---- Internet services (the DNR) ---- */

extern InetSvcRef OTOpenInternetServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext);
extern OSStatus OTAsyncOpenInternetServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext);

#define OTOpenInternetServices(cfig, oflag, err) OTOpenInternetServicesInContext(cfig, oflag, err, NULL)
#define OTAsyncOpenInternetServices(cfig, oflag, upp, contextPtr) OTAsyncOpenInternetServicesInContext(cfig, oflag, upp, contextPtr, NULL)

extern OSStatus OTInetStringToAddress(InetSvcRef ref, char* name, InetHostInfo* hinfo);
extern OSStatus OTInetAddressToName(InetSvcRef ref, InetHost addr, char* name);
extern OSStatus OTInetSysInfo(InetSvcRef ref, char* name, InetSysInfo* sysinfo);
extern OSStatus OTInetMailExchange(InetSvcRef ref, char* name, UInt16* num, InetMailExchange* mx);
extern OSStatus OTInetQuery(InetSvcRef ref, char* name, UInt16 qClass, UInt16 qType, char* buf, OTByteCount buflen, void** argv, OTByteCount argvlen, OTFlags flags);

/* ---- AppleTalk services (not available: no AppleTalk port exists) ---- */

typedef struct ATSvcInfo {
	UInt16 fNetwork;
	UInt8 fNodeID;
	UInt8 fReserved;
} ATSvcInfo;

extern ATSvcRef OTOpenAppleTalkServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext);
extern OSStatus OTAsyncOpenAppleTalkServicesInContext(OTConfigurationRef cfig, OTOpenFlags oflag, OTNotifyUPP proc, void* contextPtr, OTClientContextPtr clientContext);

#define OTOpenAppleTalkServices(cfig, oflag, err) OTOpenAppleTalkServicesInContext(cfig, oflag, err, NULL)

extern OSStatus OTATalkGetInfo(ATSvcRef ref, ATSvcInfo* info);
extern OSStatus OTATalkGetMyZone(ATSvcRef ref, TNetbuf* zone);
extern OSStatus OTATalkGetLocalZones(ATSvcRef ref, TNetbuf* zones);
extern OSStatus OTATalkGetZoneList(ATSvcRef ref, TNetbuf* zones);

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
