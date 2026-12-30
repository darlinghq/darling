// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

// GUESS: the fields are not known; trivial 88-byte (align 8) POD storage matches macOS 26 size and indirect calling convention.
public struct AlertConfiguration {
	private var storage: (UInt64, UInt64, UInt64, UInt64, UInt64, UInt64, UInt64, UInt64, UInt64, UInt64, UInt64) = (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
}
