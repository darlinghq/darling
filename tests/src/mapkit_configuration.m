// CFLAGS: -framework MapKit -framework AppKit -framework Foundation
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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
#import <MapKit/MapKit.h>
#import <objc/message.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

@interface TestMapConfigurationSubclass : MKMapConfiguration
@end

@implementation TestMapConfigurationSubclass
@end

@interface TestNSCopyingValue : NSObject <NSCopying>
{
@private
    NSInteger _tag;
}
- (instancetype)initWithTag:(NSInteger)tag;
@property (nonatomic, readonly) NSInteger tag;
@end

@implementation TestNSCopyingValue

- (instancetype)initWithTag:(NSInteger)tag
{
    if ((self = [super init])) {
        _tag = tag;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithTag:_tag];
}

- (NSInteger)tag
{
    return _tag;
}

@end

static int delegateDeallocCount;

@interface TestLookAroundDelegate : NSObject <MKLookAroundViewControllerDelegate>
{
@private
    int _willUpdateCount;
    int _didUpdateCount;
}
@property (nonatomic, readonly) int willUpdateCount;
@property (nonatomic, readonly) int didUpdateCount;
@end

@implementation TestLookAroundDelegate

- (int)willUpdateCount
{
    return _willUpdateCount;
}

- (int)didUpdateCount
{
    return _didUpdateCount;
}

- (void)lookAroundViewControllerWillUpdateScene:(MKLookAroundViewController *)viewController
{
    (void)viewController;
    _willUpdateCount++;
}

- (void)lookAroundViewControllerDidUpdateScene:(MKLookAroundViewController *)viewController
{
    (void)viewController;
    _didUpdateCount++;
}

- (void)dealloc
{
    delegateDeallocCount++;
    [super dealloc];
}

@end

static void test_map_configuration(void)
{
    @autoreleasepool {
        CHECK(MKMapElevationStyleFlat == 0);
        CHECK(MKMapElevationStyleRealistic == 1);

        MKMapConfiguration *cfg = ((MKMapConfiguration *(*)(id, SEL))objc_msgSend)([MKMapConfiguration alloc], @selector(init));
        CHECK(cfg != nil);
        CHECK([cfg isKindOfClass:[MKMapConfiguration class]]);
        CHECK(cfg.elevationStyle == MKMapElevationStyleFlat);

        cfg.elevationStyle = MKMapElevationStyleRealistic;
        CHECK(cfg.elevationStyle == MKMapElevationStyleRealistic);

        MKMapConfiguration *copyCfg = [cfg copy];
        CHECK(copyCfg != nil);
        CHECK(copyCfg != cfg);
        CHECK([copyCfg isKindOfClass:[MKMapConfiguration class]]);
        CHECK(copyCfg.elevationStyle == MKMapElevationStyleRealistic);
        CHECK([cfg isEqual:copyCfg]);
        CHECK([copyCfg isEqual:cfg]);
        CHECK([cfg hash] == [copyCfg hash]);

        copyCfg.elevationStyle = MKMapElevationStyleFlat;
        CHECK(cfg.elevationStyle == MKMapElevationStyleRealistic);
        CHECK(![cfg isEqual:copyCfg]);
        CHECK(![copyCfg isEqual:cfg]);

        CHECK([cfg isEqual:cfg]);
        CHECK(![cfg isEqual:nil]);
        CHECK(![cfg isEqual:@"not-a-config"]);

        TestMapConfigurationSubclass *sub = ((TestMapConfigurationSubclass *(*)(id, SEL))objc_msgSend)([TestMapConfigurationSubclass alloc], @selector(init));
        sub.elevationStyle = MKMapElevationStyleRealistic;
        CHECK(![cfg isEqual:sub]);
        CHECK(![sub isEqual:cfg]);
        [sub release];

        CHECK([MKMapConfiguration conformsToProtocol:@protocol(NSSecureCoding)]);
        CHECK([MKMapConfiguration supportsSecureCoding]);

        NSError *err = nil;
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:cfg requiringSecureCoding:YES error:&err];
        CHECK(data != nil && err == nil);
        MKMapConfiguration *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKMapConfiguration class] fromData:data error:&err];
        CHECK(decoded != nil && err == nil);
        CHECK(decoded != cfg);
        CHECK(decoded.elevationStyle == MKMapElevationStyleRealistic);
        CHECK([cfg isEqual:decoded]);

        NSData *flatData = [NSKeyedArchiver archivedDataWithRootObject:copyCfg requiringSecureCoding:YES error:&err];
        CHECK(flatData != nil && err == nil);
        MKMapConfiguration *decodedFlat = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKMapConfiguration class] fromData:flatData error:&err];
        CHECK(decodedFlat != nil && err == nil);
        CHECK(decodedFlat.elevationStyle == MKMapElevationStyleFlat);
        CHECK([copyCfg isEqual:decodedFlat]);

        [copyCfg release];
        [cfg release];
    }
}

