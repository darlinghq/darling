// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import GameCenterUIShims

public struct Achievement {
    public var title: String
    public var detail: String
    public var fractionComplete: Double

    public init(title: String, detail: String, fractionComplete: Double) {
        self.title = title
        self.detail = detail
        self.fractionComplete = fractionComplete
    }
}

public enum AchievementsTheme {
    case vibrant
}

public struct AchievementCardLayout {
    public struct Metrics {
        public var cardSize: CGSize
        public var cornerRadius: CGFloat
        public var inset: CGFloat
        public var lineSpacing: CGFloat

        public init(cardSize: CGSize, cornerRadius: CGFloat, inset: CGFloat, lineSpacing: CGFloat) {
            self.cardSize = cardSize
            self.cornerRadius = cornerRadius
            self.inset = inset
            self.lineSpacing = lineSpacing
        }
    }
}

open class AchievementCard: NSView {
    public static var defaultMetrics: AchievementCardLayout.Metrics {
        AchievementCardLayout.Metrics(cardSize: CGSize(width: 240, height: 80), cornerRadius: 12,
                                      inset: 12, lineSpacing: 4)
    }

    public final let metrics: AchievementCardLayout.Metrics
    public final let theme: AchievementsTheme?
    public final var alwaysShowShadow = false { didSet { updateShadow() } }
    public final var model: Achievement? { didSet { updateText() } }

    private final let titleLabel = NSTextField(labelWithString: "")
    private final let detailLabel = NSTextField(labelWithString: "")

    public init(frame: CGRect, metrics: AchievementCardLayout.Metrics, theme: AchievementsTheme?) {
        self.metrics = metrics
        self.theme = theme
        super.init(frame: frame)
        wantsLayer = true
        addSubview(titleLabel)
        addSubview(detailLabel)
        layoutLabels()
    }

    public required init?(coder: NSCoder) { nil }

    open override func resizeSubviews(withOldSize oldSize: NSSize) {
        super.resizeSubviews(withOldSize: oldSize)
        layoutLabels()
    }

    open override func draw(_ dirtyRect: NSRect) {
        (theme == .vibrant ? NSColor.selectedControlColor : NSColor.controlBackgroundColor).setFill()
        NSBezierPath(roundedRect: bounds, xRadius: metrics.cornerRadius, yRadius: metrics.cornerRadius).fill()
    }

    // The view is not flipped: the title is the upper line.
    private final func layoutLabels() {
        let width = max(0, bounds.width - 2 * metrics.inset)
        let height: CGFloat = 20
        titleLabel.frame = NSRect(x: metrics.inset, y: bounds.height - metrics.inset - height,
                                  width: width, height: height)
        detailLabel.frame = titleLabel.frame.offsetBy(dx: 0, dy: -(height + metrics.lineSpacing))
    }

    private final func updateShadow() {
        guard alwaysShowShadow else {
            shadow = nil
            return
        }
        // Keys, because Darling declares these as methods and Apple's SDK as properties.
        let drop = NSShadow()
        drop.setValue(NSColor.black.withAlphaComponent(0.25), forKey: "shadowColor")
        drop.setValue(NSNumber(value: 6), forKey: "shadowBlurRadius")
        drop.setValue(NSValue(size: NSSize(width: 0, height: -2)), forKey: "shadowOffset")
        shadow = drop
    }

    private final func updateText() {
        titleLabel.stringValue = model?.title ?? ""
        detailLabel.stringValue = model?.detail ?? ""
    }
}

private let presenterStub: Void =
    NSLog("GameCenterUI: GameLayerAchievementsPresenter is a stub, Darling has no Game Center: no achievements are read")

private let achievementsStub: Void =
    NSLog("GameCenterUI: GameLayerAchievementsViewController is a stub, Darling has no Game Center: no achievements are shown")

open class GameLayerAchievementsPresenter {
    // Without Game Center a record has no achievements to present.
    public init(gameRecord: GKGameRecord?) {
        _ = presenterStub
    }
}

public final class GameLayerAchievementsViewController: BaseViewController {
    public init(presenter: GameLayerAchievementsPresenter, navigationProxy: (any GameCenterNavigationProxy)?) {
        _ = achievementsStub
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }
}
