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

// Typecheck test: SpriteKit is a Clang module with the warp grid calls the Swift overlay makes. Not run, only compiled:
//   swiftc -frontend -typecheck tests/src/spritekit_import.swift -target x86_64-apple-macosx26.0 -sdk <SDK>

import Foundation
import SpriteKit
import simd

func warpCalls(_ positions: [SIMD2<Float>]) -> (SKWarpGeometryGrid, NSColor, NSImage) {
    let grid = SKWarpGeometryGrid(__columns: 2, rows: 2, sourcePositions: positions, destPositions: nil)
    let moved = grid.__replacingDestPositions(positions).__replacingSourcePositions(positions)
    _ = (moved.numberOfColumns, moved.numberOfRows, moved.vertexCount,
         moved.sourcePosition(at: 0), moved.destPosition(at: 0))
    return (moved, NSColor.red, NSImage())
}

// Both protocols are Foundation's; SpriteKit must not declare them again.
func archiverDelegates() -> ((any NSKeyedArchiverDelegate)?, (any NSKeyedUnarchiverDelegate)?) {
    return (nil, nil)
}
