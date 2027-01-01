// SPDX-License-Identifier: GPL-3.0-or-later

import GameServices

public struct ShimGameServicesRoot: GameServiceRootProtocol {
	public let localPlayer: Ref<any Player>

	public init(localPlayer: Ref<any Player>) throws {
		self.localPlayer = localPlayer
	}
}
