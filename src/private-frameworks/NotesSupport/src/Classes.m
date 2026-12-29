/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesSupport/NotesSupport.h>

@implementation ICAccountUtilities
@end

@implementation ICAppGroupDefaults
@end

@implementation ICArchive
@end

@implementation ICAssert
@end

@implementation ICBaseSearchIndexerDataSource
@end

@implementation ICDateHeadersUtilities
@end

@implementation ICDeviceSupport
@end

@implementation ICFolderCustomNoteSortType
@end

@implementation ICIndexerStateHandler
@end

@implementation ICLaunchConfiguration
@end

@implementation ICModelAvailabilityManager
@end

@implementation ICNoteListSortUtilities
@end

@implementation ICNoteSnippetUtilities
@end

@implementation ICPaths
@end

@implementation ICPersistenceConfiguration
@end

@implementation ICReachability
@end

@implementation ICSearchIndexer
@end

@implementation ICSettingsUtilities
@end

@implementation ICStateHandler
@end

@implementation ICUtilities
@end

@implementation ICWidget
@end

@implementation ICMutableBool
@end

@implementation ICSelectorDelayer {
	id _target;
	SEL _selector;
	NSTimeInterval _delay;
	NSUInteger _requests;
}

- (instancetype)initWithTarget:(id)target selector:(SEL)selector delay:(NSTimeInterval)delay
{
	if ((self = [super init])) {
		/* Not retained: a delayer is usually owned by its target. */
		_target = target;
		_selector = selector;
		_delay = delay;
	}
	return self;
}

- (void)requestFire
{
	/* The block retains the target, so it cannot be called after it is gone, whichever threads ask. */
	id target = _target;
	NSUInteger request = __atomic_add_fetch(&_requests, 1, __ATOMIC_RELAXED);
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(_delay * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
		if (request == __atomic_load_n(&_requests, __ATOMIC_RELAXED))
			[target performSelector:_selector withObject:self];
	});
}

@end

@implementation ICNoCopyDictionary {
	CFMutableDictionaryRef _storage;
}

- (instancetype)initWithCapacity:(NSUInteger)capacity
{
	if ((self = [super init])) {
		_storage = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	return self;
}

- (instancetype)init
{
	return [self initWithCapacity:0];
}

- (void)dealloc
{
	if (_storage)
		CFRelease(_storage);
	[super dealloc];
}

- (NSUInteger)count
{
	return CFDictionaryGetCount(_storage);
}

- (id)objectForKey:(id)key
{
	return key ? (id)CFDictionaryGetValue(_storage, key) : nil;
}

- (NSEnumerator *)keyEnumerator
{
	return [[(NSDictionary *)_storage allKeys] objectEnumerator];
}

- (void)setObject:(id)object forKey:(id<NSCopying>)key
{
	if (object == nil || key == nil)
		[NSException raise:NSInvalidArgumentException format:@"ICNoCopyDictionary: nil key or object"];
	CFDictionarySetValue(_storage, key, object);
}

- (void)removeObjectForKey:(id)key
{
	if (key)
		CFDictionaryRemoveValue(_storage, key);
}

@end
