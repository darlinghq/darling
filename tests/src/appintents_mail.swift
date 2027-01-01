// Copyright (C) 2026 Darling Developers
//
// AppIntents: the types of mail intents. An application's types can adopt them; the texts and the prepare() that they
// get without writing them. No display needed.
import AppIntents
import Foundation

func check(_ ok: Bool, _ what: String) {
	if !ok {
		print("FAIL: \(what)")
		exit(1)
	}
}

struct Finder<Entity: AppEntity>: EntityQuery {
	init() {}
	func entities(for identifiers: [Entity.ID]) async throws -> [Entity] { [] }
}

struct Account: MailAccount {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Account"
	static let defaultQuery = Finder<Account>()
	var id = "account"
	@Property(title: "Name") var displayName: String?
	@Property(title: "Address") var emailAddress: String
	init(_ name: String?, _ address: String) {
		displayName = name
		emailAddress = address
	}
}

struct Person: MailAddressee {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Person"
	static let defaultQuery = Finder<Person>()
	var id: String { emailAddress }
	@Property(title: "Name") var displayName: String?
	@Property(title: "Address") var emailAddress: String
	init(displayName: String?, emailAddress: String) {
		self.displayName = displayName
		self.emailAddress = emailAddress
	}
}

struct Box: Mailbox {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Box"
	static let defaultQuery = Finder<Box>()
	var id = "box"
	var name: String
	var account: Account?
}

struct Letter: MailMessage {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Letter"
	static let defaultQuery = Finder<Letter>()
	var displayRepresentation: DisplayRepresentation { "Letter" }
	var id = "letter"
	var sender = Person(displayName: "Ann", emailAddress: "ann@example.com")
	var to: [Person] = [], cc: [Person] = [], bcc: [Person] = [], replyTo: [Person] = []
	var subject: String?
	var body: AttributedString?
	var dateSent = Date(timeIntervalSince1970: 1), dateReceived = Date(timeIntervalSince1970: 2)
	var isRead = false, isJunk = false
	var attributes: [MailMessageAttribute] = []
	var mailbox: Box?
	var account: Account?
}

struct Send: SendMailIntent {
	static let title: LocalizedStringResource = "Send"
	var to: [Person] = [], cc: [Person] = [], bcc: [Person] = []
	var subject: String?
	var body: AttributedString?
	var attachments: [IntentFile] = []
	var account: Account?
	var inReplyTo: Letter?
	func perform() async throws -> some IntentResult { .result() }
}

final class Log: @unchecked Sendable { var prepared = 0 }

struct Mark: SetMailMessageIsReadIntent {
	static let title: LocalizedStringResource = "Mark"
	static let log = Log()
	var message = Letter()
	var read = true
	func prepare() async throws { Self.log.prepared += 1 }
	func perform() async throws -> some IntentResult { .result() }
}

func texts(_ value: some InstanceDisplayRepresentable) -> [String?] {
	let shown = value.displayRepresentation
	return [String(localized: shown.title), shown.subtitle.map { String(localized: $0) }]
}

func prepare(_ intent: some PreparableIntent) async throws { try await intent.prepare() }

/// Reaches the members through the protocol, as the system does.
func reply<S: SendMailIntent>(_ intent: inout S, to message: S.ReplyMessage, from account: S.Account)
	where S.ReplyMessage.Addressee == S.Addressee {
	intent.to = [message.sender]
	intent.cc = message.cc
	intent.subject = message.subject.map { "Re: " + $0 }
	intent.account = account
	intent.inReplyTo = message
	intent.bcc = message.bcc
	intent.body = message.body
	intent.attachments.append(IntentFile(data: Data("x".utf8), filename: "x.txt"))
}

