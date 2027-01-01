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

#ifndef _CS_RESOURCES_IMPL_H
#define _CS_RESOURCES_IMPL_H
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacMemory.h>
#include <string>
#include <stdint.h>
#include <vector>
#include <memory>
#include <list>
#include <unordered_map>
#include <pthread.h>

class Resources
{
public:
	Resources(const char* file, SInt8 openMode, bool resourceFork);

	struct ResourceData
	{
		ResID id;
		ResType type;
		std::string name;
		ResAttributes attributes;
		const uint64_t serial = nextSerial();  // no two resources have the same, unlike their addresses over time
		uint32_t mapEntry = 0;  // offset of the reference list entry in the map as read, 0 for a resource added since
		std::vector<uint8_t> dataBacking;
		Resources* parent;

		static uint64_t nextSerial();
		ResourceData() {}
		ResourceData(Handle inData);
		ResourceData(const ResourceData& that) = delete;
		ResourceData(ResourceData&& that);
		~ResourceData();

		// NULL, with the reason in error, when the resource is stored compressed and cannot be unpacked, or when the loader or the
		// decompressor closed or released it
		Handle getHandle(OSErr& error);
		// How long the resource is once unpacked, which is its stored length unless it is stored compressed
		size_t size() const;
		OSErr unpackError() const;
		// Fills the handle again if it was emptied (EmptyHandle) or made empty by SetResLoad(false). False when the resource is
		// gone afterwards (see _ResourceStillThere): the object must then not be used
		bool load();
		void flipLoadedData();
		void releaseHandle(bool freeMemory);
		void dataChanged();
private:
		bool compressed() const;
		// The resource's bytes: dataBacking, or what its decompressor makes of it; NULL if that fails, with gone set when the
		// decompressor closed or removed the resource
		const std::vector<uint8_t>* content(bool& gone);
		std::vector<uint8_t> unpacked;
		OSErr failed = noErr;
		// how often load() read the file's bytes itself, also from inside the loader
		unsigned fileReads = 0;
		// set while the decompressor runs: it may ask for this very resource, as its own code or that of one it uses
		std::vector<pthread_t> unpackers;
		Handle data = nullptr;
	};

	struct ResourceTypeData
	{
		ResType type;
		std::vector<std::unique_ptr<ResourceData>> resources;
		std::unordered_map<ResID, ResourceData*> idMap;
	};

	ResFileAttributes attributes() const { return m_attributes; }
	void setAttributes(ResFileAttributes a) { m_attributes = a; }

	std::unordered_map<ResType, ResourceTypeData>& data() { return m_resourceTypes; }
	ResourceData* dataByHandle(Handle h);
	std::unordered_map<Handle, ResourceData*>& handleMap() { return m_handleMap; }

	const std::string& file() const { return m_file; }
	bool isResourceFork() const { return m_resourceFork; }
	// The file whose resource fork this resource file stands for, when the fork was read from a file of another name (the launcher
	// of classic programs opens a sidecar or a decoded copy for the application's own file), and the length of what was read. Empty
	// and 0 for a resource file that is what it says it is.
	const std::string& standsFor() const { return m_standsFor; }
	void setStandsFor(const std::string& path) { m_standsFor = path; }
	uint64_t forkLength() const { return m_forkLength; }
	SInt8 openMode() const { return m_openMode; }

	void addMissingResourcesFrom(Resources& fallback);
	OSErr save();
	// Resources were added, removed or changed since the file was last written: CloseResFile writes it
	void markChanged() { m_changed = true; }
	bool changed() const { return m_changed; }
	void add(ResType type, ResID id, const char* name, Handle data);
	bool remove(Handle data);

	// Unpacks a compressed resource: packed is the whole stored data, header included, out has the unpacked length the header gives
	typedef OSErr (*Decompressor)(SInt16 dcmpID, const uint8_t* packed, size_t packedLength, uint8_t* out, size_t outLength);
	// For a process of the classic Mac OS, the only one whose Resource Manager knows compressed resources
	static void setClassic(bool classic);
	static void setDecompressor(Decompressor decompressor);
	// Every load of a resource into its empty handle goes through load(), whoever asked for the resource. A loader is asked first:
	// it may fill the handle itself. When it leaves the handle empty the bytes are read from the file.
	typedef void (*Loader)(Handle data);
	static void setLoader(Loader loader);
	static void setCreateHandles(bool create);
	static bool createHandles();
private:
	void loadResources();
	void loadResources(const uint8_t* mem, size_t length);
protected:
	std::string m_file;
	std::string m_standsFor;
	uint64_t m_forkLength = 0;
	const bool m_resourceFork;
	const SInt8 m_openMode;

	ResFileAttributes m_attributes;
	bool m_changed = false;
	
	std::unordered_map<ResType, ResourceTypeData> m_resourceTypes;
	std::unordered_map<Handle, ResourceData*> m_handleMap;
	static bool m_createHandles;

	friend struct ResourceData;
};

// The loader and the decompressor run code of the program without the Resource Manager's lock, and that code, or another
// thread meanwhile, may close the file or release or remove the resource. Whether the resource is still in a file that is
// open and, when handle is not NULL, still has that handle. Nothing of the resource is read unless it is.
bool _ResourceStillThere(const Resources::ResourceData* resource, uint64_t serial, ResType type, Handle handle);

#endif

