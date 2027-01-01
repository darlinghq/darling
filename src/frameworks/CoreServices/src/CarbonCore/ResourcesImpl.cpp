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
#include "FileContent.h"
#include <CarbonCore/Endian.h>
#include <CarbonCore/MacErrors.h>
#include <stdexcept>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/xattr.h>
#include <memory>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <limits>

// MacMemory.cpp: the resource bit of a handle's state. Not part of the public interface.
extern "C" void _MemorySetResourceHandle(Handle h, bool resource);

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
	const std::string content = fsContentPath(m_file);
	if (!m_resourceFork)
	{
		int fd = ::open(content.c_str(), O_RDONLY);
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
		ssize_t s = ::getxattr(content.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);
		if (s < 0)
			throw OSErr(eofErr);

		std::unique_ptr<uint8_t[]> buf(new uint8_t[s]);
		s = ::getxattr(content.c_str(), "com.apple.ResourceFork", buf.get(), s, 0, 0);
		if (s < 0)
			throw OSErr(eofErr);

		m_forkLength = s;
		loadResources(buf.get(), s);
	}
}

uint64_t Resources::ResourceData::nextSerial()
{
	static std::atomic<uint64_t> next(1);
	return next++;
}

Resources::ResourceData::ResourceData(ResourceData&& that)
{
	id = that.id;
	type = that.type;
	name = std::move(that.name);
	dataBacking = std::move(that.dataBacking);
	attributes = that.attributes;
	mapEntry = that.mapEntry;
	data = that.data;
	unpacked = std::move(that.unpacked);
	parent = that.parent;
	that.data = nullptr;
}

Resources::ResourceData::ResourceData(Handle inData)
{
	this->data = inData;
}

Resources::ResourceData::~ResourceData()
{
	if (data)
		DisposeHandle(data);
}

// Compressed resources. A resource with the compressed attribute whose data starts with the signature below is stored packed; a
// decompressor, a 'dcmp' resource named in the header, unpacks it as it is loaded.
// QUIRK: not documented by Apple. Evidence: the public format description https://formats.kaitai.io/compressed_resource/ (tier 3).
// The header is 18 bytes: the signature 0xA89F6572, its length (18), its type (8 or 9), a byte, the unpacked length, and six bytes that
// depend on the type, of which the decompressor's ID is the third and fourth (type 8) or the first and second (type 9).
// Test: tests/m68k-classic/dcmp1
namespace
{
	const size_t kCompressedHeaderLength = 18;
	const uint8_t kResCompressed = 0x01;
	bool g_classic = false;
	Resources::Decompressor g_decompressor = nullptr;
	Resources::Loader g_loader = nullptr;

	uint32_t headerLong(const std::vector<uint8_t>& d, size_t at)
	{
		return (uint32_t) d[at] << 24 | (uint32_t) d[at + 1] << 16 | (uint32_t) d[at + 2] << 8 | d[at + 3];
	}
}

void Resources::setClassic(bool classic)
{
	g_classic = classic;
}

void Resources::setDecompressor(Decompressor decompressor)
{
	g_decompressor = decompressor;
}

void Resources::setLoader(Loader loader)
{
	g_loader = loader;
}

bool Resources::ResourceData::compressed() const
{
	return g_classic && (attributes & kResCompressed) && dataBacking.size() >= kCompressedHeaderLength
		&& headerLong(dataBacking, 0) == 0xA89F6572;
}

size_t Resources::ResourceData::size() const
{
	return compressed() ? headerLong(dataBacking, 8) : dataBacking.size();
}

OSErr Resources::ResourceData::unpackError() const
{
	return failed;
}

const std::vector<uint8_t>* Resources::ResourceData::content(bool& gone)
{
	gone = false;
	failed = noErr;
	if (!compressed())
		return &dataBacking;
	const size_t length = headerLong(dataBacking, 8);
	if (!unpacked.empty() && unpacked.size() == length)
		return &unpacked;

	// (another thread that unpacks it meanwhile is not this one asking again)
	const pthread_t self = pthread_self();
	if (std::find(unpackers.begin(), unpackers.end(), self) != unpackers.end())
	{
		failed = CantDecompress;
		return nullptr;
	}

	const uint8_t headerType = dataBacking[6];
	// an application cannot have a resource of more than 16 MB: the resource map's offsets have 24 bits
	if (dataBacking[4] != 0 || dataBacking[5] != kCompressedHeaderLength || (headerType != 8 && headerType != 9) || length > 0xFFFFFF)
	{
		failed = badExtResource;
		return nullptr;
	}
	const size_t idAt = headerType == 8 ? 14 : 12;
	const SInt16 dcmpID = (SInt16) (dataBacking[idAt] << 8 | dataBacking[idAt + 1]);
	std::vector<uint8_t> out(length);
	const std::vector<uint8_t> packed(dataBacking);  // a copy: the resource may go while the decompressor runs
	const ResType ownType = type;
	const uint64_t ownSerial = serial;
	unpackers.push_back(self);
	const OSErr err = g_decompressor ? g_decompressor(dcmpID, packed.data(), packed.size(), out.data(), out.size()) : CantDecompress;
	if (!_ResourceStillThere(this, ownSerial, ownType, nullptr))
	{
		gone = true;
		return nullptr;
	}
	unpackers.erase(std::find(unpackers.begin(), unpackers.end(), self));
	if (err != noErr)
	{
		fprintf(stderr, "Resource Manager: cannot decompress '%c%c%c%c' %d with 'dcmp' %d (error %d)\n",
			(char) (type >> 24), (char) (type >> 16), (char) (type >> 8), (char) type, id, dcmpID, err);
		failed = err;
		return nullptr;
	}
	unpacked.swap(out);
	return &unpacked;
}

