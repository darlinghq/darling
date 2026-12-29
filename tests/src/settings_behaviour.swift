// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The values of the private Settings API keep what they are given. The same source runs on macOS.

import AppKit
import Foundation
import Settings

var failures = 0
func check(_ condition: Bool, _ what: String) {
    print(condition ? "PASS" : "FAIL", what)
    if !condition { failures += 1 }
}
setbuf(stdout, nil)

let plain = SidebarItem(name: "n", subtext: "s", uuid: "u")
check(plain.name == "n" && plain.subtext == "s" && plain.uuid == "u", "item keeps name, subtext and uuid")
check(plain.iconUTTypeIdentifier == nil, "item without a type")
check(plain.image == nil, "item without an image")
check(plain.icon == nil, "item without an icon")
check(plain.badgeCount == nil, "no badge")
check(plain.tooltip == nil, "no tooltip")
check(!plain.flexibleWidth, "fixed width")

let typed = SidebarItem(name: "n", subtext: nil, uuid: "u", iconUTTypeIdentifier: "public.folder")
check(typed.iconUTTypeIdentifier == "public.folder" && typed.subtext == nil, "item keeps the type")
check(typed.image == nil, "a type gives no image")
check(typed.icon == nil, "a type gives no icon")

let picture = NSImage(size: NSSize(width: 4, height: 4))
let pictured = SidebarItem(name: "n", subtext: nil, uuid: "u", image: picture, withFlexibleWidth: true)
check(pictured.image === picture, "item keeps the image")
check(pictured.icon != nil, "an image gives an icon")
check(pictured.flexibleWidth, "flexible width")

let found = SettingsSearchItem(title: "t", localization: "en", searchAnchor: "a", keywords: ["k"])
check(found.title == ["en": "t"], "title by localization")
check(found.anchor == "a", "anchor")
check(found.keywords == [["en": "k"]], "keywords by localization")
found.setLocalized(title: "T", forLocalization: "de")
check(found.title == ["en": "t", "de": "T"], "a second title")
found.setLocalized(keyword: "K", atIndex: 0, forLocalization: "de")
check(found.keywords == [["en": "k", "de": "K"]], "a second keyword")
let bare = SettingsSearchItem(title: "t", localization: "en", searchAnchor: "a", keywords: nil)
check(bare.keywords == nil, "no keywords")
found.setLocalized(keyword: "x", atIndex: 5, forLocalization: "de")
found.setLocalized(keyword: "x", atIndex: 1, forLocalization: "de")
check(found.keywords == [["en": "k", "de": "K"]], "a keyword beyond the end changes nothing")
bare.setLocalized(keyword: "x", atIndex: 0, forLocalization: "de")
check(bare.keywords == [], "missing keywords become an empty list")

check(AvailabilityType(rawValue: 0)?.description == "undetermined", "availability 0")
check(AvailabilityType(rawValue: 1)?.description == "available", "availability 1")

_ = InitializationParameters(itemIdentifier: "i", anchor: "a", navigationPath: nil, contentWidth: 100, role: "r")
_ = InitializationParameters(itemIdentifier: nil, anchor: nil, navigationPath: nil, contentWidth: nil, role: nil)
check(Log.shared === Log.shared, "one log")
Log.shared.notice("behaviour test", function: #function, file: #file, line: #line)
print(failures == 0 ? "PASS all" : "FAIL \(failures)")
exit(failures == 0 ? 0 : 1)
