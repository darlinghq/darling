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
#ifndef UIKIT_UIDOCUMENTADDITIONS_H
#define UIKIT_UIDOCUMENTADDITIONS_H

/* What the document and sharing classes add to other classes. */
#import <UIKit/UIResponder.h>
#import <UIKit/UIListContent.h>
#import <UIKit/UIActivity.h>
#import <UIKit/NSAttributedString.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIResponder (UIKitUndo)
@property (nullable, nonatomic, readonly) NSUndoManager *undoManager;
@end

@interface UIResponder (UIActivityItemsConfiguration)
@property (nullable, nonatomic, strong) id<UIActivityItemsConfigurationReading> activityItemsConfiguration;
@end

@interface NSAttributedString (UIKitDocumentsFileURL)
/* The deprecated names of initWithURL:options:documentAttributes:error:. */
- (nullable instancetype)initWithFileURL:(NSURL *)url options:(NSDictionary *)options documentAttributes:(NSDictionary * _Nullable * _Nullable)dict error:(NSError **)error;
@end

@interface UICellAccessoryLabel : UICellAccessory
- (instancetype)initWithText:(NSString *)text;
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDOCUMENTADDITIONS_H */
