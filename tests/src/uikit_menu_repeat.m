/* Copyright (C) 2026 Lubos Dolezel
 *
 * -repeatBehavior of actions, commands and key commands.  The expectations hold
 * on macOS 26.7.3 (Mac Catalyst).  No display needed. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UIAction *action = [UIAction actionWithTitle:@"a" image:nil identifier:nil handler:^(UIAction *a) {}];
		UICommand *command = [UICommand commandWithTitle:@"c" image:nil action:@selector(copy:) propertyList:nil];
		UIKeyCommand *key = [UIKeyCommand keyCommandWithInput:@"k" modifierFlags:0 action:@selector(paste:)];
		for (id element in @[ action, command, key ]) {
			CHECK([element repeatBehavior] == UIMenuElementRepeatBehaviorAutomatic);
			[element setRepeatBehavior:UIMenuElementRepeatBehaviorRepeatable];
			CHECK([element repeatBehavior] == UIMenuElementRepeatBehaviorRepeatable);
			id copy = [element copy];
			CHECK([copy repeatBehavior] == UIMenuElementRepeatBehaviorRepeatable);
		}
	}
	puts("PASS");
	return 0;
}
