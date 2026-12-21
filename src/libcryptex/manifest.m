/* Copyright (C) 2026 Lubos Dolezel */

#import "manifest.h"
#include <copyfile.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

@interface CryptexManifest : NSObject {
    int _descriptor;
}
@property(nonatomic, readonly) int descriptor;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithDescriptor:(int *)descriptor;
@end

@implementation CryptexManifest
@synthesize descriptor = _descriptor;

- (instancetype)initWithDescriptor:(int *)descriptor
{
    self = [super init];
    if (self) {
        _descriptor = *descriptor;
        *descriptor = -1;
    }
    return self;
}

- (void)dealloc
{
    if (_descriptor >= 0)
        close(_descriptor);
}
@end

int cryptex_attach_personalized_manifest(CryptexImage *image, int descriptor)
{
    if (!image)
        return EINVAL;
    int retainedDescriptor = fcntl(descriptor, F_DUPFD_CLOEXEC, 0);
    if (retainedDescriptor < 0)
        return errno;
    CryptexManifest *manifest = [[CryptexManifest alloc] initWithDescriptor:&retainedDescriptor];
    if (!manifest) {
        close(retainedDescriptor);
        return ENOMEM;
    }
    image.personalizedManifest = manifest;
    return 0;
}

int cryptex_fcopy_personalized_manifest(CryptexImage *image, int descriptor)
{
    CryptexManifest *manifest = image.personalizedManifest;
    if (!manifest)
        return ENOENT;
    @synchronized (manifest) {
        return fcopyfile(manifest.descriptor, descriptor, NULL, COPYFILE_DATA) == 0 ? 0 : errno;
    }
}
