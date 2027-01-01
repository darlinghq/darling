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

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/* The native spell checker and font panel.  Fonts cross this interface as
 * opaque NSFont objects. */
@interface UIMHTextServices : NSObject
+ (NSRange)misspelledRangeInString:(NSString *)string startingAt:(NSUInteger)offset language:(NSString *)language;
+ (nullable NSArray<NSString *> *)guessesForWordRange:(NSRange)range inString:(NSString *)string language:(NSString *)language;
+ (nullable NSArray<NSString *> *)completionsForPartialWordRange:(NSRange)range inString:(NSString *)string language:(NSString *)language;
+ (void)learnWord:(NSString *)word;
+ (BOOL)hasLearnedWord:(NSString *)word;
+ (void)unlearnWord:(NSString *)word;
+ (NSArray<NSString *> *)availableLanguages;
+ (BOOL)isFontPanelVisible;
+ (void)toggleFontPanel;
+ (void)setSelectedFont:(nullable id)font isMultiple:(BOOL)multiple changeHandler:(void (^)(void))handler;
+ (nullable id)convertFont:(nullable id)font;
@end

NS_ASSUME_NONNULL_END
