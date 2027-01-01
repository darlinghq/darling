/* Copyright (C) 2026 Lubos Dolezel
 *
 * A change history fetch without a token: drop everything, then an add for each
 * contact, as CNChangeHistoryFetchRequest.h documents.  Darling keeps no
 * history, so any token gets the same answer.  Uses the prefix's contacts; on
 * macOS this needs a permission dialog. */
#import <Contacts/Contacts.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Visitor : NSObject <CNChangeHistoryEventVisitor>
{
@public
	int drops;
	NSMutableArray *names;
}
@end

@implementation Visitor
- (void)visitDropEverythingEvent:(CNChangeHistoryDropEverythingEvent *)event { drops++; }
- (void)visitAddContactEvent:(CNChangeHistoryAddContactEvent *)event { [names addObject:event.contact.givenName]; }
@end

int main(void)
{
	@autoreleasepool {
		CNContactStore *store = [[CNContactStore alloc] init];
		CNMutableContact *contact = [[CNMutableContact alloc] init];
		contact.givenName = @"Historytest";
		CNSaveRequest *add = [[CNSaveRequest alloc] init];
		[add addContact:contact toContainerWithIdentifier:nil];
		NSError *error = nil;
		CHECK([store executeSaveRequest:add error:&error]);

		CNChangeHistoryFetchRequest *request = [[CNChangeHistoryFetchRequest alloc] init];
		request.additionalContactKeyDescriptors = @[ CNContactGivenNameKey ];
		BOOL found = NO;
		for (int pass = 0; pass < 2; pass++) {
			CNFetchResult<NSEnumerator<CNChangeHistoryEvent *> *> *result =
				[store enumeratorForChangeHistoryFetchRequest:request error:&error];
			CHECK(result != nil);
			CHECK(result.currentHistoryToken.length > 0);
			Visitor *visitor = [[Visitor alloc] init];
			visitor->names = [[NSMutableArray alloc] init];
			CNChangeHistoryEvent *first = [result.value nextObject];
			CHECK([first isKindOfClass:[CNChangeHistoryDropEverythingEvent class]]);
			[first acceptEventVisitor:visitor];
			for (CNChangeHistoryEvent *event in result.value)
				[event acceptEventVisitor:visitor];
			CHECK(visitor->drops == 1);
			found = [visitor->names containsObject:@"Historytest"];
			CHECK(found);
			request.startingToken = store.currentHistoryToken;
		}
		CNSaveRequest *remove = [[CNSaveRequest alloc] init];
		[remove deleteContact:contact];
		CHECK([store executeSaveRequest:remove error:&error]);
	}
	puts("PASS");
	return 0;
}
