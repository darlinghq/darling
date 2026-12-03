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

// Open Transport option management and option buffer helpers.

// The BSD option numbers have to be taken before the Open Transport headers replace the macros
// of the same names.
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
enum {
	BSD_IP_TOS = IP_TOS,
	BSD_IP_TTL = IP_TTL,
	BSD_IP_MULTICAST_IF = IP_MULTICAST_IF,
	BSD_IP_MULTICAST_TTL = IP_MULTICAST_TTL,
	BSD_IP_MULTICAST_LOOP = IP_MULTICAST_LOOP,
	BSD_IP_ADD_MEMBERSHIP = IP_ADD_MEMBERSHIP,
	BSD_IP_DROP_MEMBERSHIP = IP_DROP_MEMBERSHIP,
	BSD_TCP_NODELAY = TCP_NODELAY,
	BSD_TCP_MAXSEG = TCP_MAXSEG
};

#include "OTInternal.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <arpa/inet.h>

#if !defined(__LP64__)

#define ALIGN4(n) (((n) + 3) & ~3u)

// The only error is kOTBufferOverflowErr, for an option that is larger than the buffer; after the last
// option *prevOptPtr is NULL.
OSStatus OTNextOption(UInt8* buffer, UInt32 buflen, TOption** prevOptPtr)
{
	UInt8* next;
	if (*prevOptPtr == NULL)
		next = buffer;
	else
	{
		TOption* prev = *prevOptPtr;
		if (prev->len < kOTOptionHeaderSizeConst)
			return kOTBufferOverflowErr;
		next = (UInt8*) prev + ALIGN4(prev->len);
	}
	if ((UInt32) (next - buffer) + kOTOptionHeaderSizeConst > buflen)
	{
		*prevOptPtr = NULL;
		return kOTNoError;
	}
	TOption* opt = (TOption*) next;
	if (opt->len < kOTOptionHeaderSizeConst || (UInt32) (next - buffer) + opt->len > buflen)
		return kOTBufferOverflowErr;
	*prevOptPtr = opt;
	return kOTNoError;
}

TOption* OTFindOption(UInt8* buffer, UInt32 buflen, OTXTILevel level, OTXTIName name)
{
	TOption* opt = NULL;
	while (OTNextOption(buffer, buflen, &opt) == kOTNoError && opt)
		if (opt->level == level && opt->name == name)
			return opt;
	return NULL;
}

enum { OPT_INT, OPT_LINGER, OPT_KEEPALIVE_STRUCT, OPT_MEMBERSHIP, OPT_UCHAR, OPT_INADDR };

typedef struct OptDef {
	OTXTILevel level;
	OTXTIName name;
	int sockLevel;
	int sockName;
	int kind;
	int tcpOnly;
	int readOnly;
	int fixed; // a constant value, or -1
} OptDef;

