// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel

#include "iigs_gamepad.h"

#include <IOKit/hid/IOHIDLib.h>
#include <string.h>

#include "iigs_pad.h"

/* What the elements of one controller say, before it is put together */
struct gamepad {
	IOHIDDeviceRef device;
	struct iigs_pad_input input;
	uint8_t buttons;      /* the buttons 1 to 4 of the device */
	uint8_t directions;   /* a directional pad of four switches: up, down, right, left */
	int hat_x, hat_y;
};

static struct {
	IOHIDManagerRef manager;
	struct iigs_hardware *hardware;
	struct iigs_pads pads;
	struct gamepad list[IIGS_PADS];
} host;

static struct gamepad *find(IOHIDDeviceRef device)
{
	for (unsigned i = 0; i < IIGS_PADS; ++i)
		if (host.list[i].device == device)
			return &host.list[i];
	return NULL;
}

static void take(struct gamepad *pad, IOHIDValueRef value)
{
	IOHIDElementRef element = IOHIDValueGetElement(value);
	uint32_t page = IOHIDElementGetUsagePage(element), usage = IOHIDElementGetUsage(element);
	long at = IOHIDValueGetIntegerValue(value);
	long min = IOHIDElementGetLogicalMin(element), max = IOHIDElementGetLogicalMax(element);
	if (page == kHIDPage_Button) {
		if (usage >= 1 && usage <= 4)
			pad->buttons = (uint8_t)(at ? pad->buttons | 1u << (usage - 1) : pad->buttons & ~(1u << (usage - 1)));
		return;
	}
	if (page != kHIDPage_GenericDesktop)
		return;
	switch (usage) {
	case kHIDUsage_GD_X: pad->input.axis[0] = iigs_pad_position(at, min, max); break;
	case kHIDUsage_GD_Y: pad->input.axis[1] = iigs_pad_position(at, min, max); break;
	/* On a joystick these two are often a throttle and the turn of the stick, which are not a second stick. */
	case kHIDUsage_GD_Z:
		if (pad->input.second)
			pad->input.axis[2] = iigs_pad_position(at, min, max);
		break;
	case kHIDUsage_GD_Rz:
		if (pad->input.second)
			pad->input.axis[3] = iigs_pad_position(at, min, max);
		break;
	case kHIDUsage_GD_Hatswitch: iigs_pad_hat(at, min, max, &pad->hat_x, &pad->hat_y); break;
	case kHIDUsage_GD_DPadUp: case kHIDUsage_GD_DPadDown: case kHIDUsage_GD_DPadRight: case kHIDUsage_GD_DPadLeft: {
		unsigned bit = 1u << (usage - kHIDUsage_GD_DPadUp);
		pad->directions = (uint8_t)(at ? pad->directions | bit : pad->directions & ~bit);
		break;
	}
	}
}

static void give(struct gamepad *pad)
{
	struct iigs_pad_input input = pad->input;
	/* The third button of the machine is the third or fourth of the device, of which game pads often lack the third. */
	input.buttons = (uint8_t)((pad->buttons & 3) | (pad->buttons & 0xc ? 4 : 0));
	input.hat_x = pad->hat_x ? pad->hat_x : (pad->directions >> 2 & 1) - (pad->directions >> 3 & 1);
	input.hat_y = pad->hat_y ? pad->hat_y : (pad->directions >> 1 & 1) - (pad->directions & 1);
	iigs_pads_set(&host.pads, pad->device, &input, host.hardware);
}

