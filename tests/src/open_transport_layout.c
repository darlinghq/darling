// Copyright (C) 2026 Lubos Dolezel
//
// The binary interface of Open Transport: sizes and field offsets of its structures and the values of its
// constants, as published in "Inside Macintosh: Networking With Open Transport" (Apple, 1997, revised for Open
// Transport 1.3; the reference chapters 19 to 30). It needs no Open Transport function, so it runs on every system.
// Values the book does not give are listed in the comments with the other source that supports them.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stddef.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP open_transport_layout (32-bit only)\n");
	return 0;
}
#else
// chapter 20 and 22: TNetbuf (maxlen, len, buf), TEndpointInfo (eight 32-bit fields), TBind, TCall, TDiscon, TUnitData, TUDErr
_Static_assert(sizeof(TNetbuf) == 12 && offsetof(TNetbuf, maxlen) == 0 && offsetof(TNetbuf, len) == 4 && offsetof(TNetbuf, buf) == 8, "TNetbuf");
_Static_assert(sizeof(TEndpointInfo) == 32 && offsetof(TEndpointInfo, addr) == 0 && offsetof(TEndpointInfo, options) == 4 && offsetof(TEndpointInfo, tsdu) == 8 && offsetof(TEndpointInfo, etsdu) == 12 && offsetof(TEndpointInfo, connect) == 16 && offsetof(TEndpointInfo, discon) == 20 && offsetof(TEndpointInfo, servtype) == 24 && offsetof(TEndpointInfo, flags) == 28, "TEndpointInfo");
_Static_assert(sizeof(TBind) == 16 && offsetof(TBind, addr) == 0 && offsetof(TBind, qlen) == 12, "TBind");
_Static_assert(sizeof(TCall) == 40 && offsetof(TCall, addr) == 0 && offsetof(TCall, opt) == 12 && offsetof(TCall, udata) == 24 && offsetof(TCall, sequence) == 36, "TCall");
_Static_assert(sizeof(TDiscon) == 20 && offsetof(TDiscon, udata) == 0 && offsetof(TDiscon, reason) == 12 && offsetof(TDiscon, sequence) == 16, "TDiscon");
_Static_assert(sizeof(TUnitData) == 36 && offsetof(TUnitData, addr) == 0 && offsetof(TUnitData, opt) == 12 && offsetof(TUnitData, udata) == 24, "TUnitData");
_Static_assert(sizeof(TUDErr) == 28 && offsetof(TUDErr, addr) == 0 && offsetof(TUDErr, opt) == 12 && offsetof(TUDErr, error) == 24, "TUDErr");
// chapter 25: TOption (len, level, name, status, value[1]), TOptMgmt (opt, flags), t_linger, t_kpalive (two longs)
_Static_assert(sizeof(TOption) == 20 && offsetof(TOption, len) == 0 && offsetof(TOption, level) == 4 && offsetof(TOption, name) == 8 && offsetof(TOption, status) == 12 && offsetof(TOption, value) == 16, "TOption");
_Static_assert(sizeof(TOptionHeader) == 16 && offsetof(TOptionHeader, status) == 12 && sizeof(OTAddress) == 4 && offsetof(OTAddress, fAddress) == 2, "TOptionHeader, OTAddress");
_Static_assert(sizeof(TOptMgmt) == 16 && offsetof(TOptMgmt, opt) == 0 && offsetof(TOptMgmt, flags) == 12, "TOptMgmt");
_Static_assert(sizeof(t_linger) == 8 && sizeof(t_kpalive) == 8, "t_linger, t_kpalive");
// chapter 24: mappers
_Static_assert(sizeof(TRegisterRequest) == 28 && offsetof(TRegisterRequest, flags) == 24, "TRegisterRequest");
_Static_assert(sizeof(TRegisterReply) == 16 && offsetof(TRegisterReply, nameid) == 12, "TRegisterReply");
_Static_assert(sizeof(TLookupRequest) == 36 && offsetof(TLookupRequest, maxcnt) == 24 && offsetof(TLookupRequest, timeout) == 28 && offsetof(TLookupRequest, flags) == 32, "TLookupRequest");
_Static_assert(sizeof(TLookupReply) == 16 && offsetof(TLookupReply, rspcount) == 12, "TLookupReply");
_Static_assert(sizeof(TLookupBuffer) == 6 && offsetof(TLookupBuffer, fAddressBuffer) == 4, "TLookupBuffer");
// chapter 27: list structures
_Static_assert(sizeof(OTLink) == 4 && sizeof(OTLIFO) == 4 && sizeof(OTList) == 4, "lists");
// chapter 29: TCP/IP (InetDomainName is 256 bytes, so every field has the same offset with natural and with 2-byte alignment)
_Static_assert(sizeof(InetPort) == 2 && sizeof(InetHost) == 4 && sizeof(InetDomainName) == 256, "Inet types");
_Static_assert(sizeof(InetAddress) == 16 && offsetof(InetAddress, fAddressType) == 0 && offsetof(InetAddress, fPort) == 2 && offsetof(InetAddress, fHost) == 4 && offsetof(InetAddress, fUnused) == 8, "InetAddress");
_Static_assert(offsetof(DNSAddress, fName) == 2 && sizeof(DNSAddress) == 258, "DNSAddress");
_Static_assert(offsetof(InetHostInfo, name) == 0 && offsetof(InetHostInfo, addrs) == 256 && sizeof(InetHostInfo) == 296, "InetHostInfo");
_Static_assert(offsetof(InetInterfaceInfo, fAddress) == 0 && offsetof(InetInterfaceInfo, fNetmask) == 4 && offsetof(InetInterfaceInfo, fBroadcastAddr) == 8 && offsetof(InetInterfaceInfo, fDefaultGatewayAddr) == 12 && offsetof(InetInterfaceInfo, fDNSAddr) == 16 && offsetof(InetInterfaceInfo, fVersion) == 20 && offsetof(InetInterfaceInfo, fHWAddrLen) == 22 && offsetof(InetInterfaceInfo, fHWAddr) == 24 && offsetof(InetInterfaceInfo, fIfMTU) == 28 && offsetof(InetInterfaceInfo, fReservedPtrs) == 32 && offsetof(InetInterfaceInfo, fDomainName) == 40 && offsetof(InetInterfaceInfo, fIPSecondaryCount) == 296 && offsetof(InetInterfaceInfo, fReserved) == 300 && sizeof(InetInterfaceInfo) == 552, "InetInterfaceInfo");
_Static_assert(sizeof(OTAddressType) == 2 && sizeof(OTEventCode) == 4 && sizeof(OTResult) == 4 && sizeof(OTFlags) == 4 && sizeof(OTSequence) == 4 && sizeof(OTReason) == 4 && sizeof(OTQLen) == 4 && sizeof(OTXTILevel) == 4 && sizeof(OTXTIName) == 4 && sizeof(OTByteCount) == 4 && sizeof(OTLock) == 1, "scalar types");
// the 68K alignment of the Mac OS X headers: every structure is 2-byte aligned, even those of byte members
_Static_assert(_Alignof(OTLink) == 2 && _Alignof(OTLIFO) == 2 && _Alignof(OTList) == 2 && _Alignof(InetSysInfo) == 2 && _Alignof(TLookupRequest) == 2 && _Alignof(TRegisterReply) == 2 && _Alignof(OTPortRecord) == 2 && _Alignof(TNetbuf) == 2 && _Alignof(TCall) == 2, "mac68k alignment");
_Static_assert(sizeof(InetSysInfo) == 64 && sizeof(TIPAddMulticast) == 8 && offsetof(TIPAddMulticast, interfaceAddress) == 4, "InetSysInfo, TIPAddMulticast");
_Static_assert(offsetof(InetMailExchange, exchange) == 2 && offsetof(DNSQueryInfo, name) == 8 && offsetof(DNSQueryInfo, responseType) == 264 && offsetof(DNSQueryInfo, resourceLen) == 266 && offsetof(DNSQueryInfo, resourceData) == 268, "InetMailExchange, DNSQueryInfo");
// chapter 30: AppleTalk
_Static_assert(sizeof(DDPAddress) == 8 && offsetof(DDPAddress, fNetwork) == 2 && offsetof(DDPAddress, fNodeID) == 4 && offsetof(DDPAddress, fSocket) == 5 && offsetof(DDPAddress, fDDPType) == 6 && offsetof(DDPAddress, fPad) == 7, "DDPAddress");
_Static_assert(sizeof(NBPAddress) == 108 && offsetof(NBPAddress, fNBPNameBuffer) == 2, "NBPAddress");
_Static_assert(sizeof(DDPNBPAddress) == 114 && offsetof(DDPNBPAddress, fNBPNameBuffer) == 8, "DDPNBPAddress");

