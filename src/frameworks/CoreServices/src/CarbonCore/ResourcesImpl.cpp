/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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
#include "ResourcesImpl.h"
#include <CarbonCore/Endian.h>
#include <stdexcept>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/xattr.h>
#include <memory>
#include <limits>

// Resource fork format: a 16-byte big-endian file header, a data section,
// and a resource map with type/reference/name lists. The type list starts
// with a 16-bit count; reference offsets are relative to the type-list start.
// https://developer.apple.com/library/archive/documentation/mac/MoreToolbox/MoreToolbox-99.html
namespace {
bool inRange(size_t offset, size_t count, size_t length)
{
	return offset <= length && count <= length - offset;
}

uint16_t be16(const uint8_t* p)
{
	return (uint16_t(p[0]) << 8) | p[1];
}
uint32_t be24(const uint8_t* p)
{
	return (uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | p[2];
}
uint32_t be32(const uint8_t* p)
{
	return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16)
		| (uint32_t(p[2]) << 8) | p[3];
}
}

bool Resources::m_createHandles = true;

Resources::Resources(const char* file, SInt8 openMode, bool resourceFork)
: m_file(file), m_resourceFork(resourceFork), m_openMode(openMode), m_attributes(0)
{
	if (openMode != fsWrPerm)
	{
		// Load existing resources
		loadResources();
	}
}

void Resources::loadResources()
{
	if (!m_resourceFork)
	{
		int fd = ::open(m_file.c_str(), O_RDONLY);
		if (fd == -1)
			throw OSErr(fnfErr);

		off_t size = ::lseek(fd, 0, SEEK_END);

		if (size <= 0 || static_cast<uintmax_t>(size) > std::numeric_limits<size_t>::max())
		{
			::close(fd);
			throw OSErr(eofErr);
		}

		void* map = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
		::close(fd);

		if (map == MAP_FAILED)
			throw OSErr(fnfErr);

		m_forkLength = size;
		try
		{
			loadResources(static_cast<uint8_t*>(map), size);
			::munmap(map, size);
		}
		catch(...)
		{
			::munmap(map, size);
			throw;
		}
	}
	else
	{
		ssize_t s = ::getxattr(m_file.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);
		if (s < 0)
			throw OSErr(eofErr);

		std::unique_ptr<uint8_t[]> buf(new uint8_t[s]);
		s = ::getxattr(m_file.c_str(), "com.apple.ResourceFork", buf.get(), s, 0, 0);
		if (s < 0)
			throw OSErr(eofErr);

		m_forkLength = s;
		loadResources(buf.get(), s);
	}
}

Resources::ResourceData::ResourceData(ResourceData&& that)
{
	id = that.id;
	type = that.type;
	name = std::move(that.name);
	dataBacking = std::move(that.dataBacking);
	attributes = that.attributes;
	data = that.data;
	parent = that.parent;
	that.data = nullptr;
}

Resources::ResourceData::ResourceData(Handle inData)
{
	this->data = inData;
	dataChanged();
}

Resources::ResourceData::~ResourceData()
{
	if (data)
		DisposeHandle(data);
}

Handle Resources::ResourceData::getHandle()
{
	if (!data)
	{
		// With SetResLoad(false) the handle is handed out empty; LoadResource() or a later Get...Resource() with loading
		// on fills it.
		if (m_createHandles)
		{
			PtrToHand(dataBacking.data(), &data, dataBacking.size());
			flipLoadedData();
		}
		else
			data = NewEmptyHandle();
		parent->m_handleMap.insert({ data, this });
	}
	else if (m_createHandles)
		load();
	return data;
}

void Resources::ResourceData::load()
{
	if (data && !*data)
	{
		// (also gives a zero-length resource its non-NULL block)
		ReallocateHandle(data, dataBacking.size());
		if (!dataBacking.empty())
			memcpy(*data, dataBacking.data(), dataBacking.size());
		flipLoadedData();
	}
}

// The data of a resource file is in big endian order. A type whose data holds numbers has a flipper installed with
// CoreEndianInstallFlipper() for the resource manager domain, which turns the data just read into the byte order of
// the machine; the types without a flipper are handed out as they are in the file.
void Resources::ResourceData::flipLoadedData()
{
	if (data && *data && !dataBacking.empty())
		CoreEndianFlipData('rsrc', type, id, *data, dataBacking.size(), false);
}

void Resources::ResourceData::releaseHandle(bool freeMemory)
{
	if (data)
	{
		if (freeMemory)
			DisposeHandle(data);
		parent->m_handleMap.erase(data);
		data = nullptr;
	}
}

void Resources::ResourceData::dataChanged()
{
	if (data)
		dataBacking.assign(*data, *data + GetHandleSize(data));
}

