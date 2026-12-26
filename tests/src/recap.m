// CFLAGS: -Isrc/private-frameworks/Recap/include -framework Foundation -framework AppKit -framework QuartzCore -F/System/Library/PrivateFrameworks -framework Recap -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Recap/Recap.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name, *super; } kClasses[40] = {
	{"CLIArguments", "NSObject"}, {"CLTOption", "NSObject"}, {"CLTOptionParser", "NSObject"},
	{"CLTTool", "NSObject"}, {"RCPCoreAnalyticsBackedAnalyticsEventSender", "NSObject"},
	{"RCPDiscreteGestureSpec", "NSObject"}, {"RCPEvent", "NSObject"}, {"RCPEventAction", "NSObject"},
	{"RCPEventDeliveryServicePool", "NSObject"}, {"RCPEventEnvironment", "NSObject"},
	{"RCPEventScreen", "NSObject"}, {"RCPEventSenderProperties", "NSObject"}, {"RCPEventStream", "NSObject"},
	{"RCPEventStreamRecorder", "RCPEventStream"}, {"RCPEventTrack", "NSObject"}, {"RCPFilePath", "NSObject"},
	{"RCPGlobalPositionEvent", "NSObject"}, {"RCPInlinePlayer", "NSObject"}, {"RCPMovie", "NSObject"},
	{"RCPNICHIDClientManager", "NSObject"}, {"RCPNaturalInputCollectionEvent", "NSObject"},
	{"RCPNaturalInputCollectionEventStream", "NSObject"}, {"RCPNaturalInputCollectionManipulator", "NSObject"},
	{"RCPNaturalInputCollectionSelection", "NSObject"}, {"RCPPlayer", "NSObject"},
	{"RCPPlayerDisplayLinkWaiter", "NSObject"}, {"RCPPlayerPlaybackOptions", "NSObject"},
	{"RCPPointerTrackingChildEventStream", "NSObject"}, {"RCPRecorder", "NSObject"},
	{"RCPRecorderConfig", "NSObject"}, {"RCPScrollEventStream", "NSObject"},
	{"RCPStdinEventStreamGenerator", "NSObject"}, {"RCPSyntheticEventStream", "RCPEventStream"},
	{"RCPSyntheticFluidSwipeEventStream", "NSObject"}, {"RCPTimelineView", "NSView"},
	{"RCPTraceLayer", "CALayer"}, {"RCPVirtualHIDService", "NSObject"}, {"RCPVizualizerView", "NSView"},
	{"_RCPEventActionSetPointerLocation", "RCPEventAction"}, {"_RCPEventDigitizerStreamState", "NSObject"},
};

/* The first 18 are function stubs, the last 3 are data. */
static const char *const kSymbols[21] = {
	"DKDCenterRectOverRect", "DKDRectWithSize", "RCPCGImageBackedImageFromImage", "RCPDataFromHexString",
	"RCPHIDEventMatchingPredicate", "RCPHIDEventTransformLocation", "RCPLogPlayback", "RCPLogWorkarounds",
	"RCPMachDurationFromTimeInterval", "RCPMachTimestampFromTimeInterval", "RCPMediaTimingFunctionForInputType",
	"RCPSetNonDecayingThreadPriority", "RCPTimeIntervalFromMachDuration", "RCPTimeIntervalFromMachTimestamp",
	"_RCPActiveScreens", "_RCPEventHIDDigitizerEventCountOfTouchingContacts", "_RCPEventHIDEnumerateChildren",
	"_updateEventPhase", "kRPCEventStreamErrorDomainFile", "RCPLoggingSubsystem", "_CLTLogLevel",
};

static int failures;

static void expect(int ok, const char *what, const char *name)
{
	if (!ok) {
		fprintf(stderr, "FAIL %s: %s\n", what, name);
		++failures;
	}
}

