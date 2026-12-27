// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The Swift API of MailUI: texts, queries, the empty search suggestions, and what Darling does not have. Needs a display.
// It checks our own choices, so it is not meant for the framework of macOS.

import AppIntents
import AppKit
import EmailDaemon
import Foundation
import MailUI
import MailUIShims
import SwiftUI

final class Item: MUIOpenMailboxQuicklyItem {
	let id = 1
	var icon: Image { Image(systemName: "tray") }
	var tintColor: Color { .blue }
	static func == (a: Item, b: Item) -> Bool { a === b }
}

final class Delegate: NSObject, MUIOpenMailboxQuicklyDelegate {}

final class Address: NSObject, ECEmailAddressConvertible {}

final class Bar: BucketsViewControllerProtocol {}

final class BarDelegate: BucketsViewControllerDelegate {
	var log: [Int] = []
	func bucketsViewController(_ controller: any BucketsViewControllerProtocol, didSelectBucket bucket: MUIBucket, unseenPredicate: NSPredicate?) { log.append(bucket.rawValue) }
	func bucketsViewController(_ controller: any BucketsViewControllerProtocol, didDeselectBucket bucket: MUIBucket) { log.append(-bucket.rawValue) }
	func bucketsViewController(_ controller: any BucketsViewControllerProtocol, updatedPredicateForFocusedAccounts predicate: NSPredicate) -> NSPredicate { predicate }
	func bucketsViewController(_ controller: any BucketsViewControllerProtocol, performCategoryChangeAction action: EMMessageCategoryChangeAction) {}
}

@main
struct Test {
	static var failures = 0
	static func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

