// Copyright (C) 2026 Darling Developers
//
// Tests AppIntents IntentDonationManager / IntentDonationIdentifier / IntentDonationMatchingPredicate
// and EntityURLRepresentation.StringInterpolation (Token.id + EntityProperty keyPath).

import AppIntents
import Darwin
import Foundation

private struct SampleIntentA: AppIntent {
    static var title: LocalizedStringResource { "Sample A" }
    func perform() async throws -> some IntentResult { .result() }
}

private struct SampleIntentB: AppIntent {
    static var title: LocalizedStringResource { "Sample B" }
    func perform() async throws -> some IntentResult { .result() }
}

private struct SampleEntityQuery: EntityQuery {
    func entities(for identifiers: [String]) async throws -> [SampleEntity] { [] }
}

private struct SampleEntity: URLRepresentableEntity {
    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Sample" }
    static var defaultQuery: SampleEntityQuery { SampleEntityQuery() }

    let id: String
    @Property(title: "Slug") var slug: String

    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(id)") }

    static var urlRepresentation: EntityURLRepresentation<SampleEntity> {
        "sample://items/\(.id)/slug/\(\.$slug)"
    }
}

@inline(never)
private func buildURLRepresentation() -> EntityURLRepresentation<SampleEntity> {
    var interp = EntityURLRepresentation<SampleEntity>.StringInterpolation(
        literalCapacity: 16,
        interpolationCount: 2
    )
    interp.appendLiteral("sample://items/")
    interp.appendInterpolation(.id)
    interp.appendLiteral("/slug/")
    interp.appendInterpolation(\SampleEntity.$slug)
    return EntityURLRepresentation<SampleEntity>(stringInterpolation: interp)
}

@inline(never)
private func consumeURLRepresentation(_ rep: EntityURLRepresentation<SampleEntity>) -> Bool {
    withUnsafeBytes(of: rep) { $0.count >= 0 }
}

