// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#include <Block.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/stat.h>

#define FC_EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

extern NSString *const FCDefaultsSuiteName, *const FCSensitiveDefaultsSuiteName;

@interface FCAppleAccount : NSObject
@end

// The object if it is of the class, or else nil
FC_EXPORT id FCDynamicCast(Class class, id object)
{
	return [object isKindOfClass:class] ? object : nil;
}

// No difference from FCDynamicCast was seen.
FC_EXPORT id FCCheckedDynamicCast(Class class, id object)
{
	return FCDynamicCast(class, object);
}

FC_EXPORT id FCProtocolCast(Protocol *protocol, id object)
{
	return [object conformsToProtocol:protocol] ? object : nil;
}

FC_EXPORT void FCPerformIfNonNil(id object, void (^block)(id object))
{
	if (object) block(object);
}

// At once on the main thread, later from another one
FC_EXPORT void FCPerformBlockOnMainThread(dispatch_block_t block)
{
	if ([NSThread isMainThread])
		block();
	else
		dispatch_async(dispatch_get_main_queue(), block);
}

// The global queue of the class. A number that is no class gives the default queue.
FC_EXPORT dispatch_queue_t FCDispatchQueueForQualityOfService(NSQualityOfService qos)
{
	switch ((NSInteger)qos) {
		case QOS_CLASS_BACKGROUND:
		case QOS_CLASS_UTILITY:
		case QOS_CLASS_USER_INITIATED:
		case QOS_CLASS_USER_INTERACTIVE:
			return dispatch_get_global_queue(qos, 0);
		default:
			return dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0);
	}
}

static void asyncAndRelease(dispatch_queue_t queue, dispatch_block_t block)
{
	dispatch_async(queue, block);
	Block_release(block);
}

// The higher one of this class and the class of the queue counts.
FC_EXPORT void FCDispatchAsyncWithQualityOfService(dispatch_queue_t queue, NSQualityOfService qos, dispatch_block_t block)
{
	qos_class_t class = QOS_CLASS_UNSPECIFIED;
	switch ((NSInteger)qos) {
		case NSQualityOfServiceBackground:
		case NSQualityOfServiceUtility:
		case NSQualityOfServiceUserInitiated:
		case NSQualityOfServiceUserInteractive:
			class = (qos_class_t)qos;
			break;
		case NSQualityOfServiceDefault:
			class = QOS_CLASS_DEFAULT;
			break;
	}
	asyncAndRelease(queue, dispatch_block_create_with_qos_class(DISPATCH_BLOCK_ENFORCE_QOS_CLASS, class, 0, block));
}

// The higher one of the caller's class and the class of the queue counts. With dispatch_async it is that of the queue, if the
// queue has one. As with dispatch_async, a user-interactive caller counts as user-initiated.
FC_EXPORT void FCDispatchAsyncWithQoSPropagation(dispatch_queue_t queue, dispatch_block_t block)
{
	asyncAndRelease(queue, dispatch_block_create(DISPATCH_BLOCK_ASSIGN_CURRENT | DISPATCH_BLOCK_ENFORCE_QOS_CLASS, block));
}

FC_EXPORT BOOL FCDispatchGroupIsEmpty(dispatch_group_t group)
{
	return dispatch_group_wait(group, DISPATCH_TIME_NOW) == 0;
}

// Runs the block once, when the group is empty or at the given time, whichever is first. A time that is over comes first even
// if the group is empty, so dispatch_after has to be called first.
FC_EXPORT void FCDispatchGroupNotifyWithTimeout(dispatch_group_t group, dispatch_queue_t queue, dispatch_time_t time, void (^block)(BOOL timedOut))
{
	__block atomic_bool done = false;
	if (time != DISPATCH_TIME_FOREVER) {
		dispatch_after(time, queue, ^{
			if (!atomic_exchange(&done, true)) block(YES);
		});
	}
	dispatch_group_notify(group, queue, ^{
		if (!atomic_exchange(&done, true)) block(NO);
	});
}

// From 0 to 1
FC_EXPORT double FCRandom(void)
{
	return random() / (double)0x7fffffff;
}

// 1.2.3 is 1002003. Further numbers do not count.
FC_EXPORT NSInteger FCIntegerRepresentationOfBundleShortVersionString(NSString *version)
{
	NSArray *parts = [version componentsSeparatedByString:@"."];
	NSInteger result = 0;
	for (NSUInteger i = 0; i < 3; i++)
		result = result * 1000 + (i < [parts count] ? [[parts objectAtIndex:i] integerValue] : 0);
	return result;
}

// The meaning of the two numbers is not known.
FC_EXPORT BOOL FCAccountQueueIsDestructiveActionType(NSInteger type)
{
	return type == 3 || type == 6;
}

