// Copyright (C) 2026 Darling Developers
//
// AppIntents: IntentPerson, its handles, the form in which it is encoded, what is shown for it, and a parameter and a
// property that hold one. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.0 -parse-as-library -O -o appintents_person appintents_person.swift
import AppIntents
import Foundation

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

func json<T: Encodable>(_ value: T) -> String {
	let encoder = JSONEncoder()
	encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes]
	return (try? encoder.encode(value)).map { String(decoding: $0, as: UTF8.self) } ?? "not encoded"
}

/// Checks the encoded form in both directions.
func checkForm<T: Codable & Equatable>(_ value: T, _ form: String) {
	check(json(value) == form, "form of \(value): \(json(value))")
	check((try? JSONDecoder().decode(T.self, from: Data(form.utf8))) == value, "reading \(form)")
}

struct Invite: AppIntent {
	static let title: LocalizedStringResource = "Invite"
	@Parameter(title: "Guest", mode: .email) var guest: IntentPerson
	@Parameter(mode: .emailOrPhone) var host: IntentPerson?
	func perform() async throws -> some IntentResult { .result() }
}

func shown(_ person: IntentPerson) -> String { String(localized: person.displayRepresentation.title) }

@main
struct Test {
	static func main() {
		let mail = IntentPerson.Handle(emailAddress: "a@example.com", label: .work)
		let phone = IntentPerson.Handle(phoneNumber: "555")
		check(mail.value == .emailAddress("a@example.com") && mail.label == .work, "email handle")
		check(phone.value == .phoneNumber("555") && phone.label == .other, "phone handle")
		check(IntentPerson.Handle(.phoneNumber("555")) == phone, "handle of a value")
		check(IntentPerson.Handle(applicationDefined: "u", label: "L").label == .custom("L"), "label of its own")
		check(IntentPerson.Handle(applicationDefined: "u").label == .other, "no label")

		var parts = PersonNameComponents()
		parts.givenName = "Gee"
		parts.familyName = "Eff"
		checkForm(IntentPerson.Identifier.contact("C"), #"{"_contact":"C"}"#)
		checkForm(IntentPerson.Identifier.applicationDefined("A"), #"{"_applicationDefined":"A"}"#)
		checkForm(IntentPerson.Identifier.unknown, #"{"_unknown":""}"#)
		checkForm(IntentPerson.Name.displayName("D"), #"{"_displayName":"D"}"#)
		checkForm(IntentPerson.Name.components(parts), #"{"_components":{"familyName":"Eff","givenName":"Gee"}}"#)
		checkForm(IntentPerson.Name.unknown, #"{"_unknown":""}"#)
		let labels: [(IntentPerson.Handle.Label, String)] = [
			(.home, "home"), (.work, "work"), (.mobile, "mobile"), (.iPhone, "iPhone"), (.main, "main"), (.homeFax, "homeFax"),
			(.workFax, "workFax"), (.pager, "pager"), (.school, "school"), (.other, "other"), (.custom("Boat"), "Boat"),
		]
		for (label, name) in labels { checkForm(label, #"{"_label":"\#(name)"}"#) }
		let mailForm = #"{"_label":{"_label":"work"},"_value":{"_emailAddress":"a@example.com"}}"#
		let phoneForm = #"{"_label":{"_label":"other"},"_value":{"_phoneNumber":"555"}}"#
		checkForm(mail, mailForm)
		checkForm(phone, phoneForm)
		checkForm(IntentPerson.Handle(applicationDefined: "u", label: "L"), #"{"_label":{"_label":"L"},"_value":{"_applicationDefined":"u"}}"#)

		// What cannot be read is unknown in an identifier or a name, and an error elsewhere.
		func read<T: Decodable>(_ type: T.Type, _ form: String) -> T? { try? JSONDecoder().decode(type, from: Data(form.utf8)) }
		for form in ["{}", #"{"_other":"x"}"#, #"{"_unknown":null}"#, #"{"_contact":1,"_displayName":1}"#] {
			check(read(IntentPerson.Identifier.self, form) == .unknown, "identifier in \(form)")
			check(read(IntentPerson.Name.self, form) == .unknown, "name in \(form)")
			check(read(IntentPerson.Handle.Value.self, form) == nil, "no value in \(form)")
			check(read(IntentPerson.Handle.Label.self, form) == nil, "no label in \(form)")
			check(read(IntentPerson.self, form) == nil, "no person in \(form)")
		}
		check(read(IntentPerson.Identifier.self, "[]") == nil, "no identifier in a list")
		check(read(IntentPerson.Identifier.self, #"{"_applicationDefined":"A","_contact":"C"}"#) == .contact("C"), "contact first")
		check(read(IntentPerson.Name.self, #"{"_components":{"givenName":"G"},"_displayName":"D"}"#) == .displayName("D"), "shown name first")
		check(read(IntentPerson.Handle.Value.self, #"{"_emailAddress":"E","_phoneNumber":"P"}"#) == .phoneNumber("P"), "phone number first")
		check(read(IntentPerson.Handle.Value.self, #"{"_emailAddress":1,"_applicationDefined":"A"}"#) == .applicationDefined("A"), "wrong type skipped")
		// A label of its own with the name of a known one is written like that one.
		check(json(IntentPerson.Handle.Label.custom("home")) == #"{"_label":"home"}"#, "form of a custom home")

		let bare = IntentPerson(handle: mail)
		check(bare.identifier == .unknown && bare.name == .unknown && bare.handle == mail, "person of a handle")
		check(bare.aliases.isEmpty && !bare.isMe && bare.image == nil, "the rest of a person of a handle")
		checkForm(bare, #"{"_aliases":[],"_handle":\#(mailForm),"_identifier":{"_unknown":""},"_image":null,"_isMe":false,"_name":{"_unknown":""}}"#)
		let full = IntentPerson(identifier: .contact("C"), name: .displayName("D"), handle: mail, aliases: [phone], isMe: true)
		checkForm(full, #"{"_aliases":[\#(phoneForm)],"_handle":\#(mailForm),"_identifier":{"_contact":"C"},"_image":null,"_isMe":true,"_name":{"_displayName":"D"}}"#)
		check(bare != full, "two people")
		let nobody = IntentPerson(identifier: .unknown, name: .unknown, handle: nil)
		check((try? JSONDecoder().decode(IntentPerson.self, from: JSONEncoder().encode(nobody))) == nobody, "person without a handle")

		check(shown(full) == "D", "shown by name")
		check(shown(bare) == "a@example.com", "shown by address")
		check(shown(IntentPerson(handle: IntentPerson.Handle(applicationDefined: "u"))) == "u", "shown by a handle of its own")
		check(shown(IntentPerson(identifier: .unknown, name: .components(parts), handle: phone)) == "Gee Eff", "shown by the parts of the name")
		check(shown(nobody).isEmpty, "nothing to show")
		check(String(localized: full.localizedStringResource) == "D", "string resource")
		check(full.displayRepresentation.subtitle == nil && full.displayRepresentation.image == nil, "only a title")

		for (mode, raw) in [(IntentPerson.ParameterMode.contact, "contact"), (.email, "email"), (.phone, "phone"), (.emailOrPhone, "emailOrPhone")] {
			check(mode.rawValue == raw && IntentPerson.ParameterMode(rawValue: raw) == mode, "mode \(raw)")
		}
		check(IntentPerson.ParameterMode(rawValue: "fax") == nil, "no such mode")
		check(Array(IntentPerson.defaultResolverSpecification).isEmpty, "no resolvers")

		let invite = Invite()
		check(invite.host == nil, "optional parameter")
		invite.guest = full
		invite.host = bare
		check(invite.guest == full && invite.host == bare, "parameters")
		let sender = EntityProperty<IntentPerson>(title: "Sender"), receiver = EntityProperty<IntentPerson?>()
		check(receiver.wrappedValue == nil, "optional property")
		sender.wrappedValue = full
		receiver.wrappedValue = bare
		check(sender.wrappedValue == full && receiver.wrappedValue == bare, "properties")

		print(failures == 0 ? "PASS" : "\(failures) checks failed")
		exit(failures == 0 ? 0 : 1)
	}
}
