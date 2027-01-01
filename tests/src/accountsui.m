// CFLAGS: -Isrc/private-frameworks/AccountsUI/include -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework AccountsUI -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AccountsUI/AccountsUI.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name, *super; } kClasses[21] = {
	{"ACUIAccountDataclass", "NSObject"}, {"ACUIAccountDataclassCellView", "NSTableCellView"},
	{"ACUIAccountDetailsViewController", "ACUIViewController"},
	{"ACUIAccountInfoViewController", "ACUIViewController"}, {"ACUIAccountNotifier", "NSObject"},
	{"ACUIAccountRowItem", "NSObject"}, {"ACUIAccountSetupViewController", "ACUIViewController"},
	{"ACUIAccountTypeRowRadio", "NSTableCellView"}, {"ACUIAccountTypesCellView", "NSTableCellView"},
	{"ACUIAccountTypesViewController", "NSViewController"},
	{"ACUIAccountsTableViewController", "NSViewController"}, {"ACUICertificatePanelManager", "NSObject"},
	{"ACUICredentialPromptViewController", "ACUIViewController"}, {"ACUIInvisibleButton", "NSButton"},
	{"ACUIPluginManager", "NSObject"}, {"ACUISetupManagerViewController", "NSViewController"},
	{"ACUITableCellView", "NSTableCellView"}, {"ACUIUtilities", "NSObject"},
	{"ACUIViewController", "NSViewController"}, {"ACUIWebAuthViewController", "ACUIViewController"},
	{"ACUIWebLoginViewController", "ACUIViewController"},
};

/* 9 function stubs, then 2 guessed version constants and 1 string (never called). */
static const char *const kSymbols[12] = {
	"ACUIAllowAccountModification", "ACUICreateAccountInPreferencePane", "ACUIDefaultUIDataclassIdentifiers",
	"ACUIIsNetworkAvailable", "ACUIIsRunningInternetAccountsPref", "ACUILog", "ACUIOpenPreferencePaneWithArgs",
	"ACUIRevealAccountInPreferencePane", "ACUIRevealAccountInPreferencePaneAndPromptToEnable",
	"AccountsUIVersionNumber", "AccountsUIVersionString", "ACUIUID",
};

static int failures;

static void expect(int ok, const char *what, const char *name)
{
	if (!ok) {
		fprintf(stderr, "FAIL %s: %s\n", what, name);
		++failures;
	}
}

/* The symbol must be found, and be defined by AccountsUI itself. */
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
	expect([target performSelector:sel_registerName("acuiStubProbe")] == nil, "forward", name);
}

static int gACUICanaryDeallocs;
@interface ACUIFilterCanary : NSObject
@end
@implementation ACUIFilterCanary
- (void)dealloc
{
	++gACUICanaryDeallocs;
	[super dealloc];
}
@end

