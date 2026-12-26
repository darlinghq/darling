/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// NSDataAsset is declared by both AppKit and UIKit; as on macOS, UIFoundation
// defines it and both re-export it.
#import <AppKit/NSDataAsset.h>
#import <Foundation/Foundation.h>
#ifndef __ppc__
#import <CoreUI/CUICatalog.h>
#import <CoreUI/CUINamedData.h>
#endif

@implementation NSDataAsset

- (instancetype)init {
    // -init is unavailable: macOS 10.14.4 and 26.7.3 raise NSInvalidArgumentException for it.
    [self doesNotRecognizeSelector: _cmd];
    return nil;
}

- (nullable instancetype)initWithName:(NSDataAssetName)name {
    return [self initWithName:name bundle:[NSBundle mainBundle]];
}

- (nullable instancetype)initWithName:(NSDataAssetName)name bundle:(NSBundle *)bundle {
    if ((self = [super init]) == nil)
        return nil;

    // A nil name raises NSInternalInconsistencyException on macOS 10.14.4 and 26.7.3; an empty name is just not found.
    if (name == nil) {
        [self release];
        [NSException raise: NSInternalInconsistencyException
                    format: @"You cannot create an instance of NSDataAsset with a nil name."];
    }

    NSData *data = nil;
    NSString *typeIdentifier = nil;
#ifndef __ppc__
    // CoreUI has no ppc slice (there was no asset catalog for ppc programs).
    if ([name length] != 0) {
        CUINamedData *asset = [[CUICatalog defaultUICatalogForBundle: bundle != nil ? bundle : [NSBundle mainBundle]]
            dataWithName: name];
        data = [asset data];
        typeIdentifier = [asset utiType];
    }
#endif
    if (data == nil) {
        [self release];
        return nil;
    }

    NS_EXTRA(NSDataAsset, self)->_name = [name copy];
    NS_EXTRA(NSDataAsset, self)->_data = [data copy];
    NS_EXTRA(NSDataAsset, self)->_typeIdentifier = [typeIdentifier copy];
    return self;
}

- (NSDataAssetName)name {
    return [[NS_EXTRA(NSDataAsset, self)->_name retain] autorelease];
}

- (NSData *)data {
    return [[NS_EXTRA(NSDataAsset, self)->_data retain] autorelease];
}

- (NSString *)typeIdentifier {
    return [[NS_EXTRA(NSDataAsset, self)->_typeIdentifier retain] autorelease];
}

- (id)copyWithZone:(NSZone *)zone {
    return [self retain];
}

- (void)dealloc {
    if (NS_EXTRA_ALLOCATED(NSDataAsset, self)) {
        [NS_EXTRA(NSDataAsset, self)->_name release];
        [NS_EXTRA(NSDataAsset, self)->_data release];
        [NS_EXTRA(NSDataAsset, self)->_typeIdentifier release];
        NS_EXTRA_FREE(NSDataAsset, self);
    }
    [super dealloc];
}

@end
