// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
import CoreGraphics
import Darwin
import Foundation
import MediaCoreUI
import MediaCoreUIShims
import SwiftUI
import UIKit

var passed = 0
var failed = 0

func check(_ cond: Bool, _ msg: String) {
    if cond { passed += 1 } else { failed += 1; print("FAIL: \(msg)") }
}

private struct SampleItem: NowPlayingCurrentItem {
    let id: String
    let title: String
    let eyebrow: String?
    let subtitle: String?
    let titleBadges: [TrailingBadge]
    let subtitleStyle: NowPlayingViewModel.SubtitleStyle
    let metadataConfiguration: NowPlayingMetadataConfiguration
    let artworkTreatment: any NowPlayingArtworkTreatment
    let miniPlayerSubtitle: NowPlayingViewModel.MiniPlayerSubtitle?
}

private final class DummyHostedVC: NowPlayingHostedViewController {
    var updatedMetrics: DeviceMetrics?
    func didUpdateDeviceMetrics(_ metrics: DeviceMetrics) { updatedMetrics = metrics }
}

private final class DummyVideoOutput: NSObject, MPCVideoOutput {}

private final class DummyViewSource {
    var bannerView: Text { Text("banner") }
    var overlayView: Text { Text("overlay") }
}

private final class DummyController: NowPlayingController {
    let viewModel = NowPlayingViewModel()
    var hostedInitCount = 0

    var viewProvider: ViewProvider<NowPlayingLookupID, _ViewLookupNode<Text, _ViewLookupTail>> {
        ViewProvider<NowPlayingLookupID, _ViewLookupNode<Text, _ViewLookupTail>>.with(source: DummyViewSource()) { proxy in
            proxy.register(\.bannerView, id: .banner)
        }
    }

    var hostedContent: ContentLookup<NowPlayingHostedContentID, ContentLookup2<NowPlayingHostedContentID, Text, NowPlayingHostedViewControllerContainer<DummyHostedVC>>> {
        ContentLookup(
            ContentLookupItem(.queue) { Text("queue") },
            ContentLookupItem(NowPlayingHostedContentID("info"), options: []) { _ in
                self.hostedInitCount += 1
                return DummyHostedVC()
            }
        )
    }

    var footerButtonLayout: NowPlayingFooterLayout {
        NowPlayingFooterLayout { _ in
            NowPlayingButtonID.queue
            NowPlayingButtonID.route
        }
    }

    var miniPlayerAccessoryLayout: NowPlayingMiniPlayerAccessoryLayout {
        NowPlayingMiniPlayerAccessoryLayout(
            standard: .init { _ in NowPlayingMiniPlayerAccessoryID.playPauseTransportButton },
            large: .init(
                leading: { _ in NowPlayingMiniPlayerAccessoryID.backwardsTransportButton },
                metadata: .init(),
                trailing: { _ in NowPlayingMiniPlayerAccessoryID.forwardsTransportButton }
            )
        )
    }

    var miniPlayerContextInteractionDelegate: (any UIContextMenuInteractionDelegate)? { nil }
    func play() {}
    func stop() {}
    func performTimeControlAction(_ action: NowPlayingViewModel.TimeControlAction) {}
    func performVolumeControlAction(_ action: NowPlayingViewModel.VolumeControl.Action) {}
    func performMetadataButtonAction(_ action: NowPlayingViewModel.MetadataButtonAction) {}
    func performLeadingTransportAction(_ action: NowPlayingViewModel.TransportButtonAction) {}
    func performTrailingTransportAction(_ action: NowPlayingViewModel.TransportButtonAction) {}
}

