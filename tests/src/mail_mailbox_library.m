// CFLAGS: -Isrc/private-frameworks/Mail/include -Isrc/private-frameworks/MailCore/include -Isrc/private-frameworks/EmailDaemon/include -Isrc/private-frameworks/Email/include -Isrc/private-frameworks/EmailFoundation/include -Isrc/private-frameworks/AppleAccount/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework Mail -framework Email -framework EmailDaemon -framework MailCore -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Darling Developers */

/* The mailbox and library model of Darling's Mail.framework (MRC). */

#import <Foundation/Foundation.h>
#import <Mail/Mail.h>
#include <objc/runtime.h>
#include <stdio.h>

static int failures;

#define expect(condition) do { \
	if (!(condition)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); ++failures; } \
} while (0)

/* The forwarding stubs answer any message, so ask the class itself. */
static BOOL has(id object, SEL selector) { return class_respondsToSelector(object_getClass(object), selector); }

static void check_library(void)
{
	Class library = [MFLibrary class];
	MFLibrary *shared = [MFLibrary defaultLibrary];
	expect(has(library, @selector(isInitialized)) && has(shared, @selector(setInitialized:)));
	expect(![MFLibrary isInitialized]);
	[shared setInitialized:YES];
	expect([MFLibrary isInitialized]);
	[shared setInitialized:NO];
	expect(![MFLibrary isInitialized]);
	expect(has(library, @selector(log)) && [MFLibrary log] != nil && [MFLibrary log] == [MFLibrary log]);
	expect(has(library, @selector(libraryStatusAsWriter:)) && [MFLibrary libraryStatusAsWriter:NO] == 0);
	expect(has(shared, @selector(persistence)) && [shared persistence] == nil);
	expect(has(shared, @selector(upgradeMessageDirectoriesIfNeeded)) && has(shared, @selector(updateDatabaseValuesIfNeeded)));
	[shared upgradeMessageDirectoriesIfNeeded];
	[shared updateDatabaseValuesIfNeeded];
	NSArray *messages = [shared messagesMatchingCriterion:nil options:0 searchType:0];
	expect([messages isKindOfClass:[NSArray class]] && messages.count == 0);
	expect(has([MFLibraryStore class], @selector(defaultLoadOptions)) && [MFLibraryStore defaultLoadOptions] == 0);
}

