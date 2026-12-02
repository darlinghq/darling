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

#include "OTInternal.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#if !defined(__LP64__)

#define ALIGN4(n) (((n) + 3) & ~3u)

OTResult OTNextOption(UInt8* buffer, OTByteCount buflen, TOption** prevOptPtr)
{
	UInt8* next;
	if (*prevOptPtr == NULL)
		next = buffer;
	else
	{
		TOption* prev = *prevOptPtr;
		if (prev->len < kOTOptionHeaderSizeConst)
			return kOTBadOptionErr;
		next = (UInt8*) prev + ALIGN4(prev->len);
	}
	if ((OTByteCount) (next - buffer) + kOTOptionHeaderSizeConst > buflen)
		return kOTNoDataErr;
	TOption* opt = (TOption*) next;
	if (opt->len < kOTOptionHeaderSizeConst || (OTByteCount) (next - buffer) + opt->len > buflen)
		return kOTBadOptionErr;
	*prevOptPtr = opt;
	return kOTNoError;
}

TOption* OTFindOption(UInt8* buffer, OTByteCount buflen, OTXTILevel level, OTXTIName name)
{
	TOption* opt = NULL;
	while (OTNextOption(buffer, buflen, &opt) == kOTNoError)
		if (opt->level == level && opt->name == name)
			return opt;
	return NULL;
}

typedef struct OptDef {
	OTXTILevel level;
	OTXTIName name;
	int sockLevel;
	int sockName;
	int kind; // 0 int, 1 linger, 2 keepalive, 3 membership, 4 uchar
	int tcpOnly;
} OptDef;

static const OptDef kOptions[] = {
	{ XTI_GENERIC, XTI_DEBUG, SOL_SOCKET, SO_DEBUG, 0, 0 },
	{ XTI_GENERIC, XTI_LINGER, SOL_SOCKET, SO_LINGER, 1, 0 },
	{ XTI_GENERIC, XTI_RCVBUF, SOL_SOCKET, SO_RCVBUF, 0, 0 },
	{ XTI_GENERIC, XTI_SNDBUF, SOL_SOCKET, SO_SNDBUF, 0, 0 },
	{ XTI_GENERIC, XTI_RCVLOWAT, SOL_SOCKET, SO_RCVLOWAT, 0, 0 },
	{ XTI_GENERIC, XTI_SNDLOWAT, SOL_SOCKET, SO_SNDLOWAT, 0, 0 },
	{ XTI_GENERIC, OPT_KEEPALIVE, SOL_SOCKET, SO_KEEPALIVE, 2, 0 },
	{ INET_IP, kIP_TOS, IPPROTO_IP, IP_TOS, 0, 0 },
	{ INET_IP, kIP_TTL, IPPROTO_IP, IP_TTL, 0, 0 },
	{ INET_IP, kIP_REUSEADDR, SOL_SOCKET, SO_REUSEADDR, 0, 0 },
	{ INET_IP, kIP_REUSEPORT, SOL_SOCKET, SO_REUSEPORT, 0, 0 },
	{ INET_IP, kIP_DONTROUTE, SOL_SOCKET, SO_DONTROUTE, 0, 0 },
	{ INET_IP, kIP_BROADCAST, SOL_SOCKET, SO_BROADCAST, 0, 0 },
	{ INET_IP, kIP_MULTICAST_TTL, IPPROTO_IP, IP_MULTICAST_TTL, 4, 0 },
	{ INET_IP, kIP_MULTICAST_LOOP, IPPROTO_IP, IP_MULTICAST_LOOP, 4, 0 },
	{ INET_IP, kIP_ADD_MEMBERSHIP, IPPROTO_IP, IP_ADD_MEMBERSHIP, 3, 0 },
	{ INET_IP, kIP_DROP_MEMBERSHIP, IPPROTO_IP, IP_DROP_MEMBERSHIP, 3, 0 },
	{ INET_TCP, kTCP_NODELAY, IPPROTO_TCP, TCP_NODELAY, 0, 1 },
	{ INET_TCP, kTCP_MAXSEG, IPPROTO_TCP, TCP_MAXSEG, 0, 1 },
	{ INET_TCP, kTCP_KEEPALIVE, SOL_SOCKET, SO_KEEPALIVE, 2, 1 },
};

static const OptDef* findDef(OTProv* p, OTXTILevel level, OTXTIName name)
{
	for (size_t i = 0; i < sizeof(kOptions) / sizeof(kOptions[0]); i++)
	{
		const OptDef* d = &kOptions[i];
		if (d->level == level && d->name == name && (!d->tcpOnly || p->proto == OT_PROTO_TCP))
			return d;
	}
	return NULL;
}

