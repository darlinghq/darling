// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import SwiftUI
import UIKit

// MARK: - Hosted Content & Toggle Button

public final class NowPlayingHostedContentSession {
    public var deviceMetrics: DeviceMetrics?
    public var controlsHidden: Bool = false

    public init(deviceMetrics: DeviceMetrics? = nil, controlsHidden: Bool = false) {
        self.deviceMetrics = deviceMetrics
        self.controlsHidden = controlsHidden
    }
}

public protocol NowPlayingHostedViewController: AnyObject {
    func willPresentHostedContent()
    func didPresentHostedContent()
    func willDismissHostedContent()
    func didDismissHostedContent()
    func didUpdateDeviceMetrics(_ metrics: DeviceMetrics)
}

extension NowPlayingHostedViewController {
    public func willPresentHostedContent() {}
    public func didPresentHostedContent() {}
    public func willDismissHostedContent() {}
    public func didDismissHostedContent() {}
    public func didUpdateDeviceMetrics(_ metrics: DeviceMetrics) {}
}

public struct NowPlayingHostedViewControllerContainer<VC: NowPlayingHostedViewController>: View {
    public let options: [NowPlayingHostedContentOption]
    public let session: NowPlayingHostedContentSession
    private let makeViewController: (NowPlayingHostedContentSession) -> VC

    public init(
        options: [NowPlayingHostedContentOption] = [],
        session: NowPlayingHostedContentSession = NowPlayingHostedContentSession(),
        makeViewController: @escaping (NowPlayingHostedContentSession) -> VC
    ) {
        self.options = options
        self.session = session
        self.makeViewController = makeViewController
    }

    public func instantiateViewController() -> VC {
        makeViewController(session)
    }

    public var body: some View {
        EmptyView()
    }
}

open class NowPlayingHostedContentToggleButton<Label: View>: NowPlayingButton {
    public let id: NowPlayingButtonID
    public let presentedContentID: NowPlayingHostedContentID
    public let label: Label
    open var isEnabled: Bool = true

    public init(
        _ id: NowPlayingButtonID,
        presenting contentID: NowPlayingHostedContentID,
        @ViewBuilder label: () -> Label
    ) {
        self.id = id
        self.presentedContentID = contentID
        self.label = label()
    }

    open var content: some View {
        label.disabled(!isEnabled)
    }
}

// MARK: - NowPlayingController & ViewController

public protocol NowPlayingViewControllerDelegate: AnyObject {
    func willTransition(
        from oldStyle: NowPlayingViewModel.PlayerStyle,
        to newStyle: NowPlayingViewModel.PlayerStyle,
        animated: Bool
    )
    func didTransition(
        from oldStyle: NowPlayingViewModel.PlayerStyle,
        to newStyle: NowPlayingViewModel.PlayerStyle,
        animated: Bool
    )
    func didUpdateSelectedContent(
        from oldContent: NowPlayingHostedContentID?,
        to newContent: NowPlayingHostedContentID?
    )
}

open class NowPlayingViewController<Controller: NowPlayingController>: UIViewController {
    public let controller: Controller
    open weak var delegate: (any NowPlayingViewControllerDelegate)?

    public init(controller: Controller) {
        self.controller = controller
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }
}

public protocol NowPlayingController: AnyObject {
    associatedtype Lookup: ViewLookup
    associatedtype HostedContent: View

    var viewModel: NowPlayingViewModel { get }
    var viewProvider: ViewProvider<NowPlayingLookupID, Lookup> { get }
    var hostedContent: ContentLookup<NowPlayingHostedContentID, HostedContent> { get }
    var headerLayout: NowPlayingHeaderLayout { get }
    var footerButtonLayout: NowPlayingFooterLayout { get }
    var metadataAccessoryLayout: NowPlayingMetadataAccessoryLayout { get }
    var miniPlayerAccessoryLayout: NowPlayingMiniPlayerAccessoryLayout { get }
    var miniPlayerContextInteractionDelegate: (any UIContextMenuInteractionDelegate)? { get }

    func play()
    func stop()
    func metadataButtonAction()
    func performTimeControlAction(_ action: NowPlayingViewModel.TimeControlAction)
    func performVolumeControlAction(_ action: NowPlayingViewModel.VolumeControl.Action)
    func performMetadataButtonAction(_ action: NowPlayingViewModel.MetadataButtonAction)
    func performPlayheadControlAction(_ action: NowPlayingViewModel.PlayheadControlAction)
    func performLeadingTransportAction(_ action: NowPlayingViewModel.TransportButtonAction)
    func performTrailingTransportAction(_ action: NowPlayingViewModel.TransportButtonAction)
}

extension NowPlayingController {
    public var playerStyle: NowPlayingViewModel.PlayerStyle {
        viewModel.playerStyle
    }

    public func transition(to style: NowPlayingViewModel.PlayerStyle, animated: Bool) {
        _ = animated
        viewModel.setPlayerStyle(style)
    }

    public var headerLayout: NowPlayingHeaderLayout {
        NowPlayingHeaderLayout()
    }

    public var metadataAccessoryLayout: NowPlayingMetadataAccessoryLayout {
        NowPlayingMetadataAccessoryLayout()
    }

    public func metadataButtonAction() {}

    public func performPlayheadControlAction(_ action: NowPlayingViewModel.PlayheadControlAction) {
        _ = action
    }
}
