/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_CRYPTEX_OBJECTS_H
#define DARLING_CRYPTEX_OBJECTS_H

#import <Foundation/NSObject.h>
#include <stdint.h>

@interface CryptexAttributes : NSObject {
    uint64_t _authentication;
    uint64_t _personalizationFlags;
    uint64_t _mountFlags;
}
@property(nonatomic) uint64_t authentication;
@property(nonatomic) uint64_t personalizationFlags;
@property(nonatomic) uint64_t mountFlags;
@end

@interface CryptexBundle : NSObject {
    int _directoryDescriptor;
}
@property(nonatomic, readonly) int directoryDescriptor;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithDirectoryDescriptor:(int *)descriptor;
@end

__attribute__((ns_returns_retained))
CryptexAttributes *cryptex_attr_create(void);
void cryptex_attr_set_authentication(CryptexAttributes *attributes, uint64_t authentication);
void cryptex_attr_set_personalization_flags(CryptexAttributes *attributes, uint64_t flags);
void cryptex_attr_set_mount_flags(CryptexAttributes *attributes, uint64_t flags);

__attribute__((ns_returns_retained))
CryptexBundle *cryptex_bundle_create_with_directory(int *directoryDescriptor, uint64_t flags);

#endif
