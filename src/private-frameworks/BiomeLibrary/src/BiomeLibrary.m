// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

// Stubs: the methods of these classes are not known, nor are the superclass and the methods of BMEventBase.
DARLING_STUB_CLASS(BMEventBase)
DARLING_STUB_SUBCLASS(BMAppInFocus, BMEventBase)
DARLING_STUB_SUBCLASS(BMAppWebUsage, BMEventBase)
DARLING_STUB_SUBCLASS(BMDiscoverabilitySignals, BMEventBase)
DARLING_STUB_SUBCLASS(BMFindMyContactActivity, BMEventBase)
DARLING_STUB_SUBCLASS(BMSystemSettingsSearchTerms, BMEventBase)
DARLING_STUB_SUBCLASS(BMSystemSettingsSearchTermsSearchResultClickedOn, BMEventBase)

// The root of the event streams. Darling has none: every stream that a program asks it for is nil, and nothing is recorded.
DARLING_STUB_CLASS(_BMRootLibraryNode)

// Gives the same object each time.
__attribute__((visibility("default"))) id BiomeLibrary(void)
{
	static id library;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		library = [_BMRootLibraryNode new];
	});
	return library;
}
