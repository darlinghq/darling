// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

// GUESS: no requirement is known. Applications only hand the controller on.
public protocol DaemonConnectionControlling {}

/// FaceTime and Phone make one at launch. Darling has no call daemon, so it connects to nothing and logs that.
public class DaemonConnectionController: DaemonConnectionControlling {
	public init() {
		NSLog("STUB: FaceTimeAuthentication.DaemonConnectionController connects to no daemon")
	}
}