FC_EXPORT NSBundle *FCBundle(void)
{
	return [NSBundle bundleForClass:[FCAppleAccount class]];
}

FC_EXPORT NSUserDefaults *NewsCoreUserDefaults(void)
{
	static NSUserDefaults *defaults;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ defaults = [[NSUserDefaults alloc] initWithSuiteName:FCDefaultsSuiteName]; });
	return defaults;
}

FC_EXPORT NSUserDefaults *NewsCoreSensitiveUserDefaults(void)
{
	static NSUserDefaults *defaults;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ defaults = [[NSUserDefaults alloc] initWithSuiteName:FCSensitiveDefaultsSuiteName]; });
	return defaults;
}

// The places of files. The functions do not create them.
static NSURL *inLibrary(NSString *path, BOOL isDirectory)
{
	return [NSURL fileURLWithPath:[[NSHomeDirectory() stringByAppendingPathComponent:@"Library"] stringByAppendingPathComponent:path] isDirectory:isDirectory];
}

// The Library directory of the application's container, or a directory in it. Darling has no sandbox, so ~/Library and its
// Caches are everyone's, and an application may delete old files in what it gets here. An application gets its own
// directory or nil. Like the other places it is not created.
static NSURL *inContainer(NSString *subdirectory)
{
	NSBundle *bundle = [NSBundle mainBundle];
	NSString *identifier = [bundle bundleIdentifier];
	// A command line tool gets what it gets on macOS.
	if (identifier == nil && ![@[ @"app", @"appex", @"xpc" ] containsObject:[[bundle bundlePath] pathExtension]])
		return inLibrary(subdirectory ?: @"", YES);

	NSCharacterSet *others = [[NSCharacterSet characterSetWithCharactersInString:
		@"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._"] invertedSet];
	if ([identifier length] == 0 || [identifier hasPrefix:@"."] || [identifier rangeOfCharacterFromSet:others].location != NSNotFound) {
		NSLog(@"NewsCore: no container for the bundle identifier \"%@\"", identifier);
		return nil;
	}

	NSString *path = [NSHomeDirectory() stringByAppendingPathComponent:@"Library"];
	for (NSString *name in [NSArray arrayWithObjects:@"Containers", identifier, @"Data", @"Library", subdirectory, nil]) {
		path = [path stringByAppendingPathComponent:name];
		struct stat info;
		// A link could lead to a shared directory, so nothing but a directory may be there.
		if (lstat([path fileSystemRepresentation], &info) == 0 ? !S_ISDIR(info.st_mode) : errno != ENOENT) {
			NSLog(@"NewsCore: no container, %@ is not a directory of it", path);
			return nil;
		}
	}
	return [NSURL fileURLWithPath:path isDirectory:YES];
}

#define CONTAINER @"com.apple.news.public-com.apple.news.private-production"

FC_EXPORT NSURL *FCBaseURLForSharedPrivateData(void)
{
	return inLibrary(@"Group Containers/group.com.apple.news/" CONTAINER, YES);
}

FC_EXPORT NSURL *FCURLForTodayDropbox(void)
{
	return inLibrary(@"Group Containers/group.com.apple.news/" CONTAINER @"/todayWidgetDropboxData", NO);
}

FC_EXPORT NSURL *FCURLForTodayPrivateDataTransactionQueue(void)
{
	return inLibrary(@"News/" CONTAINER @"/todayPrivateDataTransactionQueue", NO);
}

FC_EXPORT NSURL *FCURLForAccountActionQueue(void)
{
	return inLibrary(@"News/actionQueue", NO);
}

FC_EXPORT NSURL *FCURLForContainerizedUserAccountHomeDirectory(void)
{
	return inContainer(nil);
}

FC_EXPORT NSURL *FCURLForContainerizedUserAccountCachesDirectory(void)
{
	return inContainer(@"Caches");
}

FC_EXPORT NSURL *FCURLForAppleInternalLibraryBundlesDirectory(void)
{
	return [NSURL fileURLWithPath:@"/AppleInternal/Library/Bundles" isDirectory:YES];
}

// Stubs: what these do is not known.
#define FC_STUB(name) FC_EXPORT void *name(void) { NSLog(@"NewsCore: %s is a stub", #name); return NULL; }

FC_STUB(FCAggregateFetchResultWithFetchResults)
FC_STUB(FCThumbnailForHeadlineMinimumSize)
FC_STUB(FCUpdateSharedAudioPlaybackState)
FC_STUB(FCURLForContainerizedUserAccountDocumentDirectory)

// 1 changes nothing for a caller that multiplies with it.
FC_EXPORT double FCPersonalizationBaselineClicksMultiplerForTagID(void)
{
	NSLog(@"NewsCore: %s is a stub", __func__);
	return 1;
}
