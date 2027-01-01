// CFLAGS: -framework Foundation -framework Accounts
// Copyright (C) 2026 Darling developers
//
// ACAccountStore answers a request for the accounts of some types: there are none.
#import <Accounts/Accounts.h>
#import <Accounts/Accounts_Private.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		ACAccountStore *store = [ACAccountStore defaultStore];
		NSArray *types = [NSArray arrayWithObject:ACAccountTypeIdentifierIMAP];
		dispatch_semaphore_t answered = dispatch_semaphore_create(0);
		__block BOOL empty = NO, sameThread = NO;

		// First, so that a crash on the other thread comes before the end of the test.
		[store accountsWithAccountTypeIdentifiers:types completion:nil];
		[store accountsWithAccountTypeIdentifiers:types completion:^(NSArray *accounts, NSError *error) {
			empty = [accounts isKindOfClass:[NSArray class]] && [accounts count] == 0 && error == nil;
			sameThread = [NSThread isMainThread];
			dispatch_semaphore_signal(answered);
		}];
		if (dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) != 0) {
			printf("FAIL: no answer\n");
			return 1;
		}
		if (!empty || sameThread) {
			printf("FAIL: empty array without an error %d, on the calling thread %d\n", empty, sameThread);
			return 1;
		}
		if (dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC)) == 0) {
			printf("FAIL: a second answer\n");
			return 1;
		}
		printf("OK\n");
		return 0;
	}
}
