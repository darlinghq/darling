// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreData
import Dispatch
import Foundation
import NotesShared

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition {
        print("FAIL:", label)
        failures += 1
    }
}

let posted = Notification.Name("NotesSharedSwiftTest")

func post(_ value: Int) {
    NotificationCenter.default.post(name: posted, object: nil, userInfo: ["value": value])
}

extension ICAccount: ICAccountObject {}

final class Counter: @unchecked Sendable {
    var count = 0
}

// The watchdog makes a missing element a failure instead of a hang.
func next(_ iterator: NotificationSource<Int>.Iterator) async -> Int? {
    let reader = Task { () -> Int? in
        var iterator = iterator
        return await iterator.next()
    }
    let watchdog = Task {
        try await Task.sleep(nanoseconds: 2_000_000_000)
        reader.cancel()
    }
    defer { watchdog.cancel() }
    return await reader.value
}

func testNotificationSource() async {
    let counter = Counter()
    let source = NotificationSource<Int>(observing: posted, object: nil) {
        counter.count += 1
        return $0.userInfo?["value"] as? Int
    }

    let cancelled = Task {
        var iterator = source.makeAsyncIterator()
        while await iterator.next() != nil {}
    }
    try? await Task.sleep(nanoseconds: 200_000_000)
    cancelled.cancel()
    await cancelled.value
    counter.count = 0
    post(0)
    check(counter.count == 0, "a cancelled iterator removes its observers")

    do {
        let first = source.makeAsyncIterator()
        let second = source.makeAsyncIterator()
        post(1)
        let a = await next(first)
        let b = await next(second)
        check(a == 1, "first iterator after a cancelled one receives")
        check(b == 1, "second iterator receives the same element")
    }
    counter.count = 0
    post(2)
    check(counter.count == 0, "a finished iterator removes its observers")
}

func testObjectReferences() {
    typealias Reference = ICObjectReferences<Int>
    let attachment = Reference.attachment(4, "a", false, [])
    let note = Reference.note(3, nil, [attachment])
    let folder = Reference.folder(2, "b", [note])
    let account = Reference.account(1, "c", [folder])

    check(account.identifier == 1 && account.title == "c" && account.type == .account, "reference getters")
    check(note.title == nil, "a note may have no title")
    check(account.recursiveChildren.map(\.identifier) == [2, 3, 4], "recursiveChildren")
    check(account.recursiveIdentifiers == [1, 2, 3, 4], "recursiveIdentifiers")
    check(account.recursiveNoteCount == 1 && account.recursiveAttachmentCount == 1, "recursive counts")
    check(account.filterChildren { $0.type != .note }.recursiveIdentifiers == [1, 2], "filterChildren")
    check(account.mapIdentifiers { $0 * 10 }.recursiveIdentifiers == [10, 20, 30, 40], "mapIdentifiers")
    check(folder < account && account != folder, "references order by title")
}

final class SaveContext: NSManagedObjectContext {
    var dirty = false
    var failing = false
    var saves = 0

    override func hasChanges() -> Bool { dirty }

    override func save() throws {
        saves += 1
        if failing {
            throw CocoaError(.coreData)
        }
    }
}

func testSave() {
    let context = SaveContext()
    check(context.ic_save(withLogDescription: "clean") && context.saves == 0, "ic_save without changes")
    context.dirty = true
    check(context.ic_save(withLogDescription: "dirty") && context.saves == 1, "ic_save with changes")
    context.failing = true
    check(!context.ic_save(withLogDescription: "expected failure %d", 1) && context.saves == 2, "ic_save failure")
}

func testIdentifiers() {
    let table = TableID(contextType: .modern, managedIdentifier: "x")
    check(table == TableID(contextType: .modern, managedIdentifier: "x"), "equal identifiers")
    check(table != TableID(contextType: .html, managedIdentifier: "x"), "context type distinguishes")
    check(table != TableID(contextType: .modern, managedIdentifier: "y"), "managed identifier distinguishes")
    check(table.description == "TableID(x)", "identifier description")

    let entities = ["ICAccount", "ICHashtag"].map { name -> NSEntityDescription in
        let entity = NSEntityDescription()
        entity.setName(name)
        entity.setManagedObjectClassName(name)
        return entity
    }
    let model = NSManagedObjectModel()
    model.setEntities(entities)
    let context = NSManagedObjectContext()
    let one = ICAccount(entity: entities[0], insertInto: context)!
    let two = ICAccount(entity: entities[0], insertInto: context)!
    let first = AccountID(authority: .init(one), contextType: .modern)
    check(first == AccountID(authority: .init(one), contextType: .modern), "one account has one identifier")
    check(first != AccountID(authority: .init(two), contextType: .modern), "two accounts differ")
    check(one.entityIdentifier == first && one.entityIdentifier != two.entityIdentifier, "account objects differ")

    let tag = ICHashtag(entity: entities[1], insertInto: context)!
    let other = ICHashtag(entity: entities[1], insertInto: context)!
    check(tag.entityIdentifier == TagID(tag) && tag.entityIdentifier != other.entityIdentifier, "tag identifiers")
}

func testQueryCoding() throws {
    struct Wire: Encodable {
        let entity: ICQueryEntity
        let type: ICQueryType
    }
    let type = ICQueryType.and([.tag(name: "t"), .deleted(false)])
    let data = try JSONEncoder().encode(Wire(entity: .note, type: type))
    let query = try JSONDecoder().decode(ICQuery.self, from: data)
    let again = try JSONEncoder().encode(Wire(entity: query.entity, type: query.type))
    let before = try JSONSerialization.jsonObject(with: data) as? NSDictionary
    let after = try JSONSerialization.jsonObject(with: again) as? NSDictionary
    check(before != nil && before == after, "ICQuery Codable round trip")
}

func testIntervals() {
    check(DispatchTimeInterval.timeInterval(1.5) == .nanoseconds(1_500_000_000), "finite interval")
    check(DispatchTimeInterval.timeInterval(.infinity) == .never, "infinite interval")
    check(DispatchTimeInterval.timeInterval(.nan) == .never, "NaN interval")
    check(DispatchTimeInterval.timeInterval(1e300) == .never, "oversized interval")
    check(DispatchTimeInterval.timeInterval(-.infinity) == .nanoseconds(0), "negative infinite interval")
}

@main
struct NotesSharedSwiftTest {
    static func main() async throws {
        await testNotificationSource()
        testObjectReferences()
        testSave()
        testIdentifiers()
        try testQueryCoding()
        testIntervals()
        print(failures == 0 ? "PASS: notesshared_swift" : "FAIL: notesshared_swift (\(failures))")
        exit(failures == 0 ? 0 : 1)
    }
}
