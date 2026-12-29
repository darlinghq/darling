/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// system_profiler: the text reports for SPHardwareDataType, SPSoftwareDataType
// and SPDisplaysDataType. Every value comes from what the system itself reports
// (sysctl, gethostuuid(), the SystemVersion.plist dictionary, uname, the
// IORegistry and CoreGraphics), so the platform identity configured in
// org.darlinghq.platform shows up here as it does everywhere else. Other data
// types are accepted and print nothing.

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPriv.h>
#include <IOKit/IOKitLib.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <uuid/uuid.h>

static void print_hardware(void)
{
	char model[128];
	char cpu[256];
	size_t len;
	int cores = 0;
	uint64_t memsize = 0;
	struct timespec wait = { 5, 0 };
	uuid_t uuid;

	printf("Hardware:\n\n");
	printf("    Hardware Overview:\n\n");

	len = sizeof(model);
	if (sysctlbyname("hw.model", model, &len, NULL, 0) == 0)
		printf("      Model Identifier: %s\n", model);

	len = sizeof(cpu);
	if (sysctlbyname("machdep.cpu.brand_string", cpu, &len, NULL, 0) == 0)
	{
#if defined(__arm64__)
		printf("      Chip: %s\n", cpu);
#else
		printf("      Processor Name: %s\n", cpu);
#endif
	}

	len = sizeof(cores);
	if (sysctlbyname("hw.physicalcpu", &cores, &len, NULL, 0) == 0 && cores > 0)
		printf("      Total Number of Cores: %d\n", cores);

	len = sizeof(memsize);
	if (sysctlbyname("hw.memsize", &memsize, &len, NULL, 0) == 0)
		printf("      Memory: %llu GB\n", (unsigned long long) (memsize >> 30));

	if (gethostuuid(uuid, &wait) == 0)
	{
		uuid_string_t string;
		uuid_unparse_upper(uuid, string);
		printf("      Hardware UUID: %s\n", string);
	}

	printf("\n");
}

static void print_software(void)
{
	struct utsname un;
	CFDictionaryRef dict = _CFCopySystemVersionDictionary();

	printf("Software:\n\n");
	printf("    System Software Overview:\n\n");

	if (dict != NULL)
	{
		char name[64], version[64], build[64];
		CFStringRef n = CFDictionaryGetValue(dict, _kCFSystemVersionProductNameKey);
		CFStringRef v = CFDictionaryGetValue(dict, _kCFSystemVersionProductVersionKey);
		CFStringRef b = CFDictionaryGetValue(dict, _kCFSystemVersionBuildVersionKey);

		if (n != NULL && v != NULL && b != NULL
			&& CFStringGetCString(n, name, sizeof(name), kCFStringEncodingUTF8)
			&& CFStringGetCString(v, version, sizeof(version), kCFStringEncodingUTF8)
			&& CFStringGetCString(b, build, sizeof(build), kCFStringEncodingUTF8))
		{
			printf("      System Version: %s %s (%s)\n", name, version, build);
		}
		CFRelease(dict);
	}

	if (uname(&un) == 0)
		printf("      Kernel Version: %s %s\n", un.sysname, un.release);

	printf("\n");
}

#define MAX_DISPLAYS 16
#define MAX_GPUS 16

// The CoreGraphics calls, loaded when needed so that the other data types work
// without a window system
struct display_info
{
	uint32_t vendor, product;
	size_t width, height;
	bool main, mirrored, builtin;
	uint64_t gpu; // registry ID of the IOPCIDevice, 0 if unknown
	char name[128];
};

static size_t find_displays(struct display_info* displays, size_t max)
{
	void* cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_LAZY);
	if (cg == NULL)
		return 0;

	int32_t (*list)(uint32_t, uint32_t*, uint32_t*) = dlsym(cg, "CGGetOnlineDisplayList");
	size_t (*width)(uint32_t) = dlsym(cg, "CGDisplayPixelsWide");
	size_t (*height)(uint32_t) = dlsym(cg, "CGDisplayPixelsHigh");
	uint32_t (*is_main)(uint32_t) = dlsym(cg, "CGDisplayIsMain");
	uint32_t (*is_mirrored)(uint32_t) = dlsym(cg, "CGDisplayIsInMirrorSet");
	uint32_t (*is_builtin)(uint32_t) = dlsym(cg, "CGDisplayIsBuiltin");
	uint32_t (*vendor)(uint32_t) = dlsym(cg, "CGDisplayVendorNumber");
	uint32_t (*model)(uint32_t) = dlsym(cg, "CGDisplayModelNumber");
	if (!list || !width || !height || !is_main || !is_mirrored || !is_builtin || !vendor || !model)
		return 0;

	uint32_t ids[MAX_DISPLAYS];
	uint32_t count = 0;
	if (list(MAX_DISPLAYS, ids, &count) != 0)
		return 0;

	size_t n = 0;
	for (uint32_t i = 0; i < count && i < MAX_DISPLAYS && n < max; i++, n++)
	{
		struct display_info* d = &displays[n];
		memset(d, 0, sizeof(*d));
		d->vendor = vendor(ids[i]);
		d->product = model(ids[i]);
		d->width = width(ids[i]);
		d->height = height(ids[i]);
		d->main = is_main(ids[i]);
		d->mirrored = is_mirrored(ids[i]);
		d->builtin = is_builtin(ids[i]);
		snprintf(d->name, sizeof(d->name), "Display");
	}
	return n;
}

