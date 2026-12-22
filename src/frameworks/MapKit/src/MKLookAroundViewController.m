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

#import <MapKit/MKLookAroundViewController.h>
#import <AppKit/NSView.h>
#import <objc/runtime.h>

static NSString *const kMKLookAroundSceneKey = @"scene";
static NSString *const kMKLookAroundNavigationEnabledKey = @"navigationEnabled";
static NSString *const kMKLookAroundShowsRoadLabelsKey = @"showsRoadLabels";
static NSString *const kMKLookAroundPointOfInterestFilterKey = @"pointOfInterestFilter";
static NSString *const kMKLookAroundBadgePositionKey = @"badgePosition";

@implementation MKLookAroundViewController

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)_applyDefaults
{
    _navigationEnabled = YES;
    _showsRoadLabels = YES;
    _badgePosition = MKLookAroundBadgePositionTopLeading;
}

- (instancetype)initWithScene:(MKLookAroundScene *)scene
{
    if ((self = [super initWithNibName:nil bundle:nil])) {
        [self _applyDefaults];
        _scene = [scene copy];
    }
    return self;
}

- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil
{
    if ((self = [super initWithNibName:nibNameOrNil bundle:nibBundleOrNil])) {
        [self _applyDefaults];
    }
    return self;
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        [self _applyDefaults];
        if ([coder allowsKeyedCoding]) {
            if ([coder containsValueForKey:kMKLookAroundNavigationEnabledKey]) {
                _navigationEnabled = [coder decodeBoolForKey:kMKLookAroundNavigationEnabledKey];
            }
            if ([coder containsValueForKey:kMKLookAroundShowsRoadLabelsKey]) {
                _showsRoadLabels = [coder decodeBoolForKey:kMKLookAroundShowsRoadLabelsKey];
            }
            if ([coder containsValueForKey:kMKLookAroundBadgePositionKey]) {
                _badgePosition = [coder decodeIntegerForKey:kMKLookAroundBadgePositionKey];
            }
            Class sceneClass = NSClassFromString(@"MKLookAroundScene");
            if (sceneClass != Nil) {
                _scene = [[coder decodeObjectOfClass:sceneClass forKey:kMKLookAroundSceneKey] copy];
            }
            Class filterClass = NSClassFromString(@"MKPointOfInterestFilter");
            if (filterClass != Nil) {
                _pointOfInterestFilter = [[coder decodeObjectOfClass:filterClass forKey:kMKLookAroundPointOfInterestFilterKey] copy];
            }
        }
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        [coder encodeBool:_navigationEnabled forKey:kMKLookAroundNavigationEnabledKey];
        [coder encodeBool:_showsRoadLabels forKey:kMKLookAroundShowsRoadLabelsKey];
        [coder encodeInteger:_badgePosition forKey:kMKLookAroundBadgePositionKey];
        if (_scene != nil) {
            [coder encodeObject:_scene forKey:kMKLookAroundSceneKey];
        }
        if (_pointOfInterestFilter != nil) {
            [coder encodeObject:_pointOfInterestFilter forKey:kMKLookAroundPointOfInterestFilterKey];
        }
    }
}

- (void)dealloc
{
    objc_storeWeak(&_delegate, nil);
    [_scene release];
    [_pointOfInterestFilter release];
    [super dealloc];
}

- (void)loadView
{
    NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0.0, 0.0, 320.0, 240.0)];
    [self setView:view];
    [view release];
}

- (void)viewDidLoad
{
    [super viewDidLoad];
}

- (nullable id <MKLookAroundViewControllerDelegate>)delegate
{
    return objc_loadWeak(&_delegate);
}

- (void)setDelegate:(nullable id <MKLookAroundViewControllerDelegate>)delegate
{
    objc_storeWeak(&_delegate, delegate);
}

- (nullable MKLookAroundScene *)scene
{
    return [[_scene retain] autorelease];
}

- (void)setScene:(nullable MKLookAroundScene *)scene
{
    if (_scene == scene) {
        return;
    }
    id <MKLookAroundViewControllerDelegate> delegate = [self delegate];
    if ([delegate respondsToSelector:@selector(lookAroundViewControllerWillUpdateScene:)]) {
        [delegate lookAroundViewControllerWillUpdateScene:self];
    }
    MKLookAroundScene *copy = [scene copy];
    [_scene release];
    _scene = copy;
    if ([delegate respondsToSelector:@selector(lookAroundViewControllerDidUpdateScene:)]) {
        [delegate lookAroundViewControllerDidUpdateScene:self];
    }
}

- (BOOL)isNavigationEnabled
{
    return _navigationEnabled;
}

- (void)setNavigationEnabled:(BOOL)navigationEnabled
{
    _navigationEnabled = navigationEnabled;
}

- (BOOL)showsRoadLabels
{
    return _showsRoadLabels;
}

- (void)setShowsRoadLabels:(BOOL)showsRoadLabels
{
    _showsRoadLabels = showsRoadLabels;
}

- (nullable MKPointOfInterestFilter *)pointOfInterestFilter
{
    return [[_pointOfInterestFilter retain] autorelease];
}

- (void)setPointOfInterestFilter:(nullable MKPointOfInterestFilter *)pointOfInterestFilter
{
    if (_pointOfInterestFilter == pointOfInterestFilter) {
        return;
    }
    MKPointOfInterestFilter *copy = [pointOfInterestFilter copy];
    [_pointOfInterestFilter release];
    _pointOfInterestFilter = copy;
}

- (MKLookAroundBadgePosition)badgePosition
{
    return _badgePosition;
}

- (void)setBadgePosition:(MKLookAroundBadgePosition)badgePosition
{
    _badgePosition = badgePosition;
}

@end
