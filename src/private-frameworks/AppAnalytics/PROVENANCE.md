# AppAnalytics

A private framework: Apple documents nothing of it. What is known, and how:

- **Names and types:** the symbols that applications import. Swift symbols carry the types, so they give the
  signatures. Names that no application imports are not here.
- **Kinds, sizes and superclasses of the types:** the Swift and Objective-C runtime of macOS 26.7.3, asked for the names
  above through public functions.
- **Behaviour:** events of our own, sent through the framework of macOS 26.7.3 by a program that was compiled
  against this module, and compared with what this framework does (`tests/src/appanalytics_events.swift`). Comments
  marked QUIRK say what came from that, comments marked GUESS what is not known.

No Apple binary was disassembled or listed, and no `.swiftinterface` or SDK header was read.

## Different on purpose

- Events stay in the process: nothing is sent over the network and nothing is stored but the identifiers.
- Consent to diagnostics is no unless the application gives it.
- The identifiers and the consent to tracking are in the user defaults, not in the keychain, and each access group has its own.
