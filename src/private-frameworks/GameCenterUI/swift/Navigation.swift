// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit

// Not class-bound: applications pass one to the view controllers, so its layout has to be Apple's.
public protocol GameCenterNavigationProxy {
    func popViewController(animated: Bool)
    func pushViewController(_ viewController: NSViewController, animated: Bool)
}

public protocol GameCenterProductNavigationProxy: GameCenterNavigationProxy {
    func showAppProductPage(for identifier: String)
}

open class NavigationButton: NSButton {}

open class DynamicTypeTextField: NSTextField {}

// Open, so that the initializing entry point that applications call is exported.
open class GameLayerNavigationItem: NSObject {
    public var title: String?
    public var subtitle: String?
    public var hideBackButton: Bool
    open var rightBarButtonItem: NavigationButton?

    public init(title: String?, subtitle: String?, hideBackButton: Bool) {
        self.title = title
        self.subtitle = subtitle
        self.hideBackButton = hideBackButton
        super.init()
    }
}

// There is no Game Center, so every screen says that and shows nothing of a player.
public class BaseViewController: NSViewController {
    public final let navigationItem = GameLayerNavigationItem(title: nil, subtitle: nil, hideBackButton: false)

    public init() {
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }

    public override func loadView() {
        let root = NSView(frame: NSRect(x: 0, y: 0, width: 640, height: 480))
        let label = NSTextField(labelWithString: "Game Center is not available on this system.")
        label.alignment = .center
        label.frame = NSRect(x: 20, y: 228, width: 600, height: 24)
        label.autoresizingMask = [.width, .minYMargin, .maxYMargin]
        root.addSubview(label)
        view = root
    }
}