Handle Resources::ResourceData::getHandle(OSErr& error)
{
	bool gone = false;
	const bool made = !data;
	error = noErr;

	if (!data && m_createHandles && g_loader)
	{
		// the loader finds the resource of the handle it is given, so the handle has to be known first
		data = NewEmptyHandle();
		parent->m_handleMap.insert({ data, this });
		if (!load())
		{
			error = resNotFound;
			return nullptr;
		}
		if (data && !*data && unpackError() != noErr)
		{
			error = unpackError();
			releaseHandle(true);
			return nullptr;
		}
	}
	else if (!data && m_createHandles)
	{
		const std::vector<uint8_t>* bytes = content(gone);
		if (gone)
		{
			error = resNotFound;
			return nullptr;
		}
		// another thread may have made the handle while the decompressor ran: there is one handle for a resource
		if (!data)
		{
			if (!bytes)
			{
				error = unpackError();
				return nullptr;
			}
			PtrToHand(bytes->data(), &data, bytes->size());
			flipLoadedData();
			parent->m_handleMap.insert({ data, this });
		}
	}
	else if (!data)
	{
		// With SetResLoad(false) the handle is handed out empty; LoadResource() or a later Get...Resource() with loading
		// on fills it.
		data = NewEmptyHandle();
		parent->m_handleMap.insert({ data, this });
	}
	else if (m_createHandles)
	{
		if (!load())
		{
			error = resNotFound;
			return nullptr;
		}
		// a handle left empty by an earlier call with SetResLoad(false) is not handed out when the content cannot be had
		if (data && !*data && unpackError() != noErr)
		{
			error = unpackError();
			return nullptr;
		}
	}
	if (!data)  // released while it was being loaded
		error = resNotFound;
	else if (made)
		_MemorySetResourceHandle(data, true);  // HGetState() tells a resource's handle from another by this
	return data;
}

bool Resources::ResourceData::load()
{
	if (data && !*data && g_loader)
	{
		const Handle handle = data;
		const ResType ownType = type;
		const uint64_t ownSerial = serial;
		const unsigned reads = fileReads;
		g_loader(handle);
		if (!_ResourceStillThere(this, ownSerial, ownType, handle))
			return false;
		if (*handle)
		{
			// what the loader wrote is in the file's byte order, unless it had the file read
			if (fileReads == reads)
				flipLoadedData();
			return true;
		}
	}
	if (data && !*data)
	{
		// (also gives a zero-length resource its non-NULL block)
		bool gone;
		const std::vector<uint8_t>* bytes = content(gone);
		if (gone)
			return false;
		// another thread may have filled or released the handle while the decompressor ran
		if (!bytes || !data || *data)
			return true;
		ReallocateHandle(data, bytes->size());
		if (!bytes->empty())
			memcpy(*data, bytes->data(), bytes->size());
		flipLoadedData();
		++fileReads;
	}
	return true;
}

// The data of a resource file is in big endian order. A type whose data holds numbers has a flipper installed with
// CoreEndianInstallFlipper() for the resource manager domain, which turns the data just read into the byte order of
// the machine; the types without a flipper are handed out as they are in the file. dataChanged() runs it for the way back.
void Resources::ResourceData::flipLoadedData()
{
	const long length = data && *data ? GetHandleSize(data) : 0;
	if (length != 0)
		CoreEndianFlipData('rsrc', type, id, *data, length, false);
}

void Resources::ResourceData::releaseHandle(bool freeMemory)
{
	if (data)
	{
		if (freeMemory)
			DisposeHandle(data);
		else
			_MemorySetResourceHandle(data, false);  // detached or removed: the program's own handle from here on
		parent->m_handleMap.erase(data);
		data = nullptr;
	}
}

