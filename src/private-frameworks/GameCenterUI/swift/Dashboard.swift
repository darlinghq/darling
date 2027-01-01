// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import GameCenterUIShims

public enum DashboardLaunchContext {
    case appStore
}

public final class ObjectGraph {}

private let dashboardStub: Void =
    NSLog("GameCenterUI: JetDashboardViewController is a stub, Darling has no Game Center: no dashboard is shown")

private let profileStub: Void =
    NSLog("GameCenterUI: PlayerProfileViewController is a stub, Darling has no Game Center: no player profile is shown")

public final class JetDashboardViewController: BaseViewController {
    public init(playerId: String?, navigationProxy: (any GameCenterNavigationProxy)?, objectGraph: ObjectGraph?,
                launchContext: DashboardLaunchContext, request: GKDashboardRequest?) {
        _ = dashboardStub
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }
}

public final class PlayerProfileViewController: BaseViewController {
    public init(playerId: String?, navigationProxy: (any GameCenterNavigationProxy)?, objectGraph: ObjectGraph?) {
        _ = profileStub
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }
}
