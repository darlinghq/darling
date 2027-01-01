/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
// The views of Apple's advertising service, which Darling does not have. Every question for an ad is answered with
// "there is none", as when the service has nothing to show, so no view is ever made for one.
//
// macOS does not tell whether only classes conform to MetricsViewReadyDelegate, InteractionPresentationDelegate and the
// protocols of PromotedContent. What is declared here is assumed; it only matters to a view with an ad.

import Foundation
import PromotedContent
import UIKit

open class PromotedContentUIModule {
    /// Prepares the module. Without ads there is nothing to prepare.
    public static func start() {}
}

extension Context {
    public func modalAdInfo() -> PromotedContentInfo? { nil }
    public func modalAdView(info: PromotedContentInfo) -> MetricsView? { nil }
    public func sponsorshipAdInfo() -> PromotedContentInfo? { nil }
    public func sponsorshipAdView(info: PromotedContentInfo) -> MetricsView? { nil }
    public func hasBothSponsorshipAndModalAds() -> Bool { false }
}

public enum ModalAdResult {
    case complete
}

public protocol ModalAdDelegate: AnyObject {
    func modalAd(_ view: UIView, didFinishWithResult result: ModalAdResult)
}

public protocol MetricsViewReadyDelegate: AnyObject {}

public protocol InteractionPresentationDelegate: AnyObject {}

public struct MetricsViewImpressionInfo {
    public let startDate: Date
    public let duration: Double
}

public protocol MetricsViewImpressionDelegate: AnyObject {
    func metricsViewImpressed(info: MetricsViewImpressionInfo)
}

public enum PrivacyMarkerType {
    case native
}

/// The label that marks an ad.
open class PrivacyMarker: UIView {
    public static func privacyMarkerSize(type: PrivacyMarkerType, sizeCategory: UIContentSizeCategory, minimumTappableSize: CGSize) -> CGSize {
        .zero
    }
}

/// A view with an ad.
open class MetricsView: UIView {
    open weak var readyDelegate: (any MetricsViewReadyDelegate)?
    open weak var modalAdDelegate: (any ModalAdDelegate)?
    open weak var impressionDelegate: (any MetricsViewImpressionDelegate)?
    open weak var interactionPresentationDelegate: (any InteractionPresentationDelegate)?

    open var privacyMarkerView: PrivacyMarker? { nil }
    open var metricsViewEdgeInsets: UIEdgeInsets { UIEdgeInsets() }
    open var diagnosticMetricHelper: any DiagnosticMetricsHelping { fatalError("There is no ad to measure") }

    open func didBecomeVisible() {}
    open func checkAdVisibility(scrollView: UIScrollView?) {}
    open func expand() {}

    public static func size(forView view: MetricsView, contentSizeCategory: UIContentSizeCategory) -> CGSize { .zero }
}

/// A view with a video ad.
open class MetricsVideoView: UIView {
    open var mediaMetricsHelper: (any MediaMetricsHelping)? { nil }
    open var isFullScreen = false
    open var privacyMarkerButton: UIButton { UIButton() }

    open func beginAction() {}
    open func videoRepresentation(completion: @escaping ((any PromotableVideoRepresentation)?) -> Void) { fatalError("There is no video ad") }
}
