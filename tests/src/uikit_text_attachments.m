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
/* Images attached to text in a UIKit application: where they land, their size and
 * which of them take the text's colour, as observed on macOS 26.7.3 (Catalyst).
 * Also draws them through an NSLayoutManager in a view's drawRect:. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

typedef struct { int left, top, right, bottom, red, blue, black; } Ink;

static Ink ink(UIImage *image)
{
	size_t width = CGImageGetWidth(image.CGImage), height = CGImageGetHeight(image.CGImage);
	unsigned char *bytes = calloc(width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(bytes, width, height, 8, width * 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image.CGImage);
	Ink result = { (int)width, (int)height, -1, -1, 0, 0, 0 };
	for (int y = 0; y < (int)height; y++) {
		for (int x = 0; x < (int)width; x++) {
			unsigned char *p = bytes + 4 * (y * width + x);
			if (p[3] <= 60)
				continue;
			result.left = MIN(result.left, x);
			result.right = MAX(result.right, x);
			result.top = MIN(result.top, y);
			result.bottom = MAX(result.bottom, y);
			result.red += p[0] > 200 && p[1] < 90 && p[2] < 90;
			result.blue += p[2] > 200 && p[0] < 90;
			result.black += p[0] < 60 && p[1] < 60 && p[2] < 60;
		}
	}
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	free(bytes);
	return result;
}

/* The attachment alone in red 20 point text, drawn at (10, 10). */
static Ink drawn(NSString *name, UIImage *image, CGRect bounds, CGSize *size)
{
	NSTextAttachment *attachment = [NSTextAttachment textAttachmentWithImage:image];
	if (!CGRectIsNull(bounds))
		attachment.bounds = bounds;
	NSMutableAttributedString *string = [[NSMutableAttributedString alloc]
		initWithAttributedString:[NSAttributedString attributedStringWithAttachment:attachment]];
	[string addAttributes:@{ NSFontAttributeName: [UIFont systemFontOfSize:20], NSForegroundColorAttributeName: UIColor.redColor }
		range:NSMakeRange(0, string.length)];
	*size = [string boundingRectWithSize:CGSizeMake(300, 100) options:NSStringDrawingUsesLineFragmentOrigin context:nil].size;
	UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat new];
	format.scale = 1;
	Ink result = ink([[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(100, 60) format:format]
		imageWithActions:^(UIGraphicsImageRendererContext *context) {
			[string drawAtPoint:CGPointMake(10, 10)];
		}]);
	printf("%s: size %g %g ink %d %d %d %d red %d blue %d black %d\n", name.UTF8String, size->width, size->height,
		result.left, result.top, result.right, result.bottom, result.red, result.blue, result.black);
	return result;
}

static BOOL near(int a, int b)
{
	return abs(a - b) <= 1;
}

/* The width an image attachment with these bounds adds after text: by the string's size, by a
 * layout manager and by a label, which have to agree. -1 when they do not. */
static CGFloat added(UIImage *image, CGRect bounds, BOOL cell)
{
	NSDictionary *font = @{ NSFontAttributeName: [UIFont systemFontOfSize:20] };
	NSTextAttachment *attachment = [NSTextAttachment textAttachmentWithImage:image];
	attachment.bounds = bounds;
	/* Without UIKit's cell the layout itself has to read the bounds, as for an AppKit cell. */
	if (!cell)
		[attachment setValue:nil forKey:@"attachmentCell"];
	NSMutableAttributedString *string = [[NSMutableAttributedString alloc] initWithString:@"Menu " attributes:font];
	UILabel *label = [UILabel new];
	label.attributedText = string;
	CGFloat textWidth = string.size.width, labelWidth = label.intrinsicContentSize.width;
	[string appendAttributedString:[NSAttributedString attributedStringWithAttachment:attachment]];
	[string addAttributes:font range:NSMakeRange(0, string.length)];
	label.attributedText = string;
	NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString:string];
	NSLayoutManager *manager = [NSLayoutManager new];
	NSTextContainer *container = [[NSTextContainer alloc] initWithSize:CGSizeMake(10000, 10000)];
	container.lineFragmentPadding = 0;
	[manager addTextContainer:container];
	[storage addLayoutManager:manager];
	[manager ensureLayoutForTextContainer:container];
	CGRect glyph = [manager boundingRectForGlyphRange:NSMakeRange(string.length - 1, 1) inTextContainer:container];
	CGFloat bySize = string.size.width - textWidth, byLayout = [manager usedRectForTextContainer:container].size.width - textWidth;
	CGFloat byLabel = label.intrinsicContentSize.width - labelWidth;
	printf("bounds %g %g %g %g: size %g layout %g label %g glyph %g x %g\n", bounds.origin.x, bounds.origin.y, bounds.size.width,
		bounds.size.height, bySize, byLayout, byLabel, glyph.size.width, glyph.size.height);
	if (fabs(byLayout - bySize) >= 1 || fabs(byLabel - bySize) >= 1)
		return -1;
	return round(bySize);
}

