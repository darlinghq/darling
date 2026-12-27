// Copyright (C) 2026 Darling Developers
//
// UIKit: colors and symbol configurations in secure archives. A color keeps following the style after it was decoded. No
// window is needed. Runs on a Mac too, built for Mac Catalyst 26 with ARC. -DDARLING_ONLY adds what only Darling does.
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdlib.h>

static int failures, checks;
static void expect(BOOL ok, NSString *what)
{
	checks++;
	printf("%s: %s\n", ok ? "ok" : "FAIL", what.UTF8String);
	failures += !ok;
}

static NSData *archive(id object, NSError **error)
{
	return [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:error];
}

static id copyOf(id object, Class class)
{
	NSData *data = archive(object, NULL);
	return data != nil ? [NSKeyedUnarchiver unarchivedObjectOfClass:class fromData:data error:NULL] : nil;
}

static BOOL sameComponents(UIColor *a, UIColor *b, UIUserInterfaceStyle style)
{
	UITraitCollection *traits = [UITraitCollection traitCollectionWithUserInterfaceStyle:style];
	CGFloat x[4] = { -1, -1, -1, -1 }, y[4] = { -2, -2, -2, -2 };
	if (![[a resolvedColorWithTraitCollection:traits] getRed:&x[0] green:&x[1] blue:&x[2] alpha:&x[3]]
	    || ![[b resolvedColorWithTraitCollection:traits] getRed:&y[0] green:&y[1] blue:&y[2] alpha:&y[3]])
		return NO;
	for (int i = 0; i < 4; i++)
		if (fabs(x[i] - y[i]) > 1e-6)
			return NO;
	return YES;
}

static void color(UIColor *color, BOOL equal, NSString *name)
{
	UIColor *copy = copyOf(color, [UIColor class]);
	expect([copy isKindOfClass:[UIColor class]], [name stringByAppendingString:@" is decoded"]);
	expect(sameComponents(color, copy, UIUserInterfaceStyleLight), [name stringByAppendingString:@" in the light style"]);
	expect(sameComponents(color, copy, UIUserInterfaceStyleDark), [name stringByAppendingString:@" in the dark style"]);
	expect([copy CGColor] != NULL, [name stringByAppendingString:@" can be drawn with"]);
	if (equal)
		expect([color isEqual:copy], [name stringByAppendingString:@" is equal"]);
}

static void configuration(UIImageSymbolConfiguration *configuration, NSString *name)
{
	UIImageSymbolConfiguration *copy = copyOf(configuration, [UIImageSymbolConfiguration class]);
	expect(copy != nil && [configuration isEqual:copy], [name stringByAppendingString:@" is equal"]);
	expect(copy != nil && ![copy isEqual:[UIImageSymbolConfiguration configurationWithPointSize:77]],
	       [name stringByAppendingString:@" is not just any configuration"]);
}

/* Stands in for a color whose archive names a method that gives no color. */
@interface NamedColor : NSObject <NSSecureCoding>
@end
@implementation NamedColor
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { return [super init]; }
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:@"supportsSecureCoding" forKey:@"UISystemColorName"];
	[coder encodeInteger:2 forKey:@"UIColorComponentCount"];
	[coder encodeDouble:0.5 forKey:@"UIWhite"];
	[coder encodeDouble:1 forKey:@"UIAlpha"];
}
@end

#ifdef DARLING_ONLY
/* A subclass of an application, with a field after those of UIColor.  On macOS
 * the initializers of UIColor give another class, so there is none to archive. */
@interface TaggedColor : UIColor
@property (nonatomic, copy) NSString *tag;
@end
@implementation TaggedColor
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]) && [self isKindOfClass:[TaggedColor class]])
		self.tag = [coder decodeObjectOfClass:[NSString class] forKey:@"tag"];
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeObject:self.tag forKey:@"tag"];
}
@end

