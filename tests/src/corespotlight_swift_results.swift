// CoreSpotlight's Swift API: the results of a query as asynchronous sequences. The whole program compiles against
// the framework of macOS; what a search finds depends on Darling's own index, so that part runs on Darling only.
import CoreSpotlight
import Foundation

var failures = 0

func expect(_ ok: Bool, _ name: String, _ got: Any = "") {
	print(ok ? "ok: \(name)" : "FAIL: \(name) \(got)")
	if !ok { failures += 1 }
}

func resultIDs(_ query: CSSearchQuery) async throws -> [String] {
	var ids: [String] = []
	for try await result in query.results {
		let item: CSSearchableItem = result.item
		ids.append(item.uniqueIdentifier)
	}
	return ids
}

func responseIDs(_ query: CSUserQuery) async throws -> [String] {
	var ids: [String] = []
	for try await response in query.responses {
		switch response {
		case .item(let found):
			expect(response.id == found.item.uniqueIdentifier, "a response is identified by its item")
			ids.append(found.item.uniqueIdentifier)
		case .suggestion(let found):
			let text: AttributedString = found.suggestion.localizedAttributedSuggestion
			expect(!text.characters.isEmpty, "a suggestion has text")
		@unknown default:
			break
		}
	}
	return ids
}

#if DARLING
// Holds back its results, so that a test can act while the query runs.
final class SlowQuery: CSSearchQuery {
	@objc(cs_resultsForQueryString:inItems:error:)
	func slowResults(_ string: NSString, _ items: NSArray, _ error: UnsafeMutableRawPointer) -> NSArray? {
		sleep(2)
		return items
	}
}

func errorCode(_ query: CSSearchQuery) async -> Int? {
	do {
		_ = try await resultIDs(query)
		return nil
	} catch {
		return (error as NSError).code
	}
}

func lifetimes() async throws {
	let twice = CSSearchQuery(queryString: "*", queryContext: nil)
	let first = try await resultIDs(twice)
	expect(first.count == 2, "the first read delivers", first)
	let second = await errorCode(twice)
	expect(second == -2002, "a second read is an error", second as Any)

	let own = CSSearchQuery(queryString: "*", queryContext: nil)
	let done = DispatchSemaphore(value: 0)
	own.completionHandler = { _ in done.signal() }
	own.start()
	let after = await errorCode(own)
	expect(after == -2002, "reading a started query is an error", after as Any)
	expect(done.wait(timeout: .now() + 5) == .success, "the caller's query completes")
	// -start copied the handler, so ask the query for the one it holds now.
	own.completionHandler?(nil)
	expect(done.wait(timeout: .now() + 5) == .success, "the caller's handler stays")

	let cancelled = SlowQuery(queryString: "*", queryContext: nil)
	let reading = Task { await errorCode(cancelled) }
	try await Task.sleep(nanoseconds: 300_000_000)
	reading.cancel()
	let ended = await reading.value
	expect(ended == nil && cancelled.isCancelled, "task cancellation ends the loop and the query", ended as Any)

	let stopped = SlowQuery(queryString: "*", queryContext: nil)
	let waiting = Task { await errorCode(stopped) }
	try await Task.sleep(nanoseconds: 300_000_000)
	stopped.cancel()
	// CSSearchQueryErrorCodeCancelled
	let code = await waiting.value
	expect(code == -2003, "cancel() ends the loop", code as Any)

	let orphan = autoreleasepool { SlowQuery(queryString: "*", queryContext: nil).results }
	var count = 0
	for try await _ in orphan { count += 1 }
	expect(count == 2, "a query that only the stream keeps still delivers", count)
}
#endif

@main
struct CoreSpotlightSwiftResults {
	static func main() async {
#if DARLING
		// A hang is a failure.
		alarm(60)
		do {
			let items = [("sun", "Sun and Moon", 1), ("moon", "Moon", 2)].map { id, title, rank -> CSSearchableItem in
				let attributes = CSSearchableItemAttributeSet(itemContentType: "public.text")
				attributes.title = title
				attributes.rankingHint = NSNumber(value: rank)
				return CSSearchableItem(uniqueIdentifier: id, domainIdentifier: nil, attributeSet: attributes)
			}
			try await CSSearchableIndex(name: "swift-results").indexSearchableItems(items)

			let all = try await resultIDs(CSSearchQuery(queryString: "*", queryContext: nil))
			expect(all == ["moon", "sun"], "a query delivers its results by rank", all)
			let none = try await resultIDs(CSSearchQuery(queryString: "title == 'Star'", queryContext: nil))
			expect(none.isEmpty, "a query without matches ends", none)
			let typed = try await responseIDs(CSUserQuery(userQueryString: "sun", userQueryContext: nil))
			expect(typed == ["sun"], "a user query responds with its items", typed)
			try await lifetimes()
		} catch {
			expect(false, "no query fails", error)
		}

		do {
			let found = try await resultIDs(CSSearchQuery(queryString: "", queryContext: nil))
			expect(false, "an empty query string is an error", found)
		} catch {
			let code = (error as NSError).code
			// CSSearchQueryErrorCodeInvalidQuery
			expect(code == -2002, "an empty query string is an invalid query", code)
		}
#endif
		print(failures == 0 ? "PASS" : "\(failures) FAILED")
		exit(failures == 0 ? 0 : 1)
	}
}
