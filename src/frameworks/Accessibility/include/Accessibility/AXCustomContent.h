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

#ifndef _ACCESSIBILITY_AXCUSTOMCONTENT_H_
#define _ACCESSIBILITY_AXCUSTOMCONTENT_H_

#import <Accessibility/AXFoundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, AXCustomContentImportance) {
    AXCustomContentImportanceDefault,
    AXCustomContentImportanceHigh,
} NS_SWIFT_NAME(AXCustomContent.Importance) API_AVAILABLE(ios(14.0), tvos(14.0), watchos(7.0), macos(11.0));

AX_EXTERN API_AVAILABLE(ios(14.0), tvos(14.0), watchos(7.0), macos(11.0))
@interface AXCustomContent : NSObject <NSCopying, NSSecureCoding>
{
@private
    NSString *_label;
    NSAttributedString *_attributedLabel;
    NSString *_value;
    NSAttributedString *_attributedValue;
    AXCustomContentImportance _importance;
}

+ (instancetype)customContentWithLabel:(NSString *)label value:(NSString *)value;
+ (instancetype)customContentWithAttributedLabel:(NSAttributedString *)label attributedValue:(NSAttributedString *)value;

@property (nonatomic, copy, readonly) NSString *label;
@property (nonatomic, copy, readonly) NSAttributedString *attributedLabel;

@property (nonatomic, copy, readonly) NSString *value;
@property (nonatomic, copy, readonly) NSAttributedString *attributedValue;

@property (nonatomic, assign) AXCustomContentImportance importance;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(ios(14.0), tvos(14.0), watchos(7.0), macos(11.0))
@protocol AXCustomContentProvider <NSObject>
@property (nonatomic, copy, null_resettable) NSArray<AXCustomContent *> *accessibilityCustomContent;

typedef NSArray<AXCustomContent *> *_Nullable(^AXCustomContentReturnBlock)(void);
@optional
@property (nonatomic, copy, nullable) AXCustomContentReturnBlock accessibilityCustomContentBlock API_AVAILABLE(ios(17.0), tvos(17.0), watchos(10.0), macos(14.0));
@end

NS_ASSUME_NONNULL_END

#endif /* _ACCESSIBILITY_AXCUSTOMCONTENT_H_ */
