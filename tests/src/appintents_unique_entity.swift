// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Guest regression test for AppIntents _UniqueEntity and _UniqueEntityQuery (13 symbols).

import AppIntents
import Darwin
import Foundation

@available(macOS 13.0, *)
private struct SampleUniqueEntity: _UniqueEntity, Equatable {
    static var typeDisplayRepresentation: TypeDisplayRepresentation {
        TypeDisplayRepresentation(name: "Sample Unique")
    }

    static var defaultQuery: SampleUniqueQuery { SampleUniqueQuery() }

    let id: String
    let title: String

    var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: LocalizedStringResource(stringLiteral: title))
    }
}

@available(macOS 13.0, *)
private struct SampleUniqueQuery: _UniqueEntityQuery {
    typealias Entity = SampleUniqueEntity

    func uniqueEntity() async throws -> SampleUniqueEntity {
        SampleUniqueEntity(id: "singleton-1", title: "Only Item")
    }
}

private enum SampleQueryError: Error, Equatable {
    case unavailable
}

@available(macOS 13.0, *)
private struct FailingUniqueEntity: _UniqueEntity {
    static var typeDisplayRepresentation: TypeDisplayRepresentation {
        TypeDisplayRepresentation(name: "Failing Unique")
    }

    static var defaultQuery: FailingUniqueQuery { FailingUniqueQuery() }

    let id: String = "never"

    var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: "Never")
    }
}

@available(macOS 13.0, *)
private struct FailingUniqueQuery: _UniqueEntityQuery {
    typealias Entity = FailingUniqueEntity

    func uniqueEntity() async throws -> FailingUniqueEntity {
        throw SampleQueryError.unavailable
    }
}

@available(macOS 13.0, *)
private func fetchViaEnumerable<Q: EnumerableEntityQuery>(_ query: Q) async throws -> Q.Result {
    try await query.allEntities()
}

@available(macOS 13.0, *)
private func fetchSuggestedViaEntityQuery<Q: EntityQuery>(_ query: Q) async throws -> Q.Result {
    try await query.suggestedEntities()
}

@available(macOS 13.0, *)
private func fetchEntitiesViaEntityQuery<Q: EntityQuery>(
    _ query: Q,
    ids: [Q.Entity.ID]
) async throws -> [Q.Entity] {
    try await query.entities(for: ids)
}

@available(macOS 13.0, *)
private func fetchViaUnique<Q: _UniqueEntityQuery>(_ query: Q) async throws -> Q.Entity {
    try await query.uniqueEntity()
}

@available(macOS 13.0, *)
private func fetchDefaultQuery<E: _UniqueEntity>(for _: E.Type) -> E.DefaultQuery {
    E.defaultQuery
}

@main
struct Main {
    @MainActor static var checks = 0
    @MainActor static var failures = 0

    @MainActor static func check(_ ok: Bool, _ name: String, _ detail: Any = "") {
        checks += 1
        if !ok {
            failures += 1
            print("FAILED: \(name): \(detail)")
        } else {
            print("ok: \(name)")
        }
        fflush(stdout)
    }

    @MainActor static func runTests() async {
        guard #available(macOS 13.0, *) else {
            check(false, "macOS 13.0+ required")
            return
        }

