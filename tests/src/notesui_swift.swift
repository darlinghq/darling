// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CoreData
import Foundation
import NotesShared
import NotesUI

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition {
        print("FAIL:", label)
        failures += 1
    }
}

@main
struct NotesUISwiftTest {
    static func main() async throws {
        let text = NSAttributedString(string: "a@b@")
        let changed = text.withMutations { $0.replace(placeholder: "@", with: NSImage(size: NSSize(width: 1, height: 1))) }
        check(text.string == "a@b@", "withMutations leaves the original")
        check(changed.string == "a\u{FFFC}b\u{FFFC}", "every placeholder becomes an attachment")
        let resolver = try ActivityEventResolver(object: nil)
        check(resolver.object == nil, "ActivityEventResolver accepts nil object")
        check(resolver.context.concurrencyType == .mainQueueConcurrencyType, "ActivityEventResolver provides a main-queue context")

        let entity = NSEntityDescription()
        entity.setName("ICCloudSyncingObject")
        entity.setManagedObjectClassName("ICCloudSyncingObject")
        let model = NSManagedObjectModel()
        model.setEntities([entity])
        let coordinator = NSPersistentStoreCoordinator(managedObjectModel: model)!
        try coordinator.addPersistentStore(ofType: NSInMemoryStoreType, configurationName: nil, at: nil, options: nil)
        let ctx = NSManagedObjectContext(concurrencyType: .privateQueueConcurrencyType)!
        ctx.setPersistentStoreCoordinator(coordinator)
        let obj = ICCloudSyncingObject(entity: entity, insertInto: ctx)!
        let attached = try ActivityEventResolver(object: obj)
        check(attached.object === obj, "ActivityEventResolver keeps attached object")
        check(attached.context === ctx, "ActivityEventResolver uses object's managedObjectContext")

        let unattached = ICCloudSyncingObject(entity: entity, insertInto: nil)!
        let fallback = try ActivityEventResolver(object: unattached)
        check(fallback.object === unattached, "ActivityEventResolver keeps unattached object")
        check(fallback.context.concurrencyType == .mainQueueConcurrencyType, "ActivityEventResolver falls back to main-queue context when object has none")
        print(failures == 0 ? "PASS: notesui_swift" : "FAIL: notesui_swift (\(failures))")
        exit(failures == 0 ? 0 : 1)
    }
}
