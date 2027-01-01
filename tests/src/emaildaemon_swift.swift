// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The identifier that Mail gives to a message, made from its parts and read back. The expected values are what macOS's
// EmailDaemon returned for the same calls in a Darling guest.
// Prints PASS when everything holds; the exit code is the number of failed checks.

import EmailDaemon
import Foundation

@main
struct EntityIDTest {
    static func main() {
        var failures: Int32 = 0
        func check(_ condition: Bool, _ line: Int = #line) {
            if !condition {
                print("FAIL line \(line)")
                failures += 1
            }
        }

        check(MailMessageEntityID.delimiter == "%")
        check(MailMessageEntityID.Version.mailEntityVersion == "1")
        check(MailMessageEntityID.Version.searchIndexerEntityVersion == "2")

        let types: [NSFileProtectionType] = [.complete, .completeUnlessOpen, .completeUntilFirstUserAuthentication, .none]
        for (i, type) in types.enumerated() {
            let id = MailMessageEntityID(mailMessageID: "MSG1", uniqueIdentifier: "UNIQ2", fileProtectionType: type)
            check(id.encodedID == "1%1%\(i + 1)%MSG1%UNIQ2")
            check(id.mailMessageID == "MSG1" && id.uniqueIdentifier == "UNIQ2")
            check(id.version == "1" && id.bundleID == "com.apple.mail" && id.protectionClass == type)

            let read = MailMessageEntityID(with: id.encodedID)
            check(read?.encodedID == id.encodedID && read?.mailMessageID == "MSG1" && read?.uniqueIdentifier == "UNIQ2")
            check(read?.version == "1" && read?.bundleID == "1" && read?.protectionClass == type)
        }

        var id = MailMessageEntityID(mailMessageID: "", uniqueIdentifier: "", fileProtectionType: .complete)
        check(id.encodedID == "1%1%1%%")
        id.mailMessageID = "CHANGED"
        id.uniqueIdentifier = "OTHER"
        check(id.mailMessageID == "CHANGED" && id.uniqueIdentifier == "OTHER" && id.encodedID == "1%1%1%%")
        id.encodedID = "1%1%1%MSG1%UNIQ2"
        check(id.encodedID == "1%1%1%MSG1%UNIQ2" && id.mailMessageID == "CHANGED" && id.uniqueIdentifier == "OTHER")

        let odd = MailMessageEntityID(with: "a%b%c%d%e")
        check(odd?.version == "a" && odd?.bundleID == "b" && odd?.mailMessageID == "d" && odd?.uniqueIdentifier == "e")
        check(odd?.protectionClass == .completeUntilFirstUserAuthentication)
        for text in ["0", "5", "-1", "+2", "02", " 2", "", "2.0"] {
            check(MailMessageEntityID(with: "1%1%\(text)%M%U")?.protectionClass == .completeUntilFirstUserAuthentication)
        }
        let empty = MailMessageEntityID(with: "%%%%")
        check(empty?.version == "" && empty?.bundleID == "" && empty?.mailMessageID == "" && empty?.uniqueIdentifier == "")

        // The parts are not escaped, so an identifier with a "%" in a part cannot be read back.
        let split = MailMessageEntityID(mailMessageID: "A%B", uniqueIdentifier: "C", fileProtectionType: .complete)
        check(split.encodedID == "1%1%1%A%B%C" && MailMessageEntityID(with: split.encodedID) == nil)
        let other = NSFileProtectionType(rawValue: "Other")
        let unknown = MailMessageEntityID(mailMessageID: "M", uniqueIdentifier: "U", fileProtectionType: other)
        check(unknown.encodedID == "1%1%3%M%U" && unknown.protectionClass == other)

        for text in ["", "word", "a%b", "a%b%c", "a%b%c%d", "1%1%1%MSG1%UNIQ2%x"] {
            check(MailMessageEntityID(with: text) == nil)
        }

        print(failures == 0 ? "PASS" : "FAIL: \(failures)")
        exit(failures)
    }
}
