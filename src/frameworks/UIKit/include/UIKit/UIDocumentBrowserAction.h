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
#ifndef UIKIT_UIDOCUMENTBROWSERACTION_H
#define UIKIT_UIDOCUMENTBROWSERACTION_H

#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_OPTIONS(NSInteger, UIDocumentBrowserActionAvailability) {
	UIDocumentBrowserActionAvailabilityMenu = 1,
	UIDocumentBrowserActionAvailabilityNavigationBar = 1 << 1,
};

@interface UIDocumentBrowserAction : NSObject
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithIdentifier:(NSString *)identifier localizedTitle:(NSString *)localizedTitle
                      availability:(UIDocumentBrowserActionAvailability)availability
                           handler:(void (^)(NSArray<NSURL *> *))handler NS_DESIGNATED_INITIALIZER;
@property (nonatomic, readonly) NSString *identifier;
@property (nonatomic, readonly) NSString *localizedTitle;
@property (nonatomic, readonly) UIDocumentBrowserActionAvailability availability;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic, copy) NSArray<NSString *> *supportedContentTypes;
@property (nonatomic) BOOL supportsMultipleItems;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDOCUMENTBROWSERACTION_H */
