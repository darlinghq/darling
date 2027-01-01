// Copyright (C) 2026 Lubos Dolezel
//
// Speech's AudioBufferSequence reads an audio file in PCM buffers, and SpeechDonation.donate() returns nil because
// there is no service to donate to.
// Build (arm64): swiftc -frontend -c -parse-as-library with the Darling Swift overlay modules, then link Speech.framework.
// 64-bit only: the Swift runtime has no i386 slice.

import AVFoundation
import Darwin
import Foundation
import Speech

private func fail(_ message: String) -> Never {
    fputs("FAIL: \(message)\n", stderr)
    exit(1)
}

// A 16-bit WAV file at 16 kHz whose frame i is i % 1000 in the first channel and the negation in the second.
private func wave(frames: Int, channels: Int = 1) -> Data {
    var data = Data()
    func put(_ value: Int, _ bytes: Int) {
        for i in 0..<bytes { data.append(UInt8(truncatingIfNeeded: value >> (8 * i))) }
    }
    let size = frames * channels * 2
    data.append(contentsOf: Array("RIFF".utf8))
    put(36 + size, 4)
    data.append(contentsOf: Array("WAVEfmt ".utf8))
    let header = [(16, 4), (1, 2), (channels, 2), (16000, 4), (32000 * channels, 4), (2 * channels, 2), (16, 2)]
    for (value, bytes) in header { put(value, bytes) }
    data.append(contentsOf: Array("data".utf8))
    put(size, 4)
    for i in 0..<frames {
        for channel in 0..<channels { put(channel == 0 ? i % 1000 : -(i % 1000), 2) }
    }
    return data
}

// The samples of each channel of a float or Int16 sequence, in units of the file's 16-bit samples.
private func samples(_ sequence: AudioBufferSequence, channels: Int) async throws -> [[Float]] {
    var iterator = sequence.makeAsyncIterator()
    var all = [[Float]](repeating: [], count: channels)
    while let buffer = try await iterator.next() {
        if buffer.frameLength == 0 { fail("empty buffer") }
        if Int(buffer.format.channelCount) != channels { fail("channel count \(buffer.format.channelCount)") }
        for channel in 0..<channels {
            for i in 0..<Int(buffer.frameLength) {
                if let data = buffer.floatChannelData {
                    all[channel].append(data[channel][i * buffer.stride] * 32768)
                } else if let data = buffer.int16ChannelData {
                    all[channel].append(Float(data[channel][i * buffer.stride]))
                } else {
                    fail("buffer is neither float nor Int16")
                }
            }
        }
    }
    if try await iterator.next() != nil { fail("next() after the end should stay nil") }
    return all
}

// Frame i must hold value(i) in the first channel and, if there is a second, its negation.
private func compare(_ data: [[Float]], _ indices: Range<Int>, tolerance: Float, _ value: (Int) -> Int) {
    for (channel, samples) in data.enumerated() {
        for i in indices where abs(samples[i] - Float(channel == 0 ? value(i) : -value(i))) > tolerance {
            fail("channel \(channel) frame \(i) is \(samples[i])")
        }
    }
}

@main
struct SpeechAudioBufferSequenceTest {
    static func main() async {
        let directory = URL(fileURLWithPath: NSTemporaryDirectory())
        let file = directory.appendingPathComponent("speech-\(getpid()).wav")
        let garbage = directory.appendingPathComponent("speech-\(getpid())-garbage.wav")
        defer {
            unlink(file.path)
            unlink(garbage.path)
        }

        do {
            try Data("not audio".utf8).write(to: garbage)

            // Longer than one buffer and not a multiple of it.
            try wave(frames: 10000).write(to: file)
            let native = try await samples(AudioBufferSequence(url: file, processingFormat: nil), channels: 1)
            if native[0].count != 10000 { fail("expected 10000 frames, got \(native[0].count)") }
            compare(native, 0..<10000, tolerance: 0.01) { $0 % 1000 }

            guard let half = AVAudioFormat(standardFormatWithSampleRate: 8000, channels: 1) else { fail("no format") }
            let resampled = try await samples(AudioBufferSequence(url: file, processingFormat: half), channels: 1)
            if resampled[0].count != 5000 { fail("expected 5000 frames, got \(resampled[0].count)") }
            // Away from the wraps the signal is a straight line, which a resampler keeps.
            compare(resampled, 2100..<2400, tolerance: 4) { 2 * $0 % 1000 }

            try wave(frames: 5000, channels: 2).write(to: file)
            let stereo = try await samples(AudioBufferSequence(url: file, processingFormat: nil), channels: 2)
            if stereo[0].count != 5000 { fail("expected 5000 stereo frames, got \(stereo[0].count)") }
            compare(stereo, 0..<5000, tolerance: 0.01) { $0 % 1000 }

            guard let packed = AVAudioFormat(commonFormat: .pcmFormatInt16, sampleRate: 16000, channels: 2,
                                             interleaved: true) else { fail("no interleaved format") }
            let integers = try await samples(AudioBufferSequence(url: file, processingFormat: packed), channels: 2)
            if integers[0].count != 5000 { fail("expected 5000 Int16 frames, got \(integers[0].count)") }
            compare(integers, 0..<5000, tolerance: 0) { $0 % 1000 }

            try wave(frames: 0).write(to: file)
            let empty = try await samples(AudioBufferSequence(url: file, processingFormat: nil), channels: 1)
            if !empty[0].isEmpty { fail("a file with no frames gave \(empty[0].count)") }
        } catch {
            fail("reading a WAV file threw \(error)")
        }

        // The last one names a readable local path, but is not a file URL.
        guard let remote = URL(string: "https://host" + file.path) else { fail("no URL") }
        for url in [directory.appendingPathComponent("speech-\(getpid())-missing.wav"), garbage, remote] {
            do {
                _ = try AudioBufferSequence(url: url, processingFormat: nil)
                fail("opening \(url) should throw")
            } catch {
                if (error as NSError).domain != NSOSStatusErrorDomain { fail("opening \(url) threw \(error)") }
            }
        }

        let donation = SpeechDonation(donorBundleID: "org.darlinghq.test", recordingDate: Date(), audioBuffers: [],
                                      locale: Locale(identifier: "en_US"), transcription: "hello",
                                      evaluation: .accurate, speechAttributes: [], taskHint: .dictation,
                                      audioSource: nil)
        if await donation.donate() != nil { fail("donate() should return nil") }

        print("PASS")
    }
}