int main(void)
{
	// events, chapter 21 (page 384 of the book) and the DNR events of chapter 29
	CHECK(T_LISTEN == 0x1 && T_CONNECT == 0x2 && T_DATA == 0x4 && T_EXDATA == 0x8 && T_DISCONNECT == 0x10 && T_ERROR == 0x20);
	CHECK(T_UDERR == 0x40 && T_ORDREL == 0x80 && T_GODATA == 0x100 && T_GOEXDATA == 0x200 && T_REQUEST == 0x400 && T_REPLY == 0x800);
	CHECK(T_PASSCON == 0x1000 && T_RESET == 0x2000);
	CHECK(T_BINDCOMPLETE == 0x20000001 && T_UNBINDCOMPLETE == 0x20000002 && T_ACCEPTCOMPLETE == 0x20000003 && T_REPLYCOMPLETE == 0x20000004);
	CHECK(T_DISCONNECTCOMPLETE == 0x20000005 && T_OPTMGMTCOMPLETE == 0x20000006 && T_OPENCOMPLETE == 0x20000007 && T_GETPROTADDRCOMPLETE == 0x20000008);
	CHECK(T_RESOLVEADDRCOMPLETE == 0x20000009 && T_GETINFOCOMPLETE == 0x2000000A && T_SYNCCOMPLETE == 0x2000000B && T_MEMORYRELEASED == 0x2000000C);
	CHECK(T_REGNAMECOMPLETE == 0x2000000D && T_DELNAMECOMPLETE == 0x2000000E && T_LKUPNAMECOMPLETE == 0x2000000F && T_LKUPNAMERESULT == 0x20000010);
	CHECK(kOTProviderIsDisconnected == 0x23000001 && kOTProviderIsReconnected == 0x23000002 && kOTProviderWillClose == 0x24000001 && kOTProviderIsClosed == 0x24000002);
	CHECK(T_DNRSTRINGTOADDRCOMPLETE == 0x10000001 && T_DNRADDRTONAMECOMPLETE == 0x10000002 && T_DNRSYSINFOCOMPLETE == 0x10000003 && T_DNRMAILEXCHANGECOMPLETE == 0x10000004 && T_DNRQUERYCOMPLETE == 0x10000005);
	CHECK(T_GETMYZONECOMPLETE == 0x23010001 && T_GETLOCALZONESCOMPLETE == 0x23010002 && T_GETZONELISTCOMPLETE == 0x23010003 && T_GETATALKINFOCOMPLETE == 0x23010004);
	// Universal Interfaces 3.4.1 (OpenTransport.h): kOTSyncIdleEvent, the event classes, the system events, the option values
	CHECK(kOTSyncIdleEvent == 0x20000011 && kPRIVATEEVENT == 0x10000000 && kCOMPLETEEVENT == 0x20000000 && kSTREAMEVENT == 0x21000000 && kSIGNALEVENT == 0x22000000 && kPROTOCOLEVENT == 0x23000000);
	CHECK(kOTConfigurationChanged == 0x26000001 && kOTSystemSleep == 0x26000002 && kOTSystemAwakenPrep == 0x26000008 && kOTStackIsLoading == 0x27000001 && kOTClosePortRequest == 0x25000005 && kOTPortNetworkChange == 0x25000007);
	CHECK(XTI_GENERIC == 0xFFFF && T_YES == 1 && T_NO == 0 && T_ALLOPT == 0 && T_UNUSED == (int) 0xFFFFFFFF && T_ABSREQ == 0x8000 && T_ADDR == 1 && T_OPT == 2 && T_UDATA == 4 && T_ALL == 0xFFFF);
	CHECK(kInitOTForApplicationMask == 1 && kInitOTForExtensionMask == 2 && kO_ASYNC == 1 && kO_NDELAY == 4 && kO_NONBLOCK == 4);
	CHECK(kIP_OPTIONS == 1 && kIP_TOS == 2 && kIP_TTL == 3 && kIP_REUSEADDR == 4 && kIP_DONTROUTE == 0x10 && kIP_BROADCAST == 0x20 && kIP_REUSEPORT == 0x200 && kIP_BROADCAST_IFNAME == 0x1015 && kIP_RCVIFADDR == 0x1016);
	// states, service types, flags, endpoint flags (chapter 22)
	CHECK(T_UNINIT == 0 && T_UNBND == 1 && T_IDLE == 2 && T_OUTCON == 3 && T_INCON == 4 && T_DATAXFER == 5 && T_OUTREL == 6 && T_INREL == 7);
	CHECK(T_COTS == 1 && T_COTS_ORD == 2 && T_CLTS == 3 && T_TRANS == 5 && T_TRANS_ORD == 6 && T_TRANS_CLTS == 7);
	CHECK(T_MORE == 1 && T_EXPEDITED == 2 && T_ACKNOWLEDGED == 4 && T_PARTIALDATA == 8 && T_NORECEIPT == 0x10 && T_TIMEDOUT == 0x20);
	CHECK(T_SENDZERO == 1 && T_XPG4_1 == 2 && T_CAN_SUPPORT_MDATA == 0x10000000 && T_CAN_RESOLVE_ADDR == 0x40000000 && T_CAN_SUPPLY_MIB == 0x20000000);
	CHECK(T_INFINITE == -1 && T_INVALID == -2 && T_UNSPEC == -3);
	// options (chapters 25 and 29)
	CHECK(T_NEGOTIATE == 4 && T_CHECK == 8 && T_DEFAULT == 0x10 && T_CURRENT == 0x80);
	CHECK(T_SUCCESS == 0x20 && T_FAILURE == 0x40 && T_PARTSUCCESS == 0x100 && T_READONLY == 0x200 && T_NOTSUPPORT == 0x400);
	CHECK(XTI_DEBUG == 1 && XTI_LINGER == 0x80 && XTI_RCVBUF == 0x1002 && XTI_RCVLOWAT == 0x1004 && XTI_SNDBUF == 0x1001 && XTI_SNDLOWAT == 0x1003 && XTI_PROTOTYPE == 0x1005);
	CHECK(OPT_CHECKSUM == 0x600 && OPT_RETRYCNT == 0x601 && OPT_INTERVAL == 0x602 && OPT_ENABLEEOM == 0x603 && OPT_SELFSEND == 0x604 && OPT_SERVERSTATUS == 0x605 && OPT_KEEPALIVE == 8 && OPT_ALERTENABLE == 0x606);
	CHECK(INET_IP == 0 && INET_TCP == 6 && INET_UDP == 0x11);
	CHECK(kIP_OPTIONS == 1 && kIP_TOS == 2 && kIP_TTL == 3 && kIP_REUSEADDR == 4 && kIP_DONTROUTE == 0x10 && kIP_BROADCAST == 0x20 && kIP_HDRINCL == 0x1002 && kIP_RCVOPTS == 0x1005 && kIP_RCVDSTADDR == 0x1007);
	CHECK(kIP_MULTICAST_IF == 0x1010 && kIP_MULTICAST_TTL == 0x1011 && kIP_MULTICAST_LOOP == 0x1012 && kIP_ADD_MEMBERSHIP == 0x1013 && kIP_DROP_MEMBERSHIP == 0x1014 && kIP_BROADCAST_IFNAME == 0x1015 && kIP_RCVIFADDR == 0x1016);
	CHECK(TCP_NODELAY == 1 && TCP_MAXSEG == 2 && TCP_NOTIFY_THRESHOLD == 0x10 && TCP_ABORT_THRESHOLD == 0x11 && TCP_CONN_NOTIFY_THRESHOLD == 0x12 && TCP_CONN_ABORT_THRESHOLD == 0x13 && TCP_OOBINLINE == 0x14 && TCP_URGENT_PTR_TYPE == 0x15 && TCP_KEEPALIVE == 8);
	CHECK(UDP_CHECKSUM == 0x600 && UDP_RX_ICMP == 2 && SET_TOS(7, 0x1c) == 0xfc);
	// addresses, constants
	CHECK(AF_INET == 2 && AF_DNS == 42 && kMaxHostAddrs == 10 && kMaxSysStringLen == 32 && kMaxHostNameLen == 255 && kOTAnyInetAddress == 0 && T_GARBAGE == 2);
	CHECK(kDefaultInetInterface == -1 && kInetInterfaceInfoVersion == 3);
	CHECK(AF_ATALK_DDP == 0x100 && AF_ATALK_DDPNBP == 0x101 && AF_ATALK_NBP == 0x102 && AF_ATALK_MNODE == 0x103);
	CHECK(kNBPMaxNameLength == 32 && kNBPMaxTypeLength == 32 && kNBPMaxZoneLength == 32 && kNBPSlushLength == 9 && kNBPEntityBufferSize == 105 && kNBPWildCard == 0x3D && kNBPImbeddedWildCard == 0xC5 && kNBPDefaultZone == 0x2A);
	CHECK(kOTInvalidConfigurationPtr == (OTConfigurationRef) -1 && kOTNoMemoryConfigurationPtr == NULL);
	CHECK(kDefaultInternetServicesPath == (OTConfigurationRef) -3 && kDefaultAppleTalkServicesPath == (OTConfigurationRef) -3);
	CHECK(kOTInvalidProviderRef == 0 && kOTInvalidEndpointRef == 0 && kOTInvalidMapperRef == 0 && kOTInvalidPortRef == 0);
	CHECK(kOTNoDeviceType == 0 && kOTEthernetDevice == 10);
	CHECK(kOTOptionHeaderSize == 16);
	// result codes (Appendix B) and the relation of the system-error codes to the positive reason values
	CHECK(kOTBadAddressErr == -3150 && kOTBufferOverflowErr == -3160 && kOTNoDataErr == -3162 && kOTLookErr == -3158 && kOTOutStateErr == -3155 && kOTNoDisconnectErr == -3163);
	CHECK(kOTAddressBusyErr == -3172 && kOTNotSupportedErr == -3167 && kOTBadReferenceErr == -3153 && kOTFlowErr == -3161 && kOTCanceledErr == -3180 && kOTBadNameErr == -3170);
	CHECK(kOTBadConfigurationErr == -3282 && kOTClientNotInittedErr == -3279);
	CHECK(kECONNREFUSEDErr == -3199 - 61 && kEADDRINUSEErr == -3199 - 48 && kETIMEDOUTErr == -3199 - 60);
	printf(g_failures ? "FAILED %d checks\n" : "PASS open_transport_layout\n", g_failures);
	return g_failures != 0;
}
#endif