void Resources::ResourceData::dataChanged()
{
	if (!data || !*data)
		return;
	// what the program changed is stored as it is
	if (compressed())
		attributes &= ~kResCompressed;
	unpacked.clear();
	dataBacking.assign(*data, *data + GetHandleSize(data));
	// back to the big endian order of the file; data that the flipper of its type does not accept is kept as it is
	if (!dataBacking.empty())
	{
		std::vector<uint8_t> flipped(dataBacking);
		if (CoreEndianFlipData('rsrc', type, id, flipped.data(), flipped.size(), true) == noErr)
			dataBacking.swap(flipped);
	}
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
			res.mapEntry = static_cast<uint32_t>(reference - map);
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
	rd.attributes = resChanged;  // to be written by UpdateResFile or CloseResFile
	rd.parent = this;
	m_changed = true;

	rd.dataChanged();
	itType->second.resources.push_back(std::make_unique<ResourceData>(std::move(rd)));

	ResourceData* rdPtr = itType->second.resources.back().get();
	itType->second.idMap.insert({ id, rdPtr });
	m_handleMap.insert({ data, rdPtr });
	_MemorySetResourceHandle(data, true);
}

// The handle stays: RemoveResource takes the resource out of the map, and its handle becomes the caller's, who disposes of
// it with DisposeHandle (Inside Macintosh: More Macintosh Toolbox, Resource Manager, "RemoveResource").
bool Resources::remove(Handle data)
{
	auto it = m_handleMap.find(data);
	if (it == m_handleMap.end())
		return false;
	ResourceData* removed = it->second;

	auto itType = m_resourceTypes.find(removed->type);
	if (itType == m_resourceTypes.end())
		return false;

	itType->second.idMap.erase(removed->id);
	removed->releaseHandle(false);
	m_changed = true;

	auto& resources = itType->second.resources;
	for (size_t i = 0; i < resources.size(); i++)
	{
		if (resources[i].get() == removed)
		{
			resources.erase(resources.begin() + i);
			break;
		}
	}
	return true;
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
		}
	}
}

namespace {
void append16(std::vector<uint8_t>& out, uint16_t value)
{
	out.push_back(static_cast<uint8_t>(value >> 8));
	out.push_back(static_cast<uint8_t>(value));
}

void append24(std::vector<uint8_t>& out, uint32_t value)
{
	out.push_back(static_cast<uint8_t>(value >> 16));
	out.push_back(static_cast<uint8_t>(value >> 8));
	out.push_back(static_cast<uint8_t>(value));
}

void put16(std::vector<uint8_t>& out, size_t at, uint16_t value)
{
	out[at] = static_cast<uint8_t>(value >> 8);
	out[at + 1] = static_cast<uint8_t>(value);
}

void put32(std::vector<uint8_t>& out, size_t at, uint32_t value)
{
	out[at] = static_cast<uint8_t>(value >> 24);
	out[at + 1] = static_cast<uint8_t>(value >> 16);
	out[at + 2] = static_cast<uint8_t>(value >> 8);
	out[at + 3] = static_cast<uint8_t>(value);
}

bool writeAll(int fd, const uint8_t* bytes, size_t length)
{
	while (length != 0)
	{
		ssize_t done = ::write(fd, bytes, length);

		if (done < 0 && errno == EINTR)
			continue;
		if (done <= 0)
			return false;
		bytes += done;
		length -= static_cast<size_t>(done);
	}
	return true;
}
}