static void test_point_of_interest_filter(void)
{
    @autoreleasepool {
        // Any strings work as categories: the filter only compares them.
        NSString *cafe = @"test.cafe";
        NSString *bank = @"test.bank";

        MKPointOfInterestFilter *all = MKPointOfInterestFilter.filterIncludingAllCategories;
        CHECK([all includesCategory:cafe]);
        CHECK(![all excludesCategory:cafe]);

        MKPointOfInterestFilter *none = MKPointOfInterestFilter.filterExcludingAllCategories;
        CHECK(![none includesCategory:cafe]);
        CHECK([none excludesCategory:cafe]);

        NSMutableArray *categories = [NSMutableArray arrayWithObject:cafe];
        MKPointOfInterestFilter *only = [[[MKPointOfInterestFilter alloc] initIncludingCategories:categories] autorelease];
        MKPointOfInterestFilter *allBut = [[[MKPointOfInterestFilter alloc] initExcludingCategories:categories] autorelease];
        [categories addObject:bank];
        CHECK([only includesCategory:cafe]);
        CHECK(![only excludesCategory:cafe]);
        CHECK(![only includesCategory:bank]);
        CHECK([only excludesCategory:bank]);
        CHECK(![allBut includesCategory:cafe]);
        CHECK([allBut excludesCategory:cafe]);
        CHECK([allBut includesCategory:bank]);
        CHECK(![allBut excludesCategory:bank]);

        MKPointOfInterestFilter *copy = [[only copy] autorelease];
        CHECK([copy isEqual:only]);
        CHECK([copy hash] == [only hash]);
        CHECK(![only isEqual:allBut]);
        CHECK(![all isEqual:none]);

        MKPointOfInterestFilter *plain = [[[MKPointOfInterestFilter alloc] init] autorelease];
        CHECK([plain includesCategory:cafe]);
        CHECK([plain isEqual:all]);
        CHECK([[[[MKPointOfInterestFilter alloc] initIncludingCategories:@[]] autorelease] isEqual:none]);
        CHECK([[[[MKPointOfInterestFilter alloc] initExcludingCategories:@[]] autorelease] isEqual:all]);
        MKPointOfInterestFilter *twice = [[[MKPointOfInterestFilter alloc] initIncludingCategories:@[ cafe, cafe ]] autorelease];
        CHECK([twice isEqual:only]);
        CHECK([twice hash] == [only hash]);

        // An archive whose list holds something else than strings is rejected.
        MKPointOfInterestFilter *bad = [[[MKPointOfInterestFilter alloc] initIncludingCategories:(id)@[ @42 ]] autorelease];
        NSData *badData = [NSKeyedArchiver archivedDataWithRootObject:bad requiringSecureCoding:YES error:NULL];
        CHECK(badData != nil);
        CHECK([NSKeyedUnarchiver unarchivedObjectOfClass:[MKPointOfInterestFilter class] fromData:badData error:NULL] == nil);

        CHECK([MKPointOfInterestFilter supportsSecureCoding]);
        for (MKPointOfInterestFilter *filter in @[ only, allBut ]) {
            NSError *err = nil;
            NSData *data = [NSKeyedArchiver archivedDataWithRootObject:filter requiringSecureCoding:YES error:&err];
            CHECK(data != nil && err == nil);
            MKPointOfInterestFilter *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKPointOfInterestFilter class] fromData:data error:&err];
            CHECK(decoded != nil && err == nil);
            CHECK([decoded isEqual:filter]);
        }
    }
}