// The number in a property: a CFNumber, or up to 4 little-endian bytes of CFData
// (the ids of a PCI device)
static bool number_value(CFTypeRef value, uint32_t* out)
{
	if (value == NULL)
		return false;
	if (CFGetTypeID(value) == CFNumberGetTypeID())
		return CFNumberGetValue((CFNumberRef) value, kCFNumberSInt32Type, out);
	if (CFGetTypeID(value) == CFDataGetTypeID() && CFDataGetLength((CFDataRef) value) == 4)
	{
		uint8_t b[4];
		CFDataGetBytes((CFDataRef) value, CFRangeMake(0, 4), b);
		*out = b[0] | b[1] << 8 | b[2] << 16 | (uint32_t) b[3] << 24;
		return true;
	}
	return false;
}

static bool number_property(io_registry_entry_t entry, CFStringRef key, uint32_t* out)
{
	CFTypeRef value = IORegistryEntryCreateCFProperty(entry, key, NULL, 0);
	bool ok = number_value(value, out);
	if (value != NULL)
		CFRelease(value);
	return ok;
}

// A NUL-terminated string held as CFData
static bool data_string_property(io_registry_entry_t entry, CFStringRef key, char* out, size_t size)
{
	CFTypeRef value = IORegistryEntryCreateCFProperty(entry, key, NULL, 0);
	bool ok = false;
	if (value != NULL && CFGetTypeID(value) == CFDataGetTypeID())
	{
		CFIndex length = CFDataGetLength((CFDataRef) value);
		if (length > 0)
		{
			snprintf(out, size, "%.*s", (int) length, (const char*) CFDataGetBytePtr((CFDataRef) value));
			ok = out[0] != '\0';
		}
	}
	if (value != NULL)
		CFRelease(value);
	return ok;
}

// The IOPCIDevice that is the entry itself or above it, 0 if there is none
static io_registry_entry_t pci_device_of(io_registry_entry_t entry)
{
	io_registry_entry_t current = entry;
	IOObjectRetain(current);
	while (current != 0)
	{
		io_name_t name;
		if (IOObjectGetClass(current, name) == KERN_SUCCESS && strcmp(name, "IOPCIDevice") == 0)
			return current;
		io_registry_entry_t parent = 0;
		kern_return_t kr = IORegistryEntryGetParentEntry(current, kIOServicePlane, &parent);
		IOObjectRelease(current);
		current = kr == KERN_SUCCESS ? parent : 0;
	}
	return 0;
}

// Takes the names, and the GPUs, of the CoreGraphics displays from the
// IODisplayConnect services with the same vendor and product
static void name_displays(struct display_info* displays, size_t count)
{
	io_iterator_t iterator = 0;
	if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IODisplayConnect"), &iterator) != KERN_SUCCESS)
		return;

	io_service_t service;
	while ((service = IOIteratorNext(iterator)) != 0)
	{
		uint32_t vendor = 0, product = 0;
		number_property(service, CFSTR("DisplayVendorID"), &vendor);
		number_property(service, CFSTR("DisplayProductID"), &product);
		CFTypeRef names = IORegistryEntryCreateCFProperty(service, CFSTR("DisplayProductName"), NULL, 0);

		for (size_t i = 0; i < count; i++)
		{
			struct display_info* d = &displays[i];
			if (vendor == 0 || d->vendor != vendor || d->product != product)
				continue;
			if (names != NULL && CFGetTypeID(names) == CFDictionaryGetTypeID())
			{
				CFTypeRef name = CFDictionaryGetValue((CFDictionaryRef) names, CFSTR("en_US"));
				if (name != NULL && CFGetTypeID(name) == CFStringGetTypeID())
					CFStringGetCString((CFStringRef) name, d->name, sizeof(d->name), kCFStringEncodingUTF8);
			}
			io_registry_entry_t pci = pci_device_of(service);
			if (pci != 0)
			{
				IORegistryEntryGetRegistryEntryID(pci, &d->gpu);
				IOObjectRelease(pci);
			}
		}

		if (names != NULL)
			CFRelease(names);
		IOObjectRelease(service);
	}
	IOObjectRelease(iterator);
}