static void subclass(void)
{
	TaggedColor *color = [[TaggedColor alloc] initWithRed:0.1 green:0.2 blue:0.3 alpha:0.4];
	color.tag = @"mine";
	TaggedColor *copy = copyOf(color, [TaggedColor class]);
	expect([copy isKindOfClass:[TaggedColor class]] && [copy.tag isEqualToString:@"mine"], @"a subclass keeps its field");
	expect(sameComponents(color, copy, UIUserInterfaceStyleLight), @"and its components");
}
#endif

static void otherMethod(void)
{
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
	[archiver setClassName:@"UIColor" forClass:[NamedColor class]];
	[archiver encodeObject:[[NamedColor alloc] init] forKey:NSKeyedArchiveRootObjectKey];
	[archiver finishEncoding];
	id decoded = nil;
	@try {
		decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[UIColor class] fromData:archiver.encodedData error:NULL];
	} @catch (NSException *exception) {
	}
	expect(decoded == nil || [decoded isKindOfClass:[UIColor class]], @"a name that is no color gives none or a color");
#ifdef DARLING_ONLY
	expect([decoded isEqual:[UIColor colorWithWhite:0.5 alpha:1]], @"it gives the archived components");
#endif
}

int main(void)
{
	@autoreleasepool {
		color([UIColor colorWithRed:0.1 green:0.2 blue:0.3 alpha:0.4], YES, @"an RGB color");
		color([UIColor colorWithWhite:0.25 alpha:0.5], YES, @"a gray color");
		color([UIColor systemRedColor], YES, @"a system color");
		color([UIColor labelColor], YES, @"the label color");
		color([UIColor colorWithDynamicProvider:^(UITraitCollection *traits) {
			return traits.userInterfaceStyle == UIUserInterfaceStyleDark ? [UIColor whiteColor] : [UIColor redColor];
		}], NO, @"a dynamic color");
		color([[UIColor systemRedColor] colorWithAlphaComponent:0.5], NO, @"a translucent system color");

		UIGraphicsBeginImageContext(CGSizeMake(4, 4));
		UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
		UIGraphicsEndImageContext();
		UIColor *pattern = [UIColor colorWithPatternImage:image];
		NSError *error = nil;
		expect(archive(pattern, &error) == nil && error.code == NSCoderInvalidValueError, @"a pattern cannot be archived");
		Class c = [UIImageSymbolConfiguration class];
		error = nil;
		expect(archive([c configurationWithHierarchicalColor:pattern], &error) == nil && error.code == NSCoderInvalidValueError,
		       @"nor can a configuration with one");
#ifdef DARLING_ONLY
		subclass();
#endif
		otherMethod();

		UITraitCollection *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];
		configuration([c configurationWithPointSize:30], @"a size");
		configuration([c configurationWithPointSize:-3], @"a negative size");
		configuration([c configurationWithPointSize:12 weight:UIImageSymbolWeightBold scale:UIImageSymbolScaleLarge],
		              @"a size with weight and scale");
		configuration([c configurationWithTextStyle:UIFontTextStyleBody], @"a text style");
		configuration([c configurationWithHierarchicalColor:[UIColor redColor]], @"a color");
		configuration([c configurationWithHierarchicalColor:[UIColor systemRedColor]], @"a system color");
		configuration([[c configurationWithPointSize:9] configurationWithTraitCollection:dark], @"a trait collection");
		configuration([[c configurationWithPointSize:9] configurationWithLocale:[NSLocale localeWithLocaleIdentifier:@"de_DE"]],
		              @"a locale");
		configuration([c configurationWithVariableValueMode:UIImageSymbolVariableValueModeDraw], @"a variable value mode");
		configuration([c configurationWithColorRenderingMode:UIImageSymbolColorRenderingModeGradient],
		              @"a color rendering mode");
	}
	printf(failures == 0 ? "PASS: %d checks\n" : "FAILED: %2$d of %1$d checks\n", checks, failures);
	return failures != 0;
}
