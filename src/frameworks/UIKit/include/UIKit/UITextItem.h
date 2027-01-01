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

#ifndef UIKIT_UITEXTITEM_H
#define UIKIT_UITEXTITEM_H

#import <UIKit/UIView.h>
#import <UIKit/UIMenu.h>
#import <AppKit/NSTextAttachment.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UITextItemContentType) {
	UITextItemContentTypeLink,
	UITextItemContentTypeTextAttachment,
	UITextItemContentTypeTag,
};

typedef NS_ENUM(NSInteger, UITextItemInteraction) {
	UITextItemInteractionInvokeDefaultAction,
	UITextItemInteractionPresentActions,
	UITextItemInteractionPreview,
};

UIKIT_EXTERN NSAttributedStringKey const UITextItemTagAttributeName;

@interface UITextItem : NSObject
@property (nonatomic, readonly) UITextItemContentType contentType;
@property (nonatomic, readonly) NSRange range;
@property (nullable, nonatomic, readonly) NSURL *link;
@property (nullable, nonatomic, readonly) NSTextAttachment *textAttachment;
@property (nullable, nonatomic, readonly) NSString *tagIdentifier;
@end

@interface UITextItemMenuPreview : NSObject
+ (instancetype)defaultPreview;
- (instancetype)initWithView:(UIView *)view;
@end

@interface UITextItemMenuConfiguration : NSObject
+ (instancetype)configurationWithMenu:(UIMenu *)menu;
+ (instancetype)configurationWithPreview:(nullable UITextItemMenuPreview *)preview menu:(UIMenu *)menu;
@end

@class UIImage;

@interface NSTextAttachment (UIKitImageAdditions)
+ (NSTextAttachment *)textAttachmentWithImage:(UIImage *)image;
@end

NS_ASSUME_NONNULL_END

#endif
