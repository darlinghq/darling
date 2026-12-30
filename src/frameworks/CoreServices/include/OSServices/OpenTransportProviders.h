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

/* the structures use the 68K (2-byte) alignment of the Mac OS X headers */
#pragma options align=mac68k

/* ---- Configuration path names ---- */

#define kTCPName "tcp"
#define kUDPName "udp"
#define kRawIPName "rawip"
#define kDNRName "dnr"

enum {
	AF_ATALK_DDP = 0x0100,
	AF_ATALK_DDPNBP = 0x0101,
	AF_ATALK_NBP = 0x0102,
	AF_ATALK_MNODE = 0x0103
};

enum {
	kNBPMaxNameLength = 32,
	kNBPMaxTypeLength = 32,
	kNBPMaxZoneLength = 32,
	kNBPSlushLength = 9,
	kNBPMaxEntityLength = (kNBPMaxNameLength + kNBPMaxTypeLength + kNBPMaxZoneLength + 3),
	kNBPEntityBufferSize = (kNBPMaxNameLength + kNBPMaxTypeLength + kNBPMaxZoneLength + kNBPSlushLength),
	kNBPWildCard = 0x3D,
	kNBPImbeddedWildCard = 0xC5,
	kNBPDefaultZone = 0x2A,
	kZIPMaxZoneLength = kNBPMaxZoneLength
};

typedef struct DDPAddress {
	OTAddressType fAddressType;
	UInt16 fNetwork;
	UInt8 fNodeID;
	UInt8 fSocket;
	UInt8 fDDPType;
	UInt8 fPad;
} DDPAddress;

typedef struct NBPAddress {
	OTAddressType fAddressType;
	UInt8 fNBPNameBuffer[kNBPEntityBufferSize];
} NBPAddress;

typedef struct DDPNBPAddress {
	OTAddressType fAddressType;
	UInt16 fNetwork;
	UInt8 fNodeID;
	UInt8 fSocket;
	UInt8 fDDPType;
	UInt8 fPad;
	UInt8 fNBPNameBuffer[kNBPEntityBufferSize];
} DDPNBPAddress;

typedef struct NBPEntity {
	UInt8 fEntity[99];
} NBPEntity;

extern OTByteCount OTInitDDPNBPAddress(DDPNBPAddress* addr, const char* name, UInt16 net, UInt8 node,
	UInt8 socket, UInt8 ddpType);
extern Boolean OTCompareDDPAddresses(const DDPAddress* addr1, const DDPAddress* addr2);
extern void OTInitNBPEntity(NBPEntity* entity);
extern OTByteCount OTGetNBPEntityLengthAsAddress(const NBPEntity* entity);
extern OTByteCount OTSetAddressFromNBPEntity(UInt8* nameBuf, const NBPEntity* entity);
extern OTByteCount OTSetAddressFromNBPString(UInt8* addrBuf, const char* name, SInt32 len);
extern Boolean OTSetNBPEntityFromAddress(NBPEntity* entity, const UInt8* addrBuf, OTByteCount len);
extern Boolean OTSetNBPName(NBPEntity* entity, const char* name);
extern Boolean OTSetNBPType(NBPEntity* entity, const char* typeVal);
extern Boolean OTSetNBPZone(NBPEntity* entity, const char* zone);
extern void OTExtractNBPName(const NBPEntity* entity, char* name);
extern void OTExtractNBPType(const NBPEntity* entity, char* typeVal);
extern void OTExtractNBPZone(const NBPEntity* entity, char* zone);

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

/* TCP and UDP option names; the names of the IP options are the kIP_ ones, because
   <netinet/in.h> uses other values for IP_TOS, IP_TTL and the like. */
#undef TCP_NODELAY
#undef TCP_MAXSEG
#undef TCP_KEEPALIVE
enum {
	TCP_NODELAY = 0x01,
	TCP_MAXSEG = 0x02,
	TCP_NOTIFY_THRESHOLD = 0x10,
	TCP_ABORT_THRESHOLD = 0x11,
	TCP_CONN_NOTIFY_THRESHOLD = 0x12,
	TCP_CONN_ABORT_THRESHOLD = 0x13,
	TCP_OOBINLINE = 0x14,
	TCP_URGENT_PTR_TYPE = 0x15,
	TCP_KEEPALIVE = 0x0008
};
#define TCP_NODELAY TCP_NODELAY
#define TCP_MAXSEG TCP_MAXSEG
#define TCP_NOTIFY_THRESHOLD TCP_NOTIFY_THRESHOLD
#define TCP_ABORT_THRESHOLD TCP_ABORT_THRESHOLD
#define TCP_CONN_NOTIFY_THRESHOLD TCP_CONN_NOTIFY_THRESHOLD
#define TCP_CONN_ABORT_THRESHOLD TCP_CONN_ABORT_THRESHOLD
#define TCP_OOBINLINE TCP_OOBINLINE
#define TCP_URGENT_PTR_TYPE TCP_URGENT_PTR_TYPE
#define TCP_KEEPALIVE TCP_KEEPALIVE

enum {
	UDP_CHECKSUM = 0x0600,
	UDP_RX_ICMP = 0x02
};
#define UDP_CHECKSUM UDP_CHECKSUM
#define UDP_RX_ICMP UDP_RX_ICMP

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


/* ---- Internet address helpers ---- */

extern void OTInitInetAddress(InetAddress* addr, InetPort port, InetHost host);
extern OTByteCount OTInitDNSAddress(DNSAddress* addr, char* str);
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
extern OSStatus OTInetQuery(InetSvcRef ref, char* name, UInt16 qClass, UInt16 qType, char* buf, OTByteCount buflen, void** argv, OTByteCount argvlen, OTFlags flags);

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

#pragma options align=reset

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
