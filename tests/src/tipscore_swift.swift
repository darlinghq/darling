// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The Swift names of TipsCore that the Tips app imports.

import Darwin
import Foundation
import TipsCore

// Read at the first log message: with it the log is also written to stderr.
setenv("OS_ACTIVITY_DT_MODE", "1", 1)

var failures = 0

func check(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL") \(what)")
	if !ok { failures += 1 }
}

// The app imports the nominal type descriptor of SupportArticle, which a stored property refers to.
struct Content {
	let article: SupportArticle
}

let image = URL(string: "file:///image.png")!
let empty = TPSAssetsInfo()
check(empty.imageIdentifier == nil && empty.imageURL == nil, "TPSAssetsInfo()")
let assets = TPSAssetsInfo(videoIdentifier: "v", videoURL: nil, imageIdentifier: "i", imageURL: image)
check(assets.imageIdentifier == "i" && assets.imageURL == image, "TPSAssetsInfo")
check(assets.videoIdentifier == "v" && assets.videoURL == nil, "TPSAssetsInfo video")
empty.videoIdentifier = "w"
empty.videoURL = image
check(empty.videoIdentifier == "w" && empty.videoURL == image, "TPSAssetsInfo video setters")
empty.imageIdentifier = "j"
empty.imageURL = image
check(empty.imageIdentifier == "j" && empty.imageURL == image, "TPSAssetsInfo setters")
let document = LinkedDocument()
check(document.product == nil, "LinkedDocument()")
document.product = "p"
check(document.product == "p", "LinkedDocument.product")
let article = SupportArticle(identifier: "a")
check(String(describing: Content.self) == "Content", "SupportArticle as a stored property")
check(article.identifier == "a" && article.title == nil && article.body == nil, "SupportArticle(identifier:)")
article.title = "t"
article.body = "b"
check(article.title == "t" && article.body == "b" && article.supportSiteURLString == nil, "SupportArticle getters")
let none = UserGuideTopic()
check(none.topicId == nil && none.productId == "" && none.version == nil, "UserGuideTopic()")
let topic = UserGuideTopic(productIdentifier: "p", topicIdentifier: "c", version: "1")
check(topic.topicId == "c" && topic.productId == "p" && topic.version == "1", "UserGuideTopic getters")
check(NSStringFromClass(TPSAssetsInfo.self) == "TPSAssetsInfo"
	&& NSStringFromClass(LinkedDocument.self) == "TPSLinkedDocument"
	&& NSStringFromClass(UserGuideTopic.self) == "TPSUserGuideTopic", "Objective-C names")

// The stub classes, imported through the framework's header.
class SwiftTip: TPSTip {}
let stubs: [NSObject.Type] = [TPSAppController.self, TPSCollection.self, TPSCommonDefines.self,
	TPSConstellationContentUtilities.self, TPSDocument.self, SwiftTip.self]
check(stubs.allSatisfy { $0.init().isKind(of: $0) }, "the Objective-C classes")
check(TPSAnalyticsLaunchTypeAppShortcuts == "TPSAnalyticsLaunchTypeAppShortcuts", "the constant in Swift")

// stderr goes to a file here.
// Debug messages are never written there, so logDebug is only called.
var path = Array("/tmp/tipscore.XXXXXX".utf8CString)
let file = path.withUnsafeMutableBufferPointer { mkstemp($0.baseAddress!) }
let saved = dup(2)
dup2(file, 2)
check(String(describing: TipsLog.self) == "TipsLog", "TipsLog")
log(TipsLog.default, "darling-test-log 100% %s %@")
logDebug(TipsLog.default, "darling-test-debug")
dup2(saved, 2)
var bytes = [UInt8](repeating: 0, count: 65536)
lseek(file, 0, SEEK_SET)
let count = read(file, &bytes, bytes.count)
close(file)
path.withUnsafeBufferPointer { _ = unlink($0.baseAddress!) }
let text = String(decoding: bytes.prefix(max(count, 0)), as: UTF8.self)
check(text.contains("darling-test-log 100% %s %@"), "log keeps the text")

func item(_ name: String, _ value: String?) -> URLQueryItem {
	URLQueryItem(name: name, value: value)
}
let url = URL(string: "tips://open?a=1&b=2&flag&empty=&a=3")!
check(url.hasQueryParams(queryItems: []), "no items wanted")
check(url.hasQueryParams(queryItems: [item("b", "2"), item("a", "1")]), "all items, any order")
check(url.hasQueryParams(queryItems: [item("a", "3"), item("a", "1")]), "a name twice in the URL")
check(url.hasQueryParams(queryItems: [item("a", "1"), item("a", "1")]), "an item wanted twice")
check(url.hasQueryParams(queryItems: [item("flag", nil), item("empty", "")]), "no value and an empty value")
check(!url.hasQueryParams(queryItems: [item("flag", "")]), "no value is not an empty value")
check(!url.hasQueryParams(queryItems: [item("empty", nil)]), "an empty value is a value")
check(!url.hasQueryParams(queryItems: [item("a", "1"), item("c", "1")]), "one item missing")
check(!url.hasQueryParams(queryItems: [item("a", "2")]), "another value")
let plain = URL(string: "tips://open")!
check(plain.hasQueryParams(queryItems: []), "no query, nothing wanted")
check(!plain.hasQueryParams(queryItems: [item("a", "1")]), "no query")

let encoded = URL(string: "tips://open?q=a%20b")!
check(encoded.hasQueryParams(queryItems: [item("q", "a b")]), "a percent-encoded value")
check(!encoded.hasQueryParams(queryItems: [item("q", "a%20b")]), "the wanted value is not encoded")

check(url.action == .unknown, "action")
let actions: Set<URL.TipSchemeAction> = [.unknown, .open("a", nil, nil), .userGuide("a", nil, nil, nil), .unknown]
check(actions.count == 3 && actions.contains(.open("a", nil, nil)), "TipSchemeAction is Hashable")
check(String(describing: URL.TipSchemeAction.self) == "TipSchemeAction", "TipSchemeAction")
check(url.appendingSupportArticleQueryParam() == url, "the support article parameter is not added")
let headerless = URLQueryItem.headerlessDisplayMode
check(!headerless.name.isEmpty && !url.hasQueryParams(queryItems: [headerless]), "headerlessDisplayMode")

print("\(failures) failures")
exit(failures == 0 ? 0 : 1)
