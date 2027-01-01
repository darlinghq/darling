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
#ifndef UIKIT_UISWITCH_H
#define UIKIT_UISWITCH_H

#import <UIKit/UIControl.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UISwitchStyle) {
	UISwitchStyleAutomatic = 0,
	UISwitchStyleCheckbox,
	UISwitchStyleSliding,
};

@interface UISwitch : UIControl
@property (nonatomic, getter=isOn) BOOL on;
- (void)setOn:(BOOL)on animated:(BOOL)animated;
@property (nullable, nonatomic, strong) UIColor *onTintColor;
@property (nullable, nonatomic, strong) UIColor *thumbTintColor;
@property (nullable, nonatomic, strong) UIImage *onImage;
@property (nullable, nonatomic, strong) UIImage *offImage;
@property (nullable, nonatomic, copy) NSString *title;
@property (nonatomic) UISwitchStyle preferredStyle;
@property (nonatomic, readonly) UISwitchStyle style;
@end

NS_ASSUME_NONNULL_END

#endif
