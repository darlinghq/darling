// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import Combine
import Foundation
import SwiftUI
import UIKit

open class NowPlayingViewModel {
    public enum PlayerStyle: Equatable, Hashable, Sendable {
        case mini
        case fullScreen

        public static func == (lhs: PlayerStyle, rhs: PlayerStyle) -> Bool {
            switch (lhs, rhs) {
            case (.mini, .mini), (.fullScreen, .fullScreen): return true
            default: return false
            }
        }
    }

    public enum SubtitleStyle: Equatable, Hashable, Sendable {
        case plain
        case menu
    }

    public struct MiniPlayerSubtitle: Equatable, Hashable, Sendable {
        public let lookupID: NowPlayingLookupID
        public init(lookupID: NowPlayingLookupID) { self.lookupID = lookupID }
        public static func lookup(_ id: NowPlayingLookupID) -> MiniPlayerSubtitle {
            MiniPlayerSubtitle(lookupID: id)
        }
    }

    public struct DurationSnapshot: Equatable, Sendable {
        public let elapsedDuration: Double
        public let duration: Double
        public let bufferedDuration: Double?
        public let snapshotTime: Double
        public let rate: Double
        public let isLoading: Bool

        public init(
            elapsedDuration: Double,
            duration: Double,
            bufferedDuration: Double?,
            snapshotTime: Double,
            rate: Double,
            isLoading: Bool
        ) {
            self.elapsedDuration = elapsedDuration
            self.duration = duration
            self.bufferedDuration = bufferedDuration
            self.snapshotTime = snapshotTime
            self.rate = rate
            self.isLoading = isLoading
        }
    }

    open class PlaybackPosition: ObservableObject {
        public let objectWillChange = ObservableObjectPublisher()

        open var snapshot: DurationSnapshot? {
            willSet { objectWillChange.send() }
        }
        open var isPaused: Bool {
            guard let snap = snapshot else { return true }
            return !snap.rate.isFinite || snap.rate == 0
        }

        public init(snapshot: DurationSnapshot? = nil) {
            self.snapshot = snapshot
        }

        open func elapsedTime(with date: Date) -> Double {
            guard let snap = snapshot,
                  snap.elapsedDuration.isFinite,
                  snap.snapshotTime.isFinite,
                  snap.rate.isFinite else { return 0 }
            let delta = date.timeIntervalSinceReferenceDate - snap.snapshotTime
            let raw = snap.elapsedDuration + delta * snap.rate
            guard raw.isFinite else { return 0 }
            let nonNegative = Swift.max(0, raw)
            if snap.duration.isFinite && snap.duration >= 0 {
                return Swift.min(nonNegative, snap.duration)
            }
            return nonNegative
        }

        open func notifyJumped(by interval: Double) {
            guard let snap = snapshot, interval.isFinite, snap.elapsedDuration.isFinite else { return }
            let sum = snap.elapsedDuration + interval
            guard sum.isFinite else { return }
            var nextElapsed = Swift.max(0, sum)
            if snap.duration.isFinite && snap.duration >= 0 {
                nextElapsed = Swift.min(nextElapsed, snap.duration)
            }
            snapshot = DurationSnapshot(
                elapsedDuration: nextElapsed,
                duration: snap.duration,
                bufferedDuration: snap.bufferedDuration,
                snapshotTime: snap.snapshotTime,
                rate: snap.rate,
                isLoading: snap.isLoading
            )
        }
    }

    public final class VolumeControl {
        public enum Action {
            public struct VolumeValue: Equatable, Sendable {
                public let value: Float
                public init(value: Float) { self.value = value }
            }

            case valueChanged(VolumeValue)
        }

        public private(set) var volume: Float = 1.0

        public init() {}

        public func setVolume(_ value: Float) {
            guard !value.isNaN else { return }
            volume = Swift.max(0, Swift.min(value, 1))
        }
    }

    public final class Metrics {
        public enum Event: Equatable, Hashable, Sendable {
            case toggle
        }

        private var handlers: [NowPlayingHostedContentID: (Bool) -> Void] = [:]

        public init() {}

        public func on(
            _ event: Event,
            for contentID: NowPlayingHostedContentID,
            handler: @escaping (Bool) -> Void
        ) {
            _ = event
            handlers[contentID] = handler
        }

        internal func emitToggle(for contentID: NowPlayingHostedContentID, active: Bool) {
            handlers[contentID]?(active)
        }
    }

    public struct LeadingTransportButtonConfiguration: Equatable, Sendable {
        public let interval: Double
        public init(interval: Double) { self.interval = interval }

        public static var seekBackward15: LeadingTransportButtonConfiguration {
            LeadingTransportButtonConfiguration(interval: 15)
        }

