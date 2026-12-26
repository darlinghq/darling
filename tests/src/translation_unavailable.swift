// Copyright (C) 2026 Lubos Dolezel
//
// Translation on a system without translation models: no language pair is supported and translating fails.
// Build (x86_64): swiftc -frontend -c -parse-as-library with the Darling Swift overlay modules, then link
// Translation.framework.

import Darwin
import Foundation
import Translation

private func fail(_ message: String) -> Never {
    fputs("FAIL: \\(message)\\n", stderr)
    exit(1)
}

@main
struct TranslationUnavailableTest {
    static func main() async {
        let english = Locale.Language(identifier: "en")
        let german = Locale.Language(identifier: "de")

        let availability = LanguageAvailability()
        if await availability.status(from: english, to: german) != .unsupported { fail("pair should be unsupported") }

        var configuration = TranslationSession.Configuration(source: english, target: german)
        let version = configuration.version
        configuration.invalidate()
        if configuration.version == version || configuration.target != german { fail("invalidate") }

        let session = TranslationSession(installedSource: english, target: german)
        do {
            _ = try await session.translate("Hello")
            fail("translate should throw")
        } catch TranslationError.unsupportedLanguagePairing {
        } catch {
            fail("unexpected error \\(error)")
        }

        print("PASS")
    }
}
