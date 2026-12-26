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

#import <UIKit/UIKit.h>
#import <UIFoundation/UIFoundationGraphicsContext.h>

// UIFoundation's, which UIKit's headers do not declare.
@interface NSTextAttachment (UITextAttachmentCell)
- (id)imageForBounds:(CGRect)bounds textContainer:(NSTextContainer *)container characterIndex:(NSUInteger)index;
- (CGRect)attachmentBoundsForTextContainer:(NSTextContainer *)container proposedLineFragment:(CGRect)fragment
	glyphPosition:(CGPoint)position characterIndex:(NSUInteger)index;
@end

// The cell UIFoundation's layout manager draws an attachment through in a UIKit
// application. It asks the attachment for the image and its bounds, so that
// subclasses are honoured, and draws with UIKit.
@interface _UITextAttachmentCell : NSObject
@property (nonatomic, assign) NSTextAttachment *attachment;
@end

@implementation _UITextAttachmentCell

static UIFont *fontFor(NSDictionary *attributes)
{
	return attributes[NSFontAttributeName] ?: [UIFont systemFontOfSize:12];
}

// The attachment's image; a symbol image takes the size of the text's font.
- (UIImage *)_imageForBounds:(CGRect)bounds attributes:(NSDictionary *)attributes index:(NSUInteger)index
{
	UIImage *image = [_attachment imageForBounds:bounds textContainer:nil characterIndex:index];
	if (![image isKindOfClass:[UIImage class]] || ![image isSymbolImage])
		return image;
	return [image imageByApplyingSymbolConfiguration:[UIImageSymbolConfiguration configurationWithFont:fontFor(attributes)]];
}

- (CGRect)_attachmentBoundsForTextAttributes:(NSDictionary *)attributes characterIndex:(NSUInteger)index
{
	SEL selector = @selector(attachmentBoundsForTextContainer:proposedLineFragment:glyphPosition:characterIndex:);
	if (CGRectEqualToRect([_attachment bounds], CGRectZero) &&
	    [(id)_attachment methodForSelector:selector] == [NSTextAttachment instanceMethodForSelector:selector]) {
		// The image's own size, with its baseline on that of the text.
		UIImage *image = [self _imageForBounds:CGRectZero attributes:attributes index:index];
		CGSize size = [image size];
		CGFloat baseline = [image respondsToSelector:@selector(hasBaseline)] && [image hasBaseline] ? [image baselineOffsetFromBottom] : 0;
		return CGRectMake(0, -baseline, size.width, size.height);
	}
	return [_attachment attachmentBoundsForTextContainer:nil proposedLineFragment:CGRectZero
		glyphPosition:CGPointZero characterIndex:index];
}

- (CGSize)cellSize
{
	return [self _attachmentBoundsForTextAttributes:nil characterIndex:0].size;
}

- (CGPoint)cellBaselineOffset
{
	return [self _attachmentBoundsForTextAttributes:nil characterIndex:0].origin;
}

- (void)drawWithFrame:(CGRect)frame inView:(id)view characterIndex:(NSUInteger)index layoutManager:(NSLayoutManager *)layoutManager
{
	NSTextStorage *storage = [layoutManager textStorage];
	NSDictionary *attributes = index < [storage length] ? [storage attributesAtIndex:index effectiveRange:NULL] : nil;
	UIImage *image = [self _imageForBounds:frame attributes:attributes index:index];
	if (![image isKindOfClass:[UIImage class]])
		return;
	// Template images, and symbols left to choose, take the colour of the text.
	UIImageRenderingMode mode = [image renderingMode];
	if (mode == UIImageRenderingModeAlwaysTemplate || (mode == UIImageRenderingModeAutomatic && [image isSymbolImage])) {
		UIColor *color = attributes[NSForegroundColorAttributeName] ?: [UIColor blackColor];
		image = [image imageWithTintColor:color renderingMode:UIImageRenderingModeAlwaysOriginal];
	}
	[image drawInRect:frame];
}

- (void)drawWithFrame:(CGRect)frame inView:(id)view
{
	[self drawWithFrame:frame inView:view characterIndex:0 layoutManager:nil];
}

@end
