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

#import <UIKit/UIKit.h>

// The Mac Catalyst volume view. There is no system volume slider or route picker to embed, so it is an empty view
// that keeps its settings.

NS_ASSUME_NONNULL_BEGIN

@interface MPVolumeView : UIView <NSCoding>
@property (nonatomic) BOOL showsVolumeSlider;
@property (nonatomic) BOOL showsRouteButton;
@property (nonatomic, readonly, getter=areWirelessRoutesAvailable) BOOL wirelessRoutesAvailable;
@property (nonatomic, readonly, getter=isWirelessRouteActive) BOOL wirelessRouteActive;
@end

NS_ASSUME_NONNULL_END

@implementation MPVolumeView

- (instancetype)initWithFrame:(CGRect)frame
{
	if (!(self = [super initWithFrame: frame]))
		return nil;
	// The documented defaults.
	_showsVolumeSlider = YES;
	_showsRouteButton = YES;
	return self;
}

- (BOOL)areWirelessRoutesAvailable { return NO; }
- (BOOL)isWirelessRouteActive { return NO; }

@end
