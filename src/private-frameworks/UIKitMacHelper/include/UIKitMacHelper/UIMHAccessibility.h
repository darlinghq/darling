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
/* The accessibility side of the bridge: the Mac's accessibility settings,
 * notifications to assistive technologies, and a description of UIKit's element
 * tree that becomes NSAccessibility elements under the host view.  These names
 * are Darling's own. */
#ifndef UIKITMACHELPER_UIMHACCESSIBILITY_H
#define UIKITMACHELPER_UIMHACCESSIBILITY_H

#import <UIKitMacHelper/UIKitMacHelper.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIMHAccessibilityRole) {
	UIMHAccessibilityRoleGroup,
	UIMHAccessibilityRoleButton,
	UIMHAccessibilityRoleLink,
	UIMHAccessibilityRoleStaticText,
	UIMHAccessibilityRoleHeading,
	UIMHAccessibilityRoleImage,
	UIMHAccessibilityRoleSlider,
	UIMHAccessibilityRoleSwitch,
	UIMHAccessibilityRoleTextField,
	UIMHAccessibilityRoleSecureTextField,
	UIMHAccessibilityRoleSearchField,
	UIMHAccessibilityRoleTextArea,
	UIMHAccessibilityRoleProgress,
	UIMHAccessibilityRoleBusy,
	UIMHAccessibilityRoleIncrementor,
	UIMHAccessibilityRoleList,
};

/* One element.  The frame is in the host window's content coordinates. */
@interface UIMHAccessibilityNode : NSObject
/* What the node stands for; the same object keeps the same native element. */
@property (nonatomic, weak, nullable) id object;
@property (nonatomic) UIMHAccessibilityRole role;
@property (nonatomic, copy, nullable) NSString *label;
@property (nonatomic, copy, nullable) NSString *value;
@property (nonatomic, copy, nullable) NSString *help;
@property (nonatomic, copy, nullable) NSString *identifier;
@property (nonatomic) CGRect frame;
@property (nonatomic) BOOL enabled;
@property (nonatomic) BOOL selected;
@property (nonatomic, copy, nullable) NSArray<UIMHAccessibilityNode *> *children;
@property (nonatomic, copy, nullable) BOOL (^press)(void);
@property (nonatomic, copy, nullable) BOOL (^escape)(void);
@property (nonatomic, copy, nullable) void (^increment)(void);
@property (nonatomic, copy, nullable) void (^decrement)(void);
@property (nonatomic, copy, nullable) void (^focus)(BOOL focused);
@property (nonatomic, copy, nullable) NSArray<NSString *> *actionNames;
@property (nonatomic, copy, nullable) NSArray<BOOL (^)(void)> *actionHandlers;
@end

/* Adopted by a host window's client that has an element tree. */
@protocol UIMHAccessibilityHostClient <NSObject>
- (NSArray<UIMHAccessibilityNode *> *)hostWindowAccessibilityNodes:(UIMHHostWindow *)window;
@end

@interface UIMHAccessibility : NSObject
+ (BOOL)isVoiceOverEnabled;
+ (BOOL)isSwitchControlEnabled;
+ (BOOL)shouldReduceMotion;
+ (BOOL)shouldReduceTransparency;
+ (BOOL)shouldIncreaseContrast;
+ (BOOL)shouldInvertColors;
+ (BOOL)shouldDifferentiateWithoutColor;
/* Calls the handler on the main thread when a setting may have changed. */
+ (void)observeSettingsWithHandler:(void (^)(void))handler;
+ (void)announce:(NSString *)text;
+ (void)postLayoutChanged;
/* The native elements for a client's nodes, children of the given host view. */
+ (NSArray *)elementsForHostWindow:(UIMHHostWindow *)window view:(id)view;
@end

NS_ASSUME_NONNULL_END

#endif
