// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -F/System/iOSSupport/System/Library/Frameworks -framework Foundation -framework UIKit
/* +[UIColor _dynamicColorWithColorsByTraitCollection:], as it behaves on macOS 26.7.3 (Mac Catalyst): which color
 * is chosen for some traits, and the dictionaries it refuses. Needs no display. */
#import <UIKit/UIKit.h>
#include <stdio.h>

@interface UIColor (Dictionary)
+ (UIColor *)_dynamicColorWithColorsByTraitCollection:(NSDictionary<UITraitCollection *, UIColor *> *)colors;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static UITraitCollection *all(NSArray *traits) { return [UITraitCollection traitCollectionWithTraitsFromCollections:traits]; }
static UIColor *red(int percent) { return [UIColor colorWithRed:percent / 100.0 green:0 blue:0 alpha:1]; }

static int chosen(NSDictionary *colors, NSArray *traits)
{
	CGFloat value = -1, other;
	[[[UIColor _dynamicColorWithColorsByTraitCollection:colors] resolvedColorWithTraitCollection:all(traits)] getRed:&value green:&other blue:&other alpha:&other];
	return (int)(value * 100 + 0.5);
}

static BOOL refused(NSDictionary *colors, NSString *reason)
{
	@try {
		[UIColor _dynamicColorWithColorsByTraitCollection:colors];
	} @catch (NSException *exception) {
		return [exception.name isEqual:NSInvalidArgumentException] && [exception.reason hasPrefix:reason];
	}
	return NO;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		UITraitCollection *none = [UITraitCollection new], *light = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleLight], *dark = [UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark];
		UITraitCollection *normal = [UITraitCollection traitCollectionWithAccessibilityContrast:UIAccessibilityContrastNormal], *high = [UITraitCollection traitCollectionWithAccessibilityContrast:UIAccessibilityContrastHigh];
		UITraitCollection *elevated = [UITraitCollection traitCollectionWithUserInterfaceLevel:UIUserInterfaceLevelElevated], *p3 = [UITraitCollection traitCollectionWithDisplayGamut:UIDisplayGamutP3], *pad = [UITraitCollection traitCollectionWithUserInterfaceIdiom:UIUserInterfaceIdiomPad];

		NSDictionary *styles = @{ none : red(1), light : red(2), dark : red(3) };
		CHECK(chosen(styles, @[]) == 1 && chosen(styles, @[ light ]) == 2 && chosen(styles, @[ dark ]) == 3);
		CHECK(chosen(styles, @[ dark, high, elevated, p3, pad ]) == 3);
		CHECK(chosen(@{ none : red(1) }, @[ dark ]) == 1);

		// the order of importance: idiom, style, contrast, gamut, level
		CHECK(chosen(@{ none : red(1), pad : red(2), all(@[ dark, high ]) : red(3) }, @[ pad, dark, high ]) == 2);
		CHECK(chosen(@{ none : red(1), dark : red(2), high : red(3) }, @[ dark, high ]) == 2);
		CHECK(chosen(@{ none : red(1), high : red(2), p3 : red(3) }, @[ high, p3 ]) == 2);
		CHECK(chosen(@{ none : red(1), all(@[ dark, p3 ]) : red(2), all(@[ dark, elevated ]) : red(3) }, @[ dark, p3, elevated ]) == 2);
		CHECK(chosen(@{ none : red(1), dark : red(2), all(@[ dark, high ]) : red(3) }, @[ dark, high ]) == 3);
		CHECK(chosen(@{ none : red(1), all(@[ dark, high ]) : red(2) }, @[ dark ]) == 1);

		// the level counts in the dark style only
		CHECK(chosen(@{ none : red(1), all(@[ light, elevated ]) : red(2) }, @[ light ]) == 2);
		CHECK(chosen(@{ none : red(1), all(@[ dark, elevated ]) : red(2) }, @[ dark ]) == 1);

		CHECK(refused(@{}, @"Requires one or more colors"));
		CHECK(refused(@{ light : red(1), dark : red(2) }, @"Dynamic color dictionary must specify a fallback color"));
		CHECK(refused(@{ high : red(1) }, @"Dynamic color dictionary must specify a fallback color"));
		CHECK(refused(@{ none : red(1), normal : red(2) }, @"Dynamic color dictionary contains a redundant trait collection"));
		CHECK(refused(@{ none : red(1), elevated : red(2) }, @"Dynamic color dictionary contains a redundant trait collection"));
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
