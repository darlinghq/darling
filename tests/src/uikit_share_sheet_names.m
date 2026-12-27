// CFLAGS: -framework Foundation -framework CoreGraphics
/* Names that Mac Catalyst applications use from ShareSheet, UIKit, AppKit, AXRuntime and UIKitMacHelper without a
 * public header. The expectations are what macOS 26 does; there the test must run from an application bundle.
 * Needs a display. UIKit is an iOSSupport framework, so it is looked up at run time. */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

@interface NSObject (Names)
+ (UIColor *)_catalystAccentColor;
+ (id)actionCustomizationWithTitle:(NSString *)t identifier:(NSString *)i footerText:(NSString *)f handler:(void (^)(void))h;
+ (id)switchCustomizationWithTitle:(NSString *)t identifier:(NSString *)i footerText:(NSString *)f value:(BOOL)v valueChangedHandler:(void (^)(BOOL))h;
+ (id)textFieldCustomizationWithText:(NSString *)t placeholder:(NSString *)p identifier:(NSString *)i footerText:(NSString *)f textChangedHandler:(void (^)(NSString *))h;
+ (id)pickerCustomizationWithIdentifier:(NSString *)i options:(NSArray *)o selectedOptionIndex:(NSInteger)n footerText:(NSString *)f valueChangedHandler:(void (^)(NSInteger))h;
- (id)_initGroupWithName:(NSString *)n identifier:(NSString *)i customizations:(NSArray *)c;
- (void)setEnabled:(BOOL)enabled;
- (BOOL)enabled;
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		failures++;
	}
}

static void *load(const char *path)
{
	void *image = dlopen(path, RTLD_NOW);
	expect(image != NULL, path);
	return image;
}

static void expectString(void *image, const char *name, NSString *value)
{
	CFStringRef const *s = image ? dlsym(image, name) : NULL;
	expect(s != NULL && [(__bridge NSString *)*s isEqualToString:value], name);
}

static BOOL has(id c, NSString *title, NSString *footer)
{
	NSString *t = [c valueForKey:@"title"], *f = [c valueForKey:@"footerText"];
	return c != nil && (t == title || [t isEqualToString:title]) && (f == footer || [f isEqualToString:footer]) &&
	       [[c valueForKey:@"identifier"] isEqualToString:@"i"] && [c enabled];
}

