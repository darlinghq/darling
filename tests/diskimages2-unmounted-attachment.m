/* Copyright (C) 2026 Lubos Dolezel */
#import <DiskArbitration/DiskArbitration.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSError.h>
#import <Foundation/NSObject.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>

#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/stat.h>

@interface NSObject (DiskImages2AttachmentFixture)
- (instancetype)initWithURL:(NSURL *)url shadowURLs:(NSArray<NSURL *> *)shadows error:(NSError **)error;
- (void)setAutoMount:(BOOL)enabled;
- (void)setFileMode:(int64_t)mode;
- (NSObject *)newAttachWithError:(NSError **)error;
- (instancetype)initWithBSDName:(NSString *)name error:(NSError **)error;
- (NSString *)BSDName;
- (NSURL *)imageURL;
- (NSArray<NSDictionary *> *)copyEntitiesList;
@end

struct EjectResult {
	BOOL finished;
	DAReturn status;
};

static void ejected(DADiskRef disk, DADissenterRef error, void *context)
{
	(void) disk;
	struct EjectResult *result = context;
	result->status = error ? DADissenterGetStatus(error) : kDAReturnSuccess;
	result->finished = YES;
}

static BOOL sameFile(NSURL *first, NSURL *second)
{
	struct stat a, b;
	return first.isFileURL && second.isFileURL &&
		stat(first.fileSystemRepresentation, &a) == 0 &&
		stat(second.fileSystemRepresentation, &b) == 0 &&
		a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 2 || !dlopen("/System/Library/PrivateFrameworks/DiskImages2.framework/Versions/A/DiskImages2", RTLD_LAZY))
			return 2;
		NSURL *source = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
		NSError *error = nil;
		Class paramsClass = NSClassFromString(@"DIAttachParams");
		NSObject *params = [[paramsClass alloc] initWithURL:source shadowURLs:nil error:&error];
		if (!params)
			return 3;
		[params setAutoMount:NO];
		[params setFileMode:2];

		NSObject *handle = [params newAttachWithError:&error];
		if (!handle) {
			fprintf(stderr, "attach failed: %s (%ld)\n", error.domain.UTF8String, (long)error.code);
			return 4;
		}
		NSString *name = [handle BSDName];
		NSObject *duplicate = [params newAttachWithError:&error];
		BOOL reused = name != nil && [name isEqualToString:[duplicate BSDName]];
		Class infoClass = NSClassFromString(@"DIAttachedDeviceInfo");
		NSObject *device = [[infoClass alloc] initWithBSDName:name error:&error];
		BOOL sourceMatches = sameFile([device imageURL], source);
		NSArray<NSDictionary *> *entities = [device copyEntitiesList];
		NSDictionary *first = [entities firstObject];
		NSDictionary *last = [entities lastObject];
		BOOL listedEntities = [entities count] == 2 &&
			[[first objectForKey:@"BSD Name"] isEqualToString:name] &&
			[[last objectForKey:@"BSD Name"] isEqualToString:[name stringByAppendingString:@"s1"]] &&
			[[last objectForKey:@"Content"] isEqualToString:@"41504653-0000-11AA-AA11-00306543ECAC"];


		DASessionRef session = DASessionCreate(kCFAllocatorDefault);
		if (!session || !name)
			return 5;
		DADiskRef disk = DADiskCreateFromBSDName(kCFAllocatorDefault, session, name.UTF8String);
		if (!disk) {
			CFRelease(session);
			return 6;
		}
		CFDictionaryRef description = DADiskCopyDescription(disk);
		BOOL unmounted = description &&
			CFDictionaryGetValue(description, kDADiskDescriptionMediaWholeKey) == kCFBooleanTrue &&
			!CFDictionaryContainsKey(description, kDADiskDescriptionVolumePathKey);
		if (description)
			CFRelease(description);

		struct EjectResult result = {0};
		DASessionScheduleWithRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
		DADiskEject(disk, kDADiskEjectOptionDefault, ejected, &result);
		for (int step = 0; step < 60 && !result.finished; ++step)
			CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, true);
		DASessionUnscheduleFromRunLoop(session, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
		CFDictionaryRef after = DADiskCopyDescription(disk);
		BOOL removed = result.finished && result.status == kDAReturnSuccess && !after;
		if (after)
			CFRelease(after);
		CFRelease(disk);
		CFRelease(session);

		printf("reused=%d sourceMatches=%d unmounted=%d entities=%d removed=%d\n",
			reused, sourceMatches, unmounted, listedEntities, removed);
		return reused && sourceMatches && unmounted && listedEntities && removed ? 0 : 7;
	}
}
