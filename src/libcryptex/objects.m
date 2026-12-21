/* Copyright (C) 2026 Lubos Dolezel */

#import "objects.h"
#include <errno.h>
#include <unistd.h>

@implementation CryptexAttributes
@synthesize authentication = _authentication;
@synthesize personalizationFlags = _personalizationFlags;
@synthesize mountFlags = _mountFlags;
@end

@implementation CryptexBundle
@synthesize directoryDescriptor = _directoryDescriptor;

- (instancetype)initWithDirectoryDescriptor:(int *)descriptor
{
    self = [super init];
    if (self) {
        _directoryDescriptor = *descriptor;
        *descriptor = -1;
    }
    return self;
}

- (void)dealloc
{
    if (_directoryDescriptor >= 0)
        close(_directoryDescriptor);
}
@end

CryptexAttributes *cryptex_attr_create(void)
{
    return [[CryptexAttributes alloc] init];
}

void cryptex_attr_set_authentication(CryptexAttributes *attributes, uint64_t authentication)
{
    attributes.authentication = authentication;
}

void cryptex_attr_set_personalization_flags(CryptexAttributes *attributes, uint64_t flags)
{
    attributes.personalizationFlags = flags;
}

void cryptex_attr_set_mount_flags(CryptexAttributes *attributes, uint64_t flags)
{
    attributes.mountFlags = flags;
}

CryptexBundle *cryptex_bundle_create_with_directory(int *directoryDescriptor, uint64_t flags)
{
    /* The observed client passes zero. */
    if (!directoryDescriptor || flags) {
        errno = EINVAL;
        return nil;
    }
    return [[CryptexBundle alloc] initWithDirectoryDescriptor:directoryDescriptor];
}