static const OptDef kOptions[] = {
	{ XTI_GENERIC, XTI_DEBUG, SOL_SOCKET, SO_DEBUG, OPT_INT, 0, 0, -1 },
	{ XTI_GENERIC, XTI_LINGER, SOL_SOCKET, SO_LINGER, OPT_LINGER, 0, 0, -1 },
	{ XTI_GENERIC, XTI_RCVBUF, SOL_SOCKET, SO_RCVBUF, OPT_INT, 0, 0, -1 },
	{ XTI_GENERIC, XTI_SNDBUF, SOL_SOCKET, SO_SNDBUF, OPT_INT, 0, 0, -1 },
	{ XTI_GENERIC, XTI_RCVLOWAT, SOL_SOCKET, SO_RCVLOWAT, OPT_INT, 0, 0, -1 },
	{ XTI_GENERIC, XTI_SNDLOWAT, SOL_SOCKET, SO_SNDLOWAT, OPT_INT, 0, 0, -1 },
	{ XTI_GENERIC, OPT_KEEPALIVE, SOL_SOCKET, SO_KEEPALIVE, OPT_KEEPALIVE_STRUCT, 0, 0, -1 },
	{ INET_IP, kIP_TOS, IPPROTO_IP, BSD_IP_TOS, OPT_INT, 0, 0, -1 },
	{ INET_IP, kIP_TTL, IPPROTO_IP, BSD_IP_TTL, OPT_INT, 0, 0, -1 },
	{ INET_IP, kIP_REUSEADDR, SOL_SOCKET, SO_REUSEADDR, OPT_INT, 0, 0, -1 },
	{ INET_IP, kIP_REUSEPORT, SOL_SOCKET, SO_REUSEPORT, OPT_INT, 0, 0, -1 },
	{ INET_IP, kIP_DONTROUTE, SOL_SOCKET, SO_DONTROUTE, OPT_INT, 0, 0, -1 },
	{ INET_IP, kIP_BROADCAST, SOL_SOCKET, SO_BROADCAST, OPT_INT, 0, 0, -1 },
	{ INET_IP, kIP_MULTICAST_IF, IPPROTO_IP, BSD_IP_MULTICAST_IF, OPT_INADDR, 0, 0, -1 },
	{ INET_IP, kIP_MULTICAST_TTL, IPPROTO_IP, BSD_IP_MULTICAST_TTL, OPT_UCHAR, 0, 0, -1 },
	{ INET_IP, kIP_MULTICAST_LOOP, IPPROTO_IP, BSD_IP_MULTICAST_LOOP, OPT_UCHAR, 0, 0, -1 },
	{ INET_IP, kIP_ADD_MEMBERSHIP, IPPROTO_IP, BSD_IP_ADD_MEMBERSHIP, OPT_MEMBERSHIP, 0, 0, -1 },
	{ INET_IP, kIP_DROP_MEMBERSHIP, IPPROTO_IP, BSD_IP_DROP_MEMBERSHIP, OPT_MEMBERSHIP, 0, 0, -1 },
	{ INET_TCP, TCP_NODELAY, IPPROTO_TCP, BSD_TCP_NODELAY, OPT_INT, 1, 0, -1 },
	{ INET_TCP, TCP_MAXSEG, IPPROTO_TCP, BSD_TCP_MAXSEG, OPT_INT, 1, 1, -1 },
	{ INET_TCP, TCP_KEEPALIVE, SOL_SOCKET, SO_KEEPALIVE, OPT_KEEPALIVE_STRUCT, 1, 0, -1 },
	// UDP: checksums are always on, and no ICMP message is ever reported
	{ INET_UDP, UDP_CHECKSUM, 0, 0, OPT_INT, 0, 0, 1 },
	{ INET_UDP, UDP_RX_ICMP, 0, 0, OPT_UCHAR, 0, 1, 0 },
};

static const OptDef* findDef(OTProv* p, OTXTILevel level, OTXTIName name)
{
	for (size_t i = 0; i < sizeof(kOptions) / sizeof(kOptions[0]); i++)
	{
		const OptDef* d = &kOptions[i];
		if (d->level != level || d->name != name)
			continue;
		if (d->tcpOnly && p->proto != OT_PROTO_TCP)
			continue;
		if (d->level == INET_UDP && p->proto != OT_PROTO_UDP)
			continue;
		return d;
	}
	return NULL;
}

// size in bytes of the option value
static UInt32 valueSize(const OptDef* d)
{
	switch (d->kind)
	{
		case OPT_LINGER:
		case OPT_KEEPALIVE_STRUCT: return sizeof(t_linger);
		case OPT_MEMBERSHIP: return sizeof(TIPAddMulticast);
		case OPT_UCHAR: return 1;
		default: return sizeof(UInt32);
	}
}

static int readOption(OTProv* p, const OptDef* d, UInt32* value)
{
	if (d->fixed >= 0)
	{
		*value = (UInt32) d->fixed;
		return 0;
	}
	switch (d->kind)
	{
		case OPT_LINGER:
		{
			struct linger lg;
			socklen_t l = sizeof(lg);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &lg, &l) < 0)
				return -1;
			((t_linger*) value)->l_onoff = lg.l_onoff ? T_YES : T_NO;
			((t_linger*) value)->l_linger = lg.l_linger;
			return 0;
		}
		case OPT_KEEPALIVE_STRUCT:
		{
			int v = 0;
			socklen_t l = sizeof(v);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &v, &l) < 0)
				return -1;
			((t_kpalive*) value)->kp_onoff = v ? T_YES : T_NO;
			((t_kpalive*) value)->kp_timeout = T_UNSPEC;
			return 0;
		}
		case OPT_MEMBERSHIP:
			return -1;
		case OPT_INADDR:
		{
			struct in_addr a;
			socklen_t l = sizeof(a);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &a, &l) < 0)
				return -1;
			*value = ntohl(a.s_addr);
			return 0;
		}
		case OPT_UCHAR:
		{
			unsigned char v = 0;
			socklen_t l = sizeof(v);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &v, &l) < 0)
				return -1;
			*value = v;
			return 0;
		}
		default:
		{
			int v = 0;
			socklen_t l = sizeof(v);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &v, &l) < 0)
				return -1;
			*value = (UInt32) v;
			return 0;
		}
	}
}