static void testCustomizations(void)
{
	Class item = NSClassFromString(@"_UIActivityItemCustomization");
	Class group = NSClassFromString(@"_UIActivityItemCustomizationGroup");
	id a = [item actionCustomizationWithTitle:@"T" identifier:@"i" footerText:@"f" handler:^{}];
	expect(has(a, @"T", @"f"), "action");
	expect(has([item actionCustomizationWithTitle:@"T" identifier:@"i" footerText:nil handler:^{}], @"T", nil), "no footer");
	expect(has([item switchCustomizationWithTitle:@"T" identifier:@"i" footerText:@"f" value:YES valueChangedHandler:^(BOOL v) {}], @"T", @"f"), "switch");
	expect(has([item textFieldCustomizationWithText:@"text" placeholder:@"p" identifier:@"i" footerText:@"f" textChangedHandler:^(NSString *s) {}], @"text", @"f"), "text field");
	id picker = [item pickerCustomizationWithIdentifier:@"i" options:@[] selectedOptionIndex:0 footerText:@"f" valueChangedHandler:^(NSInteger n) {}];
	expect(has(picker, nil, @"f"), "picker");
	expect([picker isEqual:[item pickerCustomizationWithIdentifier:@"i" options:@[] selectedOptionIndex:0 footerText:@"f" valueChangedHandler:nil]], "equal without a title");

	id b = [item actionCustomizationWithTitle:@"T" identifier:@"i" footerText:@"f" handler:nil];
	expect([a isEqual:b], "same values are equal whatever the handler");
	expect(![a isEqual:[item actionCustomizationWithTitle:@"U" identifier:@"i" footerText:@"f" handler:nil]], "other title");
	expect(![a isEqual:[item actionCustomizationWithTitle:@"T" identifier:@"j" footerText:@"f" handler:nil]], "other identifier");
	expect(![a isEqual:[item actionCustomizationWithTitle:@"T" identifier:@"i" footerText:@"g" handler:nil]], "other footer");
	expect(![a isEqual:@"T"], "not equal to a string");
	[b setEnabled:NO];
	expect(![a isEqual:b], "other enabled");

	NSMutableArray *items = [NSMutableArray arrayWithObject:b];
	id g = [[group alloc] _initGroupWithName:@"N" identifier:@"g" customizations:items];
	[items removeAllObjects];
	expect([[g valueForKey:@"customizations"] count] == 1, "the group copies its items");
	expect([g isEqual:[[group alloc] _initGroupWithName:@"N" identifier:@"g" customizations:@[b]]], "equal groups");
	expect(![g isEqual:[[group alloc] _initGroupWithName:@"O" identifier:@"g" customizations:@[b]]], "other group name");
	expect(![g isEqual:[[group alloc] _initGroupWithName:@"N" identifier:@"h" customizations:@[b]]], "other group identifier");
	expect(![g isEqual:[[group alloc] _initGroupWithName:@"N" identifier:@"g" customizations:@[]]], "other group items");

	id mixed = [[group alloc] _initGroupWithName:@"N" identifier:@"g" customizations:@[a, b]];
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:mixed requiringSecureCoding:YES error:NULL];
	id back = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:group fromData:data error:NULL] : nil;
	expect(back != nil && [mixed isEqual:back], "archived group");
	NSArray *decoded = [back valueForKey:@"customizations"];
	expect([decoded count] == 2 && [decoded[0] enabled] && ![decoded[1] enabled], "archived enabled flags");
}

static void expectRect(CGRect r, CGFloat x, CGFloat y, CGFloat w, CGFloat h, const char *what)
{
	expect(fabs(r.origin.x - x) < 1e-9 && fabs(r.origin.y - y) < 1e-9 && fabs(r.size.width - w) < 1e-9 &&
	       fabs(r.size.height - h) < 1e-9, what);
}

/* Applications bind these in AppKit. */
static void testAppKitNames(void *appkit)
{
	struct { const char *name; CGFloat value; } rates[] = {
		{"UICollectionLayoutSectionOrthogonalScrollingDecelerationRateAutomatic", -1},
		{"UICollectionLayoutSectionOrthogonalScrollingDecelerationRateNormal", 0.998},
		{"UICollectionLayoutSectionOrthogonalScrollingDecelerationRateFast", 0.99},
	};
	for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++) {
		const CGFloat *rate = appkit ? dlsym(appkit, rates[i].name) : NULL;
		expect(rate != NULL && *rate == rates[i].value, rates[i].name);
	}

	CGRect (*integral)(CGRect, CGFloat) = appkit ? dlsym(appkit, "UIRectIntegralWithScale") : NULL;
	CGRect (*centered)(CGRect, CGPoint, CGFloat) = appkit ? dlsym(appkit, "UIRectCenteredAboutPointScale") : NULL;
	expect(integral != NULL && centered != NULL, "rectangle functions");
	if (integral == NULL || centered == NULL)
		return;
	expectRect(integral(CGRectMake(0.3, 0.6, 10.2, 5.5), 1), 0, 0, 11, 7, "integral at 1x");
	expectRect(integral(CGRectMake(0.3, 0.6, 10.2, 5.5), 2), 0, 0.5, 10.5, 6, "integral at 2x");
	expectRect(integral(CGRectMake(-0.3, -0.6, 1.1, 1.1), 3), -1 / 3., -2 / 3., 4 / 3., 4 / 3., "integral at 3x");
	expectRect(integral((CGRect){{5.4, 5.4}, {-2.2, -3.3}}, 2), 5, 5, -1.5, -2.5, "integral of a negative size");
	expectRect(integral(CGRectMake(0.99996, 0, 1.00008, 1), 2), 1, 0, 1, 1, "integral of edges almost on a pixel");
	expectRect(integral(CGRectMake(0.9999, 0, 1.0002, 1), 2), 0.5, 0, 2, 1, "integral of edges just off a pixel");
	expect(CGRectIsNull(integral(CGRectNull, 0)), "integral of the null rectangle");
	expectRect(centered(CGRectMake(7, 9, 10, 5), CGPointMake(0, 0), 1), -5, -3, 10, 5, "centered at 1x");
	expectRect(centered(CGRectMake(0, 0, 3.3, 4.7), CGPointMake(10.3, 11.7), 2), 8.5, 9.5, 3.3, 4.7, "centered at 2x");
	expectRect(centered(CGRectMake(1.5, 1.5, 0, 0), CGPointMake(-4.4, 2.2), 3), -13 / 3., 7 / 3., 0, 0, "centered empty");
}