/* The symbol must be found, and be defined by Recap itself. */
static void *own_symbol(void *image, const void *base, const char *prefix, const char *name)
{
	char full[128];
	Dl_info info;
	snprintf(full, sizeof(full), "%s%s", prefix, name);
	void *address = dlsym(image, full);
	int ok = address && dladdr(address, &info) && info.dli_fbase == base;
	expect(ok, "export", full);
	return ok ? address : NULL;
}

static uint32_t count_exports(const struct mach_header_64 *header)
{
	const struct load_command *command = (const void *)(header + 1);
	const struct symtab_command *symtab = NULL;
	const struct segment_command_64 *text = NULL, *linkedit = NULL;
	for (uint32_t i = 0; i < header->ncmds; ++i) {
		const struct segment_command_64 *segment = (const void *)command;
		if (command->cmd == LC_SYMTAB)
			symtab = (const void *)command;
		else if (command->cmd == LC_SEGMENT_64 && !strcmp(segment->segname, SEG_TEXT))
			text = segment;
		else if (command->cmd == LC_SEGMENT_64 && !strcmp(segment->segname, SEG_LINKEDIT))
			linkedit = segment;
		command = (const void *)((const char *)command + command->cmdsize);
	}
	if (!symtab || !text || !linkedit)
		return 0;
	const char *base = (const char *)header - text->vmaddr + linkedit->vmaddr - linkedit->fileoff;
	const struct nlist_64 *symbols = (const void *)(base + symtab->symoff);
	uint32_t count = 0;
	for (uint32_t i = 0; i < symtab->nsyms; ++i) {
		uint8_t type = symbols[i].n_type;
		count += !(type & N_STAB) && (type & N_EXT) && (type & N_TYPE) != N_UNDF;
	}
	return count;
}

static void check_forwarding(id target, const char *name)
{
	expect([target performSelector:sel_registerName("rcpStubProbe")] == nil, "forward", name);
}

int main(void)
{
	@autoreleasepool {
		Dl_info info;
		if (!dladdr([RCPEventStream class], &info) ||
		    !strstr(info.dli_fname, "/Recap.framework/Versions/A/Recap")) {
			fprintf(stderr, "FAIL image: RCPEventStream is not from Recap\n");
			return 1;
		}
		void *image = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (!image) {
			fprintf(stderr, "FAIL dlopen: %s\n", dlerror());
			return 1;
		}
		/* 40 classes and 40 metaclasses, plus the 21 other symbols. */
		expect(count_exports(info.dli_fbase) == 101, "export count", "Recap");

		for (size_t i = 0; i < 40; ++i) {
			const char *name = kClasses[i].name;
			Class cls = objc_getClass(name);
			expect(cls && own_symbol(image, info.dli_fbase, "OBJC_CLASS_$_", name) == cls, "class", name);
			expect(cls && own_symbol(image, info.dli_fbase, "OBJC_METACLASS_$_", name) == object_getClass(cls),
			      "metaclass", name);
			if (!cls)
				continue;
			expect(class_getSuperclass(cls) == objc_getClass(kClasses[i].super), "superclass", name);
			check_forwarding(cls, name);
			/* No init or dealloc: the view classes would need a window server. */
			id object = class_createInstance(cls, 0);
			check_forwarding(object, name);
			object_dispose(object);
		}

		for (size_t i = 0; i < 21; ++i) {
			void *address = own_symbol(image, info.dli_fbase, "", kSymbols[i]);
			if (address && i < 18)
				expect(((void *(*)(void))address)() == NULL, "stub result", kSymbols[i]);
		}

		expect([kRPCEventStreamErrorDomainFile isEqualToString:@"ReCapFileErrorDomain"],
		      "string", "kRPCEventStreamErrorDomainFile");
		expect(RCPLoggingSubsystem && !*RCPLoggingSubsystem, "value", "RCPLoggingSubsystem");
		expect(_CLTLogLevel == 0, "value", "_CLTLogLevel");
		dlclose(image);
	}
	if (failures) {
		fprintf(stderr, "FAIL recap_test: %d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: recap_test\n");
	return 0;
}