static void check_setup_manager_controller(void)
{
	Class cls = [ACUISetupManagerViewController class];
	expect([cls instancesRespondToSelector:@selector(cancelWillQuit)], "responds", "cancelWillQuit");
	expect([cls instancesRespondToSelector:@selector(setCancelWillQuit:)], "responds", "setCancelWillQuit:");
	expect([cls instancesRespondToSelector:@selector(dataclassFilter)], "responds", "dataclassFilter");
	expect([cls instancesRespondToSelector:@selector(setDataclassFilter:)], "responds", "setDataclassFilter:");

	ACUISetupManagerViewController *vc1 = (ACUISetupManagerViewController *)class_createInstance(cls, 0);
	ACUISetupManagerViewController *vc2 = (ACUISetupManagerViewController *)class_createInstance(cls, 0);
	expect(vc1 != nil && vc2 != nil, "alloc", "ACUISetupManagerViewController");
	if (!vc1 || !vc2) {
		if (vc1) object_dispose(vc1);
		if (vc2) object_dispose(vc2);
		return;
	}

	expect(![vc1 cancelWillQuit] && ![vc2 cancelWillQuit], "default", "cancelWillQuit");
	[vc1 setCancelWillQuit:YES];
	expect([vc1 cancelWillQuit] && ![vc2 cancelWillQuit], "set YES", "cancelWillQuit");
	[vc1 setCancelWillQuit:NO];
	expect(![vc1 cancelWillQuit], "set NO", "cancelWillQuit");

	expect([vc1 dataclassFilter] == nil && [vc2 dataclassFilter] == nil, "default", "dataclassFilter");
	gACUICanaryDeallocs = 0;
	@autoreleasepool {
		ACUIFilterCanary *canary1 = [[[ACUIFilterCanary alloc] init] autorelease];
		NSMutableArray *mut = [NSMutableArray arrayWithObjects:@"com.apple.Dataclass.Mail", canary1, nil];
		[vc1 setDataclassFilter:mut];
		[mut removeAllObjects];
		NSArray *got = [vc1 dataclassFilter];
		expect(got != nil && got != mut && [got count] == 2 &&
		       [[got objectAtIndex:0] isEqualToString:@"com.apple.Dataclass.Mail"] &&
		       [got objectAtIndex:1] == canary1 && [vc2 dataclassFilter] == nil,
		       "copy+isolate", "dataclassFilter");
	}
	expect(gACUICanaryDeallocs == 0, "retained", "dataclassFilter canary1");

	@autoreleasepool {
		[vc1 setDataclassFilter:(id)@"not-an-array"];
		expect([vc1 dataclassFilter] == nil, "reject non-array", "dataclassFilter");
	}
	expect(gACUICanaryDeallocs == 1, "released on non-array", "dataclassFilter canary1");

	@autoreleasepool {
		ACUIFilterCanary *canary2 = [[[ACUIFilterCanary alloc] init] autorelease];
		[vc1 setDataclassFilter:[NSArray arrayWithObject:canary2]];
		expect([[vc1 dataclassFilter] count] == 1, "set canary2", "dataclassFilter");
		[vc1 setDataclassFilter:nil];
		expect([vc1 dataclassFilter] == nil, "clear nil", "dataclassFilter");
	}
	expect(gACUICanaryDeallocs == 2, "released on nil", "dataclassFilter canary2");

	@autoreleasepool {
		ACUIFilterCanary *canary3 = [[[ACUIFilterCanary alloc] init] autorelease];
		[vc1 setDataclassFilter:[NSArray arrayWithObject:canary3]];
		expect([[vc1 dataclassFilter] count] == 1, "set canary3", "dataclassFilter");
	}
	expect(gACUICanaryDeallocs == 2, "retained", "dataclassFilter canary3");

	@autoreleasepool {
		object_dispose(vc1);
		vc1 = nil;
	}
	expect(gACUICanaryDeallocs == 3, "released on dispose", "dataclassFilter canary3");

	check_forwarding(vc2, "ACUISetupManagerViewController");
	object_dispose(vc2);
}

int main(void)
{
	@autoreleasepool {
		Dl_info info;
		if (!dladdr([ACUIUtilities class], &info) ||
		    !strstr(info.dli_fname, "/AccountsUI.framework/Versions/A/AccountsUI")) {
			fprintf(stderr, "FAIL image: ACUIUtilities is not from AccountsUI\n");
			return 1;
		}
		void *image = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (!image) {
			fprintf(stderr, "FAIL dlopen: %s\n", dlerror());
			return 1;
		}
		/* 21 classes and 21 metaclasses, plus the 12 other symbols. */
		expect(count_exports(info.dli_fbase) == 54, "export count", "AccountsUI");

		for (size_t i = 0; i < 21; ++i) {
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

		for (size_t i = 0; i < 12; ++i) {
			void *address = own_symbol(image, info.dli_fbase, "", kSymbols[i]);
			if (address && i < 9)
				expect(((void *(*)(void))address)() == NULL, "stub result", kSymbols[i]);
		}

		expect([ACUIUID isEqualToString:@"uid"], "string", "ACUIUID");
		check_setup_manager_controller();
		dlclose(image);
	}
	if (failures) {
		fprintf(stderr, "FAIL accountsui_test: %d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: accountsui_test\n");
	return 0;
}
