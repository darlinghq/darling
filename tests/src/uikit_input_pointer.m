// Copyright (C) 2026 Lubos Dolezel
//
// Hover, context menus, key commands and the window's size limits, with the input of the window system, run by
// tests/uikit_input.sh.
#import "uikit_input_common.h"

static NSMutableString *trace;

@interface Target : UIView <UIContextMenuInteractionDelegate, UIPointerInteractionDelegate>
@end
@implementation Target
- (UIContextMenuConfiguration *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
			configurationForMenuAtLocation:(CGPoint)location
{
	[trace appendFormat:@"menu(%d,%d) ", (int)location.x, (int)location.y];
	return [UIContextMenuConfiguration configurationWithIdentifier:nil previewProvider:nil
		actionProvider:^UIMenu *(NSArray<UIMenuElement *> *suggested) {
			return [UIMenu menuWithTitle:@"" children:@[ [UIAction actionWithTitle:@"First" image:nil identifier:nil
				handler:^(UIAction *action) { [trace appendString:@"first "]; }] ]];
		}];
}
- (UIPointerRegion *)pointerInteraction:(UIPointerInteraction *)interaction regionForRequest:(UIPointerRegionRequest *)request
		       defaultRegion:(UIPointerRegion *)region
{
	if (![trace containsString:@"region"])
		[trace appendString:@"region "];
	return region;
}
- (void)hover:(UIHoverGestureRecognizer *)hover
{
	if (hover.state == UIGestureRecognizerStateBegan)
		[trace appendString:@"enter "];
	else if (hover.state == UIGestureRecognizerStateEnded)
		[trace appendString:@"leave "];
}
@end

/* A control of a program's own whose primary action is its menu. */
@interface MenuControl : UIControl
@end
@implementation MenuControl
- (UIContextMenuConfiguration *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
			configurationForMenuAtLocation:(CGPoint)location
{
	[trace appendString:@"control "];
	return [UIContextMenuConfiguration configurationWithIdentifier:nil previewProvider:nil
		actionProvider:^UIMenu *(NSArray<UIMenuElement *> *suggested) {
			return [UIMenu menuWithTitle:@"" children:@[ [UIAction actionWithTitle:@"Second" image:nil identifier:nil
				handler:^(UIAction *action) { [trace appendString:@"second "]; }] ]];
		}];
}
@end

@interface Commands : UIViewController
@end
@implementation Commands
- (BOOL)canBecomeFirstResponder { return YES; }
- (NSArray<UIKeyCommand *> *)keyCommands
{
	return @[ [UIKeyCommand keyCommandWithInput:@"k" modifierFlags:UIKeyModifierCommand action:@selector(command:)],
		  [UIKeyCommand keyCommandWithInput:@"f" modifierFlags:UIKeyModifierCommand action:@selector(find:)],
		  [UIKeyCommand keyCommandWithInput:UIKeyInputDownArrow modifierFlags:0 action:@selector(down:)] ];
}
/* The menu bar has Find with these keys; the responder's command wins. */
- (void)find:(id)sender { [trace appendString:@"find "]; }
- (void)command:(UIKeyCommand *)sender { [trace appendString:@"command "]; }
- (void)down:(UIKeyCommand *)sender { [trace appendString:@"down "]; }
@end

static void runTest(void)
{
	__block Target *target;
	__block Commands *controller;
	M(trace = [NSMutableString string];
	  controller = [Commands new];
	  testWindow.rootViewController = controller;
	  target = [[Target alloc] initWithFrame:CGRectMake(20, 40, 200, 100)];
	  target.backgroundColor = UIColor.grayColor;
	  [controller.view addSubview:target];
	  [target addInteraction:[[UIContextMenuInteraction alloc] initWithDelegate:target]];
	  [target addInteraction:[[UIPointerInteraction alloc] initWithDelegate:target]];
	  [target addGestureRecognizer:[[UIHoverGestureRecognizer alloc] initWithTarget:target action:@selector(hover:)]];
	  [controller becomeFirstResponder];);
	pause_(0.5);

	CGPoint inside = windowPoint(target, 50, 30), outside = windowPoint(target, 300, 200);
	M([trace setString:@""];);
	drive(0.8, [NSString stringWithFormat:@"@move %d %d", (int)outside.x, (int)outside.y]);
	drive(0.8, [NSString stringWithFormat:@"@move %d %d", (int)inside.x, (int)inside.y]);
	EXPECT(trace, @"region enter ");
	M([trace setString:@""];);
	drive(0.8, [NSString stringWithFormat:@"@move %d %d", (int)outside.x, (int)outside.y]);
	EXPECT(trace, @"leave ");

	M([trace setString:@""];);
	key(@"super", @"k", 37);
	key(@"-", @"Down", 108);
	key(@"super", @"f", 33);
	EXPECT(trace, @"command down find ");

	/* A secondary click asks for the menu at the point; its first item is chosen with the keyboard. */
	M([trace setString:@""];);
	drive(1.0, [NSString stringWithFormat:@"@rightclick %d %d", (int)inside.x, (int)inside.y]);
	/* The menu opens at the pointer, its first item next to it. */
	click(CGPointMake(inside.x + 20, inside.y + 10), 1, @"-");
	pause_(1);
	M(CHECK([trace containsString:@"menu(50,30) "]); CHECK([trace containsString:@"first "]););

	/* A click on a control opens the menu below it if the menu is the primary action, and not otherwise. */
	__block MenuControl *control;
	M([trace setString:@""];
	  control = [[MenuControl alloc] initWithFrame:CGRectMake(20, 160, 60, 30)];
	  control.contextMenuInteractionEnabled = YES;
	  [controller.view addSubview:control];);
	pause_(0.3);
	click(windowPoint(control, 30, 15), 1, @"-");
	pause_(0.5);
	EXPECT(trace, @"");
	M(control.showsMenuAsPrimaryAction = YES;);
	click(windowPoint(control, 30, 15), 1, @"-");
	pause_(1);
	click(windowPoint(control, 20, 40), 1, @"-");
	pause_(1);
	EXPECT(trace, @"control second ");

	/* The window stays within the scene's size limits. */
	__block UIWindowScene *scene;
	M(scene = testWindow.windowScene;
	  scene.sizeRestrictions.minimumSize = CGSizeMake(500, 400);
	  scene.sizeRestrictions.maximumSize = CGSizeMake(900, 700););
	pause_(1);
	/* A larger window takes the maximum at once. */
	M(CHECK(testWindow.bounds.size.width == 900 && testWindow.bounds.size.height == 700););
	drive(1.5, @"@resize 300 200");
	M(printf("size %g x %g\n", testWindow.bounds.size.width, testWindow.bounds.size.height););
	M(CHECK(testWindow.bounds.size.width == 500 && testWindow.bounds.size.height == 400););
	drive(1.5, @"@resize 1200 1000");
	M(printf("size %g x %g\n", testWindow.bounds.size.width, testWindow.bounds.size.height););
	M(CHECK(testWindow.bounds.size.width == 900 && testWindow.bounds.size.height == 700););
	drive(1.5, @"@resize 640 480");
	M(printf("size %g x %g\n", testWindow.bounds.size.width, testWindow.bounds.size.height););
	M(CHECK(testWindow.bounds.size.width == 640); CHECK(testWindow.bounds.size.height == 480););
}
