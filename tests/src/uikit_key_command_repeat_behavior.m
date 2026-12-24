// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: UIKeyCommand's repeatBehavior (Mac Catalyst 17) is UIMenuElementRepeatBehaviorAutomatic by default,
// keeps what is set, is copied with the command and is reachable through key-value coding.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UIKeyCommand *command = [UIKeyCommand keyCommandWithInput:@"f" modifierFlags:UIKeyModifierCommand
		                                                    action:@selector(copy:)];
		CHECK([command repeatBehavior] == UIMenuElementRepeatBehaviorAutomatic);
		[command setRepeatBehavior:UIMenuElementRepeatBehaviorNonRepeatable];
		CHECK([command repeatBehavior] == UIMenuElementRepeatBehaviorNonRepeatable);
		UIKeyCommand *copy = [command copy];
		CHECK([copy repeatBehavior] == UIMenuElementRepeatBehaviorNonRepeatable);
		[command setValue:@(UIMenuElementRepeatBehaviorRepeatable) forKey:@"repeatBehavior"];
		CHECK([command repeatBehavior] == UIMenuElementRepeatBehaviorRepeatable);
		CHECK([copy repeatBehavior] == UIMenuElementRepeatBehaviorNonRepeatable);
	}
	printf("OK: UIKeyCommand repeatBehavior\n");
	return 0;
}