// size in bytes of the option value
static OTByteCount valueSize(const OptDef* d)
{
	switch (d->kind)
	{
		case 1: case 2: return sizeof(t_linger);
		case 3: return sizeof(TIPAddMulticast);
		default: return sizeof(UInt32);
	}
}

static int readOption(OTProv* p, const OptDef* d, UInt32* value)
{
	switch (d->kind)
	{
		case 1:
		{
			struct linger lg;
			socklen_t l = sizeof(lg);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &lg, &l) < 0)
				return -1;
			((t_linger*) value)->l_onoff = lg.l_onoff;
			((t_linger*) value)->l_linger = lg.l_linger;
			return 0;
		}
		case 2:
		{
			int v = 0;
			socklen_t l = sizeof(v);
			if (getsockopt(p->fd, d->sockLevel, d->sockName, &v, &l) < 0)
				return -1;
			((t_kpalive*) value)->kp_onoff = v ? 1 : 0;
			((t_kpalive*) value)->kp_timeout = 0;
			return 0;
		}
		case 3:
			return -1;
		case 4:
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
		case 1:
		{
			struct linger lg = { ((const t_linger*) value)->l_onoff != 0, (int) ((const t_linger*) value)->l_linger };
			return setsockopt(p->fd, d->sockLevel, d->sockName, &lg, sizeof(lg));
		}
		case 2:
		{
			int v = ((const t_kpalive*) value)->kp_onoff != 0;
			return setsockopt(p->fd, d->sockLevel, d->sockName, &v, sizeof(v));
		}
		case 3:
		{
			const TIPAddMulticast* m = (const TIPAddMulticast*) value;
			struct ip_mreq req;
			req.imr_multiaddr.s_addr = htonl(m->multicastGroupAddress);
			req.imr_interface.s_addr = htonl(m->interfaceAddress);
			return setsockopt(p->fd, d->sockLevel, d->sockName, &req, sizeof(req));
		}
		case 4:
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

OSStatus OTOptionManagement(ProviderRef ref, TOptMgmt* req, TOptMgmt* ret)
{
	pthread_mutex_lock(&gOTLock);
	OTProv* p = OTFindProvider(ref);
	if (!p || p->kind != OT_KIND_ENDPOINT)
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadReferenceErr;
	}
	if (!req || !ret || (req->opt.len && !req->opt.buf) || (ret->opt.maxlen && !ret->opt.buf))
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadOptionErr;
	}
	OTFlags action = req->flags;
	if (action != T_NEGOTIATE && action != T_CHECK && action != T_DEFAULT && action != T_CURRENT)
	{
		pthread_mutex_unlock(&gOTLock);
		return kOTBadFlagErr;
	}
	OTByteCount outLen = 0;
	int anyOK = 0, anyBad = 0;
	TOption* in = NULL;
	OSStatus result = kOTNoError;
	for (;;)
	{
		OTResult r = OTNextOption(req->opt.buf, req->opt.len, &in);
		if (r == kOTNoDataErr)
			break;
		if (r != kOTNoError)
		{
			result = kOTBadOptionErr;
			break;
		}
		const OptDef* d = findDef(p, in->level, in->name);
		OTByteCount vsize = d ? valueSize(d) : (in->len - kOTOptionHeaderSizeConst);
		OTByteCount total = kOTOptionHeaderSizeConst + vsize;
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
			OTByteCount have = in->len - kOTOptionHeaderSizeConst;
			switch (action)
			{
				case T_NEGOTIATE:
				case T_CHECK:
					if (have < vsize)
					{
						status = T_FAILURE;
						break;
					}
					memcpy(tmp, in->value, vsize);
					if (action == T_NEGOTIATE)
						ok = writeOption(p, d, tmp) == 0;
					else
						ok = 1;
					if (ok && action == T_NEGOTIATE && d->kind != 3)
						readOption(p, d, tmp);
					status = ok ? T_SUCCESS : T_FAILURE;
					break;
				case T_CURRENT:
					ok = readOption(p, d, tmp) == 0;
					status = ok ? T_SUCCESS : T_FAILURE;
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
					break;
				}
			}
			memcpy(out->value, tmp, vsize);
		}
		else if (vsize > 0 && in->len >= kOTOptionHeaderSizeConst + vsize)
			memcpy(out->value, in->value, vsize);
		out->status = status;
		if (status == T_SUCCESS)
			anyOK = 1;
		else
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
		OTPostEvent(p, T_OPTMGMTCOMPLETE, result, ret);
		result = kOTNoError;
	}
	pthread_mutex_unlock(&gOTLock);
	return result;
}

#endif