static void add(IOHIDDeviceRef device)
{
	struct gamepad *pad = find(NULL);
	if (find(device) || !pad)
		return;
	CFArrayRef elements = IOHIDDeviceCopyMatchingElements(device, NULL, kIOHIDOptionsTypeNone);
	if (!elements)
		return;
	*pad = (struct gamepad){.device = (IOHIDDeviceRef)CFRetain(device)};
	bool z = false, rz = false;
	CFIndex count = CFArrayGetCount(elements);
	for (CFIndex i = 0; i < count; ++i) {
		IOHIDElementRef element = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, i);
		if (IOHIDElementGetUsagePage(element) != kHIDPage_GenericDesktop)
			continue;
		z |= IOHIDElementGetUsage(element) == kHIDUsage_GD_Z;
		rz |= IOHIDElementGetUsage(element) == kHIDUsage_GD_Rz;
	}
	iigs_pad_rest(&pad->input, z && rz && IOHIDDeviceConformsTo(device, kHIDPage_GenericDesktop, kHIDUsage_GD_GamePad));
	/* What is held already counts from the first read of the program. */
	for (CFIndex i = 0; i < count; ++i) {
		IOHIDElementRef element = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, i);
		IOHIDElementType type = IOHIDElementGetType(element);
		IOHIDValueRef value;
		if ((type == kIOHIDElementTypeInput_Misc || type == kIOHIDElementTypeInput_Button || type == kIOHIDElementTypeInput_Axis) &&
				IOHIDDeviceGetValue(device, element, &value) == kIOReturnSuccess)
			take(pad, value);
	}
	CFRelease(elements);
	give(pad);
}

static void arrived(void *context, IOReturn result, void *sender, IOHIDDeviceRef device)
{
	add(device);
}

static void gone(void *context, IOReturn result, void *sender, IOHIDDeviceRef device)
{
	struct gamepad *pad = find(device);
	if (!pad)
		return;
	iigs_pads_remove(&host.pads, device, host.hardware);
	CFRelease(pad->device);
	*pad = (struct gamepad){0};
}

static void changed(void *context, IOReturn result, void *sender, IOHIDValueRef value)
{
	struct gamepad *pad = find(IOHIDElementGetDevice(IOHIDValueGetElement(value)));
	if (!pad)
		return;
	take(pad, value);
	give(pad);
}

static CFDictionaryRef matching(uint32_t usage)
{
	int page = kHIDPage_GenericDesktop, number = (int)usage;
	const void *keys[] = {CFSTR(kIOHIDDeviceUsagePageKey), CFSTR(kIOHIDDeviceUsageKey)};
	const void *values[] = {CFNumberCreate(NULL, kCFNumberIntType, &page), CFNumberCreate(NULL, kCFNumberIntType, &number)};
	CFDictionaryRef dictionary = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(values[0]);
	CFRelease(values[1]);
	return dictionary;
}

void iigs_gamepad_open(struct iigs_hardware *hardware)
{
	host.hardware = hardware;
	host.manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
	if (!host.manager)
		return;
	const void *kinds[] = {matching(kHIDUsage_GD_Joystick), matching(kHIDUsage_GD_GamePad), matching(kHIDUsage_GD_MultiAxisController)};
	CFArrayRef all = CFArrayCreate(NULL, kinds, 3, &kCFTypeArrayCallBacks);
	IOHIDManagerSetDeviceMatchingMultiple(host.manager, all);
	CFRelease(all);
	for (unsigned i = 0; i < 3; ++i)
		CFRelease(kinds[i]);
	IOHIDManagerRegisterDeviceMatchingCallback(host.manager, arrived, NULL);
	IOHIDManagerRegisterDeviceRemovalCallback(host.manager, gone, NULL);
	IOHIDManagerRegisterInputValueCallback(host.manager, changed, NULL);
	IOHIDManagerScheduleWithRunLoop(host.manager, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
	if (IOHIDManagerOpen(host.manager, kIOHIDOptionsTypeNone) != kIOReturnSuccess) {
		iigs_gamepad_close();
		return;
	}
	/* Those that are there now, not only when the run loop comes to them */
	CFSetRef present = IOHIDManagerCopyDevices(host.manager);
	if (!present)
		return;
	CFIndex count = CFSetGetCount(present);
	const void *devices[IIGS_PADS];
	if (count <= IIGS_PADS) {
		CFSetGetValues(present, devices);
		for (CFIndex i = 0; i < count; ++i)
			add((IOHIDDeviceRef)devices[i]);
	}
	CFRelease(present);
}

void iigs_gamepad_close(void)
{
	if (!host.manager)
		return;
	IOHIDManagerUnscheduleFromRunLoop(host.manager, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
	IOHIDManagerClose(host.manager, kIOHIDOptionsTypeNone);
	CFRelease(host.manager);
	host.manager = NULL;
	for (unsigned i = 0; i < IIGS_PADS; ++i)
		if (host.list[i].device)
			CFRelease(host.list[i].device);
	memset(host.list, 0, sizeof(host.list));
}
