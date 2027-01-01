// Copyright (C) 2026 Lubos Dolezel
//
// The conformances that swift_conformance_lookup.swift gets with dlopen(): of a Swift type, of an Objective-C class and of
// an imported C type.

import Darwin
import Foundation

extension ObjectIdentifier: @retroactive Error {}
extension NSRecursiveLock: @retroactive Error {}
extension timespec: @retroactive Error {}
