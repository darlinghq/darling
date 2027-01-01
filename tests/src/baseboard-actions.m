// Copyright (C) 2026 Darling Developers
//
// Guest test: BSSettings/BSMutableSettings, BSActionResponse, BSActionResponder, BSAction, BSInvalidatable
// behave per the declarations in WebKit's BaseBoardSPI.h; undeclared selectors still forward safely.
#import <BaseBoard/BaseBoard.h>
#include <stdio.h>

@interface BSAction (DarlingStubTest)
- (id)darlingStubInstanceProbe;
@end

static int failures;
#define CHECK(cond, msg) do { if (cond) printf("PASS %s\n", msg); else { printf("FAIL %s\n", msg); failures++; } } while (0)

@interface Inv : NSObject <BSInvalidatable> { @public BOOL done; }
@end
@implementation Inv
- (void)invalidate { done = YES; }
@end

int main(void)
{
	@autoreleasepool {
		BSMutableSettings *m = [[BSMutableSettings alloc] init];
		CHECK([m objectForSetting:3] == nil, "unset setting is nil");
		[m setObject:@"a" forSetting:3];
		[m setObject:@"b" forSetting:7];
		CHECK([[m objectForSetting:3] isEqual:@"a"] && [[m objectForSetting:7] isEqual:@"b"], "set/get by key");
		[m setObject:@"c" forSetting:3];
		CHECK([[m objectForSetting:3] isEqual:@"c"], "overwrite");
		BSSettings *c = [m copy];
		[m setObject:@"d" forSetting:3];
		CHECK([[c objectForSetting:3] isEqual:@"c"] && [[c class] isEqual:[BSSettings class]], "copy is immutable snapshot");
		BOOL threw = NO;
		@try { [m setObject:nil forSetting:1]; } @catch (NSException *e) { threw = YES; }
		CHECK(threw, "placeholder behaviour, see P14: nil object fails loud");

		BSActionResponse *ok = [BSActionResponse response];
		CHECK(ok != nil && ok.error == nil, "+response has no error");
		NSError *err = [NSError errorWithDomain:@"d" code:5 userInfo:nil];
		CHECK([[BSActionResponse responseForError:err].error isEqual:err], "+responseForError: keeps error");

		__block BSActionResponse *got = nil;
		__block int calls = 0;
		BSActionResponder *r = [BSActionResponder responderWithHandler:^(BSActionResponse *resp) { got = resp; calls++; }];
		BSAction *a = [[BSAction alloc] initWithInfo:m responder:r];
		CHECK(a.info != m && [[a.info objectForSetting:3] isEqual:@"d"] && [[a.info objectForSetting:7] isEqual:@"b"], "info round-trips as an equal copy");
		[m setObject:@"e" forSetting:3];
		CHECK([[a.info objectForSetting:3] isEqual:@"d"], "info is a copy");
		CHECK([a canSendResponse], "can send before responding");
		[a sendResponse:ok];
		CHECK(calls == 1 && got == ok, "handler receives the response");
		CHECK(![a canSendResponse], "placeholder behaviour, see P17: cannot send twice");
		BSAction *none = [[BSAction alloc] initWithInfo:nil responder:nil];
		CHECK(![none canSendResponse] && none.info == nil, "placeholder behaviour, see P19: no responder cannot send");

		CHECK([a darlingStubInstanceProbe] == nil, "undeclared selector forwards");
		Inv *i = [[Inv alloc] init];
		[(id<BSInvalidatable>)i invalidate];
		CHECK(i->done, "BSInvalidatable invalidate");
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
