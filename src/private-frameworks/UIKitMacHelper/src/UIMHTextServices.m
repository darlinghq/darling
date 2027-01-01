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

#import <UIKitMacHelper/UIMHTextServices.h>
#import <AppKit/AppKit.h>

static void (^fontChangeHandler)(void);

@interface _UIMHFontTarget : NSObject
@end

@implementation _UIMHFontTarget
- (void)changeFont:(id)sender
{
	if (fontChangeHandler != nil)
		fontChangeHandler();
}
@end

@implementation UIMHTextServices

+ (NSRange)misspelledRangeInString:(NSString *)string startingAt:(NSUInteger)offset language:(NSString *)language
{
	return [[NSSpellChecker sharedSpellChecker] checkSpellingOfString:string startingAt:offset language:language
								    wrap:NO inSpellDocumentWithTag:0 wordCount:NULL];
}

+ (NSArray<NSString *> *)guessesForWordRange:(NSRange)range inString:(NSString *)string language:(NSString *)language
{
	return [[NSSpellChecker sharedSpellChecker] guessesForWordRange:range inString:string language:language
					       inSpellDocumentWithTag:0];
}

+ (NSArray<NSString *> *)completionsForPartialWordRange:(NSRange)range inString:(NSString *)string language:(NSString *)language
{
	return [[NSSpellChecker sharedSpellChecker] completionsForPartialWordRange:range inString:string language:language
							  inSpellDocumentWithTag:0];
}

+ (void)learnWord:(NSString *)word { [[NSSpellChecker sharedSpellChecker] learnWord:word]; }
+ (BOOL)hasLearnedWord:(NSString *)word { return [[NSSpellChecker sharedSpellChecker] hasLearnedWord:word]; }
+ (void)unlearnWord:(NSString *)word { [[NSSpellChecker sharedSpellChecker] unlearnWord:word]; }
+ (NSArray<NSString *> *)availableLanguages { return [[NSSpellChecker sharedSpellChecker] availableLanguages] ?: @[]; }

+ (BOOL)isFontPanelVisible
{
	return [NSFontPanel sharedFontPanelExists] && [[NSFontPanel sharedFontPanel] isVisible];
}

+ (void)toggleFontPanel
{
	if ([self isFontPanelVisible])
		[[NSFontPanel sharedFontPanel] orderOut:nil];
	else
		[[NSFontManager sharedFontManager] orderFrontFontPanel:nil];
}

+ (void)setSelectedFont:(id)font isMultiple:(BOOL)multiple changeHandler:(void (^)(void))handler
{
	static _UIMHFontTarget *target;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ target = [[_UIMHFontTarget alloc] init]; });
	fontChangeHandler = [handler copy];
	[[NSFontManager sharedFontManager] setTarget:target];
	if (font != nil)
		[[NSFontManager sharedFontManager] setSelectedFont:font isMultiple:multiple];
}

+ (id)convertFont:(id)font
{
	return font != nil ? [[NSFontManager sharedFontManager] convertFont:font] : nil;
}

@end