static int writeOption(OTProv* p, const OptDef* d, const UInt32* value)
{
	switch (d->kind)
	{
		case OPT_LINGER:
		{
			struct linger lg = { ((const t_linger*) value)->l_onoff != 0, (int) ((const t_linger*) value)->l_linger };
			if (((const t_linger*) value)->l_linger == T_UNSPEC)
				lg.l_linger = 0;
			return setsockopt(p->fd, d->sockLevel, d->sockName, &lg, sizeof(lg));
		}
		case OPT_KEEPALIVE_STRUCT:
		{
			int v = ((const t_kpalive*) value)->kp_onoff != 0;
			return setsockopt(p->fd, d->sockLevel, d->sockName, &v, sizeof(v));
		}
		case OPT_MEMBERSHIP:
		{
			const TIPAddMulticast* m = (const TIPAddMulticast*) value;
			struct ip_mreq req;
			req.imr_multiaddr.s_addr = htonl(m->multicastGroupAddress);
			req.imr_interface.s_addr = htonl(m->interfaceAddress);
			return setsockopt(p->fd, d->sockLevel, d->sockName, &req, sizeof(req));
		}
		case OPT_INADDR:
		{
			struct in_addr a;
			a.s_addr = htonl(*value);
			return setsockopt(p->fd, d->sockLevel, d->sockName, &a, sizeof(a));
		}
		case OPT_UCHAR:
		{
			unsigned char v = (unsigned char) *value;
			return setsockopt(p->fd, d->sockLevel, d->sockName, &v, sizeof(v));
		}
		default:
		{
			int v = (int) *value;
			return setsockopt(p->fd, d->sockLevel, d->sockName, &v, sizeof(v));
		}
	}
}