@main
struct AppIntentsDonationsURLTest {
    static func main() async {
        setbuf(stdout, nil)
        var failures = 0
        func check(_ condition: Bool, _ what: String) {
            print(condition ? "PASS" : "FAIL", what)
            if !condition { failures += 1 }
        }

        let symbols = [
            "$s10AppIntents21IntentDonationManagerV6sharedACvgZ",
            "$s10AppIntents21IntentDonationManagerVMa",
            "$s10AppIntents21IntentDonationManagerVMn",
            "$s10AppIntents21IntentDonationManagerV6donate6intentAA0cD10IdentifierVx_tAA0aC0RzlF",
            "$s10AppIntents21IntentDonationManagerV6donate6intentAA0cD10IdentifierVx_tYaKAA0aC0RzlF",
            "$s10AppIntents21IntentDonationManagerV6donate6intentAA0cD10IdentifierVx_tYaKAA0aC0RzlFTu",
            "$s10AppIntents21IntentDonationManagerV6donate6intent6resultAA0cD10IdentifierVx_q_tYaKAA0aC0RzAA0C6ResultR_r0_lF",
            "$s10AppIntents21IntentDonationManagerV6donate6intent6resultAA0cD10IdentifierVx_q_tYaKAA0aC0RzAA0C6ResultR_r0_lFTu",
            "$s10AppIntents21IntentDonationManagerV15deleteDonations8matchingSayAA0cD10IdentifierVGAA0cD17MatchingPredicateV_tYaKF",
            "$s10AppIntents21IntentDonationManagerV15deleteDonations8matchingSayAA0cD10IdentifierVGAA0cD17MatchingPredicateV_tYaKFTu",
            "$s10AppIntents24IntentDonationIdentifierVMa",
            "$s10AppIntents24IntentDonationIdentifierVMn",
            "$s10AppIntents24IntentDonationIdentifierVSeAAMc",
            "$s10AppIntents24IntentDonationIdentifierVSEAAMc",
            "$s10AppIntents24IntentDonationIdentifierVSQAAMc",
            "$s10AppIntents24IntentDonationIdentifierVSHAAMc",
            "$s10AppIntents31IntentDonationMatchingPredicateV18donationIdentifieryAcA0cdH0VFZ",
            "$s10AppIntents31IntentDonationMatchingPredicateVMa",
            "$s10AppIntents31IntentDonationMatchingPredicateVMn",
            "$s10AppIntents23EntityURLRepresentationV19StringInterpolationV5TokenO2idyAGyx__GAImAA0aC0RzlFWC",
            "$s10AppIntents23EntityURLRepresentationV19StringInterpolationV5TokenOMn",
            "$s10AppIntents23EntityURLRepresentationV19StringInterpolationV06appendF0yyAE5TokenOyx__GF",
            "$s10AppIntents23EntityURLRepresentationV19StringInterpolationV06appendF0yyqd_0_AA12_IntentValueRd__s8SendableRd__s7KeyPathCyxAA0C8PropertyCyqd__GGRbd_0_r0_lF",
        ]
        for sym in symbols {
            check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
        }

        // 1. IntentDonationManager sync/async donate, Codable/Hashable round-trip, predicate deletion
        func syncDonate(_ mgr: IntentDonationManager) -> IntentDonationIdentifier {
            mgr.donate(intent: SampleIntentA())
        }
        let manager = IntentDonationManager.shared
        let syncId = syncDonate(manager)

        do {
            let asyncId1: IntentDonationIdentifier = try await manager.donate(intent: SampleIntentA())
            let asyncId2: IntentDonationIdentifier = try await manager.donate(intent: SampleIntentB(), result: .result())
            check(syncId != asyncId1 && asyncId1 != asyncId2 && syncId != asyncId2, "donations produce distinct identifiers")

            // Codable + Hashable round-trip
            let encoded = try JSONEncoder().encode(asyncId1)
            let decoded = try JSONDecoder().decode(IntentDonationIdentifier.self, from: encoded)
            check(decoded == asyncId1 && decoded.hashValue == asyncId1.hashValue, "IntentDonationIdentifier Codable and Hashable round-trip")

            // Delete single donation by identifier
            let deletedOne = try await manager.deleteDonations(matching: .donationIdentifier(asyncId1))
            check(deletedOne == [asyncId1], "deleteDonations(matching: .donationIdentifier) deletes target")
            let deletedAgain = try await manager.deleteDonations(matching: .donationIdentifier(asyncId1))
            check(deletedAgain.isEmpty, "re-deleting same donationIdentifier returns empty array")

            // Cancelled tasks throw CancellationError without mutating store state
            let cancelledDonate = Task { () async -> Bool in
                withUnsafeCurrentTask { $0?.cancel() }
                do {
                    let _: IntentDonationIdentifier = try await manager.donate(intent: SampleIntentA())
                    return false
                } catch is CancellationError {
                    return true
                } catch {
                    return false
                }
            }
            check(await cancelledDonate.value, "cancelled donate(intent:) throws CancellationError")

            let cancelledDonateResult = Task { () async -> Bool in
                withUnsafeCurrentTask { $0?.cancel() }
                do {
                    let _: IntentDonationIdentifier = try await manager.donate(intent: SampleIntentB(), result: .result())
                    return false
                } catch is CancellationError {
                    return true
                } catch {
                    return false
                }
            }
            check(await cancelledDonateResult.value, "cancelled donate(intent:result:) throws CancellationError")

            let cancelledDelete = Task { () async -> Bool in
                withUnsafeCurrentTask { $0?.cancel() }
                do {
                    _ = try await manager.deleteDonations(matching: .donationIdentifier(syncId))
                    return false
                } catch is CancellationError {
                    return true
                } catch {
                    return false
                }
            }
            check(await cancelledDelete.value, "cancelled deleteDonations(matching:) throws CancellationError")

            // syncId and asyncId2 must still be present after cancelled delete
            let deletedSync = try await manager.deleteDonations(matching: .donationIdentifier(syncId))
            check(deletedSync == [syncId], "cancelled deleteDonations did not remove syncId")
            let deletedB = try await manager.deleteDonations(matching: .donationIdentifier(asyncId2))
            check(deletedB == [asyncId2], "deleteDonations removes remaining asyncId2")
        } catch {
            check(false, "IntentDonationManager threw unexpectedly: \(error)")
        }

        // 2. EntityURLRepresentation.StringInterpolation with Token.id and EntityProperty keyPath
        let token = EntityURLRepresentation<SampleEntity>.StringInterpolation.Token.id
        check(token == .id && token.hashValue == EntityURLRepresentation<SampleEntity>.StringInterpolation.Token.id.hashValue,
              "EntityURLRepresentation.StringInterpolation.Token.id Hashable/Equatable")
        check(consumeURLRepresentation(buildURLRepresentation()),
              "EntityURLRepresentation.StringInterpolation direct Token.id and EntityProperty keyPath")
        check(consumeURLRepresentation(SampleEntity.urlRepresentation),
              "EntityURLRepresentation literal with .id and EntityProperty keyPath")

        print(failures == 0 ? "PASS all" : "FAIL \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
