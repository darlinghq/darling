//
// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

// Typecheck test: SceneKit and ModelIO together. It needs darling#4597, without which SceneKit declares its own empty
// MDLComponent and this fails. Not run, only compiled:
//   swiftc -frontend -typecheck tests/src/scenekit_modelio_import.swift -target arm64-apple-macosx26.0 -sdk <SDK>

import ModelIO
import SceneKit

func componentCalls(_ component: MDLComponent, _ object: MDLObject, _ node: SCNNode) -> Int {
    _ = (component, object)
    return node.childNodes.count
}