OSStatus OTOptionManagement(EndpointRef ref, TOptMgmt* req, TOptMgmt* ret)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (!p || p->kind != OT_KIND_ENDPOINT)
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadReferenceErr;
	}
	if (!req || (req->opt.len && !req->opt.buf) || (ret && ret->opt.maxlen && !ret->opt.buf))
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadOptionErr;
	}
	// QUIRK: a request without a place for the result (ret NULL) is carried out and its result is dropped, as a
	// negotiation whose outcome the program does not look at. Not documented: the header of the 10.4 SDK only
	// declares the parameter. Evidence: inference (tier 4, needs maintainer approval): OTBind accepts a NULL
	// result address, and programs of the Open Transport era (written for macOS 10.4 and later, where Open Transport
	// runs) pass NULL here and need the endpoint to be configured; macOS 10.14 has no working Open Transport to
	// observe (OTCreateConfiguration returns NULL), see vd-upstream/mac-probes/rl1207-host5/ot_optmgmt.mojave.out.
	// Test: tests/src/ot_option_management_null_result.c
	TOptMgmt* callerRet = ret;
	TOptMgmt dropped;
	UInt8* droppedBuffer = NULL;
	if (!ret)
	{
		UInt32 size = req->opt.len * 2 + 256;
		droppedBuffer = (UInt8*) calloc(1, size);
		if (!droppedBuffer)
		{
			pthread_mutex_unlock(&gOTLock);
			return kOTOutOfMemoryErr;
		}
		dropped.opt.maxlen = size;
		dropped.opt.len = 0;
		dropped.opt.buf = droppedBuffer;
		dropped.flags = 0;
		ret = &dropped;
	}
	OTFlags action = req->flags;
	if (action != T_NEGOTIATE && action != T_CHECK && action != T_DEFAULT && action != T_CURRENT)
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadFlagErr;
	}
	UInt32 outLen = 0;
	int anyOK = 0, anyBad = 0;
	TOption* in = NULL;
	OSStatus result = kOTNoError;
	for (;;)
	{
		OSStatus r = OTNextOption(req->opt.buf, req->opt.len, &in);
		if (r != kOTNoError)
		{
			result = kOTBadOptionErr;
			break;
		}
		if (!in)
			break;
		if (in->name == T_ALLOPT && (action == T_DEFAULT || action == T_CURRENT))
		{
			// every option the endpoint supports
			for (size_t i = 0; i < sizeof(kOptions) / sizeof(kOptions[0]); i++)
			{
				const OptDef* d = &kOptions[i];
				if (!findDef(p, d->level, d->name) || d->kind == OPT_MEMBERSHIP)
					continue;
				UInt32 vs = valueSize(d), total = kOTOptionHeaderSizeConst + vs;
				if (outLen + ALIGN4(total) > ret->opt.maxlen)
				{
					result = kOTBufferOverflowErr;
					break;
				}
				TOption* out = (TOption*) (ret->opt.buf + outLen);
				UInt32 tmp[4] = { 0 };
				out->len = total;
				out->level = d->level;
				out->name = d->name;
				out->status = readOption(p, d, tmp) == 0 ? T_SUCCESS : T_FAILURE;
				memcpy(out->value, tmp, vs);
				outLen += ALIGN4(total);
				anyOK = 1;
			}
			if (result != kOTNoError)
				break;
			continue;
		}
		const OptDef* d = findDef(p, in->level, in->name);
		UInt32 vsize = d ? valueSize(d) : (in->len - kOTOptionHeaderSizeConst);
		UInt32 total = kOTOptionHeaderSizeConst + vsize;
		if (outLen + ALIGN4(total) > ret->opt.maxlen)
		{
			result = kOTBufferOverflowErr;
			break;
		}
		TOption* out = (TOption*) (ret->opt.buf + outLen);
		out->len = total;
		out->level = in->level;
		out->name = in->name;
		UInt32 status = T_NOTSUPPORT;
		if (d)
		{
			UInt32 tmp[4] = { 0 };
			int ok = 0;
			UInt32 have = in->len - kOTOptionHeaderSizeConst;
			switch (action)
			{
				case T_NEGOTIATE:
				case T_CHECK:
					if (d->readOnly)
					{
						readOption(p, d, tmp);
						status = T_READONLY;
						break;
					}
					if (have < vsize)
					{
						status = T_FAILURE;
						break;
					}
					memcpy(tmp, in->value, vsize);
					if (d->fixed >= 0)
						ok = tmp[0] == (UInt32) d->fixed;
					else if (action == T_NEGOTIATE)
						ok = writeOption(p, d, tmp) == 0;
					else
						ok = 1;
					if (ok && action == T_NEGOTIATE && d->fixed < 0 && d->kind != OPT_MEMBERSHIP)
						readOption(p, d, tmp);
					status = ok ? T_SUCCESS : T_FAILURE;
					break;
				case T_CURRENT:
					ok = readOption(p, d, tmp) == 0;
					status = ok ? T_SUCCESS : T_FAILURE;
					if (d->readOnly)
						status = ok ? T_READONLY : T_FAILURE;
					break;
				case T_DEFAULT:
				{
					int fd = socket(AF_INET, p->proto == OT_PROTO_TCP ? SOCK_STREAM : SOCK_DGRAM, 0);
					OTProv scratch = *p;
					scratch.fd = fd;
					ok = fd >= 0 && readOption(&scratch, d, tmp) == 0;
					if (fd >= 0)
						close(fd);
					status = ok ? T_SUCCESS : T_FAILURE;
					if (d->readOnly)
						status = ok ? T_READONLY : T_FAILURE;
					break;
				}
			}
			memcpy(out->value, tmp, vsize);
		}
		else if (vsize > 0 && in->len >= kOTOptionHeaderSizeConst + vsize)
			memcpy(out->value, in->value, vsize);
		out->status = status;
		if (status == T_SUCCESS || status == T_READONLY)
			anyOK = 1;
		if (status != T_SUCCESS)
			anyBad = 1;
		outLen += ALIGN4(total);
	}
	if (result == kOTNoError)
	{
		ret->opt.len = outLen;
		if (!anyBad)
			ret->flags = T_SUCCESS;
		else if (anyOK && action == T_NEGOTIATE)
			ret->flags = T_PARTSUCCESS;
		else
			ret->flags = T_FAILURE;
	}
	if (p->async)
	{
		OTPostEvent(p, T_OPTMGMTCOMPLETE, result, callerRet);
		result = kOTNoError;
	}
	pthread_mutex_unlock(&gOTLock);
	free(droppedBuffer);
	return result;
}

#endif
