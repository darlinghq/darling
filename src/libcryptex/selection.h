/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_CRYPTEX_SELECTION_H
#define DARLING_CRYPTEX_SELECTION_H

#import "objects.h"
#include "chip-instance.h"

@class CryptexManifest;

@interface CryptexImage : NSObject {
    int _imageDescriptor;
    CryptexManifest *_personalizedManifest;
}
@property(nonatomic, readonly) int imageDescriptor;
@property(atomic, strong) CryptexManifest *personalizedManifest;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithImageDescriptor:(int *)descriptor;
@end

int cryptex_bundle_copy_cryptex_for_chip(CryptexBundle *bundle,
    const struct img4_chip_instance *chip, const char *variant, CryptexImage *__strong *result);

#endif