        let query = fetchDefaultQuery(for: SampleUniqueEntity.self)
        do {
            let unique = try await fetchViaUnique(query)
            check(unique.id == "singleton-1" && unique.title == "Only Item", "_UniqueEntityQuery.uniqueEntity via generic dispatch", unique)

            let all = try await query.allEntities()
            check(all == [unique], "_UniqueEntityQuery.allEntities returns [uniqueEntity()]")

            let allViaEnum = try await fetchViaEnumerable(query)
            check(allViaEnum == [unique], "EnumerableEntityQuery.allEntities delegates to _UniqueEntityQuery default")

            let suggested = try await query.suggestedEntities()
            check(suggested == [unique], "_UniqueEntityQuery.suggestedEntities returns [uniqueEntity()]")

            let suggestedViaEQ = try await fetchSuggestedViaEntityQuery(query)
            check(suggestedViaEQ == [unique], "EntityQuery.suggestedEntities generic witness dispatch returns [uniqueEntity()]")

            let results = try await query.results()
            check(results == [unique], "DynamicOptionsProvider.results returns [uniqueEntity()]")

            let matched = try await query.entities(for: ["other", "singleton-1"])
            check(matched == [unique], "_UniqueEntityQuery.entities(for:) returns [entity] on match")

            let matchedViaEQ = try await fetchEntitiesViaEntityQuery(query, ids: ["singleton-1"])
            check(matchedViaEQ == [unique], "EntityQuery.entities(for:) generic witness dispatch returns [entity]")

            let duplicateMatch = try await query.entities(for: ["singleton-1", "singleton-1"])
            check(duplicateMatch == [unique], "_UniqueEntityQuery.entities(for:) does not duplicate entity")

            let missed = try await query.entities(for: ["missing"])
            check(missed.isEmpty, "_UniqueEntityQuery.entities(for:) returns [] on miss")

            let empty = try await query.entities(for: [])
            check(empty.isEmpty, "_UniqueEntityQuery.entities(for: []) returns []")

            let rep = unique.displayRepresentation
            check(rep.title.key == "Only Item", "SampleUniqueEntity.displayRepresentation title matches")
        } catch {
            check(false, "SampleUniqueQuery unexpectedly threw", error)
        }

        let failing = FailingUniqueQuery()
        do {
            _ = try await failing.allEntities()
            check(false, "allEntities() should propagate uniqueEntity() error")
        } catch let err as SampleQueryError {
            check(err == .unavailable, "allEntities() propagates uniqueEntity() error", err)
        } catch {
            check(false, "allEntities() threw unexpected error", error)
        }

        do {
            _ = try await failing.suggestedEntities()
            check(false, "suggestedEntities() should propagate uniqueEntity() error")
        } catch let err as SampleQueryError {
            check(err == .unavailable, "suggestedEntities() propagates uniqueEntity() error", err)
        } catch {
            check(false, "suggestedEntities() threw unexpected error", error)
        }

        do {
            _ = try await failing.entities(for: ["never"])
            check(false, "entities(for:) should propagate uniqueEntity() error")
        } catch let err as SampleQueryError {
            check(err == .unavailable, "entities(for:) propagates uniqueEntity() error", err)
        } catch {
            check(false, "entities(for:) threw unexpected error", error)
        }

        let symbols = [
            "$s10AppIntents13_UniqueEntityMp",
            "$s10AppIntents13_UniqueEntityPAA0aD0Tb",
            "$s10AppIntents13_UniqueEntityP12DefaultQueryAA0aD0P_AA01_cdF0Tn",
            "$s10AppIntents18_UniqueEntityQueryMp",
            "$s10AppIntents18_UniqueEntityQueryPAA010EnumerabledE0Tb",
            "$s10AppIntents18_UniqueEntityQueryP0D0AA0dE0P_AA01_cD0Tn",
            "$s10AppIntents18_UniqueEntityQueryP06uniqueD00D0QzyYaKFTq",
            "$s10AppIntents18_UniqueEntityQueryPAAE11allEntitiesSay0D0QzGyYaKF",
            "$s10AppIntents18_UniqueEntityQueryPAAE11allEntitiesSay0D0QzGyYaKFTu",
            "$s10AppIntents18_UniqueEntityQueryPAAE17suggestedEntitiesSay0D0QzGyYaKF",
            "$s10AppIntents18_UniqueEntityQueryPAAE17suggestedEntitiesSay0D0QzGyYaKFTu",
            "$s10AppIntents18_UniqueEntityQueryPAAE8entities3forSay0D0QzGSaySSG_tYaKF",
            "$s10AppIntents18_UniqueEntityQueryPAAE8entities3forSay0D0QzGSaySSG_tYaKFTu",
        ]
        let rtldDefault = UnsafeMutableRawPointer(bitPattern: -2)
        let missing = symbols.filter { dlsym(rtldDefault, $0) == nil }
        check(missing.isEmpty, "All 13 _UniqueEntity & _UniqueEntityQuery symbols resolve via dlsym", missing)
    }

    @MainActor static func main() async {
        await runTests()
        let passed = checks > 0 && failures == 0
        print(passed ? "PASS: appintents_unique_entity (\(checks) checks)" : "FAIL: appintents_unique_entity (\(failures)/\(checks) failed)")
        fflush(stdout)
        exit(passed ? 0 : 1)
    }
}
