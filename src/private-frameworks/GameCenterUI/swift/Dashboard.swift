// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import GameCenterUIShims

public enum DashboardLaunchContext {
    case appStore
}

public final class ObjectGraph {}

public final class JetDashboardViewController: BaseViewController {
    public init(playerId: String?, navigationProxy: (any GameCenterNavigationProxy)?, objectGraph: ObjectGraph?,
                launchContext: DashboardLaunchContext, request: GKDashboardRequest?) {
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }
}

public final class PlayerProfileViewController: BaseViewController {
    public init(playerId: String?, navigationProxy: (any GameCenterNavigationProxy)?, objectGraph: ObjectGraph?) {
        super.init(nibName: nil, bundle: nil)
    }

    public required init?(coder: NSCoder) { nil }
}
