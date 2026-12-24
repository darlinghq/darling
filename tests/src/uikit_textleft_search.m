/* Copyright (C) 2026 Lubos Dolezel
 *
 * Search field tokens and the search bar's scope bar. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UISearchTextField *field = [[UISearchTextField alloc] initWithFrame:CGRectMake(0, 0, 300, 34)];
		CHECK(field.allowsDeletingTokens && field.tokens.count == 0);
		[field insertToken:[UISearchToken tokenWithIcon:nil text:@"a"] atIndex:0];
		[field insertToken:[UISearchToken tokenWithIcon:nil text:@"b"] atIndex:1];
		CHECK(field.tokens.count == 2);
		[field becomeFirstResponder];
		[field deleteBackward];
		CHECK(field.tokens.count == 1);

		UISearchBar *bar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, 300, 90)];
		bar.scopeButtonTitles = @[ @"All", @"Some" ];
		bar.showsScopeBar = YES;
		bar.selectedScopeButtonIndex = 1;
		bar.selectedScopeButtonIndex = 7;
		CHECK(bar.selectedScopeButtonIndex == 1);
		CHECK([field endEditing:YES]);
	}
	puts("PASS");
	return 0;
}
