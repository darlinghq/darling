/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#pragma once
#import <UIKit/UIViewController.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSString.h>

// The numeric values (Default/Cancel/Destructive = 0/1/2, ActionSheet = 0, Alert = 1) are the ones in
// the public UIKit headers, and match what a Mac Catalyst process on macOS 26.7.3 reports.
typedef NS_ENUM(NSInteger, UIAlertActionStyle) {
    UIAlertActionStyleDefault = 0,
    UIAlertActionStyleCancel,
    UIAlertActionStyleDestructive,
} NS_SWIFT_NAME(UIAlertAction.Style);

typedef NS_ENUM(NSInteger, UIAlertControllerStyle) {
    UIAlertControllerStyleActionSheet = 0,
    UIAlertControllerStyleAlert,
} NS_SWIFT_NAME(UIAlertController.Style);

NS_ASSUME_NONNULL_BEGIN

@interface UIAlertAction : NSObject <NSCopying> {
@package
	NSString *_uiTitle;
	UIAlertActionStyle _uiStyle;
	void (^_uiHandler)(UIAlertAction *);
	BOOL _uiDisabled;
}
+ (instancetype)actionWithTitle:(nullable NSString *)title style:(UIAlertActionStyle)style
                        handler:(void (^_Nullable)(UIAlertAction *action))handler;
@property(nonatomic, readonly, nullable) NSString *title;
@property(nonatomic, readonly) UIAlertActionStyle style;
@property(nonatomic, getter=isEnabled) BOOL enabled;
@end

// title is inherited from UIViewController.
@interface UIAlertController : UIViewController {
@package
	NSString *_uiMessage;
	UIAlertControllerStyle _uiPreferredStyle;
	NSMutableArray *_uiActions;
	UIAlertAction *_uiPreferredAction;
	id _uiActionSheetPopover;
	NSMutableArray *_uiTextFields;
	NSInteger _uiSeverity;
}
+ (instancetype)alertControllerWithTitle:(nullable NSString *)title message:(nullable NSString *)message
                          preferredStyle:(UIAlertControllerStyle)preferredStyle;
@property(nonatomic, copy, nullable) NSString *message;
@property(nonatomic, readonly) UIAlertControllerStyle preferredStyle;
- (void)addAction:(UIAlertAction *)action;
@property(nonatomic, readonly) NSArray<UIAlertAction *> *actions;
@property(nonatomic, strong, nullable) UIAlertAction *preferredAction;
@end

NS_ASSUME_NONNULL_END
