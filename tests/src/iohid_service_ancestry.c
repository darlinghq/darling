/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

// An IOHIDDevice has a parent and a grandparent in the service plane, as it has on macOS, where it hangs below the drivers of the bus it
// is on. Programs rely on it: Apple's HID Utilities sample reads the properties of a device only after it has read the entry two levels
// above it, and programs built on that sample take a keyboard's usage from those properties and then queue its elements.
//
// With a number of seconds as its argument the program also waits that long and prints what the keyboard's queue delivers.
#include <CoreFoundation/CoreFoundation.h>
#include <Carbon/Carbon.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/hid/IOHIDLib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int number(CFDictionaryRef d, const char *key)
{
	CFStringRef k = CFStringCreateWithCString(NULL, key, kCFStringEncodingASCII);
	CFNumberRef n = CFDictionaryGetValue(d, k);
	int value = -1;
	if (n && CFGetTypeID(n) == CFNumberGetTypeID())
		CFNumberGetValue(n, kCFNumberIntType, &value);
	CFRelease(k);
	return value;
}

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
			return 1; \
		} \
	} while (0)

// The entry two levels above the device, and its properties
static int hasGrandparent(io_service_t device)
{
	io_registry_entry_t parent = 0, grandparent = 0;
	CHECK(IORegistryEntryGetParentEntry(device, kIOServicePlane, &parent) == KERN_SUCCESS);
	CHECK(IORegistryEntryGetParentEntry(parent, kIOServicePlane, &grandparent) == KERN_SUCCESS);
	CFMutableDictionaryRef properties = NULL;
	CHECK(IORegistryEntryCreateCFProperties(grandparent, &properties, kCFAllocatorDefault, 0) == KERN_SUCCESS);
	CHECK(properties != NULL);
	CFRelease(properties);
	IOObjectRelease(grandparent);
	IOObjectRelease(parent);
	return 0;
}

int main(int argc, char **argv)
{
	int seconds = argc > 1 ? atoi(argv[1]) : 0;
	setvbuf(stdout, NULL, _IONBF, 0);
	if (seconds) {
		Rect r = { 100, 100, 400, 500 };
		WindowRef window;
		CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute, &r, &window);
		ShowWindow(window);
		SelectWindow(window);
	}

	io_iterator_t devices = 0;
	CHECK(IOServiceGetMatchingServices(kIOMasterPortDefault, IOServiceMatching(kIOHIDDeviceKey), &devices) == KERN_SUCCESS);
	int count = 0, keyboards = 0;
	IOHIDDeviceInterface122 **interface = NULL;
	IOHIDQueueInterface **queue = NULL;
	io_service_t device;
	while ((device = IOIteratorNext(devices)) != 0) {
		count++;
		if (hasGrandparent(device))
			return 1;
		CFMutableDictionaryRef properties = NULL;
		CHECK(IORegistryEntryCreateCFProperties(device, &properties, kCFAllocatorDefault, 0) == KERN_SUCCESS);
		if (queue || number(properties, kIOHIDPrimaryUsagePageKey) != kHIDPage_GenericDesktop
			|| number(properties, kIOHIDPrimaryUsageKey) != kHIDUsage_GD_Keyboard)
			continue;
		keyboards++;
		IOCFPlugInInterface **plugin = NULL;
		SInt32 score;
		CHECK(IOCreatePlugInInterfaceForService(device, kIOHIDDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &plugin, &score) == KERN_SUCCESS);
		CHECK((*plugin)->QueryInterface(plugin, CFUUIDGetUUIDBytes(kIOHIDDeviceInterfaceID122), (LPVOID *) &interface) == S_OK);
		(*plugin)->Release(plugin);
		CHECK((*interface)->open(interface, 0) == kIOReturnSuccess);
		CFArrayRef elements = NULL;
		CHECK((*interface)->copyMatchingElements(interface, NULL, &elements) == kIOReturnSuccess);
		queue = (*interface)->allocQueue(interface);
		CHECK(queue != NULL);
		CHECK((*queue)->create(queue, 0, 64) == kIOReturnSuccess);
		int queued = 0;
		for (CFIndex i = 0; i < CFArrayGetCount(elements); i++) {
			CFDictionaryRef element = CFArrayGetValueAtIndex(elements, i);
			int usage = number(element, kIOHIDElementUsageKey);
			if (number(element, kIOHIDElementUsagePageKey) == kHIDPage_KeyboardOrKeypad && usage >= 4) {
				CHECK((*queue)->addElement(queue, (IOHIDElementCookie) (uintptr_t) number(element, kIOHIDElementCookieKey), 0) == kIOReturnSuccess);
				queued++;
			}
		}
		CHECK(queued > 0);
		CHECK((*queue)->start(queue) == kIOReturnSuccess);
	}
	printf("%d HID devices, %d keyboard(s)\n", count, keyboards);
	// a keyboard is always published, so none means the matching found nothing
	CHECK(keyboards > 0);

	if (seconds && queue) {
		printf("ready\n");
		for (int i = 0; i < seconds * 50; i++) {
			EventRef event;
			if (ReceiveNextEvent(0, NULL, 0.02, true, &event) == noErr) {
				SendEventToEventTarget(event, GetEventDispatcherTarget());
				ReleaseEvent(event);
			}
			IOHIDEventStruct hid;
			AbsoluteTime zero = { 0, 0 };
			while ((*queue)->getNextEvent(queue, &hid, zero, 0) == kIOReturnSuccess)
				printf("queue cookie %d = %d\n", (int) (uintptr_t) hid.elementCookie, (int) hid.value);
		}
	}
	printf("PASS iohid_service_ancestry\n");
	return 0;
}