static void run(UIWindow *window)
{
	UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat new];
	format.scale = 1;
	UIImage *bitmap = [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(30, 30) format:format]
		imageWithActions:^(UIGraphicsImageRendererContext *context) {
			[UIColor.blueColor setFill];
			UIRectFill(CGRectMake(0, 0, 30, 30));
		}];
	/* A line reaches from the higher of the font's ascender and the attachment's top
	 * down to the lower of the descender and the attachment's bottom. */
	UIFont *font = [UIFont systemFontOfSize:20];
	CGFloat ascender = font.ascender, descender = -font.descender;
	CGSize size;
	Ink i = drawn(@"bitmap", bitmap, CGRectNull, &size);
	CHECK(size.width == 30 && fabs(size.height - (30 + descender)) <= 1.5);
	CHECK(near(i.left, 10) && near(i.top, 10) && near(i.right, 39) && near(i.bottom, 39) && i.blue > 800 && i.red == 0);
	i = drawn(@"bounds", bitmap, CGRectMake(0, -5, 16, 16), &size);
	CHECK(size.width == 16 && fabs(size.height - (ascender + MAX(descender, 5))) <= 1.5);
	/* Its bottom is five points below the baseline. */
	CHECK(near(i.left, 10) && near(i.right, 25) && i.bottom - i.top == 15 && fabs(i.bottom + 1 - 10 - 5 - ascender) <= 1.5 && i.blue > 200);
	i = drawn(@"template", [bitmap imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate], CGRectNull, &size);
	CHECK(i.red > 800 && i.blue == 0);
	UIImage *star = [UIImage systemImageNamed:@"star.fill"];
	i = drawn(@"symbol", star, CGRectNull, &size);
	CGSize plain = size;
	CHECK(i.red > 50 && i.black == 0 && i.right - i.left >= 16 && i.right - i.left <= 28 && i.bottom <= 10 + ascender + 4);
	/* The size of a symbol follows the text's font, not its own configuration. */
	drawn(@"symbol30", [UIImage systemImageNamed:@"star.fill" withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:30]],
		CGRectNull, &size);
	CHECK(CGSizeEqualToSize(size, plain));
	i = drawn(@"original", [star imageWithTintColor:UIColor.blueColor renderingMode:UIImageRenderingModeAlwaysOriginal], CGRectNull, &size);
	CHECK(i.blue > 50 && i.red == 0);
	/* A label draws them too. */
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 100, 40)];
	NSMutableAttributedString *text = [[NSMutableAttributedString alloc] initWithString:@"a "];
	[text appendAttributedString:[NSAttributedString attributedStringWithAttachment:[NSTextAttachment textAttachmentWithImage:bitmap]]];
	label.attributedText = text;
	CHECK([label intrinsicContentSize].width > 35 && [label intrinsicContentSize].height >= 30);
	i = ink([[[UIGraphicsImageRenderer alloc] initWithSize:label.bounds.size format:format]
		imageWithActions:^(UIGraphicsImageRendererContext *context) {
			[label drawRect:label.bounds];
		}]);
	CHECK(i.blue > 800);

	/* Text ending in an attachment fits on one line at the width it measures. */
	NSMutableAttributedString *line = [[NSMutableAttributedString alloc] initWithString:@"On Android tap the Menu "];
	[line appendAttributedString:[NSAttributedString attributedStringWithAttachment:[NSTextAttachment textAttachmentWithImage:bitmap]]];
	CGRect free = [line boundingRectWithSize:CGSizeMake(10000, 10000) options:NSStringDrawingUsesLineFragmentOrigin context:nil];
	CGRect fitted = [line boundingRectWithSize:CGSizeMake(ceil(free.size.width), 10000)
		options:NSStringDrawingUsesLineFragmentOrigin context:nil];
	CHECK(fitted.size.height == free.size.height && fitted.size.width == free.size.width);

	/* Bounds other than CGRectZero give an image attachment's size in every layout, not the
	 * image's: narrower, of no width, and taller than the line. */
	CHECK(added(bitmap, CGRectMake(0, -3, 6, 16), YES) == 6);
	CHECK(added(bitmap, CGRectMake(0, -3, 0, 16), YES) == 0);
	CHECK(added(bitmap, CGRectMake(0, -8, 16, 30), YES) == 16);
	CHECK(added(bitmap, CGRectZero, YES) == 30);
	CHECK(added(bitmap, CGRectMake(0, -3, 6, 16), NO) == 6);
}

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation AppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	self.window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 400, 600)];
	self.window.rootViewController = [UIViewController new];
	[self.window makeKeyAndVisible];
	[NSTimer scheduledTimerWithTimeInterval:0.5 repeats:NO block:^(NSTimer *timer) {
		run(self.window);
		printf("PASS\n");
		exit(0);
	}];
	return YES;
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"AppDelegate");
	}
}
