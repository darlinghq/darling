/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The GPUs in the IORegistry, read the way web browsers' GPU processes read them: the display class
 * IOPCIDevices ("class-code", "vendor-id", "device-id", "model" as CFData) and the IOAccelerators.
 * The IOPCIDevices are compared with the DRM cards of the host's sysfs (/Volumes/SystemRoot/sys),
 * or of the directory given as the argument. Each of them has an IOAccelerator child with its ids, and
 * a recursive property search from that child or from a display attached to the GPU finds them.
 * Prints PASS or the FAIL lines; exit status 0 on PASS. A host without a PCI GPU has no IOPCIDevice.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failed = 1; } } while (0)

struct gpu { uint32_t class_code, vendor, device; int found; };

// the value of a 4 byte little-endian CFData property; 0 and 'present' false if it is not one
static uint32_t dataNumber(CFTypeRef v, int *present)
{
	uint8_t b[4] = {0};
	*present = v && CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength(v) == 4;
	if (*present)
		CFDataGetBytes(v, CFRangeMake(0, 4), b);
	return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t) b[3] << 24;
}

static uint32_t property(io_registry_entry_t e, CFStringRef key, int *present)
{
	CFTypeRef v = IORegistryEntryCreateCFProperty(e, key, NULL, 0);
	uint32_t result = dataNumber(v, present);
	if (v)
		CFRelease(v);
	return result;
}

// whether a recursive search through the parents finds the number
static int searchFinds(io_registry_entry_t e, CFStringRef key, uint32_t expected)
{
	int present;
	CFTypeRef v = IORegistryEntrySearchCFProperty(e, kIOServicePlane, key, NULL,
		kIORegistryIterateRecursively | kIORegistryIterateParents);
	uint32_t got = dataNumber(v, &present);
	if (v)
		CFRelease(v);
	return present && got == expected;
}

static uint32_t sysfsHex(const char *dir, const char *card, const char *sub, const char *file, int *present)
{
	char path[1024], line[64];
	snprintf(path, sizeof(path), "%s/%s/%s/%s", dir, card, sub, file);
	FILE *f = fopen(path, "r");
	*present = f && fgets(line, sizeof(line), f);
	if (f)
		fclose(f);
	return *present ? (uint32_t) strtoul(line, NULL, 16) : 0;
}

static int hostGPUs(const char *dir, struct gpu *gpus, int max)
{
	int n = 0;
	DIR *d = opendir(dir);
	struct dirent *entry;
	if (!d)
		return 0;
	while (n < max && (entry = readdir(d))) {
		const char *name = entry->d_name;
		if (strncmp(name, "card", 4) != 0 || !name[4] || strspn(name + 4, "0123456789") != strlen(name + 4))
			continue;
		// the PCI device of a paravirtual GPU is above its virtio device
		const char *sub = "device";
		int present;
		uint32_t code = sysfsHex(dir, name, sub, "class", &present);
		if (!present) {
			sub = "device/..";
			code = sysfsHex(dir, name, sub, "class", &present);
		}
		if (!present || code >> 16 != 3)
			continue;
		gpus[n].class_code = code;
		gpus[n].vendor = sysfsHex(dir, name, sub, "vendor", &present);
		gpus[n].device = sysfsHex(dir, name, sub, "device", &present);
		gpus[n].found = 0;
		n++;
	}
	closedir(d);
	return n;
}

static void checkModel(io_registry_entry_t e)
{
	CFTypeRef v = IORegistryEntryCreateCFProperty(e, CFSTR("model"), NULL, 0);
	CHECK(v != NULL);
	if (!v)
		return;
	CHECK(CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength(v) > 1);
	if (CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength(v) > 1) {
		CHECK(CFDataGetBytePtr(v)[CFDataGetLength(v) - 1] == 0);
		printf("model: %s\n", (const char *) CFDataGetBytePtr(v));
	}
	CFRelease(v);
}

