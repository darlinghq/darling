/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#import <Foundation/Foundation.h>
#import <HIServices/AXValue.h>
#include <stdbool.h>

// Use the same Foundation spell-engine plug-ins as the spelling service.
@interface NSObject (MLTESpellEngine)
+ (NSArray*) allSpellEngines;
- (NSArray*) languages;
- (NSRange) findMisspelledWordInString:(NSString*)text language:(NSString*)language
	wordCount:(NSInteger*)count countOnly:(BOOL)countOnly;
@end

static id spellEngine(NSString** language)
{
	Class engineClass = NSClassFromString(@"NSSpellEngine");
	for (id engine in [engineClass allSpellEngines])
	{
		NSArray* languages = [engine languages];
		NSArray* preferred = [NSLocale preferredLanguages];
		for (NSString* candidate in preferred)
		{
			if ([languages containsObject:candidate])
			{
				*language = candidate;
				return engine;
			}
			NSString* base = [[candidate componentsSeparatedByString:@"-"] objectAtIndex:0];
			if ([languages containsObject:base])
			{
				*language = base;
				return engine;
			}
		}
	}
	return nil;
}

bool _HIMLTESpellCheckingAvailable(void)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	NSString* language;
	bool available = spellEngine(&language) != nil;
	[pool drain];
	return available;
}

CFArrayRef _HIMLTECopyMisspelledRanges(CFStringRef text)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	NSString* language = nil;
	id engine = spellEngine(&language);
	CFMutableArrayRef result = engine ? CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks) : NULL;
	NSString* string = (NSString*) text;
	NSUInteger offset = 0, length = [string length];
	while (result && offset < length)
	{
		NSString* remaining = [string substringFromIndex:offset];
		NSInteger count = 0;
		NSRange found = [engine findMisspelledWordInString:remaining language:language wordCount:&count countOnly:NO];
		if (!found.length || found.location > length - offset || found.length > length - offset - found.location)
			break;
		CFRange range = CFRangeMake(offset + found.location, found.length);
		AXValueRef value = AXValueCreate(kAXValueCFRangeType, &range);
		if (!value)
			break;
		CFArrayAppendValue(result, value);
		CFRelease(value);
		offset = range.location + range.length;
	}
	[pool drain];
	return result;
}
#endif
