// Copyright (C) 2026 Lubos Dolezel
//
// The standard Gestalt selectors: the ones macOS 10.14 answers, with the values observed there (10.14.4), and the
// ones it does not answer (Open Transport, ADB, the machine type), which give gestaltUndefSelectorErr and a
// zeroed response.
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void answers(OSType selector, SInt32 expected)
{
	SInt32 v = 0x5a5a5a5a;
	OSErr e = Gestalt(selector, &v);
	if (e != noErr || v != expected) {
		printf("FAIL 0x%08x: err %d value 0x%x, expected 0x%x\n", (unsigned) selector, e, (unsigned) v, (unsigned) expected);
		g_failures++;
	}
}

static void undefined(OSType selector)
{
	SInt32 v = 0x5a5a5a5a;
	OSErr e = Gestalt(selector, &v);
	if (e != gestaltUndefSelectorErr || v != 0) {
		printf("FAIL 0x%08x should be undefined: err %d value 0x%x\n", (unsigned) selector, e, (unsigned) v);
		g_failures++;
	}
}

int main(void)
{
	setbuf(stdout, NULL);
	answers(gestaltSoundAttr, 0x1fff);
	answers(gestaltOSAttr, 0xfe);
	answers(gestaltQuickdrawVersion, 0x330);
	answers(gestaltQuickdrawFeatures, 0x2f);
	answers(gestaltPhysicalRAMSize, 0x7fffffff);
	answers(gestaltLogicalRAMSize, 0x7ffff000);
	answers(gestaltBusClkSpeed, 0x7fffffff);
	answers(gestaltCarbonVersion, 0x160);	// Carbon 1.6, as macOS 10.14.4 and 26.7.3 answer
	answers(gestaltLogicalPageSize, 0x1000);
	answers(gestaltAddressingModeAttr, 7);
	answers(gestaltAppearanceVersion, 0x300);
	answers('ascr', 1);	// gestaltAppleScriptAttr: AppleScript is present
	answers('ascv', 0x01100270);	// gestaltAppleScriptVersion
	answers(gestaltCFMAttr, 1);
	answers(gestaltDisplayMgrAttr, 0x99);
	answers(gestaltDisplayMgrVers, 0x40000);
	answers(gestaltAppleEventsAttr, 0x17);
	answers(gestaltFSAttr, 0x3d332);
	answers('drag', 0x3f);	// the Drag Manager: all six attribute bits
	answers('fold', 0x11);	// the Folder Manager
	answers(gestaltIconUtilitiesAttr, 0x1f);
#ifndef __LP64__
	// macOS 10.14 answers the keyboard type to 32-bit processes only
	answers(gestaltKeyboardType, 1);
#endif
	answers(gestaltMenuMgrAttr, 0x7f);
	answers(gestaltNotificationMgrAttr, 1);
	answers(gestaltResourceMgrAttr, 3);
	answers(gestaltTimeMgrVersion, 0xe);
	answers(gestaltTSMgrVersion, 0x240);
	answers(gestaltVersion, 7);
	answers(gestaltVMAttr, 0x11);
	answers(gestaltWindowMgrAttr, 0x1ff);
	answers('cmtc', 0x450);
	answers('mmap', 1);
	// QuickTime 7.7.3 as a NumVersion (macOS 10.14.4, i386 and x86_64)
	answers('qtim', 0x07738000);
	// The Thread Manager: present, specific match, ThreadsLib (macOS 10.14.4 and 26.x)
	answers('thds', 7);

	// Open Transport, ADB, the machine type and an unused selector are not there on 10.14
	undefined('otcf');
	undefined('adbs');
	undefined('mach');
	undefined('zzzz');

	// Open Transport: macOS 10.14 has no answer; the systems up to 10.6 and this implementation answer with
	// present and loaded bits for Open Transport and TCP/IP
	{
		SInt32 ot = 0;
		OSErr e = Gestalt(gestaltOpenTpt, &ot);
		SInt32 version = 0;
		OSErr v = Gestalt(gestaltOpenTptVersions, &version);
		CHECK(e != noErr || (v == noErr && version > 0x0110ffff));
		CHECK(e == gestaltUndefSelectorErr || (e == noErr && (ot & (gestaltOpenTptPresentMask | gestaltOpenTptTCPPresentMask)) == (gestaltOpenTptPresentMask | gestaltOpenTptTCPPresentMask)));
	}

	printf(g_failures ? "FAILED %d checks\n" : "PASS gestalt_standard_selectors\n", g_failures);
	return g_failures != 0;
}
