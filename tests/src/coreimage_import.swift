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

// Typecheck test: CoreImage is a Clang module. Not run, only compiled:
//   swiftc -frontend -typecheck tests/src/coreimage_import.swift -target x86_64-apple-macosx26.0 -sdk <SDK>

import CoreImage

func imageCalls(_ filter: CIFilter, _ sampler: CISampler) -> CIImage? {
    _ = (sampler, filter.inputKeys)
    filter.setDefaults()
    return filter.outputImage
}
