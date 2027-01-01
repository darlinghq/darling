// Copyright (C) 2026 Darling developers
//
// Transcriber as Journal and Voice Memos use it, without speech models: it is created and gives no results, no audio
// format suits it, and the analyzer keeps its modules and never calls the handler. Prints PASS.
// Build: swiftc -parse-as-library with the Darling Swift overlay modules, Darling's Speech module among them because
// these types are not in the public SDK, then link Darling's Speech.framework. 64-bit only.

import AVFoundation
import CoreMedia
import Foundation
import Speech

private func fail(_ message: String) -> Never {
    print("FAIL: \(message)")
    exit(1)
}

@main
struct SpeechTranscriberPrivateTest {
    static func main() async {
        let transcriber = Transcriber(locale: Locale(identifier: "en_US"), taskHint: .liveTranscription, modelOptions: nil,
                                      transcriptionOptions: [.punctuation, .emoji],
                                      reportingOptions: [.volatileResults, .multisegmentResults],
                                      attributeOptions: [.audioTimeRange])
        if transcriber.locale.identifier != "en_US" { fail("the locale is not kept") }
        do {
            for try await result in transcriber.multisegmentResults { fail("unexpected result \(result.earResultType)") }
            for try await _ in transcriber.results { fail("unexpected result") }
        } catch {
            fail("results should finish, got \(error)")
        }
        if !(await transcriber.availableCompatibleAudioFormats).isEmpty { fail("no audio format should be available") }

        do {
            _ = try await SpeechAnalyzer.bestAudioFormat(compatibleWith: [transcriber])
            fail("bestAudioFormat should throw")
        } catch {}
        let format = AVAudioFormat(standardFormatWithSampleRate: 16000, channels: 1)!
        do {
            _ = try await SpeechAnalyzer.bestAudioFormat(compatibleWith: [transcriber], considering: format)
            fail("bestAudioFormat(considering:) should throw")
        } catch {}

        let (input, continuation) = AsyncStream<AnalyzerInput>.makeStream()
        continuation.finish()
        let analyzer = SpeechAnalyzer(client: ClientInfo(identifier: "test"), inputSequence: input, audioFormat: format,
                                      modules: [transcriber], options: nil, restrictedLogging: false,
                                      analysisContext: AnalysisContext(),
                                      volatileRangeChangedHandler: { _, _, _ in fail("the handler was called") })
        let modules = await analyzer.modules
        if modules.count != 1 || modules[0] as? Transcriber !== transcriber { fail("the modules are not kept") }
        await analyzer.cancelAndFinishNow()
        print("PASS")
    }
}