        public static func configuration(for interval: Double) -> LeadingTransportButtonConfiguration? {
            guard interval > 0, interval.isFinite else { return nil }
            return LeadingTransportButtonConfiguration(interval: interval)
        }
    }

    public struct TrailingTransportButtonConfiguration: Equatable, Sendable {
        public let interval: Double
        public init(interval: Double) { self.interval = interval }

        public static var seekForward30: TrailingTransportButtonConfiguration {
            TrailingTransportButtonConfiguration(interval: 30)
        }

        public static func configuration(for interval: Double) -> TrailingTransportButtonConfiguration? {
            guard interval > 0, interval.isFinite else { return nil }
            return TrailingTransportButtonConfiguration(interval: interval)
        }
    }

    public struct TransportControlsAvailability: Equatable, Sendable {
        public let leadingButtonEnabled: Bool
        public let centerButtonEnabled: Bool
        public let trailingButtonEnabled: Bool

        public static var `default`: TransportControlsAvailability {
            TransportControlsAvailability(leadingButtonEnabled: true, centerButtonEnabled: true, trailingButtonEnabled: true)
        }

        public static func custom(
            leadingButtonEnabled: Bool,
            centerButtonEnabled: Bool,
            trailingButtonEnabled: Bool
        ) -> TransportControlsAvailability {
            TransportControlsAvailability(
                leadingButtonEnabled: leadingButtonEnabled,
                centerButtonEnabled: centerButtonEnabled,
                trailingButtonEnabled: trailingButtonEnabled
            )
        }
    }

    public enum TimeControlAction: Equatable, Sendable {
        case seek(Double)
    }

    public struct MetadataButtonAction: Equatable, Sendable {
        public init() {}
    }

    public enum PlayheadControlAction: Equatable, Sendable {
        case scrub(Double)
    }

    public enum TransportButtonAction: Equatable, Sendable {
        case trigger
    }

    public final var backdropImage: UIImage?
    open var deviceMetrics: DeviceMetrics?
    public let volumeControl = VolumeControl()
    public let metrics = Metrics()
    open var isBannerVisible: Bool = false
    open var selectedContent: NowPlayingHostedContentID?
    open var artworkTreatment: any NowPlayingArtworkTreatment = NowPlayingStandardArtworkTreatment(
        primaryArtwork: NowPlayingLookupID("primary")
    )
    open var playbackPosition = PlaybackPosition()
    open var leadingTransportButton: LeadingTransportButtonConfiguration?
    open var trailingTransportButton: TrailingTransportButtonConfiguration?

    private let scrubSubject = CurrentValueSubject<Double?, Never>(nil)
    open var activeScrubPosition: AnyPublisher<Double?, Never> {
        scrubSubject.eraseToAnyPublisher()
    }

    public private(set) var isPlaying: Bool = false
    public private(set) var playerStyle: PlayerStyle = .mini
    public private(set) var trackSections: [NowPlayingTrackSection] = []
    public private(set) var trackSectionsAnnotation: Text?
    public private(set) var appEntityIdentifier: EntityIdentifier?
    public private(set) var transportControlsAvailability: TransportControlsAvailability = .default
    public private(set) var timeControlAccessories: [NowPlayingTimeControlAccessory.Position: NowPlayingTimeControlAccessory] = [:]
    public private(set) var currentItemTitle: String?

    public init() {}

    open func setPlaying(_ playing: Bool) {
        isPlaying = playing
    }

    open func clearCurrentItem() {
        currentItemTitle = nil
        trackSections = []
        trackSectionsAnnotation = nil
        playbackPosition.snapshot = nil
    }

    open func setTrackSections(_ sections: [NowPlayingTrackSection], annotation: Text?) {
        trackSections = sections
        trackSectionsAnnotation = annotation
    }

    open func updateCurrentItem<Item: NowPlayingCurrentItem>(_ item: Item) {
        currentItemTitle = item.title
        artworkTreatment = item.artworkTreatment
    }

    open func setAppEntityIdentifier(_ identifier: EntityIdentifier?) {
        appEntityIdentifier = identifier
    }

    open func updateContentSelection(_ contentID: NowPlayingHostedContentID?, animated: Bool) {
        _ = animated
        let previous = selectedContent
        selectedContent = contentID
        if let prev = previous, prev != contentID {
            metrics.emitToggle(for: prev, active: false)
        }
        if let next = contentID, next != previous {
            metrics.emitToggle(for: next, active: true)
        }
    }

    public final func setTimeControlAccessory(
        _ accessory: NowPlayingTimeControlAccessory,
        position: NowPlayingTimeControlAccessory.Position
    ) {
        timeControlAccessories[position] = accessory
    }

    public final func setTransportControlsAvailability(_ availability: TransportControlsAvailability) {
        transportControlsAvailability = availability
    }

    internal func setPlayerStyle(_ style: PlayerStyle) {
        playerStyle = style
    }
}
