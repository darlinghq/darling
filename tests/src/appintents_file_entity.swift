// Copyright (C) 2026 Darling Developers
//
// AppIntents: file identifiers, a file entity, IntentFile, an app enum and the value types of the standard types.
// Writes a file to the temporary directory and removes it. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.0 -O -o appintents_file_entity appintents_file_entity.swift
import AppIntents
import Foundation
import UniformTypeIdentifiers

struct Document: FileEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Document"
	static var defaultQuery = DocumentQuery()
	static var supportedContentTypes: [UTType] { [.item] }
	var id: FileEntityIdentifier
	var displayRepresentation: DisplayRepresentation { "A document" }
}

struct DocumentQuery: EntityQuery {
	func entities(for identifiers: [FileEntityIdentifier]) async throws -> [Document] { identifiers.map { Document(id: $0) } }
}

struct Picture: FileEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Picture"
	static var defaultQuery = PictureQuery()
	static var supportedContentTypes: [UTType] { [.png] }
	var id: FileEntityIdentifier
	var displayRepresentation: DisplayRepresentation { "A picture" }
}

struct PictureQuery: EntityQuery {
	func entities(for identifiers: [FileEntityIdentifier]) async throws -> [Picture] { [] }
}

enum Rotation: String, AppEnum {
	case left, right
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Rotation"
	static var caseDisplayRepresentations: [Rotation: DisplayRepresentation] = [.left: "Left", .right: "Right"]
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
func contentTypes<F: FileEntity>(_ type: F.Type) -> [UTType] { F.supportedContentTypes }
func identifier<E: AppEnum>(_ type: E.Type) -> String { E.persistentIdentifier }
func title<E: AppEnum>(_ value: E) -> LocalizedStringResource { value.localizedStringResource }
func valueType<V: _IntentValue>(_ type: V.Type) -> Any.Type { V.ValueType.self }
func unwrappedType<V: _IntentValue>(_ type: V.Type) -> Any.Type { V.UnwrappedType.self }
func path(_ url: URL?) -> String? { url?.resolvingSymlinksInPath().path }

check(contentTypes(Document.self) == [.item], "every file")
check(contentTypes(Picture.self) == [.png], "content types of its own")
check(!identifier(Rotation.self).isEmpty, "identifier of an enum")
check(title(Rotation.left).key == "Left", "title of a case")
check(valueType(String.self) == String.self && valueType(Rotation.self) == Rotation.self, "value type")
check(valueType([Int].self) == Int.self && unwrappedType([Int].self) == [Int].self, "types of an array")
check(valueType(Double?.self) == Double.self && unwrappedType(Bool?.self) == Bool.self, "types of an optional")

let url = FileManager.default.temporaryDirectory.appendingPathComponent("appintents file \(UUID().uuidString).txt")
let contents = Data("text".utf8)

func run() async throws {
	check((try? FileEntityIdentifier.file(url: url)) == nil, "no identifier for a file that does not exist (not documented)")
	try contents.write(to: url)
	defer { try? FileManager.default.removeItem(at: url) }

	let file = try FileEntityIdentifier.file(url: url)
	check(!file.isDraft && file.draftIdentifier == nil, "a file is no draft")
	let located = try await file.fileURL
	check(path(located) == path(url), "URL of a file")
	let again = try FileEntityIdentifier.file(url: url)
	check(file == again && Set([file, again]).count == 1, "the same file")
	let readBack = FileEntityIdentifier.entityIdentifier(for: file.entityIdentifierString)
	let readBackURL = try await readBack?.fileURL
	check(path(readBackURL) == path(url), "a file reads back from its string")
	check(EntityIdentifier(for: Document(id: file)).identifier == file.entityIdentifierString, "identifier of the entity")
	let decoded = try JSONDecoder().decode([FileEntityIdentifier].self, from: JSONEncoder().encode([file]))
	let decodedURL = try await decoded.first?.fileURL
	check(path(decodedURL) == path(url), "a file reads back from JSON")

	let draft = FileEntityIdentifier.draft(identifier: "new")
	check(draft.isDraft && draft.draftIdentifier == "new" && draft != file, "a draft")
	let draftURL = try await draft.fileURL
	check(draftURL == nil, "a draft has no URL")
	check(FileEntityIdentifier.entityIdentifier(for: draft.entityIdentifierString) == draft, "a draft reads back")

	let accent = FileEntityIdentifier.draft(identifier: "\u{301}a")
	check(FileEntityIdentifier.entityIdentifier(for: accent.entityIdentifierString) == accent, "a combining mark reads back")

	let onDisk = IntentFile(fileURL: url, type: .plainText)
	check(onDisk.fileURL == url && onDisk.data == contents && onDisk.type == .plainText, "a file on disk")
	check(onDisk.filename == url.lastPathComponent, "name of a file on disk")
	let inMemory = IntentFile(data: contents, filename: "a.txt")
	check(inMemory.fileURL == nil && inMemory.data == contents && inMemory.filename == "a.txt", "a file in memory")
	check(!inMemory.removedOnCompletion, "a file is kept")
}

check((try? FileEntityIdentifier.file(url: URL(string: "https://example.com/a")!)) == nil, "no identifier for a web page (not documented)")
let sem = DispatchSemaphore(value: 0)
Task {
	do { try await run() } catch { check(false, "threw \(error)") }
	sem.signal()
}
sem.wait()
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
