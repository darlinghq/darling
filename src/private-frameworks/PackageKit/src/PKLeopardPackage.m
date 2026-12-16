/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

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

#import <Foundation/Foundation.h>
#import <PackageKit/PKLeopardPackage.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "PKPackageMetadata.h"

// Keep the Objective-C instance layout intact on the i386 runtime.
static char bundleComponentsKey;

static NSArray<PKBundleComponent *> *ReadBundleComponents(NSXMLElement *metadata)
{
    NSArray<NSString *> *groups = @[@"bundle-version", @"upgrade-bundle", @"update-bundle",
        @"atomic-update-bundle", @"strict-identifier", @"relocate"];
    NSMutableDictionary<NSString *, NSMutableDictionary<NSString *, NSString *> *> *byIdentifier =
        [NSMutableDictionary dictionary];

    NSMutableArray<NSXMLElement *> *elements = [NSMutableArray array];
    for (NSXMLNode *child in metadata.children) {
        if (child.kind != NSXMLElementKind)
            continue;
        if ([child.name isEqualToString:@"bundle"])
            [elements addObject:(NSXMLElement *)child];
        else if ([groups containsObject:child.name])
            [elements addObjectsFromArray:[(NSXMLElement *)child elementsForName:@"bundle"]];
    }

    // PackageInfo can declare a bundle more than once. A later entry only replaces
    // the fields it supplies. Verified with flat component packages on macOS 26.7.3.
    for (NSXMLElement *element in elements) {
        NSString *identifier = [[element attributeForName:@"id"] stringValue];
        if (!identifier)
            continue;

        NSMutableDictionary *attributes = byIdentifier[identifier];
        if (!attributes) {
            attributes = [NSMutableDictionary dictionary];
            byIdentifier[identifier] = attributes;
        }
        for (NSXMLNode *attribute in element.attributes)
            attributes[attribute.name] = attribute.stringValue;
    }

    NSMutableArray<PKBundleComponent *> *components = [NSMutableArray array];
    for (NSDictionary *attributes in byIdentifier.allValues) {
        if (attributes[@"path"])
            [components addObject:[[PKBundleComponent alloc] initWithAttributes:attributes]];
    }
    return [components sortedArrayUsingComparator:^NSComparisonResult(PKBundleComponent *first, PKBundleComponent *second) {
        return [first.bundlePath compare:second.bundlePath options:NSLiteralSearch];
    }];
}

@implementation PKLeopardPackage

- (instancetype)initWithPackageInfo:(PKPackageInfo *)info metadata:(NSXMLElement *)metadata
{
    self = [super initWithPackageInfo:info];
    if (self)
        objc_setAssociatedObject(self, &bundleComponentsKey, ReadBundleComponents(metadata), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return self;
}

- (void)enumerateBundleComponentsUsingBlock:(void (^)(PKBundleComponent *component))block
{
    if (!block)
        return;

    for (PKBundleComponent *component in objc_getAssociatedObject(self, &bundleComponentsKey))
        block(component);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
