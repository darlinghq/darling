// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import <DiskArbitration/DiskArbitration.h>
#import <Foundation/Foundation.h>

#include <darling-dmg/darling_dmg.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/mount.h>

NSString *const DIErrorDomain = @"com.apple.DiskImages2.ErrorDomain";

static void reportError(NSError **error, int code)
{
	if (error)
		*error = [NSError errorWithDomain:NSPOSIXErrorDomain code:code userInfo:nil];
}

@interface DIDeviceHandle : NSObject
@property(nonatomic, readonly, copy) NSString *BSDName;
- (instancetype)initWithBSDName:(NSString *)name;
@end

@implementation DIDeviceHandle
- (instancetype)initWithBSDName:(NSString *)name
{
	self = [super init];
	if (self)
		_BSDName = [name copy];
	return self;
}
@end

@interface DIAttachParams : NSObject
@property(nonatomic) BOOL autoMount;
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (DIDeviceHandle *)newAttachWithError:(NSError **)error;
@end

@implementation DIAttachParams {
	darling_dmg_image *_image;
}

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error
{
	self = [super init];
	if (!self)
		return nil;

	if (!url.isFileURL) {
		reportError(error, url ? ENOTSUP : EINVAL);
		return nil;
	}
	const char *path = url.fileSystemRepresentation;
	int status = path ? darling_dmg_open(path, &_image) : EINVAL;
	if (status != 0) {
		reportError(error, status);
		return nil;
	}
	_autoMount = YES;
	return self;
}

- (void)dealloc
{
	if (_image)
		darling_dmg_close(_image);
}

- (DIDeviceHandle *)newAttachWithError:(NSError **)error
{
	if (!_image || !_autoMount) {
		reportError(error, _image ? ENOTSUP : EINVAL);
		return nil;
	}

	DASessionRef session = DASessionCreate(kCFAllocatorDefault);
	if (!session) {
		reportError(error, EIO);
		return nil;
	}

	char mountPoint[PATH_MAX];
	int status = darling_dmg_attached_mount_point(_image, mountPoint, sizeof(mountPoint));
	if (status == ENOENT) {
		if (darling_dmg_license_count(_image) != 0)
			status = EACCES;
		else
			status = darling_dmg_attach(_image, NULL, mountPoint, sizeof(mountPoint));
	}
	if (status != 0) {
		CFRelease(session);
		reportError(error, status);
		return nil;
	}

	NSURL *volume = [NSURL fileURLWithFileSystemRepresentation:mountPoint isDirectory:YES relativeToURL:nil];
	DADiskRef disk = DADiskCreateFromVolumePath(kCFAllocatorDefault, session, (__bridge CFURLRef)volume);
	CFRelease(session);
	if (!disk) {
		reportError(error, ENODEV);
		return nil;
	}

	const char *bsd = DADiskGetBSDName(disk);
	NSString *name = bsd ? [NSString stringWithUTF8String:bsd] : nil;
	CFRelease(disk);
	if (!name) {
		reportError(error, ENODEV);
		return nil;
	}
	return [[DIDeviceHandle alloc] initWithBSDName:name];
}
@end

@interface DiskImages2 : NSObject
+ (BOOL)attachWithParams:(DIAttachParams *)params handle:(DIDeviceHandle **)handle error:(NSError **)error;
@end

@implementation DiskImages2
+ (BOOL)attachWithParams:(DIAttachParams *)params handle:(DIDeviceHandle **)handle error:(NSError **)error
{
	if (handle)
		*handle = nil;
	if (!params) {
		reportError(error, EINVAL);
		return NO;
	}

	DIDeviceHandle *device = [params newAttachWithError:error];
	if (handle)
		*handle = device;
	return device != nil;
}
@end

@interface DIAttachedDeviceInfo : NSObject
@property(nonatomic, readonly, copy) NSString *BSDName;
@property(nonatomic, readonly, copy) NSURL *imageURL;
- (instancetype)initWithBSDName:(NSString *)name error:(NSError **)error;
- (instancetype)initWithDevice:(DIDeviceHandle *)device error:(NSError **)error;
@end

@implementation DIAttachedDeviceInfo
- (instancetype)initWithDevice:(DIDeviceHandle *)device error:(NSError **)error
{
	return [self initWithBSDName:device.BSDName error:error];
}

- (instancetype)initWithBSDName:(NSString *)name error:(NSError **)error
{
	self = [super init];
	if (!self)
		return nil;

	const char *bsd = name.UTF8String;
	if (!bsd || !*bsd) {
		reportError(error, EINVAL);
		return nil;
	}

	DASessionRef session = DASessionCreate(kCFAllocatorDefault);
	DADiskRef disk = session ? DADiskCreateFromBSDName(kCFAllocatorDefault, session, bsd) : NULL;
	NSDictionary *description = disk ? CFBridgingRelease(DADiskCopyDescription(disk)) : nil;
	if (disk)
		CFRelease(disk);
	if (session)
		CFRelease(session);

	NSURL *volume = description[(__bridge NSString *)kDADiskDescriptionVolumePathKey];
	struct statfs fs;
	if (!volume || statfs(volume.fileSystemRepresentation, &fs) != 0 ||
			fs.f_mntfromname[0] != '/' || strncmp(fs.f_mntfromname, "/dev/", 5) == 0) {
		reportError(error, ENODEV);
		return nil;
	}

	_BSDName = [name copy];
	_imageURL = [NSURL fileURLWithFileSystemRepresentation:fs.f_mntfromname isDirectory:NO relativeToURL:nil];
	return self;
}
@end
