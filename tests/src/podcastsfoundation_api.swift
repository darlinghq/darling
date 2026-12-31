// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import Foundation
import os
import PodcastsFoundation

private enum TestPFError: Error {
    case sample
}

private final class AtomicIntBox: @unchecked Sendable {
    private let lock = NSLock()
    private var _value = 0

    var value: Int {
        get { lock.lock(); defer { lock.unlock() }; return _value }
        set { lock.lock(); _value = newValue; lock.unlock() }
    }
}

@main
enum PodcastsFoundationAPITest {
    static func main() async {
        var passed = 0
        var failed = 0

        func check(_ cond: Bool, _ msg: String) {
            if cond {
                passed += 1
            } else {
                failed += 1
                print("FAIL: \(msg)")
            }
        }

        // 1. Invoke C functions, dereference C constants, and verify ObjC classes
        let rtldDefault = UnsafeMutableRawPointer(bitPattern: -2)
        if let sym = dlsym(rtldDefault, "IMAccessibilityLocalizedNumber") {
            typealias Fn = @convention(c) (NSNumber?) -> NSString
            let fn = unsafeBitCast(sym, to: Fn.self)
            check((fn(NSNumber(value: 42)) as String) == "42" && (fn(nil) as String) == "", "IMAccessibilityLocalizedNumber")
        } else { check(false, "dlsym IMAccessibilityLocalizedNumber") }

        if let toStr = dlsym(rtldDefault, "NSPersistentStringForMTDisplayType"),
           let fromStr = dlsym(rtldDefault, "MTDisplayTypeFromPersistentString") {
            typealias ToStr = @convention(c) (Int64) -> NSString
            typealias FromStr = @convention(c) (NSString?) -> Int64
            let s = unsafeBitCast(toStr, to: ToStr.self)(1)
            let round = unsafeBitCast(fromStr, to: FromStr.self)(s)
            check(round == 1 && unsafeBitCast(fromStr, to: FromStr.self)(nil) == 0, "MTDisplayType persistent roundtrip")
        } else { check(false, "dlsym MTDisplayType persistent") }

        if let toStr = dlsym(rtldDefault, "NSPersistentStringForMTEpisodePriceType"),
           let fromStr = dlsym(rtldDefault, "MTEpisodePriceTypeFromPersistentString") {
            typealias ToStr = @convention(c) (Int64) -> NSString
            typealias FromStr = @convention(c) (NSString?) -> Int64
            let s = unsafeBitCast(toStr, to: ToStr.self)(2)
            check((s as String) == "PSUB" && unsafeBitCast(fromStr, to: FromStr.self)(s) == 2, "MTEpisodePriceType persistent roundtrip")
        } else { check(false, "dlsym MTEpisodePriceType persistent") }

        if let sym = dlsym(rtldDefault, "PFMostRestrictiveLimit") {
            typealias Fn = @convention(c) (Int64, Int64) -> Int64
            let fn = unsafeBitCast(sym, to: Fn.self)
            check(fn(5, 10) == 5 && fn(0, 10) == 10 && fn(0, 0) == 0, "PFMostRestrictiveLimit")
        } else { check(false, "dlsym PFMostRestrictiveLimit") }

        if let sym = dlsym(rtldDefault, "mt_randomPersistID") {
            typealias Fn = @convention(c) () -> Int64
            check(unsafeBitCast(sym, to: Fn.self)() != 0, "mt_randomPersistID non-zero")
        } else { check(false, "dlsym mt_randomPersistID") }

        if let sym = dlsym(rtldDefault, "MTPlaybackContinuousPlaybackEnabled") {
            typealias Fn = @convention(c) () -> ObjCBool
            check(unsafeBitCast(sym, to: Fn.self)().boolValue, "MTPlaybackContinuousPlaybackEnabled default YES")
        } else { check(false, "dlsym MTPlaybackContinuousPlaybackEnabled") }

        if let sym = dlsym(rtldDefault, "MTPodcastHidesPlayedEpisodesResolved") {
            typealias Fn = @convention(c) (Int64) -> ObjCBool
            let fn = unsafeBitCast(sym, to: Fn.self)
            check(fn(1).boolValue && !fn(2).boolValue, "MTPodcastHidesPlayedEpisodesResolved")
        } else { check(false, "dlsym MTPodcastHidesPlayedEpisodesResolved") }

        if let sym = dlsym(rtldDefault, "_MTLogCategoryPlayback") {
            typealias Fn = @convention(c) () -> UnsafeRawPointer?
            check(unsafeBitCast(sym, to: Fn.self)() != nil, "_MTLogCategoryPlayback non-nil")
        } else { check(false, "dlsym _MTLogCategoryPlayback") }

        if let sym = dlsym(rtldDefault, "os_feature_enabled_hlsrss") {
            typealias Fn = @convention(c) () -> Bool
            check(!unsafeBitCast(sym, to: Fn.self)(), "os_feature_enabled_hlsrss default false")
        } else { check(false, "dlsym os_feature_enabled_hlsrss") }

        if let sym = dlsym(rtldDefault, "kMTPodcastsDomain") {
            let nsStr = sym.assumingMemoryBound(to: Unmanaged<NSString>.self).pointee.takeUnretainedValue()
            check((nsStr as String) == "com.apple.podcasts", "kMTPodcastsDomain value")
        } else { check(false, "dlsym kMTPodcastsDomain") }
        if let sym = dlsym(rtldDefault, "kMTPreferredArtworkSize") {
            check(sym.assumingMemoryBound(to: Double.self).pointee == 600.0, "kMTPreferredArtworkSize == 600.0")
        } else { check(false, "dlsym kMTPreferredArtworkSize") }
        if let sym = dlsym(rtldDefault, "kMTSerpentAdamIdOffset") {
            check(sym.assumingMemoryBound(to: Int64.self).pointee == 1_000_000_000_000, "kMTSerpentAdamIdOffset")
        } else { check(false, "dlsym kMTSerpentAdamIdOffset") }

        for cls in [
            "IMLogger", "IMMetrics", "IMURLBag", "MTDB", "MTEpisode", "MTPodcast",
            "MTPlaylist", "MTChannel", "MTBaseQueryObserver", "MTAllPropertyChangesQueryObserver",
            "MTPropertyChangeQueryObserver", "PFAnalyticsEvent", "PFFairPlayKeyLoader",
            "PFRestrictionsController", "PodcastsApplicationStateMonitor",
        ] {
            check(NSClassFromString(cls) != nil, "ObjC class \(cls)")
        }
        if let sub = NSClassFromString("MTAllPropertyChangesQueryObserver") as? NSObject.Type,
           let base = NSClassFromString("MTBaseQueryObserver") as? NSObject.Type {
            check(sub.isSubclass(of: base), "MTAllPropertyChangesQueryObserver inherits MTBaseQueryObserver")
        } else {
            check(false, "query observer hierarchy lookup")
        }

        // 2. Metrics types + URL MetricsFieldRepresentable
        check(MetricsActionType.play.rawValue == "play", "MetricsActionType.play")
        check(MetricsTargetID.viewTranscript.rawValue == "viewTranscript", "MetricsTargetID.viewTranscript")
        check(MetricsPageID.listenNow.rawValue == "listenNow", "MetricsPageID.listenNow")
        check(MetricsTargetType.lockup.rawValue == "lockup", "MetricsTargetType.lockup")
        check(MetricsPageType.episode.rawValue == "episode", "MetricsPageType.episode")
        check(MetricsPageContext.library.rawValue == "library", "MetricsPageContext.library")
        let widgetCtx = MetricsWidgetContext(widgetID: "w1", name: "UpNext", size: 2, subjectID: "s1")
        let dict = widgetCtx.metricsDictionary
        check((dict["widgetID"] as? String) == "w1" && (dict["subjectID"] as? String) == "s1", "MetricsWidgetContext.metricsDictionary")
        let sampleURL = URL(string: "https://example.com/feed.xml")!
        check((sampleURL.metricsFieldRepresentation() as? String) == "https://example.com/feed.xml", "URL.metricsFieldRepresentation")
        check(URL(metricsFieldValue: "https://example.com/feed.xml") == sampleURL, "URL(metricsFieldValue:)")

        // 3. AdamID, StorageSpace, PriceType, MetadataSource, CropCode, EpisodeState, EpisodeUserFilter
        check(AdamID.empty.isEmpty && AdamID.empty.rawValue == 0, "AdamID.empty")
        let adam = try? AdamID.parse("123456789")
        check(adam?.rawValue == 123456789 && adam?.isEmpty == false, "AdamID.parse")
        check(AdamID("bad") == nil && AdamID("  ") == nil, "AdamID invalid returns nil")
        let encodedAdam = try? JSONEncoder().encode(adam)
        let decodedAdam = encodedAdam.flatMap { try? JSONDecoder().decode(AdamID.self, from: $0) }
        check(decodedAdam == adam, "AdamID Codable roundtrip")
        check(AdamID(metricsFieldValue: "42")?.rawValue == 42 && AdamID(metricsFieldValue: 42)?.rawValue == 42, "AdamID MetricsFieldRepresentable")
        check(AdamID(userDefaultsValue: NSNumber(value: 99 as UInt64))?.rawValue == 99, "AdamID UserDefaultsRepresentable")
        check(AdamID(userDefaultsValue: AdamID.empty.userDefaultsValue) == .empty && AdamID(userDefaultsValue: NSNumber(value: 1 as UInt64))?.rawValue == 1, "AdamID 0/1 NSNumber roundtrip")
        check(AdamID(userDefaultsValue: true) == nil && AdamID(userDefaultsValue: NSNumber(value: true)) == nil && AdamID(userDefaultsValue: NSNumber(value: -1)) == nil && AdamID(userDefaultsValue: NSNumber(value: 1.5)) == nil && AdamID(userDefaultsValue: NSNumber(value: Double.nan)) == nil, "AdamID rejects Bool/negative/fractional/NaN")
        check(AdamID(userDefaultsValue: UInt64.max)?.rawValue == UInt64.max, "AdamID UInt64.max")

        let space = StorageSpace(megabytes: 5)
        check(space.bytes == 5_000_000 && space == StorageSpace(bytes: 5_000_000), "StorageSpace")
        check(StorageSpace(megabytes: UInt64.max).bytes == UInt64.max, "StorageSpace overflow saturates")

        check(PriceType.psub.hasFairPlayDRM && PriceType.plus.hasFairPlayDRM && !PriceType.stdq.hasFairPlayDRM, "PriceType FairPlay DRM")
        check(PriceType(rawValue: "PRMO") == .prmo, "PriceType rawValue")
        check(MetadataSource(rawValue: "apple") == .apple && "provider".asMetadataSource == .provider, "MetadataSource")
        check(!CropCode.upsellMac.rawValue.isEmpty && CropCode.boundingBox != CropCode.upsellTall, "CropCode")

        let dlState = EpisodeDownloadState.downloading(0.5, false)
        check(dlState.isDownloadingOrDownloaded && !dlState.isDownloadedEpisode, "EpisodeDownloadState downloading")
        let dlDone = EpisodeDownloadState.downloaded(audioOnly: true, hasVideo: false, fromiTunesSync: true)
        check(dlDone.isDownloadedEpisode && dlDone.downloadIsAudioOnly && dlDone.isEpisodeFromiTunesSync, "EpisodeDownloadState downloaded")

        let paused = EpisodePlayState(positionInMilliseconds: 15_000, completed: false, recordedDate: nil, duration: 60_000)
        let played = EpisodePlayState(positionInMilliseconds: 0, completed: true, recordedDate: nil, duration: 60_000)
        check(paused.isEpisodePaused && !paused.isEpisodePlayed && !paused.isEpisodePlaying, "EpisodePlayState paused")
        check(played.isEpisodePlayed && !played.isPending, "EpisodePlayState played")

        let defFilter = EpisodeUserFilter.defaultFilter(seasonToShow: nil, hidesPlayedEpisodes: true)
        check(defFilter == .unplayed && defFilter.flipUpdateState == .all, "EpisodeUserFilter default + flip")
        let seasonFilter = EpisodeUserFilter.defaultFilter(seasonToShow: 3, hidesPlayedEpisodes: false)
        check(seasonFilter.isSeasonal && seasonFilter.title == "Season 3" && seasonFilter.supportsHidesPlayedEpisodes, "EpisodeUserFilter season")
        let allFilters = EpisodeUserFilter.allAvailableFilters(
            seasonNumbers: [1, 3, 2, 3, 1],
            hasBookmarkedEpisodes: true,
            hasPlayedEpisodes: true,
            hasSubscriberEpisodes: true,
            hasVideoEpisodes: true
        )
        check(allFilters.filter { $0.isSeasonal } == [.season(3), .season(2), .season(1)], "EpisodeUserFilter deduplicates and sorts seasons")

        // 4. Podcasts flags, PlaybackRateHelper, OAuthSessionError, PodcastsPlaybackError, PlaybackErrorBehavior
        check(Podcasts.isPandoLinksEnabled && Podcasts.areTranscriptsSupportedOnPlatform, "Podcasts feature flags")
        check(Podcasts.scoutingSupportedForEpisode(isHLS: true, hasFairPlayDRM: false), "scoutingSupportedForEpisode")
        check(!Podcasts.scoutingSupportedForEpisode(isHLS: true, hasFairPlayDRM: true), "scoutingSupportedForEpisode DRM false")
        check(Podcasts.liveTranscriptSupportedForEpisode(isHLS: true, hasFairPlayDRM: true), "liveTranscriptSupportedForEpisode")

        check(PlaybackRateHelper.standardRate == 1.0 && PlaybackRateHelper.supportedRates.contains(1.5), "PlaybackRateHelper constants")
        check(PlaybackRateHelper.clampedRate(5.0, hasVideo: true) == 2.0, "PlaybackRateHelper clamped video")
        check(PlaybackRateHelper.clampedRate(5.0, hasVideo: false) == 3.0, "PlaybackRateHelper clamped audio")
        check(PlaybackRateHelper.clampedRate(.nan, hasVideo: false) == 1.0, "PlaybackRateHelper NaN fallback")
        let dec = Locale.current.decimalSeparator ?? "."
        check(PlaybackRateHelper.localizedWithX(1.5) == "1\(dec)5x" && PlaybackRateHelper.localizedWithX(2.0, alwaysShowTenthsDigit: true) == "2\(dec)0x", "PlaybackRateHelper localizedWithX")
        check(PlaybackRateHelper.localizedWithX(-0.0) == "0x", "PlaybackRateHelper normalizes -0.0")

        let oauthErr: Error = OAuthSessionError.stateMismatch
        check((oauthErr as? OAuthSessionError) == .stateMismatch, "OAuthSessionError")
        let chapErr: NSError = PodcastsPlaybackError.PlayChapterError.hasNoChapters as NSError
        check(chapErr.domain == "com.apple.podcasts.PlayChapterError" && chapErr.code == 2, "PlayChapterError CustomNSError")
        let playerErr = PodcastsPlaybackError.PlayerError.providerUnavailable(providerName: "test")
        check((playerErr as NSError).code == 4, "PlayerError providerUnavailable")
        let fpErr = PodcastsPlaybackError.FairPlayError.notEntitled
        check((fpErr as NSError).code == 2, "FairPlayError")

        let btn = PlaybackErrorBehavior.Button(title: "OK", role: .cancel)
        let dlg = PlaybackErrorBehavior.Dialog(title: "Error", message: "Msg", buttons: [btn])
        let behavior = PlaybackErrorBehavior.dialog(dlg)
        check(behavior.dialog?.title == "Error" && behavior.dialog?.buttons.first?.title == "OK", "PlaybackErrorBehavior dialog")

        // 5. Logger & Swift stdlib extensions
        check(Logger.podcastsSubsystem == "com.apple.podcasts", "Logger.podcastsSubsystem")
        _ = Logger.playback; _ = Logger.database; _ = Logger.transcripts; _ = Logger.widget
        check(Double(42.9).safeInt64 == 42 && Double(-0.5).safeInt64 == 0 && Double.nan.safeInt64 == nil && Double.infinity.safeInt64 == nil && Double(1e20).safeInt64 == nil, "BinaryFloatingPoint.safeInt64")
        let dupDict = Dictionary(probablyUniqueKeysWithValues: [("a", 1), ("a", 2), ("b", 3)])
        check(dupDict == ["a": 2, "b": 3], "Dictionary(probablyUniqueKeysWithValues:)")
        check("prefix_val".removingPrefix("prefix_") == "val" && "other".removingPrefix("prefix_") == "other", "String.removingPrefix")
        check(String(playedOn: Date(), dateString: "Today") == "Played Today", "String(playedOn:dateString:)")
        check(String.Widget.upNextWidgetEpisodeKey(forPersonaWithUniqueIdentifier: "p1").contains("p1"), "String.Widget key")
        check(["aa", "b", "cc", "d"].uniqued(by: \.count) == ["aa", "b"], "Sequence.uniqued(by:)")
        check(Array([1, 2, 3].staggered()).map { "\($0)-\($1)" } == ["1-2", "2-3"], "Sequence.staggered()")
        var arr = [10, 20]
        arr += 30
        check(arr.safelyRemoveFirst() == 10 && arr == [20, 30], "Array.+= and safelyRemoveFirst")
        check((1.2349).roundedDownToNearestMillisecond == 1.234 && Double.greatestFiniteMagnitude.roundedDownToNearestMillisecond.isFinite, "Double.roundedDownToNearestMillisecond")
        check((3660.0).durationString(prefix: nil, isExplicit: true, explicitSymbol: "E", abbreviated: true) == "1h 1m E" && (1e22).durationString() == nil && Double.infinity.durationString() == nil && (-1.0).durationString() == nil, "Double.durationString")
        check((120.0).shortLowercaseResumeString(prefix: nil, isExplicit: false, explicitSymbol: nil) == "2m left", "Double.shortLowercaseResumeString")
        check([1].isNotEmpty && ![Int]().isNotEmpty, "Collection.isNotEmpty")
        let optStr: String? = "  hi  "
        let emptyOptStr: String? = "   "
        check(optStr.containsVisibleText && !emptyOptStr.containsVisibleText, "Optional<String>.containsVisibleText")
        let optArr: [Int]? = [1]
        let nilArr: [Int]? = nil
        check(optArr.isNotEmpty && !optArr.isEmpty && nilArr.isEmpty && !nilArr.isNotEmpty, "Optional<Collection> isEmpty/isNotEmpty")
        let okRes = Result<Void, Error>(success: true, error: nil)
        let failRes = Result<Void, Error>(success: false, error: TestPFError.sample)
        check(okRes.success != nil && failRes.success == nil, "Result helpers")

        // 6. Async extensions: concurrentMap & AsyncSequence.onNext
        do {
            let mapped = try await [1, 2, 3, 4].concurrentMap { $0 *= 10 }
            check(mapped == [10, 20, 30, 40], "Collection.concurrentMap preserves order")
            let stream = AsyncStream<Int> { cont in
                cont.yield(99)
                cont.finish()
            }
            let gotBox = AtomicIntBox()
            let hadNext = try await stream.onNext { value in gotBox.value = value }
            check(hadNext && gotBox.value == 99, "AsyncSequence.onNext")
            let emptyStream = AsyncStream<Int> { $0.finish() }
            let hadEmpty = try await emptyStream.onNext { _ in }
            check(!hadEmpty, "AsyncSequence.onNext empty stream")
        } catch {
            check(false, "async extensions threw: \(error)")
        }

        if failed == 0 {
            print("PASS: PodcastsFoundation Wave 1A (\(passed) checks)")
            exit(0)
        } else {
            print("FAILED: \(failed) of \(passed + failed) checks")
            exit(1)
        }
    }
}
