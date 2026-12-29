/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>
#include <objc/runtime.h>
#include <pthread.h>

static char icObserverContextsKey;
static pthread_mutex_t icObserverContextsLock = PTHREAD_MUTEX_INITIALIZER;

@implementation NSObject (ICObservation)
- (void)ic_addObserver:(NSObject *)observer forKeyPath:(NSString *)keyPath context:(void *)context
{
	[self ic_addObserver:observer
	          forKeyPath:keyPath
	             context:context
	     explicitOptions:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld];
}

- (void)ic_addObserver:(NSObject *)observer
            forKeyPath:(NSString *)keyPath
               context:(void *)context
       explicitOptions:(NSKeyValueObservingOptions)options
{
	if (observer != nil) {
		NSValue *value = [[NSValue alloc] initWithBytes:&context objCType:@encode(void *)];
		if (value != nil) {
			pthread_mutex_lock(&icObserverContextsLock);
			NSMutableSet *contexts = objc_getAssociatedObject(observer, &icObserverContextsKey);
			if (contexts == nil) {
				contexts = [[NSMutableSet alloc] init];
				objc_setAssociatedObject(observer, &icObserverContextsKey, contexts, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
				[contexts release];
			}
			[contexts addObject:value];
			pthread_mutex_unlock(&icObserverContextsLock);
			[value release];
		}
	}
	[self addObserver:observer forKeyPath:keyPath options:options context:context];
}

- (BOOL)ic_didAddObserverForContext:(void *)context inScope:(const void *)scope
{
	(void)scope;
	NSValue *value = [[NSValue alloc] initWithBytes:&context objCType:@encode(void *)];
	if (value == nil)
		return NO;
	pthread_mutex_lock(&icObserverContextsLock);
	NSMutableSet *contexts = objc_getAssociatedObject(self, &icObserverContextsKey);
	BOOL found = [contexts containsObject:value];
	pthread_mutex_unlock(&icObserverContextsLock);
	[value release];
	return found;
}

- (BOOL)ic_shouldIgnoreObserveValue:(NSDictionary *)change ofObject:(id)object forKeyPath:(NSString *)keyPath
{
	(void)object;
	(void)keyPath;
	if (change == nil)
		return NO;
	id oldValue = [change objectForKey:NSKeyValueChangeOldKey];
	id newValue = [change objectForKey:NSKeyValueChangeNewKey];
	if (oldValue == nil || newValue == nil)
		return NO;
	return oldValue == newValue || [oldValue isEqual:newValue];
}
@end

@implementation NSArray (ICPassingTest)
+ (instancetype)ic_arrayFromNonNilObject:(id)object
{
	return object != nil ? [self arrayWithObject:object] : [self array];
}

- (NSArray *)ic_objectsOfClass:(Class)cls
{
	if (cls == Nil)
		return [NSArray array];
	NSMutableArray *result = [[NSMutableArray alloc] init];
	for (id object in self) {
		if ([object isKindOfClass:cls])
			[result addObject:object];
	}
	NSArray *immutable = [NSArray arrayWithArray:result];
	[result release];
	return immutable;
}
- (NSArray *)ic_objectsPassingTest:(BOOL (^)(id, NSUInteger, BOOL *))test
{
	return [self objectsAtIndexes:[self indexesOfObjectsPassingTest:test]];
}

- (id)ic_objectPassingTest:(BOOL (^)(id, NSUInteger, BOOL *))test
{
	NSUInteger index = [self indexOfObjectPassingTest:test];
	return index == NSNotFound ? nil : [self objectAtIndex:index];
}

- (NSArray *)ic_map:(id (^)(id))block
{
	if (!block || [self count] == 0)
		return [NSArray array];
	NSMutableArray *result = [[NSMutableArray alloc] initWithCapacity:[self count]];
	for (id object in self) {
		id mapped = block(object);
		if (mapped != nil)
			[result addObject:mapped];
	}
	NSArray *immutable = [NSArray arrayWithArray:result];
	[result release];
	return immutable;
}
@end

@implementation NSAttributedString (ICTrimming)
- (NSAttributedString *)ic_stringByTrimmingLeadingTrailingWhitespace
{
	NSString *text = [self string];
	NSUInteger length = [text length];
	if (length == 0)
		return [[[NSAttributedString alloc] init] autorelease];
	NSCharacterSet *whitespace = [NSCharacterSet whitespaceAndNewlineCharacterSet];
	NSUInteger start = 0;
	while (start < length && [whitespace characterIsMember:[text characterAtIndex:start]])
		++start;
	NSUInteger end = length;
	while (end > start && [whitespace characterIsMember:[text characterAtIndex:end - 1]])
		--end;
	if (start == 0 && end == length)
		return [[self copy] autorelease];
	if (start == end)
		return [[[NSAttributedString alloc] init] autorelease];
	return [self attributedSubstringFromRange:NSMakeRange(start, end - start)];
}
@end

@implementation NSDate (ICComparison)
- (BOOL)ic_isEarlierThanDate:(NSDate *)other
{
	return other != nil && [self compare:other] == NSOrderedAscending;
}
@end

@implementation NSUndoManager (ICShared)
+ (NSUndoManager *)shared
{
	static NSUndoManager *instance;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		instance = [[NSUndoManager alloc] init];
	});
	return instance;
}
@end

@implementation NSString (ICUtilities)
- (NSString *)ic_stringByReplacingCharactersInSet:(NSCharacterSet *)set withString:(NSString *)replacement
{
	if (set == nil)
		return [[self copy] autorelease];
	NSString *rep = replacement != nil ? replacement : @"";
	return [[self componentsSeparatedByCharactersInSet:set] componentsJoinedByString:rep];
}

- (NSString *)ic_stringByRemovingAttachmentCharacters
{
	unichar attachmentChar = 0xFFFC;
	NSString *attachmentString = [NSString stringWithCharacters:&attachmentChar length:1];
	return [self stringByReplacingOccurrencesOfString:attachmentString withString:@""];
}

- (NSString *)ic_trimmedString
{
	NSString *trimmed = [self stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
	return [[trimmed copy] autorelease];
}
@end
