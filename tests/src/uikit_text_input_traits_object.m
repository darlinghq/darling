/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The object behind the key "textInputTraits" of the text views.  Expected
 * values: macOS 26.7.3 (Mac Catalyst).
 */
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#import <objc/runtime.h>

static int failures;

static void check(const char *what, const char *view, BOOL ok)
{
	printf("%s: %s: %s\n", ok ? "ok" : "FAIL", view, what);
	failures += !ok;
}

static void look(UIView *view)
{
	const char *name = object_getClassName(view);
	id traits = [view valueForKey:@"textInputTraits"];
	check("class", name, strcmp(object_getClassName(traits), "UITextInputTraits") == 0);
	check("same object again", name, traits == [view valueForKey:@"textInputTraits"]);
	check("system blue at first", name, [[traits valueForKey:@"insertionPointColor"] isEqual:[UIColor systemBlueColor]]);
	[traits setValue:[UIColor redColor] forKey:@"insertionPointColor"];
	check("keeps a color", name, [[traits valueForKey:@"insertionPointColor"] isEqual:[UIColor redColor]]);
	[view setTintColor:[UIColor greenColor]];
	check("the tint color doesn't change it", name, [[traits valueForKey:@"insertionPointColor"] isEqual:[UIColor redColor]]);
	[traits setValue:nil forKey:@"insertionPointColor"];
	check("nil", name, [traits valueForKey:@"insertionPointColor"] == nil);
}

int main(void)
{
	@autoreleasepool {
		look([[UITextView alloc] init]);
		look([[UITextField alloc] init]);
		look([[UISearchBar alloc] init]);
		look([[UISearchTextField alloc] init]);
		UITextView *view = [[UITextView alloc] init];
		[view setKeyboardType:UIKeyboardTypeURL];
		check("public traits", "UITextView", [[[view valueForKey:@"textInputTraits"] valueForKey:@"keyboardType"] integerValue] == UIKeyboardTypeURL);
		BOOL raised = NO;
		@try { [[[UITextField alloc] init] setValue:[UIColor redColor] forKey:@"insertionPointColor"]; }
		@catch (NSException *e) { raised = YES; }
		check("the view itself has no such key to set", "UITextField", raised);
	}
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
