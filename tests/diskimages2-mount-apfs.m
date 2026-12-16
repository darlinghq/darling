/* Copyright (C) 2026 Lubos Dolezel */
#import <DiskArbitration/DiskArbitration.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSError.h>
#import <Foundation/NSObject.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>

#include <dlfcn.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

@interface NSObject (DiskImages2MountFixture)
- (instancetype)initWithURL:(NSURL *)url shadowURLs:(NSArray<NSURL *> *)shadows error:(NSError **)error;
- (void)setAutoMount:(BOOL)enabled;
- (void)setFileMode:(int64_t)mode;
- (NSObject *)newAttachWithError:(NSError **)error;
- (NSString *)BSDName;
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 3 || !dlopen("/System/Library/PrivateFrameworks/DiskImages2.framework/Versions/A/DiskImages2", RTLD_LAZY))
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
		NSString *device = [[handle BSDName] stringByAppendingString:@"s1"];
		if (!device)
			return 4;

		char *arguments[] = { "/sbin/mount_apfs", "-o", "nobrowse", "-o", "nodev", "-o", "nosuid",
			"-o", "noatime", "-u", "0", "-g", "0", "-o", "rdonly", (char *)device.UTF8String, argv[2], NULL };
		pid_t child;
		int status;
		if (posix_spawn(&child, arguments[0], NULL, NULL, arguments, environ) != 0 ||
			waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
			return 5;

		const unsigned int flags = MNT_RDONLY | MNT_NODEV | MNT_NOSUID | MNT_DONTBROWSE;
		struct statfs fs;
		BOOL mounted = statfs(argv[2], &fs) == 0 && !strcmp(fs.f_fstypename, "apfs") &&
			(fs.f_flags & flags) == flags;
		NSURL *target = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[2]]];
		NSURL *plist = [target URLByAppendingPathComponent:@"Library/Developer/CoreSimulator/Profiles/Runtimes/iOS 26.5.simruntime/Contents/Resources/RuntimeRoot/System/Library/CoreServices/SystemVersion.plist"];
		NSDictionary *version = [NSDictionary dictionaryWithContentsOfURL:plist];
		BOOL content = [[version objectForKey:@"ProductBuildVersion"] isEqualToString:@"23F77"];

		DASessionRef session = DASessionCreate(kCFAllocatorDefault);
		DADiskRef volume = session ? DADiskCreateFromBSDName(kCFAllocatorDefault, session, device.UTF8String) : NULL;
		BOOL sameDisk = NO;
		for (int step = 0; volume && step < 40 && !sameDisk; ++step) {
			CFDictionaryRef description = DADiskCopyDescription(volume);
			CFURLRef path = description ? CFDictionaryGetValue(description, kDADiskDescriptionVolumePathKey) : NULL;
			sameDisk = path && [[(__bridge NSURL *)path path] isEqualToString:[target path]];
			if (description)
				CFRelease(description);
			if (!sameDisk)
				usleep(100000);
		}
		if (volume)
			CFRelease(volume);
		if (session)
			CFRelease(session);
		BOOL unmounted = unmount(argv[2], 0) == 0;
		printf("mounted=%d content=%d sameDisk=%d unmounted=%d\n", mounted, content, sameDisk, unmounted);
		return mounted && content && sameDisk && unmounted ? 0 : 6;
	}
}