static void print_memory(uint32_t megabytes)
{
	if (megabytes >= 1024 && megabytes % 1024 == 0)
		printf("      VRAM (Total): %u GB\n", megabytes / 1024);
	else
		printf("      VRAM (Total): %u MB\n", megabytes);
}

static void print_display(const struct display_info* d)
{
	printf("        %s:\n", d->name);
	printf("          Resolution: %zu x %zu\n", d->width, d->height);
	if (d->main)
		printf("          Main Display: Yes\n");
	printf("          Mirror: %s\n", d->mirrored ? "On" : "Off");
	printf("          Online: Yes\n");
	if (d->builtin)
		printf("          Connection Type: Internal\n");
}

static void print_displays(void)
{
	struct display_info displays[MAX_DISPLAYS];
	bool listed[MAX_DISPLAYS] = { false };
	size_t display_count = find_displays(displays, MAX_DISPLAYS);
	name_displays(displays, display_count);

	printf("Graphics/Displays:\n\n");

	io_iterator_t iterator = 0;
	if (IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOAccelerator"), &iterator) != KERN_SUCCESS)
		return;

	io_service_t accelerators[MAX_GPUS];
	size_t gpu_count = 0;
	io_service_t service;
	while (gpu_count < MAX_GPUS && (service = IOIteratorNext(iterator)) != 0)
		accelerators[gpu_count++] = service;
	IOObjectRelease(iterator);

	for (size_t i = 0; i < gpu_count; i++)
	{
		io_registry_entry_t pci = pci_device_of(accelerators[i]);
		io_registry_entry_t source = pci != 0 ? pci : accelerators[i];
		char model[256], location[64];
		bool has_model = pci != 0 && data_string_property(pci, CFSTR("model"), model, sizeof(model));
		uint32_t vendor = 0, device = 0, revision = 0, vram = 0;
		bool has_vendor = number_property(source, CFSTR("vendor-id"), &vendor);
		bool has_device = number_property(source, CFSTR("device-id"), &device);
		uint64_t registry_id = 0;
		IORegistryEntryGetRegistryEntryID(source, &registry_id);

		printf("    %s:\n\n", has_model ? model : "Display");
		if (has_model)
			printf("      Chipset Model: %s\n", model);
		printf("      Type: GPU\n");
		if (pci != 0)
		{
			CFTypeRef debug = IORegistryEntryCreateCFProperty(pci, CFSTR("pcidebug"), NULL, 0);
			if (debug != NULL && CFGetTypeID(debug) == CFStringGetTypeID()
				&& CFStringGetCString((CFStringRef) debug, location, sizeof(location), kCFStringEncodingUTF8))
			{
				// a GPU on bus 0 is part of the processor or chipset
				printf("      Bus: %s\n", strncmp(location, "0:", 2) == 0 ? "Built-In" : "PCIe");
			}
			if (debug != NULL)
				CFRelease(debug);
		}
		if (number_property(accelerators[i], CFSTR("VRAM,totalMB"), &vram))
			print_memory(vram);
		if (has_vendor)
		{
			const char* name = vendor == 0x10de ? "NVIDIA" : vendor == 0x1002 ? "AMD"
				: vendor == 0x8086 ? "Intel" : vendor == 0x106b ? "Apple" : NULL;
			if (name != NULL)
				printf("      Vendor: %s (0x%04x)\n", name, vendor);
		}
		if (has_device)
			printf("      Device ID: 0x%04x\n", device);
		if (pci != 0 && number_property(pci, CFSTR("revision-id"), &revision))
			printf("      Revision ID: 0x%04x\n", revision);
		if (has_vendor && vendor != 0x10de && vendor != 0x1002 && vendor != 0x8086 && vendor != 0x106b)
			printf("      Vendor ID: 0x%04x\n", vendor);

		// The displays of this GPU; those of no known GPU go with the first one
		bool heading = false;
		for (size_t j = 0; j < display_count; j++)
		{
			if (listed[j] || !(displays[j].gpu == registry_id || (i == 0 && displays[j].gpu == 0)))
				continue;
			if (!heading)
				printf("      Displays:\n");
			heading = true;
			print_display(&displays[j]);
			listed[j] = true;
		}
		printf("\n");

		if (pci != 0)
			IOObjectRelease(pci);
		IOObjectRelease(accelerators[i]);
	}
}

int main(int argc, char* argv[])
{
	if (argc <= 1)
	{
		print_displays();
		print_hardware();
		print_software();
		return 0;
	}

	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "SPHardwareDataType") == 0)
			print_hardware();
		else if (strcmp(argv[i], "SPSoftwareDataType") == 0)
			print_software();
		else if (strcmp(argv[i], "SPDisplaysDataType") == 0)
			print_displays();
	}

	return 0;
}