static void testAccentColor(void)
{
	Class color = NSClassFromString(@"UIColor"), collection = NSClassFromString(@"UITraitCollection");
	for (NSNumber *style in @[@(UIUserInterfaceStyleLight), @(UIUserInterfaceStyleDark)]) {
		UITraitCollection *traits = [collection traitCollectionWithUserInterfaceStyle:[style integerValue]];
		expect([[[color _catalystAccentColor] resolvedColorWithTraitCollection:traits]
		               isEqual:[[color tintColor] resolvedColorWithTraitCollection:traits]], "accent color");
	}
}

@interface NamesDelegate : NSObject <UIApplicationDelegate>
@end

@implementation NamesDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	void *helper = load("/System/Library/PrivateFrameworks/UIKitMacHelper.framework/UIKitMacHelper");
	id (*shared)(void) = helper ? dlsym(helper, "UINSSharedApplicationDelegate") : NULL;
	id app = [NSClassFromString(@"NSApplication") valueForKey:@"sharedApplication"];
	expect(shared != NULL && shared() != nil && shared() == [app valueForKey:@"delegate"] && shared() != self,
	       "UINSSharedApplicationDelegate is AppKit's delegate");
	testAccentColor();
	if (failures == 0)
		puts("PASS");
	exit(failures != 0);
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		void *uikit = load("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit");
		void *ax = load("/System/Library/PrivateFrameworks/AXRuntime.framework/AXRuntime");
		expectString(uikit, "UIActivityTypeCloudSharing", @"com.apple.UIKit.activity.CloudSharing");
		expectString(uikit, "UIActivityTypeCreateReminder", @"com.apple.reminders.sharingextension");
		expectString(uikit, "UIActivityTypeSaveToFiles", @"com.apple.DocumentManagerUICore.SaveToFiles");
		expectString(uikit, "UIActivityTypeSaveToNotes", @"com.apple.mobilenotes.SharingExtension");
		expectString(uikit, "UIActivityTypeUserDefaults", @"com.apple.UIKit.activity.UserDefaults");
		expectString(uikit, "UIFlowLayoutCommonRowHorizontalAlignmentKey", @"UIFlowLayoutCommonRowHorizontalAlignmentKey");
		expectString(uikit, "UIFlowLayoutLastRowHorizontalAlignmentKey", @"UIFlowLayoutLastRowHorizontalAlignmentKey");
		expectString(uikit, "UIFlowLayoutRowVerticalAlignmentKey", @"UIFlowLayoutRowVerticalAlignmentKey");
		expectString(ax, "UIAccessibilityTokenAnnouncementPriority", @"UIAccessibilityTokenAnnouncementPriority");
		expectString(ax, "UIAccessibilityTokenLowPitch", @"UIAccessibilityTokenLowPitch");
		testAppKitNames(load("/System/Library/Frameworks/AppKit.framework/AppKit"));
		testCustomizations();
		int (*run)(int, char **, NSString *, NSString *) = uikit ? dlsym(uikit, "UIApplicationMain") : NULL;
		expect(run != NULL, "UIApplicationMain");
		return run ? run(argc, argv, nil, @"NamesDelegate") : 1;
	}
}
