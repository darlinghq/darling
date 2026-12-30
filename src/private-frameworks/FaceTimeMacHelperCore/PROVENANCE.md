# FaceTimeMacHelperCore

A private framework: Apple documents nothing of it. The names and types are those of the Swift symbols that
applications import; names that no application imports are not here. No Apple binary was disassembled or listed, and
no `.swiftinterface` or SDK header was read.

`StubMacHelper` provides a logging stub conformance to `MacHelper` for `MacHelperBundle`.
MEASURED on macOS 26: `MemoryLayout<any MacHelper>.size` is 40, so `MacHelper` is not class-bound; `MemoryLayout<AlertConfiguration>.size` is 88, align 8 ([run 52210446898](https://github.com/cristim/darling/actions/runs/52210446898)).
GUESS: `SoundEventPlayerProtocol` has no requirement that Darling needs; `AlertConfiguration` fields are unknown and padded with 88 bytes of POD storage.