/// Writes every member of a message through the protocol, then reads them.
func rewrite<M: MailMessage>(_ message: inout M, _ people: [M.Addressee], _ mailbox: M.Mailbox, _ account: M.Account) -> Bool {
	message.sender = people[0]
	message.to = [people[0]]
	message.cc = [people[1]]
	message.bcc = people
	message.replyTo = [people[1]]
	message.subject = "S"
	message.body = AttributedString("B")
	message.dateSent = Date(timeIntervalSince1970: 10)
	message.dateReceived = Date(timeIntervalSince1970: 20)
	message.isRead = true
	message.isJunk = true
	message.attributes = []
	message.mailbox = mailbox
	message.account = account
	func addresses(_ list: [M.Addressee]) -> [String] { list.map(\.emailAddress) }
	let (a, b) = (people[0].emailAddress, people[1].emailAddress)
	return addresses([message.sender]) == [a] && addresses(message.to) == [a] && addresses(message.cc) == [b]
		&& addresses(message.bcc) == [a, b] && addresses(message.replyTo) == [b] && message.subject == "S"
		&& message.body == AttributedString("B") && message.dateSent < message.dateReceived && message.isRead
		&& message.isJunk && message.attributes.isEmpty && message.mailbox?.name == mailbox.name
		&& message.account?.emailAddress == account.emailAddress
}

/// Changes a mailbox and an account through the protocols.
func rename<B: Mailbox>(_ mailbox: inout B, of account: B.Account) {
	var owner = account
	owner.displayName = "Owner"
	owner.emailAddress = "owner@example.com"
	mailbox.name += "!"
	mailbox.account = owner
}

func mark<I: SetMailMessageIsReadIntent>(_ intent: inout I, _ message: I.Message, read: Bool) -> Bool {
	intent.message = message
	intent.read = read
	return intent.message.id == message.id && intent.read == read
}

func makePerson<P: MailAddressee>(_ type: P.Type, _ name: String) -> P {
	var person = P(displayName: nil, emailAddress: name)
	person.displayName = name
	person.emailAddress += "@example.com"
	return person
}

@main
struct Test {
	static func main() async throws {
		check(texts(Account("Ann", "ann@example.com")) == ["Ann", "ann@example.com"], "account")
		check(texts(Account(nil, "ann@example.com")) == ["ann@example.com", nil], "account without a name")
		check(texts(Person(displayName: "Bob", emailAddress: "bob@example.com")) == ["Bob", "bob@example.com"], "addressee")
		check(texts(Person(displayName: "", emailAddress: "bob@example.com")) == ["bob@example.com", nil], "empty name")
		check(texts(Box(name: "Bills")) == ["Bills", nil], "mailbox")

		var letter = Letter()
		letter.subject = "Lunch"
		letter.cc = [Person(displayName: nil, emailAddress: "bob@example.com")]
		var send = Send()
		reply(&send, to: letter, from: Account(nil, "me@example.com"))
		check(send.to.map(\.emailAddress) == ["ann@example.com"] && send.cc.map(\.emailAddress) == ["bob@example.com"], "people")
		check(send.subject == "Re: Lunch" && send.account?.emailAddress == "me@example.com", "subject and account")
		check(send.inReplyTo?.id == "letter", "message that is answered")

		check(send.attachments.count == 1 && send.bcc.isEmpty && send.body == nil, "attachments")

		var box = Box(name: "Bills")
		rename(&box, of: Account(nil, "me@example.com"))
		check(box.name == "Bills!" && box.account.map(texts) == ["Owner", "owner@example.com"], "changed mailbox")
		let people = [makePerson(Person.self, "ann"), makePerson(Person.self, "bob")]
		check(texts(people[0]) == ["ann", "ann@example.com"], "changed addressee")
		check(rewrite(&letter, people, box, Account(nil, "me@example.com")), "members of a message")
		var intent = Mark()
		check(mark(&intent, letter, read: false), "members of the intent that marks a message")

		try await prepare(send)
		try await prepare(Mark())
		check(Mark.log.prepared == 1, "an intent's own prepare is used")

		check(MailMessageAttribute.allCases.isEmpty && MailMessageAttribute(rawValue: "read") == nil, "attributes")
		print("PASS: appintents_mail")
	}
}
