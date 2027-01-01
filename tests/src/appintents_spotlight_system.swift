import AppIntents
import CoreSpotlight
import Darwin
import Foundation
import UniformTypeIdentifiers

private var passed = 0
private var failed = 0

private func check(_ cond: Bool, _ msg: String) {
    if cond {
        passed += 1
        print("PASS \(msg)")
    } else {
        failed += 1
        fputs("FAIL: \(msg)\n", stderr)
    }
}

private func checkExport(_ handle: UnsafeMutableRawPointer?, _ sym: String) {
    check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
}

@objc private protocol StandardAttributes {
    @objc(_csObjectForKey:) func standardAttribute(forKey key: NSString) -> AnyObject?
}

private func customValue(_ attrs: CSSearchableItemAttributeSet, _ name: String) -> Any? {
    return unsafeBitCast(attrs, to: StandardAttributes.self).standardAttribute(forKey: name as NSString)
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleIndexedEntity: IndexedEntity, URLRepresentableEntity {
    struct Query: EnumerableEntityQuery {
        init() {}
        func entities(for identifiers: [String]) async throws -> [SampleIndexedEntity] {
            identifiers.map { SampleIndexedEntity(id: $0, label: "Entity-\($0)") }
        }
        func allEntities() async throws -> [SampleIndexedEntity] {
            [SampleIndexedEntity(id: "e1", label: "One"), SampleIndexedEntity(id: "e2", label: "Two")]
        }
    }

    static var typeDisplayRepresentation: TypeDisplayRepresentation {
        TypeDisplayRepresentation(name: "Sample Item", synonyms: ["Demo Item"])
    }
    static var defaultQuery: Query { Query() }
    static var urlRepresentation: EntityURLRepresentation<SampleIndexedEntity> { "myapp://entity/\(.id)" }

    let id: String
    let label: String

    var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: "\(label)", subtitle: "Sub-\(label)", synonyms: ["Alt-\(label)"])
    }
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleMediaEntity: MediaItemRepresentableEntity {
    struct Query: EntityQuery {
        init() {}
        func entities(for identifiers: [String]) async throws -> [SampleMediaEntity] { [] }
    }

    static var typeDisplayRepresentation: TypeDisplayRepresentation { "Media Entity" }
    static var defaultQuery: Query { Query() }

    let id: String
    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "Episode \(id)") }

    var mediaRepresentation: IntentMediaItem {
        IntentMediaItem(
            identifier: id,
            title: "Episode \(id)",
            type: .podcastEpisode,
            image: Data([1, 2, 3]),
            artist: "Host",
            url: URL(string: "https://example.com/ep/\(id)")
        )
    }
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleURLIntent: URLRepresentableIntent {
    static var title: LocalizedStringResource { "Open URL" }

    @Parameter(title: "Slug")
    var slug: String

    static var urlRepresentation: IntentURLRepresentation<SampleURLIntent> {
        "myapp://open/\(\.$slug)"
    }
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleOpenURLIntent: OpenIntent, URLRepresentableIntent {
    static var title: LocalizedStringResource { "Open Indexed Entity" }

    @Parameter(title: "Target")
    var target: SampleIndexedEntity
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleResizeIntent: ResizeIntent {
    static var title: LocalizedStringResource { "Resize Item" }
    var behavior: ResizeBehavior = .larger(by: 2.0)

    func perform() async throws -> some IntentResult { .result() }
}

@available(macOS 15.0, iOS 18.0, *)
struct SampleNavigateIntent: NavigateSequentiallyIntent {
    static var title: LocalizedStringResource { "Navigate" }
    var direction: NavigateSequentiallyDirection = .next

    func perform() async throws -> some IntentResult { .result() }
}

@available(macOS 13.0, iOS 16.0, *)
struct SamplePredictableIntent: PredictableIntent {
    static var title: LocalizedStringResource { "Predict Action" }

    @Parameter(title: "Query")
    var query: String

    static var predictionConfiguration: some IntentPredictionConfiguration {
        IntentPrediction(parameters: \.$query) { q in
            DisplayRepresentation(title: "Predict \(q)")
        }
    }

    func perform() async throws -> some IntentResult { .result() }
}

@available(macOS 15.0, iOS 18.0, *)
@inline(never)
private func buildInterpolatedIntentURL() -> IntentURLRepresentation<SampleURLIntent> {
    var interp = IntentURLRepresentation<SampleURLIntent>.StringInterpolation(literalCapacity: 13, interpolationCount: 1)
    interp.appendLiteral("myapp://open/")
    interp.appendInterpolation(\SampleURLIntent.$slug)
    return IntentURLRepresentation(stringInterpolation: interp)
}

@inline(never)
private func checkIntentValue<T: _IntentValue>(_: T.Type) -> Int {
    Array(T.defaultResolverSpecification).count
}

@main
struct AppIntentsSpotlightSystemTest {
    static func main() async {
        let handle = dlopen("/System/Library/Frameworks/AppIntents.framework/Versions/A/AppIntents", RTLD_NOW)
        check(handle != nil, "dlopen AppIntents")

        let expectedExports: [String] = [
            // Spotlight association (4)
            "$sSo16CSSearchableItemC10AppIntentsE09associateC6Entity_8priorityyx_SitAC07IndexedF0RzlF",
            "$sSo16CSSearchableItemC10AppIntentsE9associate9appEntity8priorityyx_SitAC07IndexedG0RzlF",
            "$sSo28CSSearchableItemAttributeSetC10AppIntentsE09associateE6Entity_8priorityyx_SitAC07IndexedH0RzlF",
            "$sSo28CSSearchableItemAttributeSetC10AppIntentsE9associate24entityInstanceIdentifier0h4TypeJ012displayTitle0L8Subtitle0L8Synonyms15typeDisplayName0pqO018propertyDictionary8priorityySS_S3SSgSaySSGAnOSDySSypGSitF",
            // AppIntent.donate() (2)
            "$s10AppIntents0A6IntentPAAE6donateAA0C18DonationIdentifierVyYaKF",
            "$s10AppIntents0A6IntentPAAE6donateAA0C18DonationIdentifierVyYaKFTu",
            // URLRepresentableIntent + IntentURLRepresentation.StringInterpolation (8)
            "$s10AppIntents22URLRepresentableIntentPAAE7performs5NeverOyYaKF",
            "$s10AppIntents22URLRepresentableIntentPAAE7performs5NeverOyYaKFTu",
            "$s10AppIntents22URLRepresentableIntentPA2A04OpenD0RzAA0C6Entity5ValueAaDPRpzrlE7performs5NeverOyYaKF",
            "$s10AppIntents23IntentURLRepresentationV19StringInterpolationV06appendF0yyqd_0_AA01_C5ValueRd__s8SendableRd__s7KeyPathCyxAA0C9ParameterCyqd__GGRbd_0_r0_lF",
            "$s10AppIntents23IntentURLRepresentationV19StringInterpolationV13appendLiteralyySSF",
            "$s10AppIntents23IntentURLRepresentationV19StringInterpolationV15literalCapacity18interpolationCountAEyx_GSi_SitcfC",
            "$s10AppIntents23IntentURLRepresentationV19StringInterpolationVMn",
            "$s10AppIntents23IntentURLRepresentationV19stringInterpolationACyxGAC06StringF0Vyx_G_tcfC",
            // EnumerableEntityQuery (5)
            "$s10AppIntents21EnumerableEntityQueryMp",
            "$s10AppIntents21EnumerableEntityQueryP11allEntities6ResultQzyYaKFTq",
            "$s10AppIntents21EnumerableEntityQueryP21findIntentDescriptionAA0gH0VSgvgZTq",
            "$s10AppIntents21EnumerableEntityQueryPAA0dE0Tb",
            "$s10AppIntents21EnumerableEntityQueryPAAE21findIntentDescriptionAA0gH0VSgvgZ",
            // Set: _IntentValue (1)
            "$sShyxG10AppIntents12_IntentValueA2bCRzrlMc",
            // IntentMediaItem + MediaItemRepresentableEntity (8)
            "$s10AppIntents15IntentMediaItemV0E4TypeO11podcastShowyA2EmFWC",
            "$s10AppIntents15IntentMediaItemV0E4TypeO14podcastEpisodeyA2EmFWC",
            "$s10AppIntents15IntentMediaItemV0E4TypeO14podcastStationyA2EmFWC",
            "$s10AppIntents15IntentMediaItemV0E4TypeOMa",
            "$s10AppIntents15IntentMediaItemV10identifier5title4type5image6artist3urlACSSSg_AjC0E4TypeO10Foundation4DataVSgAjM3URLVSgtcfC",
            "$s10AppIntents28MediaItemRepresentableEntityMp",
            "$s10AppIntents28MediaItemRepresentableEntityP19mediaRepresentationAA06IntentcD0VvgTq",
            "$s10AppIntents28MediaItemRepresentableEntityPAA0aF0Tb",
            // ResizeIntent + ResizeBehavior (12)
            "$s10AppIntents12ResizeIntentMp",
            "$s10AppIntents12ResizeIntentP8behaviorAA0C8BehaviorOvMTq",
            "$s10AppIntents12ResizeIntentP8behaviorAA0C8BehaviorOvgTq",
            "$s10AppIntents12ResizeIntentP8behaviorAA0C8BehaviorOvsTq",
            "$s10AppIntents12ResizeIntentPAA06SystemD0Tb",
            "$s10AppIntents14ResizeBehaviorO6largeryACSdSg_tcACmFWC",
            "$s10AppIntents14ResizeBehaviorO7smalleryACSdSg_tcACmFWC",
            "$s10AppIntents14ResizeBehaviorOAA0A4EnumAAMc",
            "$s10AppIntents14ResizeBehaviorOAA12_IntentValueAAMc",
            "$s10AppIntents14ResizeBehaviorOMa",
            "$s10AppIntents14ResizeBehaviorOMn",
            "$s10AppIntents14ResizeBehaviorOs12CaseIterableAAMc",
            // NavigateSequentiallyIntent + NavigateSequentiallyDirection (11)
            "$s10AppIntents26NavigateSequentiallyIntentMp",
            "$s10AppIntents26NavigateSequentiallyIntentP9directionAA0cD9DirectionOvMTq",
            "$s10AppIntents26NavigateSequentiallyIntentP9directionAA0cD9DirectionOvgTq",
            "$s10AppIntents26NavigateSequentiallyIntentP9directionAA0cD9DirectionOvsTq",
            "$s10AppIntents26NavigateSequentiallyIntentPAA06SystemE0Tb",
            "$s10AppIntents29NavigateSequentiallyDirectionO4nextyA2CmFWC",
            "$s10AppIntents29NavigateSequentiallyDirectionO8previousyA2CmFWC",
            "$s10AppIntents29NavigateSequentiallyDirectionOAA0A4EnumAAMc",
            "$s10AppIntents29NavigateSequentiallyDirectionOMa",
            "$s10AppIntents29NavigateSequentiallyDirectionOMn",
            "$s10AppIntents29NavigateSequentiallyDirectionOs12CaseIterableAAMc",
            // PredictableIntent + IntentPrediction + IntentPredictionsBuilder (11)
            "$s10AppIntents16IntentPredictionV10parameters21displayRepresentationACyxs7KeyPathCyxqd_0_GGAH_AA07DisplayG0Vqd__ctcAHRs_AA01_C5ValueRd__s8SendableRd__AA0C9ParameterCyqd__GRbd_0_r0_lufC",
            "$s10AppIntents16IntentPredictionVMn",
            "$s10AppIntents16IntentPredictionVyxq_GAA0cD13ConfigurationAAMc",
            "$s10AppIntents17PredictableIntentMp",
            "$s10AppIntents17PredictableIntentP10PredictionAC_AA0dE13ConfigurationTn",
            "$s10AppIntents17PredictableIntentP23predictionConfiguration10PredictionQzvgZTq",
            "$s10AppIntents17PredictableIntentPAA0aD0Tb",
            "$s10Prediction10AppIntents17PredictableIntentPTl",
            "$s10AppIntents24IntentPredictionsBuilderO10buildBlockyqd__qd__0C0Qyd__RszAA0C23PredictionConfigurationRd__lFZ",
            "$s10AppIntents24IntentPredictionsBuilderO15buildExpressionyqd__qd__0C0Qyd__RszAA0C23PredictionConfigurationRd__lFZ",
            "$s10AppIntents29IntentPredictionConfigurationMp",
        ]
        for sym in expectedExports {
            checkExport(handle, sym)
        }

        // Spotlight association (all 9 keys, non-clobbering, and re-association clearing stale keys)
        let entity = SampleIndexedEntity(id: "item-42", label: "Widget")
        let attrs = CSSearchableItemAttributeSet(contentType: UTTypeReference(UTType.item.identifier)!)
        let item = CSSearchableItem(uniqueIdentifier: "u1", domainIdentifier: "d1", attributeSet: attrs)
        item.associateAppEntity(entity, priority: 7)
        check(attrs.title == nil && attrs.contentDescription == nil, "associateAppEntity leaves title and contentDescription alone")
        check((customValue(attrs, "_kMDItemAppEntityInstanceIdentifier") as? String) == "item-42", "instance identifier stored")
        check((customValue(attrs, "_kMDItemAppEntityTypeIdentifier") as? String) == SampleIndexedEntity.persistentIdentifier, "type identifier stored")
        check((customValue(attrs, "kMDItemAppEntityTitle") as? String) == "Widget", "title custom key stored")
        check((customValue(attrs, "kMDItemAppEntitySubtitle") as? String) == "Sub-Widget", "subtitle custom key stored")
        check((customValue(attrs, "kMDItemAppEntityDisplayRepresentationSynonyms") as? [String]) == ["Alt-Widget"], "display synonyms stored")
        check((customValue(attrs, "_kMDItemAppEntityTypeDisplayRepresentationName") as? String) == "Sample Item", "type display name stored")
        check((customValue(attrs, "_kMDItemAppEntityTypeDisplayRepresentationSynonyms") as? [String]) == ["Demo Item"], "type display synonyms stored")
        check((customValue(attrs, "_kMDItemAppEntityPriority") as? NSNumber)?.intValue == 7, "priority stored")

        let attrs2 = CSSearchableItemAttributeSet(contentType: UTTypeReference(UTType.item.identifier)!)
        attrs2.title = "Existing"
        attrs2.contentDescription = "ExistingDesc"
        CSSearchableItem(uniqueIdentifier: "u2", domainIdentifier: nil, attributeSet: attrs2).associate(appEntity: entity, priority: 3)
        check(attrs2.title == "Existing" && attrs2.contentDescription == "ExistingDesc", "associate preserves existing title and contentDescription")

        let attrs3 = CSSearchableItemAttributeSet(contentType: UTTypeReference(UTType.item.identifier)!)
        attrs3.associate(
            entityInstanceIdentifier: "id-9",
            entityTypeIdentifier: "CustomType",
            displayTitle: "Direct Title",
            displaySubtitle: "Direct Sub",
            displaySynonyms: ["Syn1"],
            typeDisplayName: "TypeName",
            typeDisplaySynonyms: ["TSyn"],
            propertyDictionary: ["b": 2, "a": 1],
            priority: 11
        )
        check((customValue(attrs3, "_kMDItemAppEntityPropertyKeys") as? [String]) == ["a", "b"], "direct associate stores sorted property keys")
        attrs3.associate(entityInstanceIdentifier: "id-10", entityTypeIdentifier: "CustomType2", displayTitle: "Second", priority: 2)
        check(customValue(attrs3, "kMDItemAppEntitySubtitle") == nil &&
              customValue(attrs3, "kMDItemAppEntityDisplayRepresentationSynonyms") == nil &&
              customValue(attrs3, "_kMDItemAppEntityTypeDisplayRepresentationName") == nil &&
              customValue(attrs3, "_kMDItemAppEntityTypeDisplayRepresentationSynonyms") == nil &&
              customValue(attrs3, "_kMDItemAppEntityPropertyKeys") == nil,
              "re-associating clears stale optional custom keys")

        // Set: _IntentValue
        check(checkIntentValue(Set<String>.self) == 0, "Set<String>: _IntentValue")

        // MediaItemRepresentableEntity & IntentMediaItem
        let mediaRep = SampleMediaEntity(id: "ep-1").mediaRepresentation
        check(mediaRep.identifier == "ep-1" && mediaRep.title == "Episode ep-1" && mediaRep.type == .podcastEpisode &&
              mediaRep.artist == "Host" && mediaRep.image == Data([1, 2, 3]) &&
              mediaRep.url?.absoluteString == "https://example.com/ep/ep-1", "IntentMediaItem fields")
        check(IntentMediaItem(type: .podcastShow) != IntentMediaItem(type: .podcastStation), "IntentMediaItem ItemType cases")

        // ResizeBehavior & ResizeIntent
        check(ResizeBehavior.allCases.count == 2 &&
              ResizeBehavior(rawValue: ResizeBehavior.larger(by: 1.5).rawValue) == .larger(by: 1.5) &&
              ResizeBehavior(rawValue: ResizeBehavior.smaller(by: nil).rawValue) == .smaller(by: nil) &&
              ResizeBehavior(rawValue: "invalid") == nil, "ResizeBehavior allCases and rawValue round-trips")
        var resizeIntent = SampleResizeIntent()
        resizeIntent.behavior = .smaller(by: 0.5)
        check(resizeIntent.behavior == .smaller(by: 0.5), "ResizeIntent behavior get/set")

        // NavigateSequentiallyDirection & NavigateSequentiallyIntent
        check(NavigateSequentiallyDirection.allCases == [.next, .previous] &&
              NavigateSequentiallyDirection(rawValue: "next") == .next &&
              NavigateSequentiallyDirection(rawValue: "previous") == .previous, "NavigateSequentiallyDirection")
        var navIntent = SampleNavigateIntent()
        navIntent.direction = .previous
        check(navIntent.direction == .previous, "NavigateSequentiallyIntent direction get/set")

        // PredictableIntent & IntentPredictionsBuilder
        let predConfig = SamplePredictableIntent.predictionConfiguration
        check(type(of: predConfig) == IntentPrediction<SamplePredictableIntent, KeyPath<SamplePredictableIntent, IntentParameter<String>>>.self,
              "PredictableIntent predictionConfiguration")

        // IntentURLRepresentation StringInterpolation runtime exercise
        _ = buildInterpolatedIntentURL()
        _ = SampleURLIntent.urlRepresentation
        check(true, "IntentURLRepresentation StringInterpolation constructed")

        // AppIntent.donate() + Task cancellation
        do {
            let donationID = try await SampleResizeIntent().donate()
            let deleted = try await IntentDonationManager.shared.deleteDonations(matching: .donationIdentifier(donationID))
            check(deleted == [donationID], "AppIntent.donate() records donation deletable by ID")
        } catch {
            check(false, "AppIntent.donate() unexpectedly threw \(error)")
        }
        let cancelledTask = Task { () -> Bool in
            withUnsafeCurrentTask { $0?.cancel() }
            do {
                _ = try await SampleResizeIntent().donate()
                return false
            } catch is CancellationError {
                return true
            } catch {
                return false
            }
        }
        check(await cancelledTask.value, "AppIntent.donate() respects Task cancellation")

        // EnumerableEntityQuery (allEntities, suggestedEntities, results, findIntentDescription)
        check(SampleIndexedEntity.Query.findIntentDescription == nil, "EnumerableEntityQuery default findIntentDescription")
        do {
            let q = SampleIndexedEntity.Query()
            let all = try await q.allEntities()
            let suggested = try await q.suggestedEntities()
            let res = try await q.results()
            check(all.count == 2 && suggested.count == 2 && res.count == 2 && all[0].id == "e1" && res[1].id == "e2",
                  "EnumerableEntityQuery allEntities/suggestedEntities/results")
        } catch {
            check(false, "EnumerableEntityQuery threw \(error)")
        }

        // URLRepresentableIntent.perform() (both generic and OpenIntent+URLRepresentableEntity specializations)
        do {
            try await SampleURLIntent().perform()
        } catch let err as AppIntentError {
            check(err == AppIntentError.Unrecoverable.unsupportedOnDevice, "URLRepresentableIntent.perform() throws unsupportedOnDevice")
        } catch {
            check(false, "URLRepresentableIntent.perform() unexpected error \(error)")
        }
        do {
            try await SampleOpenURLIntent().perform()
        } catch let err as AppIntentError {
            check(err == AppIntentError.Unrecoverable.unsupportedOnDevice, "OpenIntent & URLRepresentableIntent.perform() throws unsupportedOnDevice")
        } catch {
            check(false, "SampleOpenURLIntent.perform() unexpected error \(error)")
        }

        if failed == 0 {
            print("PASS all")
        }
        exit(failed == 0 ? 0 : 1)
    }
}