static void check_mailboxes(void)
{
	NSArray *none = [MFMailbox smartMailboxes];
	expect([none isKindOfClass:[NSArray class]] && none.count == 0);
	MFMailbox *mailbox = [[[MFMailbox alloc] initWithDictionaryRepresentation:@{
		MFMailboxKeyName: @"Projects",
		MFSmartMailboxKeyID: @"projects-id",
		MFMailboxChildrenKey: @[@{MFMailboxKeyName: @"Darling"}, @"not a dictionary"],
	} copyUUID:YES] autorelease];
	expect([[mailbox displayName] isEqual:@"Projects"]);
	expect([[mailbox persistentUIIdentifier] isEqual:@"projects-id"]);
	expect([mailbox children].count == 1 && [[[[mailbox children] firstObject] displayName] isEqual:@"Darling"]);
	MFMailbox *fresh = [[[MFMailbox alloc] initWithDictionaryRepresentation:@{MFSmartMailboxKeyID: @"projects-id"} copyUUID:NO] autorelease];
	expect([fresh persistentUIIdentifier].length && ![[fresh persistentUIIdentifier] isEqual:@"projects-id"]);
	expect([fresh displayName] == nil && [fresh children].count == 0);
	expect(has(mailbox, @selector(displayNameUsingAccountNameIfSpecial:allowOrphanedAlertString:)) && [[mailbox displayNameUsingAccountNameIfSpecial:YES allowOrphanedAlertString:NO] isEqual:@"Projects"]);
	expect(has(mailbox, @selector(account)) && [mailbox account] == [MFLocalAccount localAccount]);
	expect(has(mailbox, @selector(accountRelativePath)) && [[mailbox accountRelativePath] isEqual:@""]);
	expect(has(mailbox, @selector(isSpecialMailbox)) && ![mailbox isSpecialMailbox]);
	NSMutableArray *copied = [mailbox mutableCopyOfChildren];
	expect([copied isEqual:[mailbox children]] && copied.count == 1);
	[copied release];
	__block NSUInteger visited = 0;
	[mailbox enumerateVisibleChildrenHidingGmail:NO usingBlock:^(__unused id child, __unused NSUInteger idx, __unused BOOL *stop) { ++visited; }];
	expect(visited == 1);

	MFSpecialMailbox *made = [[[MFSpecialMailbox alloc] initWithDictionaryRepresentation:@{MFMailboxKeyName: @"Mine"} copyUUID:NO] autorelease];
	expect([[made displayName] isEqual:@"Mine"] && ![made isSpecialMailbox]);
	MFSpecialMailbox *parentMailbox = [[[MFSpecialMailbox alloc] initWithDictionaryRepresentation:@{
		MFMailboxChildrenKey: @[@{MFMailboxKeyName: @"Child"}],
	} copyUUID:NO] autorelease];
	expect([parentMailbox children].count == 1 && [[[[parentMailbox children] firstObject] displayName] isEqual:@"Child"]);
	NSMutableArray *ownChildren = [parentMailbox mutableCopyOfChildren];
	expect(ownChildren.count == 1);
	[ownChildren release];
	MFMailbox *empty = [[[MFMailbox alloc] initWithDictionaryRepresentation:nil copyUUID:YES] autorelease];
	expect([empty displayName] == nil && [empty persistentUIIdentifier].length && [empty children].count == 0);
	MFMailbox *notADictionary = [[[MFMailbox alloc] initWithDictionaryRepresentation:(NSDictionary *)@"text" copyUUID:YES] autorelease];
	expect([notADictionary displayName] == nil && [notADictionary children].count == 0);
	MFMailbox *wrongTypes = [[[MFMailbox alloc] initWithDictionaryRepresentation:@{MFMailboxKeyName: @1, MFSmartMailboxKeyID: @2, MFMailboxChildrenKey: @"none"} copyUUID:YES] autorelease];
	expect([wrongTypes displayName] == nil && [[wrongTypes persistentUIIdentifier] isKindOfClass:[NSString class]] && [wrongTypes children].count == 0);

	NSMutableArray *list = [NSMutableArray array];
	if (mailbox) [list addObject:mailbox];
	[MFMailbox setSmartMailboxes:list];
	[list removeAllObjects];
	expect([MFMailbox smartMailboxes].count == 1 && [[MFMailbox smartMailboxes] firstObject] == mailbox);
	[MFMailbox setSmartMailboxes:nil];
	expect([MFMailbox smartMailboxes] != nil && [MFMailbox smartMailboxes].count == 0);

	NSDictionary *persisted = @{MFMailboxKeyName: @"Projects"};
	expect([MFMailbox _switchMailboxTypesFromPersistedTypesForMailboxDictionary:persisted] == persisted);
	MFSpecialMailbox *inbox = [MFSpecialMailbox inboxMailbox];
	expect(has(inbox, @selector(criterion)) && [inbox criterion] == nil);
	id file = [MFSyncedSmartMailboxesFile syncedSmartMailboxesFile];
	expect([file isKindOfClass:[MFSyncedSmartMailboxesFile class]] && file == [MFSyncedSmartMailboxesFile syncedSmartMailboxesFile]);
	NSArray *vips = [[MFVIPSendersController sharedInstance] VIPSendersMailboxes];
	expect([vips isKindOfClass:[NSArray class]] && vips.count == 0);
}

static void check_criteria_and_sorting(void)
{
	MFMessageCriterion *criterion = [[[MFMessageCriterion alloc] init] autorelease];
	expect(has(criterion, @selector(setCriterionType:)) && has(criterion, @selector(setQualifier:)) && has(criterion, @selector(setSpecialMailboxTypeCode:)));
	expect([criterion criterionType] == 0 && [criterion qualifier] == 0 && [criterion specialMailboxTypeCode] == 0);
	[criterion setCriterionType:3];
	[criterion setQualifier:5];
	[criterion setSpecialMailboxTypeCode:7];
	expect([criterion criterionType] == 3 && [criterion qualifier] == 5 && [criterion specialMailboxTypeCode] == 7);

	MFMessageSortingInformation *information = [[[MFMessageSortingInformation alloc] init] autorelease];
	expect(has(information, @selector(setSortValues:)) && has(information, @selector(setSkipAutomaticSecondarySort:)));
	expect([information sortValues] == nil && ![information skipAutomaticSecondarySort]);
	NSArray *values = @[@"a"];
	[information setSortValues:values];
	[information setSkipAutomaticSecondarySort:YES];
	expect([information sortValues] == values && [information skipAutomaticSecondarySort]);

	Class value = [MFMessageSortingValue class];
	expect(has(value, @selector(copySortDataForMessages:sortOrders:includeDataForAutomaticSecondarySort:withDelegate:)));
	expect([MFMessageSortingValue copySortDataForMessages:@[] sortOrders:@[] includeDataForAutomaticSecondarySort:NO withDelegate:nil] == nil);
	NSArray *expanded = [MFMessageThread messagesByExpandingThreads:values];
	expect([expanded isEqual:values]);
}

int main(void)
{
	@autoreleasepool {
		check_library();
		check_mailboxes();
		check_criteria_and_sorting();
	}
	if (failures) { fprintf(stderr, "FAIL mail_mailbox_library: %d\n", failures); return 1; }
	printf("PASS: mail_mailbox_library\n");
	return 0;
}
