// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// A client of the three protocols of PaperKit that describe a shared canvas. Every member is called through the
// protocol, so the program binds the names that an application conforming to them binds.

import CoreGraphics
import Darwin
import Foundation
import PaperKit

var failures = 0
func check(_ condition: Bool, _ label: String) {
	print(condition ? "ok:" : "FAIL:", label)
	if !condition { failures += 1 }
}

// Darling's CoreGraphics module has no Swift initializers for these; the C functions return owned objects.
@_silgen_name("CGBitmapContextCreate")
func createContext(_ data: UnsafeMutableRawPointer?, _ width: Int, _ height: Int, _ bitsPerComponent: Int, _ bytesPerRow: Int,
	_ space: CGColorSpace, _ bitmapInfo: UInt32) -> CGContext
@_silgen_name("CGBitmapContextCreateImage")
func createImage(_ context: CGContext) -> CGImage

final class Messenger: PaperKitLiveStreamMessenger {
	let messages: AsyncStream<Data>
	private let continuation: AsyncStream<Data>.Continuation
	private(set) var thumbnail: Data?

	init() { (messages, continuation) = AsyncStream.makeStream(of: Data.self) }

	func send(_ message: Data) throws {
		if message.isEmpty { throw CocoaError(.featureUnsupported) }
		continuation.yield(message)
	}
	func send(thumbnail: Data) throws { self.thumbnail = thumbnail }
}

final class Participants: ParticipantDetailsDataSource {
	var localParticipantID: String { "me" }
	func name(for participantID: String) -> String { "Name of \(participantID)" }
	func color(for participantID: String) -> CGColor {
		CGColor(colorSpace: CGColorSpaceCreateDeviceGray(), components: [0.25, 1])!
	}
	func avatarImage(for participantID: String, size: CGSize) async -> CGImage {
		await Task.yield()
		return createImage(createContext(nil, Int(size.width), Int(size.height), 8, 0, CGColorSpaceCreateDeviceGray(), 0))
	}
	func participantIsPresent(_ participantID: String) -> Bool { participantID == "me" }
}

final class Attachment: PaperKitStreamableAttachment {
	var liveStreamMessenger: (any PaperKitLiveStreamMessenger)?
	var participantDetailsDataSource: (any ParticipantDetailsDataSource)?
}

func firstMessage<M: PaperKitLiveStreamMessenger>(of messenger: M) async throws -> Data? {
	for try await message in messenger.messages { return message as? Data }
	return nil
}

// Not optimized, or the calls through PaperKitStreamableAttachment would become direct calls of Attachment.
@_optimize(none)
func use<A: PaperKitStreamableAttachment>(_ attachment: inout A) async throws {
	check(attachment.liveStreamMessenger == nil && attachment.participantDetailsDataSource == nil, "a new attachment is not shared")

	let messenger = Messenger()
	attachment.liveStreamMessenger = messenger
	attachment.participantDetailsDataSource = Participants()

	let shared = attachment.liveStreamMessenger!
	try shared.send(Data([1, 2, 3]))
	try shared.send(thumbnail: Data([4]))
	check(try await firstMessage(of: shared) == Data([1, 2, 3]), "a sent message arrives in messages")
	check(messenger.thumbnail == Data([4]), "send(thumbnail:) is a call of its own")
	var thrown: CocoaError?
	do { try shared.send(Data()) } catch { thrown = error as? CocoaError }
	check(thrown?.code == .featureUnsupported, "send passes the messenger's error on")

	let people = attachment.participantDetailsDataSource!
	check(people.localParticipantID == "me", "localParticipantID")
	check(people.name(for: "ann") == "Name of ann", "name(for:)")
	check(people.color(for: "ann").components?.first == 0.25, "color(for:)")
	check(people.participantIsPresent("me") && !people.participantIsPresent("ann"), "participantIsPresent")
	let image = await people.avatarImage(for: "ann", size: CGSize(width: 12, height: 7))
	check(image.width == 12 && image.height == 7, "avatarImage(for:size:)")

	attachment.liveStreamMessenger = nil
	check(attachment.liveStreamMessenger == nil, "the messenger can be removed")
}

setvbuf(stdout, nil, _IONBF, 0) // so that a crash does not lose the lines before it

var info = Dl_info()
let loaded = dladdr(dlsym(UnsafeMutableRawPointer(bitPattern: -2), "$s8PaperKit0aB19LiveStreamMessengerMp"), &info) != 0
check(loaded, "PaperKit is loaded")
if loaded { print("PaperKit:", String(cString: info.dli_fname)) }

var attachment = Attachment()
do { try await use(&attachment) } catch { check(false, "unexpected error: \(error)") }
print(failures == 0 ? "PASS: paperkit_protocols" : "FAIL: \(failures) checks")
exit(failures == 0 ? 0 : 1)
