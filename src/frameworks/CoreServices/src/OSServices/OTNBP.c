/* Copyright (C) 2026 Lubos Dolezel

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

#include "OTInternal.h"

#if !__LP64__

#include <string.h>

OTByteCount OTInitDDPNBPAddress(DDPNBPAddress* addr, const char* name, UInt16 net, UInt8 node, UInt8 socket,
	UInt8 ddpType)
{
	if (!addr || !name)
		return 0;
	NBPAddress nbp;
	OTByteCount length = OTInitNBPAddress(&nbp, name) - sizeof(nbp.fAddressType);
	memset(addr, 0, sizeof(*addr));
	addr->fAddressType = AF_ATALK_DDPNBP;
	addr->fNetwork = net;
	addr->fNodeID = node;
	addr->fSocket = socket;
	addr->fDDPType = ddpType;
	memcpy(addr->fNBPNameBuffer, nbp.fNBPNameBuffer, length);
	return offsetof(DDPNBPAddress, fNBPNameBuffer) + length;
}

Boolean OTCompareDDPAddresses(const DDPAddress* addr1, const DDPAddress* addr2)
{
	return addr1 && addr2 && addr1->fAddressType == addr2->fAddressType &&
		addr1->fNetwork == addr2->fNetwork && addr1->fNodeID == addr2->fNodeID &&
		addr1->fSocket == addr2->fSocket && addr1->fDDPType == addr2->fDDPType;
}

void OTInitNBPEntity(NBPEntity* entity)
{
	if (entity)
		memset(entity, 0, sizeof(*entity));
}

enum { NBPParts = 3 };

static Boolean splitEntity(const NBPEntity* entity, const UInt8* parts[NBPParts], size_t lengths[NBPParts])
{
	if (!entity)
		return false;
	size_t pos = 0;
	for (unsigned i = 0; i < NBPParts; ++i) {
		if (pos == sizeof(entity->fEntity))
			return false;
		lengths[i] = entity->fEntity[pos++];
		if (lengths[i] > kNBPMaxNameLength || lengths[i] > sizeof(entity->fEntity) - pos)
			return false;
		parts[i] = &entity->fEntity[pos];
		pos += lengths[i];
	}
	return true;
}

static void setEntity(NBPEntity* entity, const UInt8* parts[NBPParts], const size_t lengths[NBPParts])
{
	NBPEntity next = { { 0 } };
	size_t pos = 0;
	for (unsigned i = 0; i < NBPParts; ++i) {
		next.fEntity[pos++] = lengths[i];
		memcpy(&next.fEntity[pos], parts[i], lengths[i]);
		pos += lengths[i];
	}
	*entity = next;
}

OTByteCount OTGetNBPEntityLengthAsAddress(const NBPEntity* entity)
{
	const UInt8* parts[NBPParts];
	size_t lengths[NBPParts];
	return splitEntity(entity, parts, lengths) ? lengths[0] + lengths[1] + lengths[2] + 2 : 0;
}

OTByteCount OTSetAddressFromNBPEntity(UInt8* nameBuf, const NBPEntity* entity)
{
	const UInt8* parts[NBPParts];
	size_t lengths[NBPParts];
	if (!nameBuf || !splitEntity(entity, parts, lengths))
		return 0;

	// GUESS: The NBP address length counts the separators and excludes the C terminator.
	UInt8 address[kNBPMaxEntityLength];
	size_t pos = 0;
	for (unsigned i = 0; i < NBPParts; ++i) {
		if (i)
			address[pos++] = i == 1 ? ':' : '@';
		memcpy(address + pos, parts[i], lengths[i]);
		pos += lengths[i];
	}
	memcpy(nameBuf, address, pos);
	return pos;
}

Boolean OTSetNBPEntityFromAddress(NBPEntity* entity, const UInt8* addrBuf, OTByteCount len)
{
	if (!entity || !addrBuf || len > kNBPMaxEntityLength)
		return false;
	const UInt8* separator = memchr(addrBuf, ':', len);
	if (!separator)
		return false;
	size_t remaining = len - (separator + 1 - addrBuf);
	const UInt8* zone = memchr(separator + 1, '@', remaining);
	if (!zone)
		return false;
	const UInt8* parts[NBPParts] = { addrBuf, separator + 1, zone + 1 };
	const size_t lengths[NBPParts] = { separator - addrBuf, zone - separator - 1, addrBuf + len - zone - 1 };
	for (unsigned i = 0; i < NBPParts; ++i) {
		if (lengths[i] > kNBPMaxNameLength || memchr(parts[i], '\0', lengths[i]))
			return false;
	}
	setEntity(entity, parts, lengths);
	return true;
}

OTByteCount OTSetAddressFromNBPString(UInt8* addrBuf, const char* name, SInt32 len)
{
	if (!name || len < -1)
		return 0;
	NBPEntity entity;
	size_t size = len == -1 ? strlen(name) : (size_t) len;
	if (size > kNBPMaxEntityLength || !OTSetNBPEntityFromAddress(&entity, (const UInt8*) name, size))
		return 0;
	return OTSetAddressFromNBPEntity(addrBuf, &entity);
}

static Boolean setPart(NBPEntity* entity, unsigned part, const char* value)
{
	const UInt8* parts[NBPParts];
	size_t lengths[NBPParts];
	if (!value || !splitEntity(entity, parts, lengths))
		return false;
	size_t size = strlen(value);
	if (size > kNBPMaxNameLength)
		return false;
	parts[part] = (const UInt8*) value;
	lengths[part] = size;
	setEntity(entity, parts, lengths);
	return true;
}

Boolean OTSetNBPName(NBPEntity* entity, const char* name) { return setPart(entity, 0, name); }
Boolean OTSetNBPType(NBPEntity* entity, const char* typeVal) { return setPart(entity, 1, typeVal); }
Boolean OTSetNBPZone(NBPEntity* entity, const char* zone) { return setPart(entity, 2, zone); }

static void extractPart(const NBPEntity* entity, unsigned part, char* out)
{
	const UInt8* parts[NBPParts];
	size_t lengths[NBPParts];
	if (!out)
		return;
	if (!splitEntity(entity, parts, lengths)) {
		*out = '\0';
		return;
	}
	memcpy(out, parts[part], lengths[part]);
	out[lengths[part]] = '\0';
}

void OTExtractNBPName(const NBPEntity* entity, char* name) { extractPart(entity, 0, name); }
void OTExtractNBPType(const NBPEntity* entity, char* typeVal) { extractPart(entity, 1, typeVal); }
void OTExtractNBPZone(const NBPEntity* entity, char* zone) { extractPart(entity, 2, zone); }

#endif