static id archive_round_trip(id object, Class cls)
{
    NSError *err = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:&err];
    CHECK(data != nil && err == nil);
    id decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:cls fromData:data error:&err];
    CHECK(decoded != nil && err == nil);
    return decoded;
}

static void test_standard_map_configuration(void)
{
    @autoreleasepool {
        CHECK(MKStandardMapEmphasisStyleDefault == 0);
        CHECK(MKStandardMapEmphasisStyleMuted == 1);

        MKStandardMapConfiguration *config = [[[MKStandardMapConfiguration alloc] init] autorelease];
        CHECK([config isKindOfClass:[MKMapConfiguration class]]);
        CHECK(config.elevationStyle == MKMapElevationStyleFlat);
        CHECK(config.emphasisStyle == MKStandardMapEmphasisStyleDefault);
        CHECK(config.pointOfInterestFilter == nil);
        CHECK(!config.showsTraffic);
        CHECK([[[MKStandardMapConfiguration new] autorelease] isEqual:config]);

        MKStandardMapConfiguration *elevated = [[[MKStandardMapConfiguration alloc] initWithElevationStyle:MKMapElevationStyleRealistic] autorelease];
        CHECK(elevated.elevationStyle == MKMapElevationStyleRealistic);
        CHECK(elevated.emphasisStyle == MKStandardMapEmphasisStyleDefault);
        MKStandardMapConfiguration *muted = [[[MKStandardMapConfiguration alloc] initWithEmphasisStyle:MKStandardMapEmphasisStyleMuted] autorelease];
        CHECK(muted.elevationStyle == MKMapElevationStyleFlat);
        CHECK(muted.emphasisStyle == MKStandardMapEmphasisStyleMuted);
        MKStandardMapConfiguration *both = [[[MKStandardMapConfiguration alloc] initWithElevationStyle:MKMapElevationStyleRealistic emphasisStyle:MKStandardMapEmphasisStyleMuted] autorelease];
        CHECK(both.elevationStyle == MKMapElevationStyleRealistic);
        CHECK(both.emphasisStyle == MKStandardMapEmphasisStyleMuted);
        CHECK(![config isEqual:elevated]);
        CHECK(![config isEqual:muted]);

        both.showsTraffic = YES;
        both.pointOfInterestFilter = MKPointOfInterestFilter.filterExcludingAllCategories;
        MKStandardMapConfiguration *copy = [[both copy] autorelease];
        CHECK(copy != both);
        CHECK([copy isMemberOfClass:[MKStandardMapConfiguration class]]);
        CHECK([copy isEqual:both] && [copy hash] == [both hash]);
        copy.showsTraffic = NO;
        CHECK(![copy isEqual:both]);
        copy.showsTraffic = YES;
        copy.pointOfInterestFilter = nil;
        CHECK(![copy isEqual:both]);
        CHECK(![both isEqual:copy]);

        MKStandardMapConfiguration *decoded = archive_round_trip(both, [MKStandardMapConfiguration class]);
        CHECK([decoded isEqual:both]);
        CHECK(decoded.showsTraffic);
        CHECK([decoded.pointOfInterestFilter isEqual:MKPointOfInterestFilter.filterExcludingAllCategories]);
    }
}

