// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import JetEngine
import SwiftUI

// The app's views name the object graph here. Nothing reads it from the environment, so the view is unchanged.
extension View {
	public func intentDispatcher(from graph: BaseObjectGraph) -> some View { self }

	public func actionDispatcher<Graph: BaseObjectGraph>(from graph: Graph) -> some View { self }
}