@main
struct MediaCoreUIAPITest {
    static func main() {
        // 1. CoreGraphics & UIEdgeInsets extensions (incl. overflow safety)
        check(CGFloat(1.26).roundValue(scale: 2) == 1.5, "CGFloat.roundValue(scale: 2)")
        check(CGFloat(3.7).roundValue(scale: 0) == 3.7, "CGFloat.roundValue(scale: 0)")
        check(CGFloat.greatestFiniteMagnitude.roundValue(scale: 2) == .greatestFiniteMagnitude, "CGFloat.roundValue overflow guard")
        let sz = CGSize(width: 200, height: 100)
        check(sz.aspectRatio == 2.0 && CGSize(width: 10, height: 0).aspectRatio == 0, "CGSize.aspectRatio")
        check(sz.scaled(0.5) == CGSize(width: 100, height: 50) && !sz.description.isEmpty, "CGSize.scaled/description")

        let dir = NSDirectionalEdgeInsets(top: 1, leading: 2, bottom: 3, trailing: 4)
        let ltr = UIEdgeInsets(directionalEdgeInsets: dir, layoutDirection: .leftToRight)
        let rtl = UIEdgeInsets(directionalEdgeInsets: dir, layoutDirection: .rightToLeft)
        check(ltr.left == 2 && ltr.right == 4 && rtl.left == 4 && rtl.right == 2, "UIEdgeInsets directional LTR/RTL")
        check(ltr.applyingLayoutDirection(.rightToLeft) == rtl, "UIEdgeInsets.applyingLayoutDirection")
        let edgeInset = UIEdgeInsets(edges: [.top, .right], inset: 8)
        check(edgeInset == UIEdgeInsets(top: 8, left: 0, bottom: 0, right: 8) && edgeInset.negated() == UIEdgeInsets(top: -8, left: 0, bottom: 0, right: -8), "UIEdgeInsets edges/negated")

        // 2. DeviceMetrics, MCUINamespace & SwiftUI EnvironmentValues
        var env = EnvironmentValues()
        let metrics = DeviceMetrics(size: sz, layout: .regularExtended, padding: .init(horizontal: 16, top: 8, bottom: 12))
        env.mcui.deviceMetrics = metrics
        env.mcui.nowPlayingHorizontalPadding = 24
        let sec = NowPlayingTrackSection(title: "Intro", startTime: 0, endTime: 30)
        env.mcui.nowPlayingDisplayedTrackSection = sec
        check(env.mcui.deviceMetrics == metrics && env.mcui.nowPlayingHorizontalPadding == 24 && env.mcui.nowPlayingDisplayedTrackSection == sec, "EnvironmentValues.mcui")
        check(env.mcui.miniPlayerWidth == .unconstrained && NowPlayingMiniPlayerAccessoryLayout.WidthConstraint.medium < .unconstrained, "WidthConstraint")
        check(!NowPlayingBackdropGroupName.isEmpty && TrailingBadge.explicit != TrailingBadge.koreaAgeRestricted, "BackdropGroupName/TrailingBadge")

        // 3. SwiftUI components: WaveformView, FittedTextStack, BubbleTip, BackdropView, Modifiers
        let palette = WaveformColorPalette(playingColor: .red, pausedColor: .gray, bufferingColorMin: .blue, bufferingColorMax: .green)
        _ = WaveformView(state: .playing(mode: .unavailable)).waveformColorPalette(palette).mcui.waveformSize(18).mcui.glowEffect(isActive: true)
        let stack = FittedTextStack(totalLineLimit: 3, alignment: .leading, spacing: 4) {
            FittedText(Text("Title"), maxLines: 1)
            FittedText(Text("Subtitle"), maxLines: 2)
        }
        check(stack.items.count == 2 && stack.totalLineLimit == 3, "FittedTextStack builder")
        var closed = false
        let tip = BubbleTip(image: .symbol("star"), title: "Tip", subtitle: "Details", actions: [], closeButtonHandler: { closed = true })
        tip.closeButtonHandler?()
        check(closed, "BubbleTip closeButtonHandler")
        _ = BackdropView(image: nil).matchToNowPlayingView(.metadataEyebrow)
        _ = BackdropLayerView(groupName: NowPlayingBackdropGroupName).mcui.nowPlayingAutomationIdentifier("bg")

        // 4. Existential NowPlayingArtworkTreatment.isEqual, MPCVideoOutput, ViewProvider.register(provider)
        let stdA: any NowPlayingArtworkTreatment = NowPlayingStandardArtworkTreatment.standard(primaryArtwork: .banner, miniPlayerArtwork: .overlay, metadataArtwork: nil)
        let stdB: any NowPlayingArtworkTreatment = NowPlayingStandardArtworkTreatment.standard(primaryArtwork: .overlay, miniPlayerArtwork: .banner, metadataArtwork: nil)
        let bgTreat: any NowPlayingArtworkTreatment = NowPlayingBackgroundStaticArtworkTreatment.background(image: nil, primaryArtwork: .banner)
        check(stdA.isEqual(stdA) && !stdA.isEqual(stdB) && !stdA.isEqual(bgTreat), "existential NowPlayingArtworkTreatment.isEqual")

        let videoOut = DummyVideoOutput()
        let vidEnabled1: any NowPlayingArtworkTreatment = NowPlayingMPCVideoOutputArtworkTreatment.video(output: videoOut, state: .enabled(miniPlayerArtwork: .banner, metadataArtwork: nil))
        let vidEnabled2: any NowPlayingArtworkTreatment = NowPlayingMPCVideoOutputArtworkTreatment.video(output: videoOut, state: .enabled(miniPlayerArtwork: .overlay, metadataArtwork: nil))
        let vidDisabled1: any NowPlayingArtworkTreatment = NowPlayingMPCVideoOutputArtworkTreatment.video(output: videoOut, state: .disabled(displayingTreatment: stdA))
        let vidDisabled2: any NowPlayingArtworkTreatment = NowPlayingMPCVideoOutputArtworkTreatment.video(output: videoOut, state: .disabled(displayingTreatment: stdB))
        check(vidEnabled1.isEqual(vidEnabled1) && !vidEnabled1.isEqual(vidEnabled2), "MPCVideoOutput enabled state equality")
        check(!vidDisabled1.isEqual(vidDisabled2) && !vidEnabled1.isEqual(vidDisabled1), "MPCVideoOutput disabled fallback equality")

        let subProvider = ViewProvider<NowPlayingLookupID, _ViewLookupNode<Text, _ViewLookupTail>>.with(source: DummyViewSource()) {
            $0.register(\.overlayView, id: .overlay)
        }
        let nestedProvider = ViewProvider<NowPlayingLookupID, _ViewLookupNode<Group<TupleView<(Text, EmptyView)>>, _ViewLookupTail>>.with(source: DummyViewSource()) {
            $0.register(subProvider)
        }
        _ = nestedProvider.lookup.storage
        let toggleBtn = NowPlayingHostedContentToggleButton(.queue, presenting: .queue) { Text("Queue") }
        toggleBtn.isEnabled = false
        check(!toggleBtn.isEnabled && toggleBtn.id == .queue && NowPlayingButtonID.lookup(.contextMenuButton).geometryID.rawValue.contains("contextMenuButton"), "ToggleButton/ButtonID")

        // 5. NowPlayingViewModel, PlaybackPosition (NaN/inf/negative + ObservableObject), VolumeControl, Metrics, Controller
        let vm = NowPlayingViewModel()
        vm.setPlaying(true); check(vm.isPlaying, "setPlaying")
        vm.volumeControl.setVolume(0.75)
        vm.volumeControl.setVolume(.nan)
        check(vm.volumeControl.volume == 0.75, "VolumeControl ignores NaN")
        vm.volumeControl.setVolume(2.0)
        check(vm.volumeControl.volume == 1.0, "VolumeControl clamps upper bound")

        var changeEvents = 0
        let cancellable = vm.playbackPosition.objectWillChange.sink { _ in changeEvents += 1 }
        vm.playbackPosition.snapshot = .init(elapsedDuration: 10, duration: 100, bufferedDuration: 50, snapshotTime: 1000, rate: 2.0, isLoading: false)
        check(!vm.playbackPosition.isPaused && changeEvents == 1, "PlaybackPosition ObservableObject emits")
        check(vm.playbackPosition.elapsedTime(with: Date(timeIntervalSinceReferenceDate: 1005)) == 20.0, "PlaybackPosition elapsedTime")
        vm.playbackPosition.notifyJumped(by: .nan)
        check(vm.playbackPosition.snapshot?.elapsedDuration == 10.0, "PlaybackPosition notifyJumped ignores NaN")
        vm.playbackPosition.notifyJumped(by: 15)
        check(vm.playbackPosition.snapshot?.elapsedDuration == 25.0 && changeEvents == 2, "PlaybackPosition notifyJumped")
        // Negative (live/unknown) duration does not clamp elapsed to 0
        vm.playbackPosition.snapshot = .init(elapsedDuration: 12, duration: -1, bufferedDuration: nil, snapshotTime: 1000, rate: 1.0, isLoading: false)
        check(vm.playbackPosition.elapsedTime(with: Date(timeIntervalSinceReferenceDate: 1005)) == 17.0, "PlaybackPosition negative duration")
        vm.playbackPosition.snapshot = .init(elapsedDuration: 0, duration: 10, bufferedDuration: nil, snapshotTime: 0, rate: .nan, isLoading: false)
        check(vm.playbackPosition.isPaused, "PlaybackPosition NaN rate isPaused")
        cancellable.cancel()

        var toggledEvents: [Bool] = []
        vm.metrics.on(.toggle, for: .queue) { toggledEvents.append($0) }
        vm.updateContentSelection(.queue, animated: false)
        vm.updateContentSelection(nil, animated: false)
        check(toggledEvents == [true, false], "Metrics toggle callback")

        let item = SampleItem(
            id: "1", title: "Track", eyebrow: "Album", subtitle: "Artist",
            titleBadges: [.explicit], subtitleStyle: .menu,
            metadataConfiguration: .init(interaction: .button(.singleAction)),
            artworkTreatment: stdA, miniPlayerSubtitle: .lookup(.banner)
        )
        vm.updateCurrentItem(item)
        vm.setTrackSections([sec], annotation: Text("1 section"))
        vm.setTimeControlAccessory(.default, position: .center)
        vm.setTransportControlsAvailability(.custom(leadingButtonEnabled: true, centerButtonEnabled: true, trailingButtonEnabled: false))
        check(vm.currentItemTitle == "Track" && vm.trackSections.count == 1, "updateCurrentItem/setTrackSections")
        check(NowPlayingViewModel.LeadingTransportButtonConfiguration.configuration(for: 15) == .seekBackward15 && NowPlayingViewModel.LeadingTransportButtonConfiguration.configuration(for: -5) == nil, "LeadingTransportButtonConfiguration")
        check(NowPlayingViewModel.TrailingTransportButtonConfiguration.configuration(for: 30) == .seekForward30, "TrailingTransportButtonConfiguration")
        vm.clearCurrentItem()
        check(vm.currentItemTitle == nil && vm.trackSections.isEmpty, "clearCurrentItem")

        let ctrl = DummyController()
        let hosted = ctrl.hostedContent
        check(ctrl.hostedInitCount == 0, "ContentLookupItem lazily defers viewController closure")
        _ = hosted.content.second.content.instantiateViewController()
        check(ctrl.hostedInitCount == 1, "NowPlayingHostedViewControllerContainer instantiates on demand")
        check(ctrl.playerStyle == .mini, "NowPlayingController default playerStyle")
        ctrl.transition(to: .fullScreen, animated: false)
        check(ctrl.playerStyle == .fullScreen && ctrl.footerButtonLayout.builder(env).items == [.queue, .route], "Controller transition + layout builder")

        // 6. Direct dladdr + dlsym ownership verification of key symbols on MediaCoreUI
        let keySymbols = [
            "$s11MediaCoreUI13DeviceMetricsVMa",
            "$s11MediaCoreUI13MCUINamespaceVMn",
            "$s11MediaCoreUI13WaveformStateO7playingyA2C12SamplingModeO_tcACmFWC",
            "$s11MediaCoreUI12WaveformViewV05SwiftC00E0AAMc",
            "$s11MediaCoreUI15FittedTextStackV05SwiftC04ViewAAMc",
            "$s11MediaCoreUI9BubbleTipV5image5title8subtitle7actions18closeButtonHandlerACyAA0D5ImageO05SwiftC015ModifiedContentVyAK4TextVAA0dE17TitleViewModifierVGAMyAoA0de8SubtitlesT0VGGAJSg_S2SSgSayAA0D6ActionVGyycSgtcAJRszARRs_AURs0_rlufC",
            "$s11MediaCoreUI8BackdropO17CompositeRendererC8snapshot13configurationSo7UIImageCAC21SnapshotConfigurationV_tYaKFZ",
            "$s11MediaCoreUI8ScopeBarCMa",
            "$s11MediaCoreUI19NowPlayingViewModelCMa",
            "$s11MediaCoreUI19NowPlayingViewModelC13backdropImageSo7UIImageCSgvg",
            "$s11MediaCoreUI19NowPlayingViewModelC22setAppEntityIdentifieryy0I7Intents0jK0VSgFTj",
            "$s11MediaCoreUI20NowPlayingControllerMp",
            "$s11MediaCoreUI21NowPlayingCurrentItemMp",
            "$s11MediaCoreUI26NowPlayingArtworkTreatmentMp",
            "$s11MediaCoreUI26NowPlayingArtworkTreatmentPAAE7isEqualySbAaB_pF",
            "$s11MediaCoreUI35NowPlayingHostedContentToggleButtonC7contentQrvgTj",
            "$s11MediaCoreUI35NowPlayingMiniPlayerAccessoryLayoutV15WidthConstraintVSLAAMc",
            "$s7SwiftUI17EnvironmentValuesV09MediaCoreB0E4mcuiAD13MCUINamespaceVyACGvg",
            "$s7SwiftUI4ViewP09MediaCoreB0E7popover11isPresented24permittedArrowDirections0G11Dismissable16passthroughViews09containerC08onAppear0P7Dismiss7contentQrAA7BindingVySbG_So09UIPopoverJ9DirectionVSbSaySo6UIViewCGATSgyATcSgAWqd__yctAaBRd__lF",
            "$sSo6UIFontC11MediaCoreUIE13preferredFont12forTextStyle6weightABSo0ahI0a_So0A6WeightatFZ",
            "$sSo12UIEdgeInsetsV11MediaCoreUIE5edges5insetABSo10UIRectEdgeV_0D8Graphics7CGFloatVtcfC",
            "$s12CoreGraphics7CGFloatV05MediaA2UIE10roundValue5scaleA2C_tF",
        ]
        var info = Dl_info()
        let firstAddr = dlsym(UnsafeMutableRawPointer(bitPattern: -2), keySymbols[0])
        var handle: UnsafeMutableRawPointer? = nil
        if let addr = firstAddr, dladdr(addr, &info) != 0, let fname = info.dli_fname {
            let path = String(cString: fname)
            let ok = path.hasSuffix("/MediaCoreUI.framework/Versions/A/MediaCoreUI") || path.hasSuffix("/MediaCoreUI.framework/MediaCoreUI")
            check(ok, "resolved image is MediaCoreUI (\(path))")
            if ok { handle = dlopen(fname, RTLD_NOLOAD | RTLD_LAZY) }
        }
        check(handle != nil, "MediaCoreUI framework image loaded")
        if let h = handle {
            defer { dlclose(h) }
            for sym in keySymbols {
                let symAddr = dlsym(h, sym)
                var symInfo = Dl_info()
                check(symAddr != nil && dladdr(symAddr, &symInfo) != 0 && symInfo.dli_fbase == info.dli_fbase, "symbol in MediaCoreUI: \(sym)")
            }
        }

        if failed == 0 {
            print("PASS: mediacoreui_api (\(passed)/\(passed) checks)")
        } else {
            print("FAIL: mediacoreui_api (\(passed) passed, \(failed) failed)")
            exit(1)
        }
    }
}
