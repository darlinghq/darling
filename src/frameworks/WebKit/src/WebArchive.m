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

// The data of an archive is a property list: a dictionary with the main resource, the subresources and the archives of
// the subframes, each resource a dictionary of its data and attributes. The keys are those of the WebKit project's
// LegacyWebArchive (WebCore, open source), so archives can be exchanged with other WebKits.

#import <WebKit/WebArchive.h>
#import <WebKit/WebResource.h>
#import "WebViewInternal.h"

NSString *WebArchivePboardType = @"Apple Web Archive pasteboard type";
// Private names that Mail imports, as declared in WebKit's WebNSPasteboardExtras.h. Test: tests/src/small_private_functions.m
NSString *WebURLPboardType = @"public.url";
NSString *WebURLNamePboardType = @"public.url-name";

static NSString *const kMainResource = @"WebMainResource";
static NSString *const kSubresources = @"WebSubresources";
static NSString *const kSubframeArchives = @"WebSubframeArchives";

// The instance has one pointer, as in Apple's header (the i386 slice has the fragile Objective-C ABI).
@interface WebArchivePrivate : NSObject {
@public
    WebResource *mainResource;
    NSArray *subresources;
    NSArray *subframeArchives;
}
@end

@implementation WebArchivePrivate
- (void)dealloc {
    [mainResource release];
    [subresources release];
    [subframeArchives release];
    [super dealloc];
}
@end

static BOOL isArrayOf(id object, Class elementClass) {
    NSUInteger i, count;
    if (![object isKindOfClass:[NSArray class]]) {
        return NO;
    }
    count = [object count];
    for (i = 0; i < count; i++) {
        if (![[object objectAtIndex:i] isKindOfClass:elementClass]) {
            return NO;
        }
    }
    return YES;
}

@interface WebArchive (PropertyList)
- (id)_initWithPropertyList:(id)list;
- (NSDictionary *)_propertyList;
@end

@implementation WebArchive

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _private = [[WebArchivePrivate alloc] init];
    }
    return self;
}

- (instancetype)initWithMainResource:(WebResource *)mainResource subresources:(NSArray *)subresources
                    subframeArchives:(NSArray *)subframeArchives {
    self = [self init];
    if (self == nil) {
        return nil;
    }
    if (mainResource == nil || (subresources != nil && !isArrayOf(subresources, [WebResource class]))
        || (subframeArchives != nil && !isArrayOf(subframeArchives, [WebArchive class]))) {
        [self release];
        return nil;
    }
    _private->mainResource = [mainResource retain];
    _private->subresources = [subresources copy];
    _private->subframeArchives = [subframeArchives copy];
    return self;
}

- (instancetype)initWithData:(NSData *)data {
    id list = data == nil ? nil : [NSPropertyListSerialization propertyListFromData:data mutabilityOption:NSPropertyListImmutable
                                                                             format:NULL errorDescription:NULL];
    return [self _initWithPropertyList:list];
}

// Subresources and subframes that cannot be read are left out.
- (id)_initWithPropertyList:(id)list {
    WebResource *main;
    NSMutableArray *resources = [NSMutableArray array], *archives = [NSMutableArray array];
    id entries;
    NSUInteger i;

    if (![list isKindOfClass:[NSDictionary class]]) {
        [self release];
        return nil;
    }
    main = [[[WebResource alloc] _initWithPropertyList:[list objectForKey:kMainResource]] autorelease];
    entries = [list objectForKey:kSubresources];
    if ([entries isKindOfClass:[NSArray class]]) {
        for (i = 0; i < [entries count]; i++) {
            WebResource *resource = [[WebResource alloc] _initWithPropertyList:[entries objectAtIndex:i]];
            if (resource != nil) {
                [resources addObject:resource];
            }
            [resource release];
        }
    }
    entries = [list objectForKey:kSubframeArchives];
    if ([entries isKindOfClass:[NSArray class]]) {
        for (i = 0; i < [entries count]; i++) {
            WebArchive *archive = [[WebArchive alloc] _initWithPropertyList:[entries objectAtIndex:i]];
            if (archive != nil) {
                [archives addObject:archive];
            }
            [archive release];
        }
    }
    return [self initWithMainResource:main subresources:resources subframeArchives:archives];
}

- (NSDictionary *)_propertyList {
    NSMutableDictionary *list = [NSMutableDictionary dictionary];
    NSMutableArray *entries;
    NSUInteger i, count;

    [list setObject:[_private->mainResource _propertyListWithFrameName:YES] forKey:kMainResource];
    count = [_private->subresources count];
    if (count != 0) {
        entries = [NSMutableArray array];
        for (i = 0; i < count; i++) {
            [entries addObject:[[_private->subresources objectAtIndex:i] _propertyListWithFrameName:NO]];
        }
        [list setObject:entries forKey:kSubresources];
    }
    count = [_private->subframeArchives count];
    if (count != 0) {
        entries = [NSMutableArray array];
        for (i = 0; i < count; i++) {
            [entries addObject:[[_private->subframeArchives objectAtIndex:i] _propertyList]];
        }
        [list setObject:entries forKey:kSubframeArchives];
    }
    return list;
}

- (id)initWithCoder:(NSCoder *)decoder {
    WebResource *main = [decoder decodeObjectForKey:kMainResource];
    if (![main isKindOfClass:[WebResource class]]) {
        main = nil;
    }
    return [self initWithMainResource:main subresources:[decoder decodeObjectForKey:kSubresources]
                     subframeArchives:[decoder decodeObjectForKey:kSubframeArchives]];
}

- (void)encodeWithCoder:(NSCoder *)encoder {
    [encoder encodeObject:_private->mainResource forKey:kMainResource];
    [encoder encodeObject:_private->subresources forKey:kSubresources];
    [encoder encodeObject:_private->subframeArchives forKey:kSubframeArchives];
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone {
    (void)zone;
    return [self retain];
}

- (WebResource *)mainResource {
    return [[_private->mainResource retain] autorelease];
}

// Documented: nil if there are none.
- (NSArray *)subresources {
    return [_private->subresources count] != 0 ? [[_private->subresources retain] autorelease] : nil;
}

- (NSArray *)subframeArchives {
    return _private->subframeArchives != nil ? [[_private->subframeArchives retain] autorelease] : [NSArray array];
}

- (NSData *)data {
    if (_private->mainResource == nil) {
        return nil;
    }
    return [NSPropertyListSerialization dataFromPropertyList:[self _propertyList] format:NSPropertyListBinaryFormat_v1_0
                                            errorDescription:NULL];
}

@end