static void test_hybrid_and_imagery_map_configurations(void)
{
    @autoreleasepool {
        MKHybridMapConfiguration *hybrid = [[[MKHybridMapConfiguration alloc] init] autorelease];
        CHECK(hybrid.elevationStyle == MKMapElevationStyleFlat);
        CHECK(hybrid.pointOfInterestFilter == nil);
        CHECK(!hybrid.showsTraffic);
        CHECK([[[MKHybridMapConfiguration new] autorelease] isEqual:hybrid]);
        CHECK([[[MKImageryMapConfiguration new] autorelease] elevationStyle] == MKMapElevationStyleFlat);

        MKStandardMapConfiguration *standard = [[[MKStandardMapConfiguration alloc] init] autorelease];
        NSData *standardData = [NSKeyedArchiver archivedDataWithRootObject:standard requiringSecureCoding:YES error:NULL];
        CHECK(standardData != nil);
        NSError *wrongClass = nil;
        CHECK([NSKeyedUnarchiver unarchivedObjectOfClass:[MKHybridMapConfiguration class] fromData:standardData error:&wrongClass] == nil);
        CHECK(wrongClass != nil);

        hybrid = [[[MKHybridMapConfiguration alloc] initWithElevationStyle:MKMapElevationStyleRealistic] autorelease];
        CHECK(hybrid.elevationStyle == MKMapElevationStyleRealistic);
        hybrid.showsTraffic = YES;
        hybrid.pointOfInterestFilter = MKPointOfInterestFilter.filterExcludingAllCategories;

        MKHybridMapConfiguration *copy = [[hybrid copy] autorelease];
        CHECK([copy isEqual:hybrid] && [copy hash] == [hybrid hash]);
        copy.showsTraffic = NO;
        CHECK(![copy isEqual:hybrid]);
        CHECK([archive_round_trip(hybrid, [MKHybridMapConfiguration class]) isEqual:hybrid]);

        MKImageryMapConfiguration *flat = [[[MKImageryMapConfiguration alloc] init] autorelease];
        MKImageryMapConfiguration *imagery = [[[MKImageryMapConfiguration alloc] initWithElevationStyle:MKMapElevationStyleRealistic] autorelease];
        CHECK(flat.elevationStyle == MKMapElevationStyleFlat);
        CHECK(imagery.elevationStyle == MKMapElevationStyleRealistic);
        CHECK(![imagery isEqual:flat]);
        CHECK(![imagery isEqual:hybrid]);
        CHECK([[[imagery copy] autorelease] isEqual:imagery]);
        CHECK([archive_round_trip(imagery, [MKImageryMapConfiguration class]) isEqual:imagery]);
    }
}