	@MainActor static func main() async {
		check("".partiallyRedactedString == "" && "ab".partiallyRedactedString == "ab", "short texts are kept")
		check(!"abcdef".partiallyRedactedString.contains("bcdef"), "a longer text is redacted")
		let address = "abcdef@example.com".partiallyRedactedAddress ?? ""
		check(address.hasSuffix("@example.com") && !address.contains("bcdef"), "an address is redacted")
		check("abcdef".partiallyRedactedAddress?.contains("abcdef") == false, "a text without @ is redacted")
		check("kind == \"abc 12\" && x".redactedQueryString == "kind == \"xxx xx\" && x", "a query is redacted between quotes")

		check(String?.none.isNilOrEmpty && Optional("").isNilOrEmpty && !Optional(" ").isNilOrEmpty, "isNilOrEmpty")
		let english = Locale(identifier: "en_US")
		check(Optional("two words").capitalizedIfDesirable(locale: english) == "Two words", "capital letter")
		check(Optional("ABC").capitalizedIfDesirable(locale: english) == "ABC", "the rest is kept")
		check(String?.none.capitalizedIfDesirable(locale: english) == nil, "no text")
		check(Optional(AttributedString("a b")).toString == "a b" && AttributedString?.none.toString == nil, "toString")
		check(Optional(AttributedString("a")).htmlString == nil, "htmlString")
		check(["/tmp/a.txt"].asIntentFiles.map(\.filename) == ["a.txt"], "files of an intent")
		let font = NSFont.systemFont(ofSize: 12)
		check("a".height(width: 500, font: font) > 0, "height of a line")
		check(String(repeating: "word ", count: 50).height(width: 50, font: font) > "a".height(width: 50, font: font), "height of several lines")

		check(CSQueryBuilder().build().isEmpty && CSQueryBuilder().buildOr().isEmpty, "query without conditions")
		let builder = CSQueryBuilder().addIDPredicate("a\"b").addInboxPredicate()
		check(builder.build().contains("\"a\\\"b\"") && builder.build().contains(" && "), "all conditions: \(builder.build())")
		let more = CSQueryBuilder().addAppEntityIDPredicate("E1").addAuthorPredicate("A1").addConversationIDPredicate("C1").build()
		check(["\"E1\"", "\"A1\"", "\"C1\""].allSatisfy { more.contains($0) }, "conditions with a value: \(more)")
		check(CSQueryBuilder().addEmailPredicate().build().contains("email"), "messages only")
		check(builder.buildOr().contains(" || ") && !builder.buildOr().contains(" && "), "one condition")
		let read: [MailMessageQueryComparator] = [.isRead(true)], unread: [MailMessageQueryComparator] = [.isRead(false)]
		check(read.mailMessageQuery != unread.mailMessageQuery, "read and unread")
		let texts: [MailMessageQueryComparator] = [.subject("S1"), .senderEquals("N1", "a@example.com")]
		check(["S1", "N1", "a@example.com"].allSatisfy { texts.mailMessageQuery.contains($0) }, "subject and sender")
		let start = Date(timeIntervalSinceReferenceDate: 1000), end = Date(timeIntervalSinceReferenceDate: 5000)
		let range: [MailMessageQueryComparator] = [.withinDateRange(start, end)]
		check(range.mailMessageQuery.contains("1000.0, 5000.0"), "dates of a query")
		check([MailMessageQueryComparator.subject(nil)].mailMessageQuery == [MailMessageQueryComparator]().mailMessageQuery, "no subject")
		check(type(of: CSQueryBuilder.queryContext) == type(of: CSQueryBuilder.searchIndexerQueryContext), "query contexts")

		let category = MUISearchSuggestionCategory()
		var cache = GroupedSearchItems.SectionCache(sortedSectionKinds: [(.contacts, category)], makeItem: { _ in nil })
		cache.items.beginUpdate()
		cache.items.replaceSections(with: [MUISearchSuggestion()])
		cache.items.endUpdateAndRemoveOldSections()
		check(cache.cachedSections().isEmpty && cache.items.suggestions(in: category).isEmpty, "no sections")
		check(cache.items[MUISearchSuggestion()] == nil && !cache.items.containsAllMailboxesSuggestion(), "no items")
		check(SearchItem.Contact(suggestion: MUIContactSuggestion()) == nil, "no contact of a stub")
		check(GroupedSearchItems.Section.Kind.contacts.title != GroupedSearchItems.Section.Kind.links.title, "headings")

		check(MUIBucket(rawValue: 1).localizedTitle != MUIBucket(rawValue: 2).localizedTitle, "titles of categories")
		let tip = MUIOnboardingTip(rawValue: 1)
		check(tip.title == nil && !tip.showActionButtons, "no introduction")
		check(tip.badgeCountInformationLabel(withPrimaryUnreadCount: 3, otherUnreadCount: 4).contains("4"), "unread messages")
		check(AppIntentError.noActiveAccounts != AppIntentError.noMessagesFound, "errors")

		let document = await DocumentThumbnailGenerator.generateThumbnail(url: URL(fileURLWithPath: "/tmp/a"), scale: 2)
		let place = await LocationSnapshotGenerator.getLocationFromAddress(address: "Street 1")
		check(document == nil && place == nil, "no pictures")
		var answered = false
		RichLinkMetadataGenerator(messageRepository: nil).retreiveMetadata(for: "a", messageID: "b") { answered = $0 == nil }
		check(answered, "no details of a link")

		let helper = MUILastSeenBucketHelper(mailboxes: [], configuration: .init(
			messageRepository: EMMessageRepository(), mailboxRepository: EMMailboxRepository(),
			mailboxCategoryStorage: EMMailboxCategoryCloudStorage(), predicateUpdater: { $0 }, unseenCountUpdater: { _, _ in }))
		let pair = EFPair<NSDate, NSDate>()
		helper.setlastSeenDates(pair, for: MUIBucket(rawValue: 1))
		check(helper.lastSeenDates(for: MUIBucket(rawValue: 1)) === pair && helper.lastSeenDates(for: MUIBucket(rawValue: 2)) !== pair, "dates")
		helper.clearState()
		check(helper.lastSeenDates(for: MUIBucket(rawValue: 1)) !== pair, "dates are forgotten")

		check(MemoryLayout<any BucketsViewControllerProtocol>.size == 16 && MemoryLayout<any BucketsViewControllerDelegate>.size == 16, "protocols are bound to classes")
		let delegate = BarDelegate(), asDelegate: any BucketsViewControllerDelegate = delegate
		asDelegate.bucketsViewController(Bar(), didSelectBucket: MUIBucket(rawValue: 5), unseenPredicate: nil)
		asDelegate.bucketsViewController(Bar(), didDeselectBucket: MUIBucket(rawValue: 5))
		check(delegate.log == [5, -5], "delegate of the categories")
		_ = MUIOpenMailboxQuicklyView<Item>(delegate: Delegate()).body
		check(QuickReply.additionalWebViewPadding == 0, "quick reply")

		let heading = SectionTitleSupplementaryView_macOS(frame: NSRect(x: 0, y: 0, width: 100, height: 20))
		heading.updateWithTitle(title: "A")
		heading.updateWithTitle(title: "B")
		check(heading.subviews.count == 1 && (heading.subviews.first as? NSTextField)?.stringValue == "B", "heading")
		check(SectionTitleSupplementaryView_macOS.reuseIdentifier.rawValue == SectionTitleSupplementaryView_macOS.reuseIdentifierString, "identifier")

		let ada = IntentPerson(identifier: .unknown, name: .displayName("Ada"), handle: .init(emailAddress: "a@example.com"))
		let phone = IntentPerson(handle: .init(phoneNumber: "123"))
		check(ada.displayString == "Ada" && ada.rawEmailAddress == "a@example.com", "name and address of a person")
		check(IntentPerson(handle: .init(emailAddress: "b@example.com")).displayString == "b@example.com", "a person without a name")
		check(phone.rawEmailAddress == nil && [phone, ada].emailAddresses == ["a@example.com"], "only email addresses")
		let nobody = Address().intentPerson
		check(nobody.handle == nil && nobody.name == .unknown && nobody.identifier == .unknown, "an address that cannot be read")

		let id = MailMessageEntityID(mailMessageID: "m1", uniqueIdentifier: "u1", fileProtectionType: .complete)
		check(id.encodedID.mailMessageID == "m1" && id.encodedID.uniqueIdentifier == "u1", "parts of an identifier")
		check("m2".mailMessageID == "m2" && "m2".uniqueIdentifier == "m2", "text that is no identifier")
		let item = CSSearchableItem()
		item.uniqueIdentifier = id.encodedID
		check(item.mailMessageEntityID.mailMessageID == "m1" && String.encodeMessageID(using: item) == id.encodedID, "message of an item")
		let other = CSSearchableItem()
		other.uniqueIdentifier = "m3"
		check(other.mailMessageEntityID.mailMessageID == "m3" && String.encodeMessageID(using: other).mailMessageID == "m3", "item with another identifier")
		check(other.mailMessageEntityID.uniqueIdentifier == "" && other.mailMessageEntityID.protectionClass == .completeUntilFirstUserAuthentication, "what another identifier does not say")
		check(item.senderIntentPerson == nil && (item.toIntentPersons + item.ccIntentPersons + item.bccIntentPersons).isEmpty, "no recipients")
		check(CSSearchableItemAttributeSet().additionalRecipientEmailAddresses == nil
			&& CSSearchableItemAttributeSet().hiddenAdditionalRecipientEmailAddresses == nil, "no more recipients")
		var found = true
		do { _ = try EMMessageRepository().message(forMailMessageEntityID: id) } catch { found = (error as? AppIntentError) != .noMessagesFound }
		check(!found, "no message")
		check((try? EMMessageRepository().messageObjectIDs(forMailMessageEntityIDs: [id]).isEmpty) == true, "no messages")

		print(failures == 0 ? "PASS: mailui_swift" : "\(failures) checks failed")
		exit(failures == 0 ? 0 : 1)
	}
}