OSErr Resources::save()
{
	const std::string content = fsContentPath(m_file);
	if (m_openMode == fsRdPerm)
		return wrPermErr;

	try
	{
		// A resource marked as changed is written with what its handle holds now
		for (auto& entry : m_resourceTypes)
			for (auto& resource : entry.second.resources)
				if (resource->attributes & resChanged)
					resource->dataChanged();

		std::vector<ResourceTypeData*> types;
		size_t resourceCount = 0, nameLength = 0, dataLength = 0;

		types.reserve(m_resourceTypes.size());
		// A type whose last resource was removed is left out of the map.
		for (auto& entry : m_resourceTypes)
			if (!entry.second.resources.empty())
				types.push_back(&entry.second);
		std::sort(types.begin(), types.end(), [](const ResourceTypeData* a, const ResourceTypeData* b) { return a->type < b->type; });
		for (const ResourceTypeData* type : types)
		{
			if (type->resources.size() > 0x10000)
				return paramErr;
			resourceCount += type->resources.size();
			for (const auto& resource : type->resources)
			{
				if (resource->name.size() > 255 || resource->dataBacking.size() > UINT32_MAX)
					return paramErr;
				if (!resource->name.empty())
					nameLength += 1 + resource->name.size();
				dataLength += 4 + resource->dataBacking.size();
			}
		}
		if (types.size() > 0x10000 || resourceCount > (SIZE_MAX - 2 - 8 * types.size()) / 12 ||
			dataLength > 0xFFFFFF || nameLength > 0xFFFF)
			return paramErr;

		const size_t dataOffset = 256;
		const size_t typeOffset = 28;
		const size_t typeListLength = 2 + 8 * types.size() + 12 * resourceCount;
		const size_t nameOffset = typeOffset + typeListLength;
		const size_t mapLength = nameOffset + nameLength;
		const size_t mapOffset = dataOffset + dataLength;
		if (typeListLength > 0xFFFF || nameOffset > 0xFFFF || mapOffset > UINT32_MAX || mapLength > UINT32_MAX ||
			mapOffset > SIZE_MAX - mapLength)
			return paramErr;

		std::vector<uint8_t> fork(mapOffset + mapLength, 0);
		put32(fork, 0, static_cast<uint32_t>(dataOffset));
		put32(fork, 4, static_cast<uint32_t>(mapOffset));
		put32(fork, 8, static_cast<uint32_t>(dataLength));
		put32(fork, 12, static_cast<uint32_t>(mapLength));
		memcpy(fork.data() + mapOffset, fork.data(), 16);
		put16(fork, mapOffset + 22, static_cast<uint16_t>(m_attributes));
		put16(fork, mapOffset + 24, static_cast<uint16_t>(typeOffset));
		put16(fork, mapOffset + 26, static_cast<uint16_t>(nameOffset));

		std::vector<uint8_t> typeList;
		std::vector<uint8_t> names;
		typeList.reserve(typeListLength);
		names.reserve(nameLength);
		append16(typeList, types.empty() ? 0xFFFF : static_cast<uint16_t>(types.size() - 1));
		size_t referenceOffset = 2 + 8 * types.size();
		for (const ResourceTypeData* type : types)
		{
			typeList.push_back(static_cast<uint8_t>(type->type >> 24));
			typeList.push_back(static_cast<uint8_t>(type->type >> 16));
			typeList.push_back(static_cast<uint8_t>(type->type >> 8));
			typeList.push_back(static_cast<uint8_t>(type->type));
			append16(typeList, static_cast<uint16_t>(type->resources.size() - 1));
			append16(typeList, static_cast<uint16_t>(referenceOffset));
			referenceOffset += 12 * type->resources.size();
		}

		size_t resourceDataOffset = 0;
		for (const ResourceTypeData* type : types)
		{
			for (const auto& resource : type->resources)
			{
				append16(typeList, static_cast<uint16_t>(resource->id));
				if (resource->name.empty())
					append16(typeList, 0xFFFF);
				else
				{
					append16(typeList, static_cast<uint16_t>(names.size()));
					names.push_back(static_cast<uint8_t>(resource->name.size()));
					names.insert(names.end(), resource->name.begin(), resource->name.end());
				}
				// resChanged only marks a resource to be written; it is not kept in the file.
				typeList.push_back(static_cast<uint8_t>(resource->attributes & ~resChanged));
				append24(typeList, static_cast<uint32_t>(resourceDataOffset));
				typeList.insert(typeList.end(), 4, 0);

				put32(fork, dataOffset + resourceDataOffset, static_cast<uint32_t>(resource->dataBacking.size()));
				if (!resource->dataBacking.empty())
					memcpy(fork.data() + dataOffset + resourceDataOffset + 4, resource->dataBacking.data(), resource->dataBacking.size());
				resourceDataOffset += 4 + resource->dataBacking.size();
			}
		}
		memcpy(fork.data() + mapOffset + typeOffset, typeList.data(), typeList.size());
		if (!names.empty())
			memcpy(fork.data() + mapOffset + nameOffset, names.data(), names.size());

		bool ok;
		if (m_resourceFork)
		{
			// setxattr() writes the resource fork from its position and leaves what was behind it (setxattr(2)): a fork
			// that got shorter is removed first, or the file would not end where its header says
			const ssize_t was = ::getxattr(content.c_str(), "com.apple.ResourceFork", nullptr, 0, 0, 0);

			ok = was <= static_cast<ssize_t>(fork.size()) || removexattr(content.c_str(), "com.apple.ResourceFork", 0) == 0;
			ok = ok && setxattr(content.c_str(), "com.apple.ResourceFork", fork.data(), fork.size(), 0, 0) == 0;
		}
		else
		{
			int fd = ::open(content.c_str(), O_WRONLY | O_TRUNC);
			ok = fd >= 0 && writeAll(fd, fork.data(), fork.size());
			if (fd >= 0 && ::close(fd) != 0)
				ok = false;
		}
		if (!ok)
			return ioErr;
		m_forkLength = fork.size();
		for (auto& entry : m_resourceTypes)
			for (auto& resource : entry.second.resources)
				resource->attributes &= ~resChanged;
		m_changed = false;
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}
