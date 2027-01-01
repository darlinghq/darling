// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

// The Swift names of TipsCore that the Tips app imports.

import Darwin
import Foundation
import TipsCore

var failures = 0

func check(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL") \(what)")
	if !ok { failures += 1 }
}

// Nothing creates these objects, so the getters are linked and not called.
struct Content {
	let article: SupportArticle
}
func readContent(_ assets: TPSAssetsInfo, _ document: LinkedDocument, _ content: Content, _ topic: UserGuideTopic) -> [String?] {
	[assets.imageIdentifier, assets.imageURL?.path, document.product, content.article.identifier,
		content.article.title, content.article.body, content.article.supportSiteURLString, topic.topicId]
}
let getters: [Any] = [readContent]
check(getters.count == 1 && MemoryLayout<Content>.size > 0, "the getters of the content classes")

// With this variable the log is also written to stderr, which goes to a file here.
setenv("OS_ACTIVITY_DT_MODE", "1", 1)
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
check(text.contains("darling-test-debug"), "logDebug keeps the text")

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

if case .open(let first, let second, let third) = url.action {
	check(first == nil && second == nil && third == nil, "action")
} else {
	check(false, "action")
}
check(String(describing: URL.TipSchemeAction.self) == "TipSchemeAction", "TipSchemeAction")
check(url.appendingSupportArticleQueryParam() == url, "the support article parameter is not added")
let headerless = URLQueryItem.headerlessDisplayMode
check(!headerless.name.isEmpty && !url.hasQueryParams(queryItems: [headerless]), "headerlessDisplayMode")

print("\(failures) failures")
exit(failures == 0 ? 0 : 1)
