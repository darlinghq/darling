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
#ifndef UIKIT_NSITEMPROVIDER_UIKITADDITIONS_H
#define UIKIT_NSITEMPROVIDER_UIKITADDITIONS_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIPreferredPresentationStyle) {
	UIPreferredPresentationStyleUnspecified = 0,
	UIPreferredPresentationStyleInline,
	UIPreferredPresentationStyleAttachment,
};

@interface NSItemProvider (UIKitAdditions)
@property (nonatomic, copy, nullable) NSData *teamData;
@property (nonatomic) CGSize preferredPresentationSize;
@property (nonatomic) UIPreferredPresentationStyle preferredPresentationStyle;
@end

@protocol UIItemProviderPresentationSizeProviding <NSObject>
@property (nonatomic, readonly) CGSize preferredPresentationSizeForItemProvider;
@end

@protocol UIItemProviderReadingAugmentationProviding
+ (nullable id)objectWithItemProviderData:(NSData *)data typeIdentifier:(NSString *)typeIdentifier
                           requestedClass:(Class)requestedClass error:(NSError **)outError;
@property (class, nonatomic, readonly, copy) NSArray<NSString *> *additionalLeadingReadableTypeIdentifiersForItemProvider;
@property (class, nonatomic, readonly, copy) NSArray<NSString *> *additionalTrailingReadableTypeIdentifiersForItemProvider;
@end

@protocol UIItemProviderReadingAugmentationDesignating <NSItemProviderReading>
+ (Class<UIItemProviderReadingAugmentationProviding>)_ui_augmentingNSItemProviderReadingClass;
@end

@interface UIImage (UIKitItemProvider) <NSItemProviderReading, NSItemProviderWriting>
@end

@interface UIColor (UIKitItemProvider) <NSItemProviderReading, NSItemProviderWriting>
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_NSITEMPROVIDER_UIKITADDITIONS_H */