static void test_lookaround_view_controller(void)
{
    @autoreleasepool {
        CHECK(MKLookAroundBadgePositionTopLeading == 0);
        CHECK(MKLookAroundBadgePositionTopTrailing == 1);
        CHECK(MKLookAroundBadgePositionBottomTrailing == 2);

        MKLookAroundViewController *vc = [[MKLookAroundViewController alloc] init];
        CHECK(vc != nil);
        CHECK([vc isKindOfClass:[NSViewController class]]);
        CHECK([vc isKindOfClass:[MKLookAroundViewController class]]);

        CHECK(vc.navigationEnabled == YES);
        CHECK(vc.isNavigationEnabled == YES);
        CHECK(vc.showsRoadLabels == YES);
        CHECK(vc.badgePosition == MKLookAroundBadgePositionTopLeading);
        CHECK(vc.scene == nil);
        CHECK(vc.pointOfInterestFilter == nil);
        CHECK(vc.delegate == nil);

        vc.navigationEnabled = NO;
        CHECK(vc.isNavigationEnabled == NO);
        vc.showsRoadLabels = NO;
        CHECK(vc.showsRoadLabels == NO);
        vc.badgePosition = MKLookAroundBadgePositionTopTrailing;
        CHECK(vc.badgePosition == MKLookAroundBadgePositionTopTrailing);
        vc.badgePosition = MKLookAroundBadgePositionBottomTrailing;
        CHECK(vc.badgePosition == MKLookAroundBadgePositionBottomTrailing);

        TestNSCopyingValue *sceneVal = [[TestNSCopyingValue alloc] initWithTag:42];
        TestNSCopyingValue *filterVal = [[TestNSCopyingValue alloc] initWithTag:99];
        vc.pointOfInterestFilter = (MKPointOfInterestFilter *)filterVal;
        CHECK(vc.pointOfInterestFilter != nil);
        CHECK((id)vc.pointOfInterestFilter != (id)filterVal);
        CHECK(((TestNSCopyingValue *)vc.pointOfInterestFilter).tag == 99);

        delegateDeallocCount = 0;
        @autoreleasepool {
            TestLookAroundDelegate *del = [[TestLookAroundDelegate alloc] init];
            NSUInteger rcBefore = [del retainCount];
            vc.delegate = del;
            CHECK([del retainCount] == rcBefore);
            CHECK(vc.delegate == del);

            vc.scene = (MKLookAroundScene *)sceneVal;
            CHECK(vc.scene != nil);
            CHECK((id)vc.scene != (id)sceneVal);
            CHECK(((TestNSCopyingValue *)vc.scene).tag == 42);
            CHECK(del.willUpdateCount == 1);
            CHECK(del.didUpdateCount == 1);

            [del release];
        }
        CHECK(delegateDeallocCount == 1);
        CHECK(vc.delegate == nil);

        vc.scene = nil;
        CHECK(vc.scene == nil);
        vc.pointOfInterestFilter = nil;
        CHECK(vc.pointOfInterestFilter == nil);
        vc.pointOfInterestFilter = MKPointOfInterestFilter.filterExcludingAllCategories;

        CHECK(!vc.isViewLoaded);
        id view = vc.view;
        CHECK(view != nil);
        CHECK([view isKindOfClass:NSClassFromString(@"NSView")]);
        CHECK(vc.isViewLoaded);

        CHECK([MKLookAroundViewController conformsToProtocol:@protocol(NSSecureCoding)]);
        CHECK([MKLookAroundViewController supportsSecureCoding]);

        NSError *err = nil;
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:vc requiringSecureCoding:YES error:&err];
        CHECK(data != nil && err == nil);
        MKLookAroundViewController *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKLookAroundViewController class] fromData:data error:&err];
        CHECK(decoded != nil && err == nil);
        CHECK(decoded != vc);
        CHECK(decoded.isNavigationEnabled == NO);
        CHECK(decoded.showsRoadLabels == NO);
        CHECK(decoded.badgePosition == MKLookAroundBadgePositionBottomTrailing);
        CHECK(decoded.delegate == nil);
        CHECK([decoded.pointOfInterestFilter isEqual:MKPointOfInterestFilter.filterExcludingAllCategories]);

        MKLookAroundViewController *vcNib = [[MKLookAroundViewController alloc] initWithNibName:nil bundle:nil];
        CHECK(vcNib != nil);
        CHECK(vcNib.isNavigationEnabled == YES);
        CHECK(vcNib.showsRoadLabels == YES);
        CHECK(vcNib.badgePosition == MKLookAroundBadgePositionTopLeading);
        [vcNib release];

        MKLookAroundViewController *vcScene = [[MKLookAroundViewController alloc] initWithScene:(MKLookAroundScene *)sceneVal];
        CHECK(vcScene != nil);
        CHECK(vcScene.scene != nil);
        CHECK((id)vcScene.scene != (id)sceneVal);
        CHECK(vcScene.isNavigationEnabled == YES);
        CHECK(vcScene.showsRoadLabels == YES);
        CHECK(vcScene.badgePosition == MKLookAroundBadgePositionTopLeading);
        [vcScene release];

        [filterVal release];
        [sceneVal release];
        [vc release];
    }
}

int main(void)
{
    test_map_configuration();
    test_point_of_interest_filter();
    test_standard_map_configuration();
    test_hybrid_and_imagery_map_configurations();
    test_lookaround_view_controller();
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
