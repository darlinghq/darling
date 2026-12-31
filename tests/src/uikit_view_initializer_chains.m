/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Which initializers of a subclass run when a view is made with another one: subclasses set themselves up in one of them.
 * The same results on macOS 27.3 (Mac Catalyst).
 */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <string.h>

static int failures;
static char order[200];

static void Note(const char *step) { strlcat(order, step, sizeof(order)); }

#define FRAME - (instancetype)initWithFrame:(CGRect)frame { Note("frame "); return [super initWithFrame:frame]; }

@interface Cell : UITableViewCell
@end
@implementation Cell
FRAME
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)identifier
{
	Note(style == UITableViewCellStyleDefault && identifier == nil ? "default " : "style ");
	return [super initWithStyle:style reuseIdentifier:identifier];
}
@end

@interface Header : UITableViewHeaderFooterView
@end
@implementation Header
FRAME
- (instancetype)initWithReuseIdentifier:(NSString *)identifier { Note("reuse "); return [super initWithReuseIdentifier:identifier]; }
@end

@interface Effect : UIVisualEffectView
@end
@implementation Effect
FRAME
- (instancetype)initWithEffect:(UIVisualEffect *)effect { Note("effect "); return [super initWithEffect:effect]; }
@end

@interface Image : UIImageView
@end
@implementation Image
FRAME
- (instancetype)initWithImage:(UIImage *)image { Note("image "); return [super initWithImage:image]; }
@end

@interface Indicator : UIActivityIndicatorView
@end
@implementation Indicator
FRAME
- (instancetype)initWithActivityIndicatorStyle:(UIActivityIndicatorViewStyle)style
{
	Note("style ");
	return [super initWithActivityIndicatorStyle:style];
}
@end

@interface Segments : UISegmentedControl
@end
@implementation Segments
FRAME
- (instancetype)initWithItems:(NSArray *)items { Note("items "); return [super initWithItems:items]; }
@end

static void Check(const char *name, UIView *view, const char *expected, CGSize size)
{
	if (strcmp(order, expected) != 0 || (size.width >= 0 && !CGSizeEqualToSize(view.frame.size, size))) {
		printf("FAIL %s: \"%s\" instead of \"%s\", %g x %g\n", name, order, expected, view.frame.size.width, view.frame.size.height);
		failures++;
	}
	order[0] = 0;
}

int main(void)
{
	@autoreleasepool {
		CGRect rect = CGRectMake(5, 6, 100, 50);
		CGSize any = CGSizeMake(-1, -1);
		Check("cell init", [[Cell alloc] init], "frame default ", CGSizeMake(320, 44));
		Check("cell frame", [[Cell alloc] initWithFrame:rect], "frame default ", CGSizeMake(320, 44));
		Check("cell style", [[Cell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"a"], "style ", any);
		Check("header init", [[Header alloc] init], "frame reuse ", any);
		Check("header reuse", [[Header alloc] initWithReuseIdentifier:@"a"], "reuse ", any);
		Check("effect init", [[Effect alloc] init], "frame effect ", CGSizeZero);
		Check("effect frame", [[Effect alloc] initWithFrame:rect], "frame effect ", rect.size);
		Check("effect effect", [[Effect alloc] initWithEffect:nil], "effect ", CGSizeZero);
		Image *image = [[Image alloc] initWithImage:nil];
		Check("image image", image, "image ", CGSizeZero);
		if (image.userInteractionEnabled) {
			printf("FAIL an image view takes touches\n");
			failures++;
		}
		Check("image init", [[Image alloc] init], "frame ", CGSizeZero);
		Check("indicator style", [[Indicator alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge], "style ", any);
		Check("indicator frame", [[Indicator alloc] initWithFrame:rect], "frame ", any);
		Segments *segments = [[Segments alloc] initWithItems:@[@"a", @"b"]];
		Check("segments items", segments, "items ", any);
		if (segments.numberOfSegments != 2) {
			printf("FAIL %ld segments\n", (long)segments.numberOfSegments);
			failures++;
		}
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