static void checkDevice(io_service_t device, struct gpu *gpus, int count)
{
	int present, i;
	uint32_t code = property(device, CFSTR("class-code"), &present);
	CHECK(present && code >> 16 == 3);
	uint32_t vendor = property(device, CFSTR("vendor-id"), &present);
	CHECK(present);
	uint32_t id = property(device, CFSTR("device-id"), &present);
	CHECK(present);
	property(device, CFSTR("subsystem-vendor-id"), &present);
	CHECK(present);
	property(device, CFSTR("subsystem-id"), &present);
	CHECK(present);
	property(device, CFSTR("revision-id"), &present);
	CHECK(present);
	checkModel(device);
	CHECK(IOObjectConformsTo(device, "IOPCIDevice"));
	printf("IOPCIDevice: class-code=%06x vendor-id=%04x device-id=%04x\n", code, vendor, id);

	for (i = 0; i < count; i++) {
		if (!gpus[i].found && gpus[i].class_code == code && gpus[i].vendor == vendor && gpus[i].device == id) {
			gpus[i].found = 1;
			break;
		}
	}
	CHECK(i < count);

	io_iterator_t children;
	io_registry_entry_t child;
	int accelerators = 0;
	CHECK(IORegistryEntryGetChildIterator(device, kIOServicePlane, &children) == KERN_SUCCESS);
	while ((child = IOIteratorNext(children))) {
		if (IOObjectConformsTo(child, "IOAccelerator")) {
			accelerators++;
			CHECK(property(child, CFSTR("vendor-id"), &present) == vendor && present);
			CHECK(searchFinds(child, CFSTR("class-code"), code));
		}
		IOObjectRelease(child);
	}
	IOObjectRelease(children);
	CHECK(accelerators == 1);
}

int main(int argc, char **argv)
{
	struct gpu gpus[16];
	const char *dir = argc > 1 ? argv[1] : "/Volumes/SystemRoot/sys/class/drm";
	int count = hostGPUs(dir, gpus, 16);
	int devices = 0, accelerators = 0, displays = 0, i;
	io_iterator_t it;
	io_service_t s;

	CHECK(IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOPCIDevice"), &it) == KERN_SUCCESS);
	while ((s = IOIteratorNext(it))) {
		devices++;
		checkDevice(s, gpus, count);
		IOObjectRelease(s);
	}
	IOObjectRelease(it);
	CHECK(devices == count);
	for (i = 0; i < count; i++)
		CHECK(gpus[i].found);

	CHECK(IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IOAccelerator"), &it) == KERN_SUCCESS);
	while ((s = IOIteratorNext(it))) {
		accelerators++;
		CFTypeRef class = IORegistryEntryCreateCFProperty(s, CFSTR("IOClass"), NULL, 0);
		CHECK(class && CFGetTypeID(class) == CFStringGetTypeID());
		if (class)
			CFRelease(class);
		IOObjectRelease(s);
	}
	IOObjectRelease(it);
	CHECK(accelerators >= devices);

	// a display whose GPU is a PCI device is below it, so that the GPU's ids are found from the display
	CHECK(IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching("IODisplayConnect"), &it) == KERN_SUCCESS);
	while ((s = IOIteratorNext(it))) {
		io_registry_entry_t parent;
		if (IORegistryEntryGetParentEntry(s, kIOServicePlane, &parent) == KERN_SUCCESS) {
			if (IOObjectConformsTo(parent, "IOPCIDevice")) {
				int present;
				uint32_t vendor = property(parent, CFSTR("vendor-id"), &present);
				CHECK(searchFinds(s, CFSTR("vendor-id"), vendor));
				displays++;
			}
			IOObjectRelease(parent);
		}
		IOObjectRelease(s);
	}
	IOObjectRelease(it);

	printf("%s (%d IOPCIDevice, %d IOAccelerator, %d displays on a PCI GPU)\n",
		failed ? "FAILED" : "PASS", devices, accelerators, displays);
	return failed;
}
