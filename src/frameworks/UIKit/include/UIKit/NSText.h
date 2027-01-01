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
#ifndef UIKIT_NSTEXT_H
#define UIKIT_NSTEXT_H

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>

/* Text alignment and line breaking, shared with AppKit's declarations through
 * the same guard macros, so either framework's header may come first.  On
 * x86_64 (Mac Catalyst included) right and center keep their AppKit values;
 * TargetConditionals.h decides through TARGET_ABI_USES_IOS_VALUES. */
#ifndef TARGET_ABI_USES_IOS_VALUES
#define TARGET_ABI_USES_IOS_VALUES (!TARGET_CPU_X86_64)
#endif

#if !__NSTEXT_ALIGNMENT_SHARED_SECTION__
#define __NSTEXT_ALIGNMENT_SHARED_SECTION__ 1
typedef NS_ENUM(NSInteger, NSTextAlignment) {
	NSTextAlignmentLeft = 0,
#if TARGET_ABI_USES_IOS_VALUES
	NSTextAlignmentCenter = 1,
	NSTextAlignmentRight = 2,
#else
	NSTextAlignmentRight = 1,
	NSTextAlignmentCenter = 2,
#endif
	NSTextAlignmentJustified = 3,
	NSTextAlignmentNatural = 4,
};
#endif

#if !__NSPARAGRAPH_STYLE_SHARED_SECTION__
#define __NSPARAGRAPH_STYLE_SHARED_SECTION__ 1
typedef NS_ENUM(NSUInteger, NSLineBreakMode) {
	NSLineBreakByWordWrapping = 0,
	NSLineBreakByCharWrapping,
	NSLineBreakByClipping,
	NSLineBreakByTruncatingHead,
	NSLineBreakByTruncatingTail,
	NSLineBreakByTruncatingMiddle,
};

typedef NS_OPTIONS(NSUInteger, NSLineBreakStrategy) {
	NSLineBreakStrategyNone = 0,
	NSLineBreakStrategyPushOut = 1 << 0,
	NSLineBreakStrategyHangulWordPriority = 1 << 1,
	NSLineBreakStrategyStandard = 0xFFFF,
};
#endif

#endif /* UIKIT_NSTEXT_H */
