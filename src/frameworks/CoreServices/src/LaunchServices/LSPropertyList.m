/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Tests: tests/src/launchservices_record_entitlements.m.
#import "LSRecordPrivate.h"
#include "../../../../tools/codesign/signature.h"

@implementation LSPropertyList

- (instancetype)_initWithDictionary:(NSDictionary *)dictionary
{
    self = [super init];
    if (self != nil)
        _dictionary = [dictionary copy];
    return self;
}

- (void)dealloc
{
    [_dictionary release];
    [super dealloc];
}

- (id)objectForKey:(NSString *)key ofClass:(Class)valueClass
{
    id value = [_dictionary objectForKey:key];
    return valueClass == Nil || [value isKindOfClass:valueClass] ? value : nil;
}

@end

NSDictionary *_LSCopySignedEntitlements(NSURL *executableURL)
{
    NSData *file = executableURL != nil ? [NSData dataWithContentsOfURL:executableURL options:NSDataReadingMappedIfSafe error:NULL] : nil;
    struct cs_slice slices[CS_MAX_SLICES];
    struct cs_signature signature;
    char error[CS_ERROR_SIZE];

    // the slices of an application are signed with the same entitlements
    if (cs_slices([file bytes], [file length], slices, error) < 1 ||
        cs_read_signature(slices[0].data, slices[0].length, &signature, error) != 0 || signature.entitlements == NULL)
        return nil;

    // the property list follows the blob's magic number and length
    NSData *data = [NSData dataWithBytes:signature.entitlements + 8 length:signature.entitlements_length - 8];
    id entitlements = [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable format:NULL error:NULL];
    return [entitlements isKindOfClass:[NSDictionary class]] ? [entitlements retain] : nil;
}
