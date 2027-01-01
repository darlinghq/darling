// CFLAGS: -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
//
// The frameworks of /System/iOSSupport that share their name with a macOS framework (unzippered twins). A Mac
// Catalyst process finds the twin for the macOS path, so the twin must hold the macOS framework's classes as well
// as its UIKit ones, and must not re-export the macOS framework. Prints PASS, or FAIL lines with a non-zero exit
// status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <stdio.h>
#include <string.h>

static int failures;

static BOOL boolMessage(id receiver, SEL selector)
{
	return ((BOOL (*)(id, SEL))objc_msgSend)(receiver, selector);
}

static BOOL boolMessageWithObject(id receiver, SEL selector, id object)
{
	return ((BOOL (*)(id, SEL, id))objc_msgSend)(receiver, selector, object);
}

static const char *const root = "/System/iOSSupport/System/Library/Frameworks";

static const struct mach_header_64 *headerOf(const char *path)
{
	for (uint32_t i = 0; i < _dyld_image_count(); i++) {
		if (strcmp(_dyld_get_image_name(i), path) == 0)
			return (const struct mach_header_64 *)_dyld_get_image_header(i);
	}
	return NULL;
}

static BOOL reexportsAnything(const struct mach_header_64 *header)
{
	const struct load_command *command = (const struct load_command *)(header + 1);
	for (uint32_t i = 0; i < header->ncmds; i++) {
		if (command->cmd == LC_REEXPORT_DYLIB)
			return YES;
		command = (const struct load_command *)((const char *)command + command->cmdsize);
	}
	return NO;
}

// The twin defines its UIKit class and a class of the macOS framework itself.
static void checkTwin(const char *name, const char *uikitClass, const char *macClass)
{
	char path[512];
	snprintf(path, sizeof(path), "%s/%s.framework/Versions/A/%s", root, name, name);
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!handle) {
		printf("FAIL: %s: %s\n", name, dlerror());
		failures++;
		return;
	}
	char symbol[256];
	snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", uikitClass);
	if (!dlsym(handle, symbol)) {
		printf("FAIL: %s has no %s\n", name, uikitClass);
		failures++;
	}
	if (macClass) {
		snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", macClass);
		Dl_info info;
		void *address = dlsym(handle, symbol);
		if (!address || !dladdr(address, &info) || strcmp(info.dli_fname, path) != 0) {
			printf("FAIL: %s does not define %s itself\n", name, macClass);
			failures++;
		}
	}
	const struct mach_header_64 *header = headerOf(path);
	if (!header) {
		printf("FAIL: %s is not among the loaded images\n", name);
		failures++;
	} else if (reexportsAnything(header)) {
		printf("FAIL: %s re-exports a library\n", name);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_LOCAL)) {
			printf("FAIL: UIKit: %s\n", dlerror());
			return 2;
		}
		checkTwin("QuickLook", "QLPreviewController", NULL);
		checkTwin("ContactsUI", "CNContactContentViewController", "CNContactPicker");
		checkTwin("AVKit", "AVPlayerViewController", "AVRoutePickerView");
		checkTwin("MediaPlayer", "MPVolumeView", "MPNowPlayingInfoCenter");
		checkTwin("SafariServices", "SFSafariViewController", NULL);
		checkTwin("VisionKit", "VNDocumentCameraViewController", NULL);

		// The UIKit classes follow their documented defaults.
		Class superclass = NSClassFromString(@"UIViewController");
		Class player = NSClassFromString(@"AVPlayerViewController");
		if (![player isSubclassOfClass: superclass]) {
			printf("FAIL: AVPlayerViewController is not a UIViewController\n");
			failures++;
		} else {
			id controller = ((id (*)(id, SEL, id, id))objc_msgSend)([player alloc], @selector(initWithNibName:bundle:), nil, nil);
			if (![[controller valueForKey: @"showsPlaybackControls"] boolValue]) {
				printf("FAIL: AVPlayerViewController does not show playback controls by default\n");
				failures++;
			}
			[controller release];
		}
		Class pip = NSClassFromString(@"AVPictureInPictureController");
		if (boolMessage(pip, @selector(isPictureInPictureSupported))) {
			printf("FAIL: picture in picture is reported supported\n");
			failures++;
		}
		Class readingList = NSClassFromString(@"SSReadingList");
		if (!boolMessageWithObject(readingList, @selector(supportsURL:), [NSURL URLWithString: @"https://example.com/"])
				|| boolMessageWithObject(readingList, @selector(supportsURL:), [NSURL URLWithString: @"ftp://example.com/"])) {
			printf("FAIL: SSReadingList supportsURL: does not accept only http and https\n");
			failures++;
		}
		Class camera = NSClassFromString(@"VNDocumentCameraViewController");
		if (boolMessage(camera, @selector(isSupported))) {
			printf("FAIL: the document camera is reported supported\n");
			failures++;
		}
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
