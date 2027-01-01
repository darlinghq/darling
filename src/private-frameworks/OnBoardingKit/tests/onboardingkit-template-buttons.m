/*
 * Regression test for OBTemplateContainerViewController tray buttons and
 * OBTemplateView -initWithTitle:bodyText:symbol:contentLayoutStyle:.
 *   clang -fno-objc-arc -framework AppKit -framework OnBoardingKit \
 *         -o /tmp/onboardingkit-template-buttons \
 *         src/private-frameworks/OnBoardingKit/tests/onboardingkit-template-buttons.m
 * Exits non-zero on failure.
 */
#import <AppKit/AppKit.h>
#import <OnBoardingKit/OnBoardingKit.h>
#include <stdio.h>

static int fail;

static void report(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		fail = 1;
}

int main(void)
{
	@autoreleasepool {
		NSMutableString *t1 = [NSMutableString stringWithString:@"Continue"];
		NSMutableString *t2 = [NSMutableString stringWithString:@"Go Back"];
		NSMutableString *t3 = [NSMutableString stringWithString:@"Learn More"];
		OBTemplateContainerViewController *vc =
			[[[OBTemplateContainerViewController alloc]
				initWithFirstButtonTitle:t1
				       secondButtonTitle:t2
				         linkButtonTitle:t3] autorelease];
		[t1 setString:@"Mutated1"];
		[t2 setString:@"Mutated2"];
		[t3 setString:@"Mutated3"];
		report(vc != nil, "OBTemplateContainerViewController initWithFirstButtonTitle:... returns non-nil");
		report([vc isKindOfClass:[NSViewController class]], "OBTemplateContainerViewController is NSViewController");

		NSButton *b1 = [vc firstButton];
		report(b1 != nil, "firstButton returns non-nil");
		report([b1 isKindOfClass:[NSButton class]], "firstButton is NSButton");
		report([b1 isKindOfClass:[OBBoldTrayButton class]], "firstButton is OBBoldTrayButton");
		report([[b1 title] isEqualToString:@"Continue"], "firstButton uses copied initial title");
		report([vc firstButton] == b1, "firstButton returns stable cached instance");

		NSButton *b2 = [vc secondButton];
		report(b2 != nil, "secondButton returns non-nil");
		report([b2 isKindOfClass:[NSButton class]], "secondButton is NSButton");
		report([b2 isKindOfClass:[OBLinkTrayButton class]], "secondButton is OBLinkTrayButton");
		report([[b2 title] isEqualToString:@"Go Back"], "secondButton uses copied initial title");
		report([vc secondButton] == b2, "secondButton returns stable cached instance");

		NSButton *b3 = [vc linkButton];
		report(b3 != nil, "linkButton returns non-nil");
		report([b3 isKindOfClass:[NSButton class]], "linkButton is NSButton");
		report([b3 isKindOfClass:[OBLinkTrayButton class]], "linkButton is OBLinkTrayButton");
		report([[b3 title] isEqualToString:@"Learn More"], "linkButton uses copied initial title");
		report([vc linkButton] == b3, "linkButton returns stable cached instance");

		NSButton *custom1 = [[[NSButton alloc] initWithFrame:NSZeroRect] autorelease];
		[custom1 setTitle:@"Custom1"];
		NSButton *custom2 = [[[NSButton alloc] initWithFrame:NSZeroRect] autorelease];
		[custom2 setTitle:@"Custom2"];
		[vc setFirstButton:custom1];
		[vc setFirstButton:custom1];
		report([vc firstButton] == custom1, "setFirstButton: stores and self-assigns safely");
		[vc setFirstButton:custom2];
		report([vc firstButton] == custom2, "setFirstButton: replaces existing button");
		[vc setFirstButton:nil];
		report([vc firstButton] == nil, "setFirstButton:nil stays nil without resurrecting");

		[vc setSecondButton:custom1];
		[vc setSecondButton:custom1];
		report([vc secondButton] == custom1, "setSecondButton: stores and self-assigns safely");
		[vc setSecondButton:nil];
		report([vc secondButton] == nil, "setSecondButton:nil stays nil without resurrecting");

		[vc setLinkButton:custom1];
		[vc setLinkButton:custom1];
		report([vc linkButton] == custom1, "setLinkButton: stores and self-assigns safely");
		[vc setLinkButton:nil];
		report([vc linkButton] == nil, "setLinkButton:nil stays nil without resurrecting");

		OBTemplateContainerViewController *mixed =
			[[[OBTemplateContainerViewController alloc]
				initWithFirstButtonTitle:@"Next"
				       secondButtonTitle:nil
				         linkButtonTitle:nil] autorelease];
		report([[[mixed firstButton] title] isEqualToString:@"Next"],
		       "mixed nil titles: firstButton keeps non-nil title");
		report([mixed secondButton] != nil, "mixed nil titles: secondButton lazily created");
		report([mixed linkButton] != nil, "mixed nil titles: linkButton lazily created");

		OBTemplateContainerViewController *def = [[[OBTemplateContainerViewController alloc] init] autorelease];
		report([def firstButton] != nil, "default-init firstButton returns non-nil");
		report([def secondButton] != nil, "default-init secondButton returns non-nil");
		report([def linkButton] != nil, "default-init linkButton returns non-nil");

		NSMutableString *mTitle = [NSMutableString stringWithString:@"Welcome"];
		NSMutableString *mBody = [NSMutableString stringWithString:@"Transfer your data."];
		OBTemplateView *tv = [[[OBTemplateView alloc]
			     initWithTitle:mTitle
			          bodyText:mBody
			            symbol:@"arrow.left.arrow.right"
			contentLayoutStyle:2] autorelease];
		[mTitle setString:@"Mutated"];
		[mBody setString:@"Mutated"];
		report(tv != nil, "OBTemplateView initWithTitle:bodyText:symbol:contentLayoutStyle: returns non-nil");
		report([tv isKindOfClass:[NSView class]], "OBTemplateView is NSView");
		report([[tv title] isEqualToString:@"Welcome"], "OBTemplateView copies title in init");
		report([[tv bodyText] isEqualToString:@"Transfer your data."], "OBTemplateView copies bodyText in init");
		report([[tv symbol] isEqual:@"arrow.left.arrow.right"], "OBTemplateView stores symbol");
		report([tv contentLayoutStyle] == 2, "OBTemplateView stores contentLayoutStyle");

		NSMutableString *setT = [NSMutableString stringWithString:@"UpdatedTitle"];
		NSMutableString *setB = [NSMutableString stringWithString:@"UpdatedBody"];
		[tv setTitle:setT];
		[tv setBodyText:setB];
		[setT setString:@"MutatedAgain"];
		[setB setString:@"MutatedAgain"];
		report([[tv title] isEqualToString:@"UpdatedTitle"], "setTitle: copies mutable string");
		report([[tv bodyText] isEqualToString:@"UpdatedBody"], "setBodyText: copies mutable string");
		NSImage *img = [[[NSImage alloc] initWithSize:NSMakeSize(16, 16)] autorelease];
		[tv setSymbol:img];
		report([tv symbol] == img, "setSymbol: retains new symbol object");
		[tv setSymbol:nil];
		report([tv symbol] == nil, "setSymbol:nil clears symbol");
		[tv setContentLayoutStyle:5];
		report([tv contentLayoutStyle] == 5, "setContentLayoutStyle: updates style");

		OBTemplateView *tvFrame = [[[OBTemplateView alloc] initWithFrame:NSMakeRect(0, 0, 100, 50)] autorelease];
		report(tvFrame != nil && [tvFrame title] == nil && [tvFrame bodyText] == nil &&
		       [tvFrame symbol] == nil && [tvFrame contentLayoutStyle] == 0,
		       "OBTemplateView initWithFrame: starts with zeroed properties");

		OBTemplateView *tvNil = [[[OBTemplateView alloc]
			     initWithTitle:nil
			          bodyText:nil
			            symbol:img
			contentLayoutStyle:0] autorelease];
		report(tvNil != nil && [tvNil title] == nil && [tvNil bodyText] == nil,
		       "OBTemplateView accepts nil title and bodyText");
		report([tvNil symbol] == img, "OBTemplateView retains non-string symbol object");
	}
	return fail;
}
