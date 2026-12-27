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

@main
struct CoreSpotlightSwiftResults {
	static func main() async {
#if DARLING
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