void Resources::loadResources(const uint8_t* mem, size_t length)
{
	m_resourceTypes.clear();
	m_handleMap.clear();
	m_attributes = 0;
	if (!mem || !inRange(0, 16, length))
		throw OSErr(eofErr);

	const size_t dataOffset = be32(mem);
	const size_t mapOffset = be32(mem + 4);
	const size_t dataLength = be32(mem + 8);
	const size_t mapLength = be32(mem + 12);
	if (!inRange(dataOffset, dataLength, length) ||
		!inRange(mapOffset, mapLength, length) || mapLength < 30)
		throw OSErr(eofErr);

	const uint8_t* map = mem + mapOffset;
	m_attributes = static_cast<ResFileAttributes>(be16(map + 22));
	const size_t typeOffset = be16(map + 24);
	const size_t nameOffset = be16(map + 26);
	if (!inRange(typeOffset, 2, mapLength) || nameOffset > mapLength)
		throw OSErr(eofErr);

	const size_t numTypesField = be16(map + typeOffset);
	const size_t numTypes = numTypesField == 0xffff ? 0 : numTypesField + 1;
	if (numTypes > (mapLength - typeOffset - 2) / 8)
		throw OSErr(eofErr);

	for (size_t i = 0; i < numTypes; ++i)
	{
		const size_t typePos = typeOffset + 2 + i * 8;
		const uint32_t type = be32(map + typePos);
		const size_t count = static_cast<size_t>(be16(map + typePos + 4)) + 1;
		const size_t refOffset = be16(map + typePos + 6);
		if (refOffset > mapLength - typeOffset ||
			count > (mapLength - typeOffset - refOffset) / 12)
			throw OSErr(eofErr);

		ResourceTypeData typeData;
		typeData.type = type;
		for (size_t j = 0; j < count; ++j)
		{
			const uint8_t* reference = map + typeOffset + refOffset + j * 12;
			ResourceData res;
			res.id = static_cast<ResID>(be16(reference));
			const size_t nameRel = be16(reference + 2);
			res.attributes = static_cast<ResAttributes>(reference[4]);
			const size_t resourceOffset = be24(reference + 5);

			if (nameRel != 0xffff)
			{
				if (nameRel > mapLength - nameOffset ||
					!inRange(nameOffset + nameRel, 1, mapLength))
					throw OSErr(eofErr);
				const size_t namePos = nameOffset + nameRel;
				const size_t nameLength = map[namePos];
				if (!inRange(namePos + 1, nameLength, mapLength))
					throw OSErr(eofErr);
				res.name.assign(reinterpret_cast<const char*>(map + namePos + 1), nameLength);
			}

			if (!inRange(resourceOffset, 4, dataLength))
				throw OSErr(eofErr);
			const size_t blockLength = be32(mem + dataOffset + resourceOffset);
			if (!inRange(resourceOffset + 4, blockLength, dataLength))
				throw OSErr(eofErr);
			const uint8_t* block = mem + dataOffset + resourceOffset + 4;
			res.dataBacking.assign(block, block + blockLength);
			res.type = type;
			res.parent = this;
			typeData.resources.emplace_back(std::make_unique<ResourceData>(std::move(res)));
			ResourceData* entry = typeData.resources.back().get();
			typeData.idMap.emplace(entry->id, entry);
			typeData.nameMap.emplace(entry->name, entry);
		}
		// A resource has no handle until the first Get...Resource() asks for it (see ResourceData::getHandle())
		m_resourceTypes.emplace(type, std::move(typeData));
	}
}

void Resources::setCreateHandles(bool create)
{
	m_createHandles = create;
}

bool Resources::createHandles()
{
	return m_createHandles;
}

void Resources::add(ResType type, ResID id, const char* name, Handle data)
{
	auto itType = m_resourceTypes.find(type);
	if (itType == m_resourceTypes.end())
	{
		itType = m_resourceTypes.insert({ type, ResourceTypeData{ type } }).first;
	}

	ResourceData rd(data);

	rd.id = id;
	rd.type = type;
	rd.name = name;
	rd.attributes = 0;
	rd.parent = this;

	itType->second.resources.push_back(std::make_unique<ResourceData>(std::move(rd)));

	ResourceData* rdPtr = itType->second.resources.back().get();
	itType->second.idMap.insert({ id, rdPtr });
	itType->second.nameMap.insert({ name, rdPtr });
	m_handleMap.insert({ data, rdPtr });
}

void Resources::remove(Handle data)
{
	auto it = m_handleMap.find(data);
	if (it == m_handleMap.end())
		return;

	auto itType = m_resourceTypes.find(it->second->type);
	if (itType == m_resourceTypes.end())
		return;

	itType->second.idMap.erase(it->second->id);
	itType->second.nameMap.erase(it->second->name);
	m_handleMap.erase(data);

	auto& resources = itType->second.resources;
	for (size_t i = 0; i < resources.size(); i++)
	{
		if (resources[i].get() == it->second)
		{
			resources.erase(resources.begin() + i);
			break;
		}
	}
}

Resources::ResourceData* Resources::dataByHandle(Handle h)
{
	auto it = m_handleMap.find(h);
	if (it == m_handleMap.end())
		return nullptr;
	return it->second;
}

// Both files are newly parsed and have no resource handles yet.
void Resources::addMissingResourcesFrom(Resources& fallback)
{
	for (auto& [type, fallbackData] : fallback.m_resourceTypes)
	{
		auto& typeData = m_resourceTypes.try_emplace(type, ResourceTypeData{ type }).first->second;
		for (auto& resource : fallbackData.resources)
		{
			if (typeData.idMap.count(resource->id))
				continue;

			ResourceData* entry = resource.get();
			entry->parent = this;
			typeData.resources.push_back(std::move(resource));
			typeData.idMap.emplace(entry->id, entry);
			typeData.nameMap.emplace(entry->name, entry);
		}
	}
}

void Resources::save()
{
	// TODO
}
