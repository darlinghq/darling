/* Copyright (C) 2026 Lubos Dolezel */
#import <DiskArbitration/DiskArbitration.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSNumber.h>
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

@interface NSObject (DiskManagementFixture)
- (void)setDefaultDASession:(DASessionRef)session;
- (DASessionRef)defaultDASession;
- (DADiskRef)copyWholeDiskForDisk:(DADiskRef)disk error:(int *)error;
- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force timeout:(double)timeout errorDict:(NSDictionary **)error;
- (BOOL)ejectDisk:(DADiskRef)disk errorDict:(NSDictionary **)error;
@end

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
		if ((argc != 3 && argc != 4) || !dlopen("/System/Library/PrivateFrameworks/DiskImages2.framework/Versions/A/DiskImages2", RTLD_LAZY))
			return 2;
		if (!dlopen("/System/Library/PrivateFrameworks/DiskManagement.framework/Versions/A/DiskManagement", RTLD_NOW))
			return 8;
		NSObject *manager = [[NSClassFromString(@"DMManager") alloc] init];
		if (![manager respondsToSelector:@selector(unmountDisk:entireDisk:force:timeout:errorDict:)]) {
			puts("DiskManagement unmount operation unavailable");
			return 77;
		}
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
		NSString *devicePath = [@"/dev/" stringByAppendingString:device];
		BOOL namedSource = mounted && strcmp(fs.f_mntfromname, devicePath.UTF8String) == 0;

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
		if (!mounted || !content || !sameDisk || !namedSource) {
			unmount(argv[2], 0);
			return 6;
		}
		BOOL defaultEmpty = [manager defaultDASession] == NULL;
		[manager setDefaultDASession:session];
		BOOL defaultSet = [manager defaultDASession] == session;
		int wholeError = -1;
		DADiskRef whole = [manager copyWholeDiskForDisk:volume error:&wholeError];
		DADiskRef publicWhole = DADiskCopyWholeDisk(volume);
		BOOL sameWhole = whole && publicWhole && wholeError == 0 && CFEqual(whole, publicWhole);
		NSDictionary *details = nil;
		if (argc == 4 && strcmp(argv[3], "eject-mounted") == 0) {
			BOOL ejectedMounted = sameWhole && [manager ejectDisk:whole errorDict:&details] &&
				[[details objectForKey:@"Action"] isEqual:@"Eject"] &&
				[[details objectForKey:@"Error"] isEqual:@0];
			BOOL removed = statfs(argv[2], &fs) == 0 && strcmp(fs.f_mntfromname, devicePath.UTF8String) != 0;
			if (!removed)
				unmount(argv[2], 0);
			if (whole)
				CFRelease(whole);
			if (publicWhole)
				CFRelease(publicWhole);
			CFRelease(volume);
			CFRelease(session);
			[manager release];
			printf("mountedEject=%d removed=%d\n", ejectedMounted, removed);
			return ejectedMounted && removed ? 0 : 7;
		}
		BOOL unmounted = [manager unmountDisk:volume entireDisk:NO force:NO timeout:20 errorDict:&details];
		BOOL unmountDetails = [[details objectForKey:@"Action"] isEqual:@"Unmount"] &&
			[[details objectForKey:@"Dissenter"] isEqual:@NO];
		details = nil;
		BOOL repeated = ![manager unmountDisk:volume entireDisk:NO force:NO timeout:20 errorDict:&details] &&
			[[details objectForKey:@"Dissenter"] isEqual:@YES] &&
			[[details objectForKey:@"DissenterStatus"] intValue] == (int32_t)kDAReturnNotMounted;
		details = nil;
		BOOL ejected = whole && [manager ejectDisk:whole errorDict:&details] &&
			[[details objectForKey:@"Action"] isEqual:@"Eject"] &&
			[[details objectForKey:@"Error"] isEqual:@0];
		if (!unmounted)
			unmount(argv[2], 0);
		if (whole)
			CFRelease(whole);
		if (publicWhole)
			CFRelease(publicWhole);
		CFRelease(volume);
		CFRelease(session);
		[manager release];
		printf("defaultEmpty=%d defaultSet=%d sameWhole=%d unmounted=%d unmountDetails=%d repeated=%d ejected=%d\n",
			defaultEmpty, defaultSet, sameWhole, unmounted, unmountDetails, repeated, ejected);
		return defaultEmpty && defaultSet && sameWhole && unmounted && unmountDetails && repeated && ejected ? 0 : 7;
	}
}
